#include "Ring.h"
#include "../PluginProcessor.h"

namespace ckt::ui
{
static constexpr float kA0 = 225.0f, kA1 = 495.0f;   // dial travel, degrees clockwise from 12 o'clock

juce::Point<float> RingPanel::slotCentre (int position)
{
    const float a = juce::degreesToRadians (135.0f + 54.0f * (float) position);
    return { cx + 148.0f * std::cos (a), cy + 116.0f * std::sin (a) };
}

// ============================================================================ SlotTile
SlotTile::SlotTile (CktAudioProcessor& p, int s, std::function<void (int)> onSelect)
    : slot (s), proc (p), select (std::move (onSelect))
{
    setTooltip (juce::String (slotBlurb (s)) + " Click to edit, drag onto another slot to swap them.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::String SlotTile::subtitle() const
{
    auto choice = [this] (const char* id) { const auto& d = def (id); return juce::String (d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, (int) std::lround (proc.getPlain (id)))]); };
    if (proc.getPlain (sid (slot, "on")) < 0.5f) return "off";
    switch (slot)
    {
        case kFilter: return choice ("filter_type").replace ("-P", "-p");
        case kEcho:   return choice ("echo_time").replace (" Dotted", " dotted").replace (" Triplet", " triplet");
        case kWash:   return choice ("wash_type");
        case kCrush:
        {
            const int t = (int) std::lround (proc.getPlain ("crush_type"));
            return t == 2 ? juce::String ("rate /") + juce::String (juce::roundToInt (proc.getPlain ("crush_rate")))
                          : juce::String (juce::roundToInt (proc.getPlain ("crush_bits"))) + "-bit";
        }
        case kPhase:  return choice ("phase_type");
        default:      return choice ("gate_rate");
    }
}

void SlotTile::setDepth (float d)
{
    if (std::abs (d - depth) > 0.01f || (d <= 0.0f) != (depth <= 0.0f)) { depth = d; repaint(); }
}

void SlotTile::paint (juce::Graphics& g)
{
    const auto& t = col::slot (slot);
    const bool on = proc.getPlain (sid (slot, "on")) > 0.5f;
    auto r = getLocalBounds().toFloat().reduced (5.0f);
    if (depth > 0.0f) drawGlow (g, r, t.acc, 6.0f, 5.0f, 2.5f * depth);
    juce::ColourGradient fill (t.deep.withAlpha (0.35f + 0.5f * depth), r.getX(), r.getY(), col::panel.withAlpha (0.95f), r.getX(), r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (selected ? juce::Colours::white : dropHover ? t.hi : t.acc.withAlpha (on ? 0.35f + 0.65f * depth : 0.2f));
    g.drawRoundedRectangle (r, 6.0f, selected || dropHover ? 1.6f : 1.2f);

    g.setColour (t.acc.withAlpha (on ? 1.0f : 0.35f));
    g.fillEllipse (r.getRight() - 9.0f, r.getY() + 3.5f, 5.0f, 5.0f);

    g.setColour ((on ? col::text : col::dim).withAlpha (on ? 0.7f + 0.3f * std::min (1.0f, depth * 2.0f) : 0.6f));
    g.setFont (LnF::inter (LnF::Weight::extraBold, 10.5f));
    g.drawText (slotTitle (slot), r.withHeight (17.0f).translated (0, 2.0f), juce::Justification::centred);
    g.setColour (col::text.withAlpha (on ? 0.75f : 0.4f));
    g.setFont (LnF::inter (LnF::Weight::medium, 7.5f));
    g.drawText (subtitle(), r.withTrimmedTop (16.0f).withHeight (10.0f), juce::Justification::centred);
    // how hard it works right now
    const auto bar = juce::Rectangle<float> (r.getX() + 8.0f, r.getBottom() - 3.5f, r.getWidth() - 16.0f, 1.6f);
    g.setColour (col::edge.brighter (0.2f));
    g.fillRoundedRectangle (bar, 0.8f);
    g.setColour (t.hi);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * depth), 0.8f);
}

void SlotTile::mouseDown (const juce::MouseEvent&) { dragging = false; }

void SlotTile::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() > 5)
        if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragging = true;
            dnd->startDragging (slot, this, juce::ScaledImage (createComponentSnapshot (getLocalBounds(), true, 2.0f), 2.0));
        }
}

void SlotTile::mouseUp (const juce::MouseEvent&)
{
    if (! dragging && select) select (slot);
    dragging = false;
}

void SlotTile::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    auto order = proc.getOrder();
    const int from = (int) d.description;
    auto a = std::find (order.begin(), order.end(), from), b = std::find (order.begin(), order.end(), slot);
    if (a != order.end() && b != order.end()) { std::iter_swap (a, b); proc.setOrder (order); }
    repaint();
}

// ============================================================================ BigDial
BigDial::BigDial (CktAudioProcessor& p) : proc (p), param (p.apvts.getParameter ("dial"))
{
    setTooltip (def ("dial").tip + " Double-click to snap it back to 0.");
}

bool BigDial::editable() const { return proc.getPlain ("mode") < 0.5f; }

void BigDial::setDial (float v)
{
    param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

void BigDial::mouseDown (const juce::MouseEvent&)
{
    if (! editable()) return;
    dragging = true;
    startValue = param->getValue();
    param->beginChangeGesture();
}
void BigDial::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float delta = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 900.0f : 260.0f);
    setDial (startValue + delta);
}
void BigDial::mouseUp (const juce::MouseEvent&)
{
    if (dragging) param->endChangeGesture();
    dragging = false;
}
void BigDial::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! editable()) return;
    param->beginChangeGesture(); setDial (0.0f); param->endChangeGesture();
}
void BigDial::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (! editable()) return;
    param->beginChangeGesture(); setDial (param->getValue() + w.deltaY * 0.15f); param->endChangeGesture();
}

void BigDial::refresh()
{
    const float v = editable() ? param->getValue() : proc.getEngine().macro.load();
    if (std::abs (v - shown) > 0.001f) { shown = v; repaint(); }
}

void BigDial::paint (juce::Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto order = proc.getOrder();
    const bool tr = ! editable();
    const float a0 = juce::degreesToRadians (kA0), a1 = juce::degreesToRadians (kA1);
    const float ang = a0 + shown * (a1 - a0);

    // ticks
    for (int i = 0; i <= 30; ++i)
    {
        const float t = (float) i / 30.0f, a = a0 + t * (a1 - a0);
        const float r0 = 89.0f, r1 = i % 5 == 0 ? 96.0f : 93.0f;
        g.setColour (t <= shown ? col::ringBlend (order, t).withAlpha (0.9f) : col::faint.withAlpha (0.6f));
        g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), 1.2f);
    }
    // track
    juce::Path track;
    track.addCentredArc (c.x, c.y, 74.0f, 74.0f, 0.0f, a0, a1, true);
    g.setColour (col::panel2.brighter (0.05f));
    g.strokePath (track, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // value arc, blending through the slot colours
    const int segs = 64;
    for (int i = 0; i < segs; ++i)
    {
        const float t0 = (float) i / segs, t1 = (float) (i + 1) / segs;
        if (t0 >= shown) break;
        juce::Path seg;
        seg.addCentredArc (c.x, c.y, 74.0f, 74.0f, 0.0f, a0 + t0 * (a1 - a0), a0 + std::min (t1, shown) * (a1 - a0) + 0.01f, true);
        const auto colr = col::ringBlend (order, t0);
        g.setColour (colr.withAlpha (0.22f));
        g.strokePath (seg, juce::PathStrokeType (20.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour (colr);
        g.strokePath (seg, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    // body
    const float br = 58.0f;
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - br - 3, c.y - br + 2, 2 * br + 6, 2 * br + 6);
    juce::ColourGradient body (juce::Colour (44, 44, 54), c.x, c.y - br, juce::Colour (14, 14, 18), c.x, c.y + br, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - br, c.y - br, 2 * br, 2 * br);
    g.setColour (juce::Colour (70, 70, 84));
    g.drawEllipse (c.x - br, c.y - br, 2 * br, 2 * br, 1.2f);
    g.setColour (juce::Colour (30, 30, 38));
    g.drawEllipse (c.x - br + 6, c.y - br + 6, 2 * br - 12, 2 * br - 12, 1.0f);
    // pointer
    juce::Path ptr;
    ptr.startNewSubPath (0.0f, -br + 8.0f); ptr.lineTo (0.0f, -br + 22.0f);
    g.setColour (juce::Colours::white);
    g.strokePath (ptr, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::rotation (ang).translated (c));
    // read-out
    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::bold, 8.0f, 0.8f));
    g.drawText (tr ? "BUILD" : "DIAL", juce::Rectangle<float> (c.x - 40, c.y - 30, 80, 12), juce::Justification::centred);
    g.setColour (col::text);
    g.setFont (LnF::inter (LnF::Weight::extraBold, 24.0f));
    g.drawText (juce::String (juce::roundToInt (shown * 100.0f)) + "%", juce::Rectangle<float> (c.x - 50, c.y - 17, 100, 30), juce::Justification::centred);
    g.setColour (tr ? col::rose().hi : col::ringBlend (order, shown).brighter (0.3f));
    g.setFont (LnF::inter (LnF::Weight::medium, 8.0f));
    g.drawText (tr ? "riding the curve" : shown < 0.005f ? "turn me" : "drag to ride", juce::Rectangle<float> (c.x - 50, c.y + 14, 100, 12), juce::Justification::centred);
}

// ============================================================================ RingPanel
RingPanel::RingPanel (CktAudioProcessor& p, std::function<void (int)> onSelect)
    : proc (p), dial (p), style (p.apvts, "ring_style", col::violet(), { "IN TURN", "TOGETHER" }),
      peak (p.apvts, "trans_peak", col::violet(), "PEAK")
{
    addAndMakeVisible (dial);
    for (int s = 0; s < kNumSlots; ++s)
    {
        tiles[(size_t) s] = std::make_unique<SlotTile> (p, s, onSelect);
        addAndMakeVisible (*tiles[(size_t) s]);
    }
    addAndMakeVisible (style);
    style.gap = 3;
    peak.titleSize = 7.5f; peak.valueSize = 8.5f; peak.titleH = 11; peak.valueH = 12;
    addChildComponent (peak);
}

void RingPanel::resized()
{
    dial.setBounds (juce::Rectangle<int> (200, 200).withCentre ({ (int) cx, (int) cy }));
    shownOrder = proc.getOrder();
    for (int j = 0; j < kNumSlots; ++j)
    {
        const auto c = slotCentre (j);
        tiles[(size_t) shownOrder[(size_t) j]]->setBounds (juce::Rectangle<int> (90, 42).withCentre (c.toInt()));
    }
    style.setBounds (12, 30, 64, 34);
    style.buttons[0]->setBounds (0, 0, 64, 15);
    style.buttons[1]->setBounds (0, 18, 64, 15);
    peak.setBounds (316, 26, 52, 64);
}

void RingPanel::setSelected (int s)
{
    for (int i = 0; i < kNumSlots; ++i) tiles[(size_t) i]->setSelected (i == s);
}

void RingPanel::refresh()
{
    if (proc.getOrder() != shownOrder) { resized(); repaint(); }
    auto& e = proc.getEngine();
    for (int s = 0; s < kNumSlots; ++s) tiles[(size_t) s]->setDepth (e.slotDepth[s].load());
    dial.refresh();
    const bool tr = proc.getPlain ("mode") > 0.5f;
    if (peak.isVisible() != tr) { peak.setVisible (tr); repaint(); }
    for (auto& t : tiles) t->repaint();
}

void RingPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r);
    g.setColour (col::text.withAlpha (0.9f));
    g.setFont (LnF::inter (LnF::Weight::bold, 9.0f, 2.0f));
    g.drawText ("FX RING", juce::Rectangle<float> (14, 8, 100, 16), juce::Justification::centredLeft);

    // legend
    struct L { const char* t; const Theme* th; };
    const L legend[] = { { "FILTER", &col::ice() }, { "SPACE", &col::violet() }, { "GLITCH", &col::rose() } };
    float x = 214.0f;
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f));
    for (auto& l : legend)
    {
        g.setColour (l.th->acc);
        g.fillEllipse (x, 13.0f, 6.0f, 6.0f);
        g.setColour (l.th->hi);
        g.drawText (l.t, juce::Rectangle<float> (x + 9.0f, 9.0f, 50.0f, 14.0f), juce::Justification::centredLeft);
        x += 52.0f;
    }

    // the orbit the slots sit on
    g.setColour (col::edge.withAlpha (0.8f));
    g.drawEllipse (cx - 148.0f, cy - 116.0f, 296.0f, 232.0f, 1.0f);

    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::regular, 8.0f));
    const bool tr = proc.getPlain ("mode") > 0.5f;
    g.drawText (tr ? "The build turns the dial: slots light up on the way to the drop." : "Slots light up and fade in as you turn.",
                juce::Rectangle<float> (0, r.getBottom() - 16.0f, r.getWidth(), 12.0f), juce::Justification::centred);
}
} // namespace ckt::ui
