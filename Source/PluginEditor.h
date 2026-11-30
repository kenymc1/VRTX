#pragma once
#include "PluginProcessor.h"
#include "gui/CktLookAndFeel.h"
#include "gui/Widgets.h"
#include "gui/TopDisplay.h"
#include "gui/Ring.h"
#include "gui/Panels.h"
#include "gui/PresetBar.h"

/** CKT's window. Everything sits on a 1000 x 700 board that scales with the window. */
class CktAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                      public juce::DragAndDropContainer,
                                      private juce::Timer
{
public:
    explicit CktAudioProcessorEditor (CktAudioProcessor&);
    ~CktAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designW = 1000, designH = 700;

private:
    class Board final : public juce::Component
    {
    public:
        explicit Board (CktAudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintBoard (g); }
        CktAudioProcessorEditor& ed;
    };

    void paintBoard (juce::Graphics&);
    void paintLogo (juce::Graphics&, juce::Rectangle<float>);
    void timerCallback() override;
    void selectSlot (int s);
    juce::String hoverText() const;

    CktAudioProcessor& proc;
    ckt::ui::CktLookAndFeel lnf;
    Board board { *this };
    ckt::ui::ChoiceChips mode;
    ckt::ui::Knob input, output;
    ckt::ui::PresetBar presetBar;
    ckt::ui::TopDisplay display;
    ckt::ui::RiserPanel riser;
    ckt::ui::RingPanel ring;
    ckt::ui::MasterPanel master;
    ckt::ui::SlotEditor slotEditor;
    ckt::ui::PerformPanel perform;

    int selected = -1;
    juce::String info, tempoText, tempoSub;
    bool lastTransition = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CktAudioProcessorEditor)
};
