#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Widgets.h"

class CktAudioProcessor;

namespace ckt::ui
{
/** The top display. TRANSITION: the build timeline with its curve, playhead and drop.
    FX: a live spectrum of what CKT plays. IN and OUT meters on the right in both. */
class TopDisplay final : public juce::Component
{
public:
    explicit TopDisplay (CktAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void refresh();   // ~30 times a second

private:
    void paintTimeline (juce::Graphics&, juce::Rectangle<float> r);
    void paintSpectrum (juce::Graphics&, juce::Rectangle<float> r);
    void paintMeters (juce::Graphics&, juce::Rectangle<float> r);
    bool transition() const;

    CktAudioProcessor& proc;
    juce::TextButton go { "GO" };
    ChoiceChips trigger, length;
    juce::TextButton curve;
    std::unique_ptr<juce::ParameterAttachment> goAttach, curveAttach;
    int curveShape = 1;
    bool goHeld = false;

    // build waveform, one peak per slice of the build
    static constexpr int bins = 240;
    std::array<float, bins> wave {};
    int lastState = 0;
    float lastProgress = 0.0f;
    int blink = 0;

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
