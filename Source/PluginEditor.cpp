#include "PluginEditor.h"

using namespace ckt;
using namespace ckt::ui;

CktAudioProcessorEditor::CktAudioProcessorEditor (CktAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      mode (p.apvts, "mode", col::violet(), { "FX", "TRANSITION" }),
      input (p.apvts, "in_gain", col::violet(), "INPUT"),
      output (p.apvts, "out_gain", col::violet(), "OUTPUT"),
      presetBar (p), display (p), riser (p),
      ring (p, [this] (int s) { selectSlot (s); }),
      master (p),
      slotEditor (p, [this] { selectSlot (-1); }),
      perform (p)
{
    setLookAndFeel (&lnf);
    board.setLookAndFeel (&lnf);
    addAndMakeVisible (board);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &mode, &input, &output, &presetBar, &display, &riser, &ring, &master, &perform })
        board.addAndMakeVisible (c);
    board.addChildComponent (slotEditor);

    mode.gap = 0;
    auto gainText = [] (float v) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; };
    for (auto* k : { &input, &output })
    {
        k->format = gainText;
        k->titleSize = 7.5f; k->valueSize = 9.0f; k->titleH = 12; k->valueH = 13;
    }
    mode.setBounds (470, 22, 236, 34);
    input.setBounds (862, 6, 52, 66);
    output.setBounds (928, 6, 52, 66);
    presetBar.setBounds (16, 82, 968, 24);
    display.setBounds (16, 114, 968, 124);
    riser.setBounds (16, 246, 284, 274);
    ring.setBounds (310, 246, 380, 274);
    master.setBounds (700, 246, 284, 274);
    slotEditor.setBounds (700, 246, 284, 274);
    perform.setBounds (16, 528, 968, 78);

    setResizable (true, true);
    setResizeLimits (designW * 6 / 10, designH * 6 / 10, designW * 2, designH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) designW / designH);
    setSize (designW, designH);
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

void CktAudioProcessorEditor::selectSlot (int s)
{
    if (s == selected) s = -1;
    selected = s;
    slotEditor.setSlot (s);
    slotEditor.setVisible (s >= 0);
    master.setVisible (s < 0);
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
    riser.refresh();
    ring.refresh();
    perform.refresh();

    auto& e = proc.getEngine();
    const bool tr = proc.getPlain ("mode") > 0.5f;
    juce::String t1 = juce::String (e.bpm.load(), 1) + " BPM";
    juce::String t2 = (e.hostSync.load() ? "SYNC TO HOST  " : "INTERNAL  ") + juce::String (e.sigNum.load()) + "/" + juce::String (e.sigDen.load());
    auto i = hoverText();
    if (i.isEmpty())
        i = tr ? "TRANSITION: press GO and the build turns the dial for you, drops on the bar and snaps back. Hover over anything to learn what it does."
               : "FX: turn the big dial and the slots come in around the ring. Hover over anything to learn what it does.";
    if (t1 != tempoText || t2 != tempoSub || i != info || tr != lastTransition)
    {
        tempoText = t1; tempoSub = t2; info = i; lastTransition = tr;
        board.repaint (juce::Rectangle<int> (720, 16, 124, 46));
        board.repaint (juce::Rectangle<int> (16, 614, 968, 28));
    }
}

void CktAudioProcessorEditor::paintLogo (juce::Graphics& g, juce::Rectangle<float> r)
{
    // "CKT" in heavy italic, violet to rose, with a swoosh arrow running under it
    juce::GlyphArrangement ga;
    const auto f = LnF::inter (LnF::Weight::displayBlack, 44.0f, 1.0f);
    ga.addLineOfText (f, "CKT", 0.0f, 0.0f);
    juce::Path text;
    ga.createPath (text);
    const auto b = text.getBounds();
    text.applyTransform (juce::AffineTransform::translation (-b.getX(), -b.getY())
                            .sheared (-0.18f, 0.0f)
                            .translated (r.getX() + 10.0f, r.getY() + 8.0f));
    const auto tb = text.getBounds();

    juce::Path swoosh;
    swoosh.startNewSubPath (r.getX(), tb.getBottom() + 8.0f);
    swoosh.cubicTo (r.getX() + 60.0f, tb.getBottom() + 14.0f, tb.getRight() + 10.0f, tb.getBottom() + 6.0f, tb.getRight() + 52.0f, tb.getY() + 6.0f);
    const auto tip = swoosh.getCurrentPosition();
    juce::ColourGradient sg (col::ice().acc.withAlpha (0.2f), r.getX(), 0, col::rose().acc, tip.x, 0, false);
    sg.addColour (0.5, col::violet().acc);
    g.setGradientFill (sg);
    g.strokePath (swoosh, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path head;
    head.addTriangle (tip.x + 6.0f, tip.y - 6.0f, tip.x - 9.0f, tip.y - 3.0f, tip.x - 1.0f, tip.y + 9.0f);
    g.setColour (col::rose().acc);
    g.fillPath (head);

    for (int i = 3; i > 0; --i)
    {
        g.setColour (col::violet().acc.withAlpha (0.07f));
        g.strokePath (text, juce::PathStrokeType ((float) i * 3.0f));
    }
    juce::ColourGradient tg (col::violet().hi, tb.getX(), tb.getY(), col::rose().acc, tb.getRight(), tb.getBottom(), false);
    tg.addColour (0.55, col::violet().acc);
    g.setGradientFill (tg);
    g.fillPath (text);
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
    paintLogo (g, { 20.0f, 10.0f, 210.0f, 60.0f });

    // tagline
    g.setColour (col::text.withAlpha (0.9f));
    g.setFont (LnF::inter (LnF::Weight::bold, 10.0f, 2.4f));
    g.drawText ("PERFORMANCE MULTI-FX", juce::Rectangle<float> (250, 22, 210, 16), juce::Justification::centredLeft);
    g.setColour (col::violet().acc.withAlpha (0.6f));
    g.fillRect (250.0f, 44.0f, 120.0f, 1.0f);
    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::medium, 9.0f, 1.6f));
    g.drawText ("+ TRANSITION BUILDER", juce::Rectangle<float> (250, 52, 210, 14), juce::Justification::centredLeft);

    // mode label
    g.setColour (col::faint.brighter (0.3f));
    g.setFont (LnF::inter (LnF::Weight::bold, 7.0f, 1.6f));
    g.drawText ("MODE", juce::Rectangle<float> (470, 8, 100, 12), juce::Justification::centredLeft);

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

    // info bar
    {
        auto r = juce::Rectangle<float> (16, 614, 968, 28);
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
    g.setColour (col::faint.brighter (0.15f));
    g.setFont (LnF::inter (LnF::Weight::bold, 8.0f, 3.0f));
    g.drawText ("McEASTLAND MEDIA GROUP", juce::Rectangle<float> (0, 664, W, 20), juce::Justification::centred);
    g.setColour (col::violet().acc.withAlpha (0.35f));
    g.fillRect (W * 0.5f - 20.0f, 686.0f, 40.0f, 1.0f);
    juce::ignoreUnused (H);
}
