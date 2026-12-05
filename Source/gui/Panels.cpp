#include "Panels.h"
#include "../PluginProcessor.h"

namespace ckt::ui
{
static void heading (juce::Graphics& g, const juce::String& text, float x, float y, juce::Colour c = col::text.withAlpha (0.9f))
{
    g.setColour (c);
    g.setFont (LnF::inter (LnF::Weight::bold, 9.0f, 2.0f));
    g.drawText (text, juce::Rectangle<float> (x, y, 200.0f, 16.0f), juce::Justification::centredLeft);
}

static void note (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, juce::Justification j = juce::Justification::centredLeft,
                  float size = 8.0f, juce::Colour c = col::dim)
{
    g.setColour (c);
    g.setFont (LnF::inter (LnF::Weight::regular, size));
    g.drawFittedText (text, r.toNearestInt(), j, 2, 0.9f);
}

static juce::String choiceText (const std::string& id, float v)
{
    const auto& d = def (id);
    return juce::String (d.choices[(size_t) juce::jlimit (0, (int) d.choices.size() - 1, (int) std::lround (v))]);
}

static juce::String pct (float v) { return juce::String (juce::roundToInt (v)) + "%"; }

// ============================================================================ MASTER
MasterPanel::MasterPanel (CktAudioProcessor& p)
    : proc (p),
      mix (p.apvts, "mix", col::violet(), "MIX"),
      loCut (p.apvts, "lo_cut", col::violet(), "LO CUT"),
      hiCut (p.apvts, "hi_cut", col::violet(), "HI CUT"),
      duck (p.apvts, "duck", col::violet(), "DUCK"),
      tails (p.apvts, "tails", col::violet(), "TAILS")
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &mix, &loCut, &hiCut, &duck, &tails }) addAndMakeVisible (c);
    mix.showTitle = false;
    mix.valueSize = 15.0f; mix.valueH = 20;
    mix.format = pct;
    auto hz = [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
    loCut.format = [hz] (float v) { return v <= 20.5f ? juce::String ("Off") : hz (v); };
    hiCut.format = [hz] (float v) { return v >= 19950.0f ? juce::String ("Off") : hz (v); };
    duck.format = pct;
    for (auto* k : { &loCut, &hiCut, &duck }) { k->titleSize = 8.5f; k->valueSize = 10.0f; }
}

void MasterPanel::resized()
{
    mix.setBounds (142 - 46, 46, 92, 112);
    const int cx[] = { 42, 100, 158 };
    Knob* k[] = { &loCut, &hiCut, &duck };
    for (int i = 0; i < 3; ++i) k[i]->setBounds (cx[i] - 29, 192, 58, 74);
    tails.setBounds (214, 214, 54, 22);
}

void MasterPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, &col::violet());
    heading (g, "MASTER", 14, 9);
    note (g, "after the ring", { 150, 9, 120, 16 }, juce::Justification::centredRight);
    note (g, "Wet and dry for the whole plugin.", { 14, 160, r.getWidth() - 28.0f, 14 }, juce::Justification::centred, 8.0f, col::faint.brighter (0.3f));
    g.setColour (col::edge);
    g.fillRect (14.0f, 182.0f, r.getWidth() - 28.0f, 1.0f);
    note (g, "ring out", { 206, 240, 70, 12 }, juce::Justification::centred, 7.5f);
    g.setColour (col::text.withAlpha (0.85f));
    g.setFont (LnF::inter (LnF::Weight::bold, 8.5f, 0.4f));
    g.drawText ("MIX", juce::Rectangle<float> (0, 30, r.getWidth(), 14), juce::Justification::centred);
}

// ============================================================================ SLOT EDITOR
SlotEditor::SlotEditor (CktAudioProcessor& p) : proc (p) {}

void SlotEditor::setSlot (int s)
{
    if (s == slot) return;
    slot = s;
    knobs.clear(); chips.clear(); chipTitles.clear(); on.reset();
    if (s < 0) return;
    const auto& t = col::slot (s);
    on = std::make_unique<ParamToggle> (proc.apvts, sid (s, "on"), t, "ON");
    addAndMakeVisible (*on);

    auto chip = [&] (const std::string& id, juce::String title, juce::StringArray labels = {})
    {
        chips.push_back (std::make_unique<ChoiceChips> (proc.apvts, id, t, labels));
        chipTitles.push_back (title);
        addAndMakeVisible (*chips.back());
    };
    auto knob = [&] (const std::string& id, juce::String title, std::function<juce::String (float)> f = {})
    {
        knobs.push_back (std::make_unique<Knob> (proc.apvts, id, t, title));
        knobs.back()->format = f;
        knobs.back()->titleSize = 8.5f;
        knobs.back()->valueSize = 10.0f;
        addAndMakeVisible (*knobs.back());
    };
    knob (sid (s, "amount"), "AMOUNT", pct);
    switch (s)
    {
        case kFilter:
            chip ("filter_type", "TYPE", { "HIGH-PASS", "LOW-PASS", "BAND-PASS" });
            knob ("filter_reso", "RESO", pct);
            knob ("filter_drive", "DRIVE", pct);
            break;
        case kEcho:
            chip ("echo_time", "TIME", { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/8T" });
            knob ("echo_feedback", "FEEDBACK", pct);
            knob ("echo_tone", "TONE", pct);
            knob ("echo_width", "WIDTH", pct);
            break;
        case kWash:
            chip ("wash_type", "SPACE", { "ROOM", "HALL", "PLATE", "CLOUD" });
            knob ("wash_size", "SIZE", pct);
            knob ("wash_tone", "TONE", pct);
            knob ("wash_width", "WIDTH", pct);
            break;
        case kCrush:
            chip ("crush_type", "TYPE", { "BITS + RATE", "BITS", "RATE" });
            knob ("crush_bits", "BITS", [] (float v) { return juce::String (v, 1) + " bit"; });
            knob ("crush_rate", "RATE", [] (float v) { return "/" + juce::String (v, 1); });
            knob ("crush_tone", "TONE", pct);
            break;
        case kPhase:
            chip ("phase_type", "TYPE", { "PHASER", "FLANGER", "JET" });
            chip ("phase_rate", "RATE", { "2 BAR", "1 BAR", "1/2", "1/4", "1/8", "1/16" });
            knob ("phase_depth", "DEPTH", pct);
            knob ("phase_feedback", "FEEDBACK", pct);
            break;
        default:
            chip ("gate_rate", "RATE", { "1/8", "1/16", "1/32", "1/16T", "1/8D" });
            knob ("gate_shape", "SHAPE", [] (float v) { return v < 25.0f ? juce::String ("Hard") : v < 70.0f ? juce::String ("Soft") : juce::String ("Pulse"); });
            knob ("gate_duty", "LENGTH", pct);
            break;
    }
    resized();
    repaint();
}

void SlotEditor::resized()
{
    if (on != nullptr) on->setBounds (232, 8, 40, 20);
    for (size_t i = 0; i < chips.size(); ++i)
        chips[i]->setBounds (14, 84 + (int) i * 38, getWidth() - 28, 20);
    const int n = (int) knobs.size();
    const int y = chips.size() > 1 ? 166 : 136;
    const float step = std::min (66.0f, (getWidth() - 28.0f) / (float) n);
    const float x0 = (getWidth() - step * (float) n) * 0.5f;
    for (int i = 0; i < n; ++i)
        knobs[(size_t) i]->setBounds (juce::roundToInt (x0 + step * (float) i), y, juce::roundToInt (step), 82);
}

void SlotEditor::paint (juce::Graphics& g)
{
    if (slot < 0) return;
    const auto& t = col::slot (slot);
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, &t);
    g.setColour (t.acc);
    g.fillEllipse (14.0f, 13.0f, 7.0f, 7.0f);
    heading (g, slotTitle (slot), 26, 9, t.hi);
    note (g, juce::String (slotBlurb (slot)), { 14, 32, r.getWidth() - 28.0f, 28 }, juce::Justification::topLeft, 8.0f);
    g.setColour (col::faint.brighter (0.2f));
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.5f));
    for (size_t i = 0; i < chipTitles.size(); ++i)
        g.drawText (chipTitles[i], juce::Rectangle<float> (14.0f, 68.0f + (float) i * 38.0f, 120.0f, 14.0f), juce::Justification::centredLeft);
    note (g, "Click a slot on the ring to edit it. Drag to reorder.", { 14, r.getBottom() - 20.0f, r.getWidth() - 28.0f, 14 },
          juce::Justification::centred, 7.5f, col::faint.brighter (0.3f));
}

// ============================================================================ PAD
Pad::Pad (CktAudioProcessor& p, int i)
    : proc (p), pad (i), param (p.apvts.getParameter (juce::String ("pad_") + padKey (i))),
      rate (p.apvts, std::string (padKey (i)) + "_rate", col::rose())
{
    rate.format = [this] (int v) { return choiceText (rate.id, (float) v).toUpperCase(); };
    addAndMakeVisible (rate);
    setTooltip (def (std::string ("pad_") + padKey (i)).tip + " The chip sets its length.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Pad::set (bool v)
{
    // the host sees one touch for as long as the pad plays, so it records the whole hold
    proc.setPad (pad, v);
}

void Pad::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showMidiMenu (*this, std::string ("pad_") + padKey (pad)); return; }
    const bool latch = proc.getPlain ("pad_latch") > 0.5f;
    const bool isOn = param->getValue() > 0.5f;
    if (latch) set (! isOn);
    else { held = true; set (true); }
    repaint();
}

void Pad::mouseUp (const juce::MouseEvent&)
{
    if (held) { held = false; if (proc.getPlain ("pad_latch") < 0.5f) set (false); }
    repaint();
}

void Pad::resized()
{
    if (big) rate.setBounds (getWidth() - 80, getHeight() - 34, 66, 22);
    else     rate.setBounds (getWidth() - 62, getHeight() - 24, 54, 17);
}

void Pad::refresh()
{
    const float l = proc.getEngine().padLevel[pad].load();
    const bool isOn = param->getValue() > 0.5f;
    if (std::abs (l - level) > 0.01f || isOn != lastOn) { level = l; lastOn = isOn; repaint(); }
}

void Pad::paint (juce::Graphics& g)
{
    const auto& t = col::rose();
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const float lit = std::max (level, lastOn ? 0.35f : 0.0f);
    if (lit > 0.0f) drawGlow (g, r, t.acc, 8.0f, 6.0f, 2.0f * lit);
    juce::ColourGradient fill (t.deep.withAlpha (0.4f + 0.6f * lit), r.getX(), r.getY(), col::panel2.interpolatedWith (t.lo, 0.5f * lit), r.getX(), r.getBottom(), false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (lastOn ? t.hi : t.acc.withAlpha (0.45f));
    g.drawRoundedRectangle (r, 8.0f, lastOn ? 1.6f : 1.1f);

    const bool latch = proc.getPlain ("pad_latch") > 0.5f;
    const juce::String state = lastOn ? (level > 0.05f ? (latch && ! held ? "LATCHED" : "PLAYING") : "WAITING FOR THE BEAT")
                                      : (latch ? "CLICK TO LATCH" : "HOLD");
    if (big)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f + 0.2f * lit));
        g.setFont (LnF::inter (LnF::Weight::extraBold, 18.0f, 0.8f));
        g.drawText (padTitle (pad), juce::Rectangle<float> (r.getX() + 14.0f, r.getY() + 10.0f, r.getWidth() - 28.0f, 26.0f), juce::Justification::centredLeft);
        g.setColour (lastOn ? t.hi : col::dim);
        g.setFont (LnF::inter (LnF::Weight::regular, 10.0f));
        g.drawText (lastOn ? (level > 0.05f ? "playing" : "waiting for the beat") : (latch ? "click to latch" : "hold to play"),
                    juce::Rectangle<float> (r.getX() + 14.0f, r.getY() + 36.0f, r.getWidth() - 28.0f, 16.0f), juce::Justification::centredLeft);
        g.setColour (lastOn ? t.hi : col::dim);
        g.setFont (LnF::inter (LnF::Weight::bold, 8.5f, 1.4f));
        g.drawText (latch ? "LATCH" : "HOLD", juce::Rectangle<float> (r.getX() + 14.0f, r.getBottom() - 30.0f, 80.0f, 16.0f), juce::Justification::centredLeft);
        return;
    }
    g.setColour (juce::Colours::white.withAlpha (0.75f + 0.25f * lit));
    g.setFont (LnF::inter (LnF::Weight::extraBold, 12.0f, 0.6f));
    g.drawText (padTitle (pad), juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 7.0f, r.getWidth() - 20.0f, 18.0f), juce::Justification::centredLeft);
    g.setColour (lastOn ? t.hi : col::dim);
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.2f));
    g.drawText (state, juce::Rectangle<float> (r.getX() + 10.0f, r.getBottom() - 21.0f, r.getWidth() - 80.0f, 14.0f), juce::Justification::centredLeft);
}

// ============================================================================ PERFORM
PerformPanel::PerformPanel (CktAudioProcessor& p)
    : proc (p), latch (p.apvts, "pad_latch", col::rose(), "LATCH"), quant (p.apvts, "pad_quant", col::rose())
{
    for (int i = 0; i < kNumPads; ++i) { pads[(size_t) i] = std::make_unique<Pad> (p, i); addAndMakeVisible (*pads[(size_t) i]); }
    addAndMakeVisible (latch);
    quant.format = [] (int v) { return choiceText ("pad_quant", (float) v).toUpperCase(); };
    addAndMakeVisible (quant);
}

void PerformPanel::setBig (bool b)
{
    big = b;
    for (auto& pd : pads) pd->setBig (b);
    resized();
    repaint();
}

void PerformPanel::resized()
{
    if (big)
    {
        for (int i = 0; i < kNumPads; ++i) pads[(size_t) i]->setBounds (14 + i * 198, 38, 188, 116);
        latch.setBounds (818, 66, 128, 26);
        quant.setBounds (818, 118, 128, 26);
        return;
    }
    for (int i = 0; i < kNumPads; ++i) pads[(size_t) i]->setBounds (136 + i * 168, 7, 162, 64);
    latch.setBounds (814, 34, 62, 24);
    quant.setBounds (884, 34, 70, 24);
}

void PerformPanel::refresh() { for (auto& pd : pads) pd->refresh(); }

void PerformPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, &col::rose());
    if (big)
    {
        g.setColour (col::text.withAlpha (0.9f));
        drawSpaced (g, "PERFORM", { 16, 10, 100, 18 }, LnF::inter (LnF::Weight::bold, 10.5f, 3.0f));
        note (g, "Hold a pad to play it over everything. Pads land on the beat.", { 112, 10, 500, 18 }, juce::Justification::centredLeft, 9.0f);
        g.setColour (col::faint.brighter (0.3f));
        g.setFont (LnF::inter (LnF::Weight::bold, 8.0f, 1.6f));
        g.drawText ("PADS", juce::Rectangle<float> (818, 48, 128, 14), juce::Justification::centred);
        g.drawText ("QUANT", juce::Rectangle<float> (818, 100, 128, 14), juce::Justification::centred);
        return;
    }
    heading (g, "PERFORM", 14, 10);
    note (g, "Hold a pad to play it over everything. Pads land on the beat.", { 14, 28, 116, 40 }, juce::Justification::topLeft, 7.5f);
    g.setColour (col::faint.brighter (0.2f));
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.5f));
    g.drawText ("PADS", juce::Rectangle<float> (814, 16, 62, 14), juce::Justification::centred);
    g.drawText ("QUANT", juce::Rectangle<float> (884, 16, 70, 14), juce::Justification::centred);
}
// ============================================================================ MACROS
MacroPanel::MacroPanel (CktAudioProcessor& p) : proc (p)
{
    for (int k = 0; k < kNumMacros; ++k)
    {
        auto* kn = knobs.add (new Knob (p.apvts, "macro" + std::to_string (k + 1), col::violet(), "MACRO " + juce::String (k + 1)));
        kn->titleSize = 7.5f; kn->valueSize = 9.5f; kn->titleH = 12; kn->valueH = 13;
        addAndMakeVisible (kn);
    }
    refresh();
}

juce::Rectangle<float> MacroPanel::rowBox (int k, int r)
{
    const float x = cardX0 + (float) k * (cardW + cardGap) + 68.0f + (float) (r / 4) * 63.0f;
    const float y = cardY + 15.0f + (float) (r % 4) * 14.5f;
    return { x, y, 60.0f, 12.0f };
}

void MacroPanel::resized()
{
    for (int k = 0; k < knobs.size(); ++k)
        knobs[k]->setBounds (juce::roundToInt (cardX0 + (float) k * (cardW + cardGap) + 6.0f), (int) cardY + 3, 56, 68);
}

void MacroPanel::refresh()
{
    bool changed = false;
    if (proc.macroSerial() != seenSerial)
    {
        seenSerial = proc.macroSerial();
        for (int k = 0; k < kNumMacros; ++k)
        {
            rows[(size_t) k].clear();
            for (const auto& t : proc.macroTargets (k)) rows[(size_t) k].push_back ({ t.id, t.depth, t.slot });
        }
        changed = true;
    }
    for (int k = 0; k < kNumMacros; ++k)
    {
        const float v = proc.getPlain ("macro" + std::to_string (k + 1));
        if (std::abs (v - shownVal[(size_t) k]) > 0.2f) { shownVal[(size_t) k] = v; changed = true; }
    }
    if (changed) repaint();
}

bool MacroPanel::hit (juce::Point<float> pos, int& macro, int& row) const
{
    for (int k = 0; k < kNumMacros; ++k)
        for (int i = 0; i < (int) rows[(size_t) k].size(); ++i)
            if (rowBox (k, i).expanded (1.5f).contains (pos)) { macro = k; row = i; return true; }
    macro = row = -1;
    return false;
}

static juce::String shortName (const std::string& id)
{
    auto n = juce::String (def (id).name).toUpperCase();
    return n.replace ("FEEDBACK", "FDBK").replace (" AMOUNT", " AMT").replace ("LENGTH", "LEN");
}

void MacroPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, &col::violet());
    heading (g, "MACROS", 14, 8);
    note (g, "Right-click a knob: Assign to Macro. Drag a row for depth.", { 14, 26, 114, 46 },
          juce::Justification::topLeft, 7.5f);
    const auto& t = col::violet();
    for (int k = 0; k < kNumMacros; ++k)
    {
        const juce::Rectangle<float> card (cardX0 + (float) k * (cardW + cardGap), cardY, cardW, cardH);
        g.setColour (col::panel2.withAlpha (0.7f));
        g.fillRoundedRectangle (card, 6.0f);
        g.setColour (col::edge.brighter (0.2f));
        g.drawRoundedRectangle (card.reduced (0.5f), 6.0f, 1.0f);
        const auto& list = rows[(size_t) k];
        g.setColour (col::faint.brighter (0.3f));
        g.setFont (LnF::inter (LnF::Weight::bold, 6.5f, 1.0f));
        g.drawText (list.empty() ? "NOTHING ON IT" : juce::String ((int) list.size()) + " OF " + juce::String (kMacroSlots),
                    juce::Rectangle<float> (card.getX() + 68.0f, card.getY() + 3.0f, 120.0f, 10.0f), juce::Justification::centredLeft);
        if (list.empty())
        {
            note (g, "Right-click a knob anywhere and pick Assign to Macro " + juce::String (k + 1) + ".",
                  { card.getX() + 68.0f, card.getY() + 18.0f, 122.0f, 30.0f }, juce::Justification::topLeft, 7.5f);
            continue;
        }
        const float amt = shownVal[(size_t) k] / 100.0f;
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const auto& row = list[(size_t) i];
            const auto b = rowBox (k, i);
            const bool hot = (k == hoverMacro && i == hoverRow) || (k == dragMacro && i == dragRow);
            g.setColour (hot ? col::panel2.brighter (0.25f) : col::panel2.brighter (0.08f));
            g.fillRoundedRectangle (b, 3.0f);
            // how far it goes: right of centre turns the knob up, left turns it down; the bright part is where the macro has it now
            const float mid = b.getCentreX(), half = b.getWidth() * 0.5f;
            const float w = std::abs (half * row.depth);
            g.setColour (t.acc.withAlpha (0.28f));
            g.fillRoundedRectangle (std::min (mid, mid + half * row.depth), b.getY(), std::max (1.0f, w), b.getHeight(), 3.0f);
            if (amt > 0.0f)
            {
                g.setColour (t.acc.withAlpha (0.7f));
                g.fillRoundedRectangle (std::min (mid, mid + half * row.depth * amt), b.getBottom() - 2.5f, std::max (1.0f, w * amt), 2.5f, 1.0f);
            }
            g.setColour (col::text.withAlpha (0.35f));
            g.fillRect (mid - 0.5f, b.getY() + 1.0f, 1.0f, b.getHeight() - 2.0f);
            g.setColour (col::text.withAlpha (hot ? 1.0f : 0.85f));
            g.setFont (LnF::inter (LnF::Weight::bold, 6.5f, 0.2f));
            g.drawFittedText (shortName (row.id), b.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }
}

void MacroPanel::mouseDown (const juce::MouseEvent& e)
{
    int k, i;
    dragMacro = dragRow = -1;
    if (! hit (e.position, k, i)) return;
    const auto row = rows[(size_t) k][(size_t) i];
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addSectionHeader (juce::String (def (row.id).name) + " on Macro " + juce::String (k + 1));
        m.addItem (1, "Remove from Macro " + juce::String (k + 1));
        m.addItem (2, "Turn it up as the macro goes up");
        m.addItem (3, "Turn it down as the macro goes up");
        juce::Component::SafePointer<MacroPanel> safe (this);
        const auto id = row.id;
        const int slot = row.slot;
        const float depth = row.depth;
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, id, k, slot, depth] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->proc.unassignMacro (id);
            else if (r == 2) safe->proc.setMacroDepth (k, slot, std::abs (depth) < 0.01f ? 0.5f : std::abs (depth));
            else if (r == 3) safe->proc.setMacroDepth (k, slot, std::abs (depth) < 0.01f ? -0.5f : -std::abs (depth));
            safe->refresh();
        });
        return;
    }
    dragMacro = k; dragRow = i; dragStart = row.depth;
}

void MacroPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMacro < 0) return;
    auto& row = rows[(size_t) dragMacro][(size_t) dragRow];
    const float d = juce::jlimit (-1.0f, 1.0f, dragStart + (float) e.getDistanceFromDragStartX() / 60.0f - (float) e.getDistanceFromDragStartY() / 120.0f);
    row.depth = d;
    proc.setMacroDepth (dragMacro, row.slot, d);
    seenSerial = proc.macroSerial();
    repaint();
}

void MacroPanel::mouseUp (const juce::MouseEvent&) { dragMacro = dragRow = -1; repaint(); }

void MacroPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    int k, i;
    if (e.mods.isPopupMenu() || ! hit (e.position, k, i)) return;
    auto& row = rows[(size_t) k][(size_t) i];
    row.depth = row.depth < 0.0f ? -0.5f : 0.5f;
    proc.setMacroDepth (k, row.slot, row.depth);
    repaint();
}

void MacroPanel::mouseMove (const juce::MouseEvent& e)
{
    int k, i;
    hit (e.position, k, i);
    if (k != hoverMacro || i != hoverRow) { hoverMacro = k; hoverRow = i; repaint(); }
}

void MacroPanel::mouseExit (const juce::MouseEvent&) { hoverMacro = hoverRow = -1; repaint(); }

juce::String MacroPanel::getTooltip()
{
    if (hoverMacro >= 0 && hoverRow >= 0 && hoverRow < (int) rows[(size_t) hoverMacro].size())
    {
        const auto& row = rows[(size_t) hoverMacro][(size_t) hoverRow];
        const int pctDepth = juce::roundToInt (row.depth * 100.0f);
        return juce::String (def (row.id).name) + " moves " + juce::String (std::abs (pctDepth)) + "% of its travel "
             + (pctDepth < 0 ? "down" : "up") + " when Macro " + juce::String (hoverMacro + 1)
             + " is all the way up. Drag to change, double-click for 50%, right-click to remove.";
    }
    return "MACROS: one knob, many moves. Right-click any knob and pick Assign to Macro, then MIDI learn the macro to play it from your controller.";
}

// ============================================================================ SIMPLE PAGE
static const char* simpleBlurb (int k)
{
    static const char* b[] = { "stutter, gate and repeats", "filter rise and swirl", "reverb and echo tails",
                               "drive and bit crush", "ping-pong and stereo" };
    return b[k];
}

/** What each big knob drives, as chips under it (label, colour). */
static std::vector<std::pair<juce::String, const Theme*>> simpleDrives (int k)
{
    switch (k)
    {
        case kChop:  return { { "GATE", &col::rose() }, { "STUTTER", &col::rose() }, { "ECHO", &col::violet() } };
        case kSweep: return { { "FILTER", &col::ice() }, { "RESO", &col::ice() }, { "PHASE", &col::ice() } };
        case kSpace: return { { "WASH", &col::violet() }, { "ECHO", &col::violet() }, { "DUCK", nullptr } };
        case kDirt:  return { { "CRUSH", &col::rose() }, { "DRIVE", &col::ice() } };
        default:     return { { "ECHO", &col::violet() }, { "WASH", &col::violet() }, { "STEREO", &col::ice() } };
    }
}

const Theme& SimplePage::themeFor (int k)
{
    static const Theme blue { { 110, 140, 255 }, { 180, 196, 255 }, { 70, 90, 230 }, { 26, 34, 92 } };
    switch (k) { case kChop: case kDirt: return col::rose(); case kSweep: return col::ice(); case kSpace: return col::violet(); default: return blue; }
}

SimplePage::SimplePage (CktAudioProcessor& p)
    : proc (p), mix (p.apvts, "mix", col::violet(), "MIX"), tails (p.apvts, "tails", col::violet(), "TAILS")
{
    for (int k = 0; k < kNumSimple; ++k)
    {
        auto* kn = knobs.add (new Knob (p.apvts, simpleKey (k), themeFor (k), simpleTitle (k)));
        kn->showTitle = false;
        kn->valueSize = 15.0f; kn->valueH = 26;
        kn->format = pct;
        addAndMakeVisible (kn);
    }
    mix.showTitle = false;
    mix.valueSize = 15.0f; mix.valueH = 26;
    mix.format = pct;
    addAndMakeVisible (mix);
    addAndMakeVisible (tails);
}

void SimplePage::resized()
{
    const float colW = (float) knobsW / (float) kNumSimple;
    for (int k = 0; k < kNumSimple; ++k)
    {
        const int cx = juce::roundToInt (colW * ((float) k + 0.5f));
        knobs[k]->setBounds (cx - 64, 66, 128, 152);
    }
    const int mx = knobsW + 8, mw = getWidth() - mx;
    mix.setBounds (mx + mw / 2 - 64, 60, 128, 152);
    tails.setBounds (mx + mw / 2 - 48, 246, 96, 24);
}

void SimplePage::paint (juce::Graphics& g)
{
    auto knobsBox = juce::Rectangle<float> (0.0f, 0.0f, (float) knobsW, (float) getHeight());
    drawPanel (g, knobsBox, &col::violet());
    const float colW = (float) knobsW / (float) kNumSimple;
    for (int k = 0; k < kNumSimple; ++k)
    {
        const auto& t = themeFor (k);
        const float x0 = colW * (float) k;
        if (k > 0)
        {
            g.setColour (col::edge.brighter (0.15f));
            g.fillRect (x0, 18.0f, 1.0f, (float) getHeight() - 36.0f);
        }
        g.setGradientFill (juce::ColourGradient (t.hi, x0, 18.0f, t.acc, x0 + colW, 40.0f, false));
        g.setFont (LnF::inter (LnF::Weight::extraBold, 20.0f, 1.2f));
        g.drawText (simpleTitle (k), juce::Rectangle<float> (x0, 16.0f, colW, 26.0f), juce::Justification::centred);
        note (g, simpleBlurb (k), { x0 + 6.0f, 42.0f, colW - 12.0f, 14.0f }, juce::Justification::centred, 9.0f);

        g.setColour (col::faint.brighter (0.25f));
        g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.6f));
        g.drawText ("DRIVES", juce::Rectangle<float> (x0, 220.0f, colW, 12.0f), juce::Justification::centred);

        // the chips: up to two on the first line, the rest under them
        const auto drives = simpleDrives (k);
        const auto font = LnF::inter (LnF::Weight::bold, 7.5f, 0.6f);
        auto chipW = [&] (const juce::String& s) { return juce::GlyphArrangement::getStringWidth (font, s) + 20.0f; };
        for (int line = 0; line < 2; ++line)
        {
            const int a = line == 0 ? 0 : 2, b = line == 0 ? std::min (2, (int) drives.size()) : (int) drives.size();
            if (a >= b) continue;
            float total = 0.0f;
            for (int i = a; i < b; ++i) total += chipW (drives[(size_t) i].first) + (i > a ? 4.0f : 0.0f);
            float x = x0 + (colW - total) * 0.5f;
            const float y = 238.0f + (float) line * 22.0f;
            for (int i = a; i < b; ++i)
            {
                const auto& d = drives[(size_t) i];
                const float w = chipW (d.first);
                auto r = juce::Rectangle<float> (x, y, w, 16.0f);
                const auto c = d.second != nullptr ? d.second->acc : col::dim;
                g.setColour (c.withAlpha (0.14f));
                g.fillRoundedRectangle (r, 8.0f);
                g.setColour (c.withAlpha (0.55f));
                g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
                g.setColour (c);
                g.fillEllipse (r.getX() + 6.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
                g.setColour (col::text.withAlpha (0.9f));
                g.setFont (font);
                g.drawText (d.first, r.withTrimmedLeft (12.0f).withTrimmedRight (4.0f), juce::Justification::centred);
                x += w + 4.0f;
            }
        }
    }

    // MASTER
    const float mx = (float) knobsW + 8.0f;
    auto m = juce::Rectangle<float> (mx, 0.0f, (float) getWidth() - mx, (float) getHeight());
    drawPanel (g, m, &col::violet());
    g.setColour (col::text.withAlpha (0.9f));
    drawSpaced (g, "MASTER", { mx + 14.0f, 10.0f, 100.0f, 16.0f }, LnF::inter (LnF::Weight::bold, 10.0f, 2.6f));
    note (g, "after the ring", { mx + 80.0f, 10.0f, m.getWidth() - 94.0f, 16.0f }, juce::Justification::centredRight, 8.0f);
    g.setColour (col::text.withAlpha (0.85f));
    g.setFont (LnF::inter (LnF::Weight::bold, 11.0f, 1.0f));
    g.drawText ("MIX", juce::Rectangle<float> (mx, 40.0f, m.getWidth(), 16.0f), juce::Justification::centred);
    note (g, "wet and dry for the whole plugin", { mx + 6.0f, 212.0f, m.getWidth() - 12.0f, 14.0f }, juce::Justification::centred, 8.5f);
    g.setColour (col::edge.brighter (0.2f));
    g.fillRect (mx + 12.0f, 234.0f, m.getWidth() - 24.0f, 1.0f);
}

// ============================================================================ FX ROW
FxRow::FxRow (CktAudioProcessor& p)
    : proc (p), gateRate (p.apvts, "gate_rate", col::rose())
{
    for (int i = 0; i < 8; ++i)
    {
        const std::string id = fxRowId (i);
        const auto& t = i == 0 ? col::violet() : i == 2 ? col::ice() : col::slot (i == 1 ? kFilter : i - 2);
        auto* kn = knobs.add (new Knob (p.apvts, id, t, fxRowTitle (i)));
        kn->showValue = false;
        kn->titleSize = 9.0f; kn->titleH = 18;
        addAndMakeVisible (kn);
    }
    gateRate.format = [] (int v) { return choiceText ("gate_rate", (float) v).toUpperCase(); };
    gateRate.setTooltip ("How fast the GATE chops.");
    addAndMakeVisible (gateRate);
    styleButton (learn, col::violet());
    learn.setTooltip ("Pick one of the eight knobs, then turn a knob on your controller to take it over.");
    learn.onClick = [this]
    {
        juce::PopupMenu m;
        m.addSectionHeader ("MIDI learn one of the eight");
        for (int i = 0; i < 8; ++i)
        {
            const auto lbl = proc.midiLabel (fxRowId (i));
            m.addItem (i + 1, juce::String (i + 1) + "  " + fxRowTitle (i) + (lbl.isNotEmpty() ? "   (" + lbl + ")" : juce::String()));
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&learn), [this] (int r)
        {
            if (r >= 1 && r <= 8) proc.startMidiLearn (fxRowId (r - 1));
        });
    };
    addAndMakeVisible (learn);
    shown.fill (-1.0f);
}

void FxRow::resized()
{
    for (int i = 0; i < 8; ++i)
        knobs[i]->setBounds (juce::roundToInt (centreX (i)) - 36, 12, 72, 66);
    gateRate.setBounds (874, 44, 50, 20);
    learn.setBounds (16, 80, 108, 22);
}

void FxRow::refresh()
{
    for (int i = 0; i < 8; ++i)
    {
        const float v = proc.getPlain (fxRowId (i));
        if (std::abs (v - shown[(size_t) i]) > 0.05f) { shown[(size_t) i] = v; repaint (juce::Rectangle<int> (juce::roundToInt (centreX (i)) - 40, 80, 80, 22)); }
    }
}

void FxRow::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, &col::violet());
    g.setColour (col::text.withAlpha (0.9f));
    drawSpaced (g, "FX", { 16.0f, 12.0f, 60.0f, 18.0f }, LnF::inter (LnF::Weight::bold, 11.0f, 3.0f));
    note (g, "the 8 knobs on your\nkeyboard land here", { 16.0f, 34.0f, 140.0f, 30.0f }, juce::Justification::topLeft, 9.0f);
    g.setColour (col::edge.brighter (0.2f));
    g.fillRect (796.0f, 18.0f, 1.0f, r.getHeight() - 36.0f);
    note (g, "rate", { 874.0f, 66.0f, 50.0f, 12.0f }, juce::Justification::centred, 7.5f);

    for (int i = 0; i < 8; ++i)
    {
        const auto& t = i == 0 ? col::violet() : i == 2 ? col::ice() : col::slot (i == 1 ? kFilter : i - 2);
        const auto id = std::string (fxRowId (i));
        const float v = proc.getPlain (id);
        const juce::String txt = juce::String (juce::roundToInt (v)) + "%";
        const auto font = LnF::inter (LnF::Weight::medium, 11.0f);
        const float tw = juce::GlyphArrangement::getStringWidth (font, txt);
        const float total = 14.0f + 6.0f + tw;
        const float x = centreX (i) - total * 0.5f;
        auto badge = juce::Rectangle<float> (x, 84.0f, 14.0f, 14.0f);
        g.setColour (t.lo);
        g.fillRoundedRectangle (badge, 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (LnF::inter (LnF::Weight::extraBold, 8.5f));
        g.drawText (juce::String (i + 1), badge, juce::Justification::centred);
        g.setColour (col::text);
        g.setFont (font);
        g.drawText (txt, juce::Rectangle<float> (x + 20.0f, 83.0f, tw + 4.0f, 16.0f), juce::Justification::centredLeft);
    }
}
} // namespace ckt::ui
