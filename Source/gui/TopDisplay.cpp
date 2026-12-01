#include "TopDisplay.h"
#include "../PluginProcessor.h"
#include "../dsp/EngineParams.h"

namespace ckt::ui
{

TopDisplay::TopDisplay (CktAudioProcessor& p) : proc (p) {}

void TopDisplay::refresh()
{
    auto& e = proc.getEngine();

    // meters with a little fall and a peak hold
    const float in[4] = { e.inPeak[0].load(), e.inPeak[1].load(), e.outPeak[0].load(), e.outPeak[1].load() };
    for (int i = 0; i < 4; ++i)
    {
        const float db = gainToDb (in[i]);
        meter[(size_t) i] = std::max (db, meter[(size_t) i] - 1.6f);
        if (db >= hold[(size_t) i]) { hold[(size_t) i] = db; holdAge[(size_t) i] = 0; }
        else if (++holdAge[(size_t) i] > 40) hold[(size_t) i] = std::max (db, hold[(size_t) i] - 1.0f);
    }

    // spectrum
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
    g.setColour (col::violet().hi);
    g.setFont (LnF::inter (LnF::Weight::extraBold, 9.0f, 1.6f));
    g.drawText ("OUTPUT", juce::Rectangle<float> (18, 6, 150, 14), juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (LnF::inter (LnF::Weight::regular, 8.0f));
    g.drawText ("a live picture of everything VRTX plays", juce::Rectangle<float> (80, 6, 260, 14), juce::Justification::centredLeft);
    paintSpectrum (g, juce::Rectangle<float> (18, 24, 766, 86));
    paintMeters (g, juce::Rectangle<float> (796, 6, 166, 112));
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
