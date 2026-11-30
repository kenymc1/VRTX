#include "TopDisplay.h"
#include "../PluginProcessor.h"
#include "../dsp/EngineParams.h"

namespace ckt::ui
{

TopDisplay::TopDisplay (CktAudioProcessor& p)
    : proc (p),
      trigger (p.apvts, "trans_trigger", col::violet(), { "PRESS GO", "LOOP" }),
      length (p.apvts, "trans_bars", col::violet(), { "1", "2", "4", "8" })
{
    go.setTooltip (def ("trans_go").tip);
    styleButton (go, col::rose());
    go.setClickingTogglesState (false);
    // GO is a trigger: pressing switches it on, letting go switches it off. The build itself
    // runs until the drop, so the button shows the build, not the switch.
    goAttach = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter ("trans_go"), [] (float) {});
    go.onStateChange = [this]
    {
        const bool down = go.isDown();
        if (down == goHeld) return;
        goHeld = down;
        if (down) { goAttach->beginGesture(); goAttach->setValueAsPartOfGesture (1.0f); }
        else { goAttach->setValueAsPartOfGesture (0.0f); goAttach->endGesture(); }
    };
    addAndMakeVisible (go);
    addAndMakeVisible (trigger);
    addAndMakeVisible (length);
    length.gap = 3;
    curve.setTooltip (def ("trans_curve").tip + " Click to change.");
    styleButton (curve, col::violet());
    curveAttach = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter ("trans_curve"),
        [this] (float v) { curveShape = (int) std::lround (v); repaint(); });
    curveAttach->sendInitialUpdate();
    curve.onClick = [this] { curveAttach->setValueAsCompleteGesture ((float) ((curveShape + 1) % 3)); };
    addAndMakeVisible (curve);
}

void TopDisplay::paintOverChildren (juce::Graphics& g)
{
    if (! curve.isVisible()) return;
    // the curve shape drawn on its button
    auto cb = curve.getBounds().toFloat().reduced (8.0f, 5.0f);
    juce::Path c;
    for (int i = 0; i <= 20; ++i)
    {
        const float x = i / 20.0f, y = buildCurve (curveShape, x);
        const juce::Point<float> pt (cb.getX() + x * cb.getWidth(), cb.getBottom() - y * cb.getHeight());
        if (i == 0) c.startNewSubPath (pt); else c.lineTo (pt);
    }
    g.setColour (juce::Colours::white);
    g.strokePath (c, juce::PathStrokeType (1.4f));
}

bool TopDisplay::transition() const { return proc.getPlain ("mode") > 0.5f; }

void TopDisplay::resized()
{
    go.setBounds (362, 5, 40, 17);
    trigger.setBounds (408, 5, 112, 17);
    length.setBounds (574, 5, 94, 17);
    curve.setBounds (742, 4, 42, 19);
}

void TopDisplay::refresh()
{
    auto& e = proc.getEngine();
    const bool tr = transition();
    go.setVisible (tr && proc.getPlain ("trans_trigger") < 0.5f);
    {
        const int st = proc.getEngine().buildState.load();
        const bool live = st == (int) Engine::Build::armed || st == (int) Engine::Build::building;
        go.setToggleState (live || goHeld, juce::dontSendNotification);
        const juce::String txt = live ? "STOP" : "GO";
        if (go.getButtonText() != txt) go.setButtonText (txt);
    }
    trigger.setVisible (tr); length.setVisible (tr); curve.setVisible (tr);

    // meters with a little fall and a peak hold
    const float in[4] = { e.inPeak[0].load(), e.inPeak[1].load(), e.outPeak[0].load(), e.outPeak[1].load() };
    for (int i = 0; i < 4; ++i)
    {
        const float db = gainToDb (in[i]);
        meter[(size_t) i] = std::max (db, meter[(size_t) i] - 1.6f);
        if (db >= hold[(size_t) i]) { hold[(size_t) i] = db; holdAge[(size_t) i] = 0; }
        else if (++holdAge[(size_t) i] > 40) hold[(size_t) i] = std::max (db, hold[(size_t) i] - 1.0f);
    }

    // build waveform
    const int st = e.buildState.load();
    const float prog = e.buildProgress.load();
    if (st == (int) Engine::Build::building)
    {
        if (lastState != st || prog + 0.5f < lastProgress) wave.fill (0.0f);
        const int b = juce::jlimit (0, bins - 1, (int) (prog * bins));
        const float pk = std::max (in[2], in[3]);
        const int from = lastState == st ? juce::jlimit (0, b, (int) (lastProgress * bins)) : b;
        for (int i = from; i <= b; ++i) wave[(size_t) i] = std::max (wave[(size_t) i] * (i == b ? 1.0f : 0.0f), pk);
    }
    lastState = st; lastProgress = prog;
    ++blink;

    // spectrum
    if (! tr)
    {
        const int w = e.fifoWrite.load (std::memory_order_acquire);
        for (int i = 0; i < 2048; ++i) fftData[(size_t) i] = e.fifo[(w - 2048 + i) & (Engine::fifoSize - 1)];
        std::fill (fftData.begin() + 2048, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable (fftData.data(), 2048);
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        for (int i = 0; i < 1024; ++i)
        {
            const float db = gainToDb (fftData[(size_t) i] / 512.0f, -100.0f);
            spectrum[(size_t) i] = db > spectrum[(size_t) i] ? db : spectrum[(size_t) i] * 0.85f + db * 0.15f;
        }
    }
    repaint();
}

void TopDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r);
    const bool tr = transition();
    const auto& v = col::violet();

    g.setColour (v.hi);
    g.setFont (LnF::inter (LnF::Weight::extraBold, 9.0f, 1.6f));
    g.drawText (tr ? "BUILD TO THE DROP" : "OUTPUT", juce::Rectangle<float> (18, 6, 150, 14), juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::regular, 8.0f));
    if (tr)
    {
        g.drawText ("the dial rides this curve, then snaps back", juce::Rectangle<float> (160, 6, 200, 14), juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (LnF::inter (LnF::Weight::bold, 7.5f, 0.6f));
        g.drawText ("LENGTH", juce::Rectangle<float> (530, 6, 42, 14), juce::Justification::centredLeft);
        g.drawText ("BARS", juce::Rectangle<float> (672, 6, 30, 14), juce::Justification::centredLeft);
        g.drawText ("CURVE", juce::Rectangle<float> (706, 6, 34, 14), juce::Justification::centredLeft);
    }
    else
        g.drawText ("a live picture of everything CKT plays", juce::Rectangle<float> (80, 6, 260, 14), juce::Justification::centredLeft);

    const juce::Rectangle<float> area (18, 24, 766, 86);
    if (tr) paintTimeline (g, area); else paintSpectrum (g, area);
    paintMeters (g, juce::Rectangle<float> (796, 6, 166, 112));
}

void TopDisplay::paintTimeline (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto& e = proc.getEngine();
    const int bars = buildBars ((int) std::lround (proc.getPlain ("trans_bars")));
    const float peak = proc.getPlain ("trans_peak") * 0.01f;
    const int st = e.buildState.load();
    const bool loop = proc.getPlain ("trans_trigger") > 0.5f;
    const bool building = st == (int) Engine::Build::building;
    const float prog = building ? e.buildProgress.load() : (st == (int) Engine::Build::tail ? 1.0f : 0.0f);
    const auto order = proc.getOrder();
    const auto plot = r.withTrimmedTop (12.0f);

    // bar grid
    for (int b = 0; b <= bars; ++b)
    {
        const float x = r.getX() + r.getWidth() * (float) b / (float) bars;
        g.setColour (col::edge.brighter (0.1f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        if (b < bars)
        {
            g.setColour (col::dim);
            g.setFont (LnF::inter (LnF::Weight::medium, 7.5f));
            g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 3, r.getY(), 20, 10), juce::Justification::centredLeft);
            for (int beat = 1; beat < 4; ++beat)
            {
                const float bx = x + r.getWidth() / (float) bars * beat / 4.0f;
                g.setColour (col::edge.withAlpha (0.5f));
                g.drawVerticalLine ((int) bx, plot.getY() + 10, plot.getBottom());
            }
        }
    }

    // what was playing during the build
    {
        juce::Path w;
        const float mid = plot.getCentreY() + 6.0f, amp = plot.getHeight() * 0.34f;
        for (int i = 0; i < bins; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (i + 0.5f) / bins;
            const float a = std::min (1.0f, wave[(size_t) i]) * amp;
            if (a > 0.2f) w.addRectangle (x - 0.7f, mid - a, 1.4f, 2.0f * a);
        }
        g.setColour (col::text.withAlpha (0.13f));
        g.fillPath (w);
    }

    // the curve: filled up to the playhead, outline after it
    juce::Path fill, line;
    const int steps = 160;
    const float px = plot.getX() + plot.getWidth() * prog;
    auto yAt = [&] (float x) { return plot.getBottom() - buildCurve ((int) std::lround (proc.getPlain ("trans_curve")), x) * peak * (plot.getHeight() - 14.0f); };
    fill.startNewSubPath (plot.getX(), plot.getBottom());
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / steps;
        const float x = plot.getX() + plot.getWidth() * t, y = yAt (t);
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        if (t <= prog) fill.lineTo (x, y);
    }
    if (prog > 0.0f)
    {
        fill.lineTo (px, yAt (prog));
        fill.lineTo (px, plot.getBottom());
        fill.closeSubPath();
        juce::ColourGradient gr (col::ringBlend (order, 0.0f).withAlpha (0.25f), plot.getX(), plot.getBottom(),
                                 col::ringBlend (order, prog).withAlpha (0.95f), px, plot.getY(), false);
        for (int k = 1; k < 6; ++k)
        {
            const float t = (float) k / 5.0f * prog;
            gr.addColour (t / std::max (0.001f, prog), col::ringBlend (order, t).withAlpha (0.25f + 0.7f * t / std::max (0.001f, prog)));
        }
        g.setGradientFill (gr);
        g.fillPath (fill);
    }
    {
        juce::ColourGradient gr (col::ice().acc, plot.getX(), 0, col::rose().hi, plot.getRight(), 0, false);
        gr.addColour (0.5, col::violet().hi);
        g.setGradientFill (gr);
        g.strokePath (line, juce::PathStrokeType (1.6f));
    }

    // drop marker
    {
        const float dx = plot.getRight(), dy = yAt (1.0f);
        g.setColour (col::violet().hi.withAlpha (0.6f));
        g.drawVerticalLine ((int) dx, r.getY(), r.getBottom());
        juce::Path dia; dia.addPolygon ({ dx, dy }, 4, 7.0f);
        g.setColour (col::violet().acc); g.fillPath (dia);
        g.setColour (juce::Colours::white); g.strokePath (dia, juce::PathStrokeType (1.2f));
        g.setFont (LnF::inter (LnF::Weight::bold, 7.5f));
        g.setColour (col::text);
        g.drawText ("DROP", juce::Rectangle<float> (dx - 60, r.getBottom() - 12, 56, 11), juce::Justification::centredRight);
        if (proc.getPlain ("impact_on") > 0.5f)
        {
            g.setColour (col::dim); g.setFont (LnF::inter (LnF::Weight::medium, 6.5f));
            g.drawText ("IMPACT", juce::Rectangle<float> (dx - 60, r.getBottom() - 23, 56, 10), juce::Justification::centredRight);
        }
    }

    // playhead
    if (building)
    {
        g.setColour (juce::Colours::white);
        g.drawLine (px, r.getY(), px, plot.getBottom(), 1.4f);
        const float y = yAt (prog);
        g.setColour (col::rose().acc); g.fillEllipse (px - 4.5f, y - 4.5f, 9, 9);
        g.setColour (juce::Colours::white); g.drawEllipse (px - 4.5f, y - 4.5f, 9, 9, 1.3f);
        const float bar = 1.0f + prog * bars;
        const auto label = "BAR " + juce::String (bar, 1) + "  " + juce::String (juce::roundToInt (e.macro.load() * 100.0f)) + "%";
        auto box = juce::Rectangle<float> (px + 6.0f, r.getY() + 1.0f, 64.0f, 13.0f);
        if (box.getRight() > r.getRight() - 4) box.setX (px - 70.0f);
        g.setColour (col::bg.withAlpha (0.9f)); g.fillRoundedRectangle (box, 3.0f);
        g.setColour (col::violet().hi.withAlpha (0.8f)); g.drawRoundedRectangle (box, 3.0f, 1.0f);
        g.setColour (juce::Colours::white); g.setFont (LnF::inter (LnF::Weight::bold, 7.5f));
        g.drawText (label, box, juce::Justification::centred);
    }
    else
    {
        juce::String msg;
        if (st == (int) Engine::Build::armed) msg = (blink / 8) % 2 == 0 ? "starting at the bar..." : "";
        else if (st == (int) Engine::Build::tail) msg = "DROP!";
        else if (loop) msg = "LOOP builds while your track plays";
        else msg = "press GO, or draw it in your DAW, and the build starts at the bar";
        g.setColour (st == (int) Engine::Build::tail ? col::rose().hi : col::text.withAlpha (0.65f));
        g.setFont (LnF::inter (LnF::Weight::bold, st == (int) Engine::Build::tail ? 13.0f : 9.0f, 0.5f));
        g.drawText (msg, plot.withTrimmedBottom (plot.getHeight() * 0.4f), juce::Justification::centred);
    }
}

void TopDisplay::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> r)
{
    const double sr = proc.getEngine().getSampleRate();
    auto xFor = [&] (float hz) { return r.getX() + r.getWidth() * std::log10 (hz / 20.0f) / 3.0f; };
    auto yFor = [&] (float db) { return r.getBottom() - r.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 84.0f) / 84.0f); };
    g.setFont (LnF::inter (LnF::Weight::medium, 7.0f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xFor (hz);
        g.setColour (col::edge.withAlpha (0.8f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (col::faint);
        g.drawText (hz >= 1000 ? juce::String ((int) hz / 1000) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x + 2, r.getY(), 30, 10), juce::Justification::centredLeft);
    }
    juce::Path p;
    p.startNewSubPath (r.getX(), r.getBottom());
    for (int px = 0; px <= (int) r.getWidth(); px += 2)
    {
        const float hz = 20.0f * std::pow (1000.0f, px / r.getWidth());
        const float bin = (float) (hz / sr * 2048.0);
        const int b0 = juce::jlimit (1, 1022, (int) bin);
        const float db = juce::jmap (bin - (float) b0, spectrum[(size_t) b0], spectrum[(size_t) b0 + 1]) + 4.5f * std::log2 (hz / 1000.0f);
        p.lineTo (r.getX() + (float) px, yFor (db));
    }
    p.lineTo (r.getRight(), r.getBottom());
    p.closeSubPath();
    const auto order = proc.getOrder();
    juce::ColourGradient gr (col::ringBlend (order, 0.0f).withAlpha (0.55f), r.getX(), 0, col::ringBlend (order, 1.0f).withAlpha (0.55f), r.getRight(), 0, false);
    gr.addColour (0.5, col::ringBlend (order, 0.5f).withAlpha (0.55f));
    g.setGradientFill (gr);
    g.fillPath (p);
    g.setColour (col::text.withAlpha (0.55f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

void TopDisplay::paintMeters (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (col::edge);
    g.drawVerticalLine ((int) r.getX(), r.getY(), r.getBottom());
    const float top = r.getY() + 6.0f, bottom = r.getBottom() - 14.0f;
    auto yFor = [&] (float db) { return bottom - (bottom - top) * juce::jlimit (0.0f, 1.0f, (db + 54.0f) / 54.0f); };
    const int segs = 22;
    const float segH = (bottom - top) / segs;
    auto column = [&] (float x, int i)
    {
        for (int s = 0; s < segs; ++s)
        {
            const float db = -54.0f + 54.0f * (s + 0.5f) / segs;
            const auto cell = juce::Rectangle<float> (x, bottom - (s + 1) * segH + 1.0f, 11.0f, segH - 2.0f);
            const bool lit = meter[(size_t) i] >= db;
            juce::Colour c = db > -3.0f ? col::rose().acc : db > -9.0f ? juce::Colour (255, 196, 110) : col::violet().acc.interpolatedWith (col::violet().hi, (float) s / segs);
            g.setColour (lit ? c : col::panel2);
            g.fillRect (cell);
        }
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.fillRect (x, yFor (hold[(size_t) i]) - 1.0f, 11.0f, 1.5f);
    };
    const float x0 = r.getX() + 14.0f;
    column (x0, 0); column (x0 + 14.0f, 1);
    column (x0 + 92.0f, 2); column (x0 + 106.0f, 3);
    g.setFont (LnF::inter (LnF::Weight::medium, 7.0f));
    g.setColour (col::dim);
    for (float db : { 0.0f, -6.0f, -12.0f, -24.0f, -48.0f })
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (x0 + 36.0f, yFor (db) - 5.0f, 40.0f, 10.0f), juce::Justification::centred);
    g.setFont (LnF::inter (LnF::Weight::bold, 8.0f, 0.5f));
    g.setColour (col::text);
    g.drawText ("IN", juce::Rectangle<float> (x0 - 4.0f, bottom + 2.0f, 33.0f, 11.0f), juce::Justification::centred);
    g.drawText ("OUT", juce::Rectangle<float> (x0 + 88.0f, bottom + 2.0f, 33.0f, 11.0f), juce::Justification::centred);
}
} // namespace ckt::ui
