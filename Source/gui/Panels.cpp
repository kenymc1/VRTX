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

// ============================================================================ RISER
RiserPanel::RiserPanel (CktAudioProcessor& p)
    : proc (p),
      power (p.apvts, "riser_on", col::violet(), "ON"),
      noise (p.apvts, "riser_noise", col::violet(), "NOISE SWEEP"),
      up (p.apvts, "riser_up", col::violet(), "UP-LIFTER"),
      down (p.apvts, "riser_down", col::violet(), "DOWN-LIFTER"),
      cymbal (p.apvts, "riser_cymbal", col::violet(), "REV CYMBAL"),
      impact (p.apvts, "impact_on", col::rose(), "IMPACT"),
      impactType (p.apvts, "impact_type", col::rose()),
      level (p.apvts, "riser_level", col::violet(), "LEVEL"),
      tone (p.apvts, "riser_tone", col::violet(), "TONE"),
      width (p.apvts, "riser_width", col::violet(), "WIDTH"),
      tail (p.apvts, "riser_tail", col::violet(), "TAIL")
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &power, &noise, &up, &down, &cymbal, &impact, &impactType, &level, &tone, &width, &tail })
        addAndMakeVisible (c);
    level.format = [] (float v) { return v <= -35.9f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; };
    tone.format  = [] (float v) { return v < 34.0f ? juce::String ("Dark") : v < 67.0f ? juce::String ("Warm") : juce::String ("Bright"); };
    width.format = pct;
    tail.format  = [] (float v) { const char* t[] = { "Off", "1/4 bar", "1/2 bar", "1 bar" }; return juce::String (t[juce::jlimit (0, 3, (int) std::lround (v))]); };
    for (auto* k : { &level, &tone, &width, &tail }) { k->titleSize = 8.5f; k->valueSize = 10.0f; }
    shownOn = proc.getPlain ("riser_on") < 0.5f;   // so the first refresh sets the look
    refresh();
}

void RiserPanel::resized()
{
    power.setBounds (232, 8, 40, 18);
    noise.setBounds (14, 70, 124, 27);
    up.setBounds (146, 70, 124, 27);
    down.setBounds (14, 102, 124, 27);
    cymbal.setBounds (146, 102, 124, 27);
    impact.setBounds (14, 138, 124, 26);
    impactType.setBounds (146, 138, 124, 26);
    const int cx[] = { 36, 102, 168, 234 };
    Knob* k[] = { &level, &tone, &width, &tail };
    for (int i = 0; i < 4; ++i) k[i]->setBounds (cx[i] - 31, 172, 62, 78);
}

void RiserPanel::refresh()
{
    const bool on = proc.getPlain ("riser_on") > 0.5f;
    if (on != shownOn)
    {
        shownOn = on;
        for (juce::Component* c : std::initializer_list<juce::Component*> { &noise, &up, &down, &cymbal, &impact, &impactType, &level, &tone, &width, &tail })
            c->setAlpha (on ? 1.0f : 0.45f);
        repaint();
    }
}

void RiserPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, shownOn ? &col::violet() : nullptr);
    heading (g, "RISER", 14, 9);
    note (g, "Built-in sounds, locked to tempo.", { 14, 26, 256, 14 });
    g.setColour (col::faint);
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.5f));
    g.drawText ("SOUND", juce::Rectangle<float> (14, 52, 100, 14), juce::Justification::centredLeft);
    g.setColour (col::edge);
    g.fillRect (14.0f, 167.0f, r.getWidth() - 28.0f, 1.0f);
    const bool tr = proc.getPlain ("mode") > 0.5f;
    note (g, tr ? "Rises with the build, impact on the drop." : "Rises as you turn the big dial.",
          { 14, r.getBottom() - 20.0f, r.getWidth() - 28.0f, 14 }, juce::Justification::centred, 7.5f, col::faint.brighter (0.3f));
}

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
SlotEditor::SlotEditor (CktAudioProcessor& p, std::function<void()> onDone) : proc (p), done (std::move (onDone))
{
    doneButton.onClick = [this] { if (done) done(); };
    doneButton.setTooltip ("Back to MASTER.");
    addAndMakeVisible (doneButton);
}

void SlotEditor::setSlot (int s)
{
    if (s == slot) return;
    slot = s;
    knobs.clear(); chips.clear(); chipTitles.clear(); on.reset();
    if (s < 0) return;
    const auto& t = col::slot (s);
    styleButton (doneButton, t);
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
    doneButton.setBounds (222, 8, 50, 20);
    if (on != nullptr) on->setBounds (176, 8, 40, 20);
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
    note (g, "Drag it on the ring to change the order.", { 14, r.getBottom() - 20.0f, r.getWidth() - 28.0f, 14 },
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
    param->beginChangeGesture();
    param->setValueNotifyingHost (v ? 1.0f : 0.0f);
    param->endChangeGesture();
}

void Pad::mouseDown (const juce::MouseEvent&)
{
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

void Pad::resized() { rate.setBounds (getWidth() - 62, getHeight() - 24, 54, 17); }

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

    g.setColour (juce::Colours::white.withAlpha (0.75f + 0.25f * lit));
    g.setFont (LnF::inter (LnF::Weight::extraBold, 12.0f, 0.6f));
    g.drawText (padTitle (pad), juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 7.0f, r.getWidth() - 20.0f, 18.0f), juce::Justification::centredLeft);
    const bool latch = proc.getPlain ("pad_latch") > 0.5f;
    const juce::String state = lastOn ? (level > 0.05f ? (latch && ! held ? "LATCHED" : "PLAYING") : "WAITING FOR THE BEAT")
                                      : (latch ? "CLICK TO LATCH" : "HOLD");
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

void PerformPanel::resized()
{
    for (int i = 0; i < kNumPads; ++i) pads[(size_t) i]->setBounds (136 + i * 168, 7, 162, 64);
    latch.setBounds (814, 34, 62, 24);
    quant.setBounds (884, 34, 70, 24);
}

void PerformPanel::refresh() { for (auto& pd : pads) pd->refresh(); }

void PerformPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, &col::rose());
    heading (g, "PERFORM", 14, 10);
    note (g, "Hold a pad to play it over everything. Pads land on the beat.", { 14, 28, 116, 40 }, juce::Justification::topLeft, 7.5f);
    g.setColour (col::faint.brighter (0.2f));
    g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 1.5f));
    g.drawText ("PADS", juce::Rectangle<float> (814, 16, 62, 14), juce::Justification::centred);
    g.drawText ("QUANT", juce::Rectangle<float> (884, 16, 70, 14), juce::Justification::centred);
}
} // namespace ckt::ui
