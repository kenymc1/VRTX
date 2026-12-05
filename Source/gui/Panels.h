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
/** MACROS: four knobs, each turning up to eight knobs at once by its own depth. */
class MacroPanel final : public juce::Component, public juce::TooltipClient
{
public:
    explicit MacroPanel (CktAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    static constexpr float cardX0 = 136.0f, cardW = 198.0f, cardGap = 8.0f, cardY = 6.0f, cardH = 74.0f;
    /** Where one assigned knob's row sits on the panel. */
    static juce::Rectangle<float> rowBox (int macro, int row);
private:
    struct Row { std::string id; float depth = 0.0f; int slot = -1; };
    bool hit (juce::Point<float> pos, int& macro, int& row) const;
    CktAudioProcessor& proc;
    juce::OwnedArray<Knob> knobs;
    std::array<std::vector<Row>, kNumMacros> rows;
    std::array<float, kNumMacros> shownVal {};
    int seenSerial = -1;
    int dragMacro = -1, dragRow = -1, hoverMacro = -1, hoverRow = -1;
    float dragStart = 0.0f;
};
} // namespace ckt::ui
