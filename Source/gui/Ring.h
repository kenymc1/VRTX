#pragma once
#include "Widgets.h"

class CktAudioProcessor;

namespace ckt::ui
{
/** One effect slot on the ring. Lights up as the dial reaches it; drag it onto another slot to swap them, click to edit it. */
class SlotTile final : public juce::Component, public juce::SettableTooltipClient, public juce::DragAndDropTarget
{
public:
    SlotTile (CktAudioProcessor& p, int slot, std::function<void (int)> onSelect);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.isInt() && (int) d.description != slot; }
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override  { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void setDepth (float d);
    void setSelected (bool s) { if (s != selected) { selected = s; repaint(); } }
    juce::String subtitle() const;
    const int slot;
private:
    CktAudioProcessor& proc;
    std::function<void (int)> select;
    float depth = 0.0f;
    bool selected = false, dragging = false, dropHover = false;
};

/** The big dial in the middle of the ring. */
class BigDial final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit BigDial (CktAudioProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh();
private:
    bool editable() const;
    void setDial (float v01);
    CktAudioProcessor& proc;
    juce::RangedAudioParameter* param;
    float shown = 0.0f, startValue = 0.0f;
    bool dragging = false;
};

/** FX RING: the dial, the six slots around it, the ring style and (in TRANSITION) the build's peak. */
class RingPanel final : public juce::Component
{
public:
    RingPanel (CktAudioProcessor& p, std::function<void (int)> onSelect);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void setSelected (int s);
    static juce::Point<float> slotCentre (int position);
    static constexpr float cx = 190.0f, cy = 142.0f;
private:
    CktAudioProcessor& proc;
    BigDial dial;
    std::array<std::unique_ptr<SlotTile>, kNumSlots> tiles;
    ChoiceChips style;
    Knob peak;
    std::array<int, kNumSlots> shownOrder {};
};
} // namespace ckt::ui
