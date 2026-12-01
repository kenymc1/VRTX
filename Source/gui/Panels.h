#pragma once
#include "Widgets.h"

class CktAudioProcessor;

namespace ckt::ui
{
/** MASTER: what happens after the ring. */
class MasterPanel final : public juce::Component
{
public:
    explicit MasterPanel (CktAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    CktAudioProcessor& proc;
    Knob mix, loCut, hiCut, duck;
    ParamToggle tails;
};

/** The controls of one slot: the one you clicked on the ring. */
class SlotEditor final : public juce::Component
{
public:
    explicit SlotEditor (CktAudioProcessor& p);
    void setSlot (int s);
    int getSlot() const { return slot; }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    CktAudioProcessor& proc;
    int slot = -1;
    std::unique_ptr<ParamToggle> on;
    std::vector<std::unique_ptr<ChoiceChips>> chips;
    std::vector<juce::String> chipTitles;
    std::vector<std::unique_ptr<Knob>> knobs;
};

/** One PERFORM pad: hold it (or click it with LATCH on) to play it. */
class Pad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Pad (CktAudioProcessor& p, int pad);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();
private:
    void set (bool on);
    CktAudioProcessor& proc;
    const int pad;
    juce::RangedAudioParameter* param;
    ChoiceButton rate;
    float level = 0.0f;
    bool held = false, lastOn = false;
};

/** PERFORM: the four pads, LATCH and QUANT. */
class PerformPanel final : public juce::Component
{
public:
    explicit PerformPanel (CktAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
private:
    CktAudioProcessor& proc;
    std::array<std::unique_ptr<Pad>, kNumPads> pads;
    ParamToggle latch;
    ChoiceButton quant;
};
} // namespace ckt::ui
