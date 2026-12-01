#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Widgets.h"

class CktAudioProcessor;

namespace ckt::ui
{
/** The top display: a live spectrum of what VRTX plays, with IN and OUT meters on the right. */
class TopDisplay final : public juce::Component
{
public:
    explicit TopDisplay (CktAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void refresh();   // ~30 times a second

private:
    void paintSpectrum (juce::Graphics&, juce::Rectangle<float> r);
    void paintMeters (juce::Graphics&, juce::Rectangle<float> r);

    CktAudioProcessor& proc;
    // spectrum
    juce::dsp::FFT fft { 11 };
    juce::dsp::WindowingFunction<float> window { 2048, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 4096> fftData {};
    std::array<float, 1024> spectrum {};

    // meters
    std::array<float, 4> meter {}, hold {};
    std::array<int, 4> holdAge {};
};
} // namespace ckt::ui
