#include "PluginEditor.h"

using namespace ckt;
using namespace ckt::ui;

CktAudioProcessorEditor::CktAudioProcessorEditor (CktAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      input (p.apvts, "in_gain", col::violet(), "INPUT"),
      output (p.apvts, "out_gain", col::violet(), "OUTPUT"),
      presetBar (p), display (p),
      ring (p, [this] (int s) { selectSlot (s); }),
      master (p),
      slotEditor (p),
      macros (p),
      perform (p),
      simplePage (p),
      fxRow (p)
{
    setLookAndFeel (&lnf);
    board.setLookAndFeel (&lnf);
    addAndMakeVisible (board);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &input, &output, &presetBar, &display, &slotEditor, &ring, &master, &macros, &perform, &simplePage, &fxRow, &simpleBtn, &fullBtn })
        board.addAndMakeVisible (c);

    auto gainText = [] (float v) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; };
    for (auto* k : { &input, &output })
    {
        k->format = gainText;
        k->titleSize = 7.5f; k->valueSize = 9.0f; k->titleH = 12; k->valueH = 13;
    }
    input.setBounds (862, 6, 52, 66);
    output.setBounds (928, 6, 52, 66);
    presetBar.setBounds (16, 82, 968, 24);
    display.setBounds (16, 114, 968, 104);
    ring.setBounds (310, 268, 380, 274);
    master.setBounds (700, 268, 284, 274);
    slotEditor.setBounds (16, 268, 284, 274);
    macros.setBounds (16, 550, 968, 86);
    simplePage.setBounds (16, 442, 968, 288);
    fxRow.setBounds (16, 740, 968, 122);

    // SIMPLE or FULL: the same sound either way, just more or fewer controls on screen
    for (auto* b : { &simpleBtn, &fullBtn })
    {
        ckt::ui::styleButton (*b, col::violet());
        b->setClickingTogglesState (false);
    }
    simpleBtn.setTooltip ("SIMPLE: the pads, five big knobs that each move several effects, and the eight FX knobs.");
    fullBtn.setTooltip ("FULL: every effect, the ring and the macros. Nothing you set on SIMPLE is lost.");
    simpleBtn.onClick = [this] { proc.setSimpleView (true); showView (true); };
    fullBtn.onClick = [this] { proc.setSimpleView (false); showView (false); };
    simpleBtn.setBounds (16, 226, 90, 30);
    fullBtn.setBounds (110, 226, 88, 30);

    // the VRTX logo opens About: the version, and how to use VRTX with a MIDI controller
    logoHotspot.setTooltip ("About VRTX: the version, and how to use VRTX with a MIDI controller.");
    logoHotspot.onClick = [this] { if (about != nullptr) about->show(); };
    logoHotspot.setBounds (16, 6, 224, 66);
    board.addAndMakeVisible (logoHotspot);
    about = std::make_unique<mcea::AboutSplash> (makeAboutInfo());
    about->setBounds (0, 0, designW, designH);
    board.addChildComponent (*about);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
    selectSlot (-1);
    showView (p.isSimpleView());
    seenLearn = p.learnCount();
    startTimerHz (30);
}

CktAudioProcessorEditor::~CktAudioProcessorEditor()
{
    stopTimer();
    board.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void CktAudioProcessorEditor::resized()
{
    board.setBounds (0, 0, designW, designH);
    board.setTransform (juce::AffineTransform::scale ((float) getWidth() / designW, (float) getHeight() / designH));
}

void CktAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (col::bg); }

mcea::AboutInfo CktAudioProcessorEditor::makeAboutInfo()
{
    mcea::AboutInfo i;
    i.name = "VRTX";
    i.tagline = "Performance multi-FX";
    i.version = JucePlugin_VersionString;
    i.drawLogo = [] (juce::Graphics& g, juce::Rectangle<float> box)
    {
        drawLogo (g, { box.getCentreX() - 105.0f, box.getCentreY() - 32.0f, 210.0f, 60.0f }, "VRTX");
    };
    juce::StringArray eight;
    for (size_t k = 0; k < 8 && k < paramDefs().size(); ++k) eight.add (paramDefs()[k].name);
    i.tips = mcea::standardMidiTips ("VRTX", eight,
        "Right-click any control and pick MIDI Learn, then turn a knob, fader or button on your controller.",
        "Right-click a control and pick Forget MIDI to let go of its knob.");
    auto& s = i.style;
    s.card = col::panel; s.edge = col::edge.brighter (0.3f);
    s.ink = col::text; s.label = col::text.withAlpha (0.72f); s.muted = col::dim;
    s.heading = col::violet().hi; s.accentLo = col::violet().lo; s.accentHi = col::rose().acc;
    s.font = [] (mcea::AboutWeight w, float size, float tracking)
    {
        using Wt = LnF::Weight;
        const Wt cw = w == mcea::AboutWeight::regular ? Wt::regular : w == mcea::AboutWeight::medium ? Wt::medium
                    : w == mcea::AboutWeight::bold ? Wt::bold : Wt::extraBold;
        return LnF::inter (cw, size, tracking);
    };
    s.drawCompanyLogo = [] (juce::Graphics& g, float cx, float cy) { drawCompanyLogo (g, cx, cy, 9.5f); };
    return i;
}

void CktAudioProcessorEditor::showView (bool simple)
{
    simpleView = simple;
    simpleBtn.setToggleState (simple, juce::dontSendNotification);
    fullBtn.setToggleState (! simple, juce::dontSendNotification);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &slotEditor, &ring, &master, &macros })
        c->setVisible (! simple);
    simplePage.setVisible (simple);
    perform.setBig (simple);
    perform.setBounds (simple ? juce::Rectangle<int> (16, 266, 968, 166) : juce::Rectangle<int> (16, 644, 968, 78));
    board.repaint();
}

void CktAudioProcessorEditor::selectSlot (int s)
{
    if (s < 0) s = proc.getOrder()[0];   // the editor always shows a slot
    selected = s;
    slotEditor.setSlot (s);
    ring.setSelected (s);
}

juce::String CktAudioProcessorEditor::hoverText() const
{
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    if (c == nullptr || ! board.isParentOf (c)) return {};
    for (; c != nullptr && c != &board; c = c->getParentComponent())
        if (auto* t = dynamic_cast<juce::TooltipClient*> (c))
        {
            auto s = t->getTooltip();
            if (s.isNotEmpty()) return s;
        }
    return {};
}

void CktAudioProcessorEditor::timerCallback()
{
    presetBar.refresh();
    display.refresh();
    ring.refresh();
    perform.refresh();
    macros.refresh();
    fxRow.refresh();
    if (proc.isSimpleView() != simpleView) showView (proc.isSimpleView());   // the host loaded a set

    auto& e = proc.getEngine();
    juce::String t1 = juce::String (e.bpm.load(), 1) + " BPM";
    juce::String t2 = (e.hostSync.load() ? "SYNC TO HOST  " : "INTERNAL  ") + juce::String (e.sigNum.load()) + "/" + juce::String (e.sigDen.load());
    juce::String i;
    const auto now = juce::Time::getMillisecondCounter();
    if (proc.learnCount() != seenLearn) { seenLearn = proc.learnCount(); learnedUntil = now + 4000; }
    const auto learning = proc.learningParam();
    if (! learning.empty())
        i = "MIDI LEARN: move a knob, fader or button on your controller to take over " + juce::String (def (learning).name)
          + ". Right-click it again to cancel.";
    else if (now < learnedUntil && ! proc.lastLearned().empty())
        i = juce::String (def (proc.lastLearned()).name) + " now follows your controller's " + proc.midiLabel (proc.lastLearned()) + ".";
    else
        i = hoverText();
    if (i.isEmpty())
        i = simpleView ? "SIMPLE: each big knob moves several effects at once. Tap FULL to fine tune, nothing you set here is lost."
                       : "Turn the big dial and the six effects come in around the ring. Click a slot to edit it. The 8 knobs below land on your keyboard.";
    if (t1 != tempoText || t2 != tempoSub || i != info)
    {
        tempoText = t1; tempoSub = t2; info = i;
        board.repaint (juce::Rectangle<int> (720, 16, 124, 46));
        board.repaint (juce::Rectangle<int> (16, 870, 968, 28));
    }
}

void CktAudioProcessorEditor::paintBoard (juce::Graphics& g)
{
    const auto W = (float) designW, H = (float) designH;
    g.fillAll (col::bg);
    {
        juce::ColourGradient glow (col::violet().deep.withAlpha (0.45f), W * 0.5f, 0.0f, col::bg.withAlpha (0.0f), W * 0.5f, 260.0f, true);
        g.setGradientFill (glow);
        g.fillRect (0.0f, 0.0f, W, 260.0f);
    }
    drawLogo (g, { 20.0f, 10.0f, 210.0f, 60.0f }, "VRTX");

    // tagline
    g.setColour (col::text.withAlpha (0.9f));
    g.setFont (LnF::inter (LnF::Weight::bold, 10.0f, 2.4f));
    g.drawText ("PERFORMANCE MULTI-FX", juce::Rectangle<float> (250, 22, 210, 16), juce::Justification::centredLeft);
    g.setColour (col::violet().acc.withAlpha (0.6f));
    g.fillRect (250.0f, 44.0f, 120.0f, 1.0f);
    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::medium, 9.0f, 1.6f));
    g.drawText ("SIX EFFECTS  +  PERFORM PADS", juce::Rectangle<float> (250, 52, 260, 14), juce::Justification::centredLeft);

    // tempo box
    {
        auto r = juce::Rectangle<float> (726, 22, 112, 34);
        g.setColour (col::panel);
        g.fillRoundedRectangle (r, 6.0f);
        const bool sync = proc.getEngine().hostSync.load();
        g.setColour ((sync ? col::violet().acc : col::edge.brighter (0.3f)).withAlpha (0.7f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (sync ? col::violet().acc : col::faint);
        g.fillEllipse (r.getX() + 8.0f, r.getY() + 9.0f, 5.0f, 5.0f);
        g.setColour (col::text);
        g.setFont (LnF::inter (LnF::Weight::extraBold, 12.0f));
        g.drawText (tempoText, r.withTrimmedLeft (18.0f).withHeight (21.0f).translated (0, 1.0f), juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (LnF::inter (LnF::Weight::bold, 7.0f, 0.8f));
        g.drawText (tempoSub, r.withTrimmedLeft (8.0f).withTrimmedTop (20.0f).withHeight (11.0f), juce::Justification::centredLeft);
        g.setColour (col::faint.brighter (0.3f));
        g.drawText ("TEMPO", juce::Rectangle<float> (726, 8, 100, 12), juce::Justification::centredLeft);
    }

    // header divider
    juce::ColourGradient line (col::edge.withAlpha (0.0f), 0, 76, col::violet().acc.withAlpha (0.5f), W * 0.5f, 76, false);
    line.addColour (1.0, col::edge.withAlpha (0.0f));
    g.setGradientFill (line);
    g.fillRect (16.0f, 76.0f, W - 32.0f, 1.0f);

    // view bar note
    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::regular, 10.5f));
    g.drawText (simpleView ? "Five big knobs, each moves several effects. The pads stay right here."
                           : "Every effect, the ring and the macros. SIMPLE is one tap away.",
                juce::Rectangle<float> (212, 226, 600, 30), juce::Justification::centredLeft);

    // info bar
    {
        auto r = juce::Rectangle<float> (16, 870, 968, 28);
        g.setColour (col::panel.withAlpha (0.8f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (col::violet().acc);
        g.fillEllipse (r.getX() + 11.0f, r.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setColour (col::text.withAlpha (0.82f));
        g.setFont (LnF::inter (LnF::Weight::regular, 9.5f));
        g.drawFittedText (info, r.withTrimmedLeft (24.0f).withTrimmedRight (12.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
    }

    // footer
    drawCompanyLogo (g, W * 0.5f, 926.0f, 9.5f);
    juce::ignoreUnused (H);
}
