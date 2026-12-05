#pragma once
#include "PluginProcessor.h"
#include "gui/CktLookAndFeel.h"
#include "gui/Widgets.h"
#include "gui/TopDisplay.h"
#include "gui/Ring.h"
#include "gui/Panels.h"
#include "gui/PresetBar.h"
#include "gui/AboutSplash.h"

/** VRTX's window. Everything sits on a 1000 x 952 board that scales with the window. */
class CktAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                      public juce::DragAndDropContainer,
                                      private juce::Timer
{
public:
    explicit CktAudioProcessorEditor (CktAudioProcessor&);
    ~CktAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designW = 1000, designH = 952;

private:
    class Board final : public juce::Component
    {
    public:
        explicit Board (CktAudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintBoard (g); }
        CktAudioProcessorEditor& ed;
    };

    void paintBoard (juce::Graphics&);
    void timerCallback() override;
    void selectSlot (int s);
    void showView (bool simple);
    juce::String hoverText() const;
    mcea::AboutInfo makeAboutInfo();

    CktAudioProcessor& proc;
    ckt::ui::CktLookAndFeel lnf;
    Board board { *this };
    ckt::ui::Knob input, output;
    ckt::ui::PresetBar presetBar;
    ckt::ui::TopDisplay display;
    ckt::ui::RingPanel ring;
    ckt::ui::MasterPanel master;
    ckt::ui::SlotEditor slotEditor;
    ckt::ui::MacroPanel macros;
    ckt::ui::PerformPanel perform;
    ckt::ui::SimplePage simplePage;
    ckt::ui::FxRow fxRow;
    juce::TextButton simpleBtn { "SIMPLE" }, fullBtn { "FULL" };
    bool simpleView = true;
    mcea::LogoHotspot logoHotspot;
    std::unique_ptr<mcea::AboutSplash> about;

    int selected = -1;
    int seenLearn = 0;
    juce::uint32 learnedUntil = 0;
    juce::String info, tempoText, tempoSub;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CktAudioProcessorEditor)
};
