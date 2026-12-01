#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/Engine.h"
#include "ParamDefs.h"

class CktAudioProcessor final : public juce::AudioProcessor,
                                private juce::AudioProcessorParameter::Listener
{
public:
    CktAudioProcessor();
    ~CktAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    ckt::Engine& getEngine() { return engine; }

    float getPlain (const std::string& id) const { return paramMap.at (id)->load(); }
    /** Sets a parameter as one complete move (the host sees it, undo records it unless it is played live). */
    void setParamPlain (const juce::String& id, float plain);

    // ---- ring order
    std::array<int, ckt::kNumSlots> getOrder() const { return ckt::orderFromIndex ((int) std::lround (getPlain ("ring_order"))); }
    void setOrder (const std::array<int, ckt::kNumSlots>& order) { setParamPlain ("ring_order", (float) ckt::indexFromOrder (order)); }

    // ---- presets
    struct PresetInfo { juce::String name, category, tag; int factoryIndex = -1; juce::File file; };
    const std::vector<PresetInfo>& getPresets() const { return presets; }
    void refreshUserPresets();
    void loadPreset (int index);
    void stepPreset (int delta);
    /** Saves the current settings as your own preset. Returns an empty string, or what went wrong. */
    juce::String saveUserPreset (const juce::String& name);
    void rollPreset();
    juce::String getPresetName() const { return apvts.state.getProperty ("presetName", "Init").toString(); }
    juce::String getPresetTag() const;
    int getPresetIndex() const;
    static juce::File presetFolder();

    // ---- snapshots A to D
    int getActiveSnapshot() const { return juce::jlimit (0, 3, (int) apvts.state.getProperty ("snapshot", 0)); }
    bool snapshotHasData (int i) const;
    void selectSnapshot (int i);
    void copySnapshotTo (int i);

    // ---- undo and redo
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo();
    void redo();

    // ---- MIDI: learn a controller's knobs, and play the pads from notes C1 to D#1
    static constexpr int padNoteBase = 36;
    /** The next CC that arrives drives this parameter. */
    void startMidiLearn (const std::string& id) { learnParam.store (ckt::paramIndex (id)); }
    void cancelMidiLearn() { learnParam.store (-1); }
    void forgetMidi (const std::string& id);
    /** "CC 21, channel 1", or empty when nothing drives it. */
    juce::String midiLabel (const std::string& id) const;
    /** The parameter waiting for a CC, or empty. */
    std::string learningParam() const;
    /** Goes up by one each time a CC is learned, so the screen can say so. */
    int learnCount() const { return learnSerial.load(); }
    std::string lastLearned() const;

    /** True for the pads and GO: played live, never stored in presets, snapshots or undo. */
    static bool isPerform (const std::string& id);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    ckt::EngineParams readParams() const;

    using Values = std::vector<float>;   // every parameter's plain value, in paramDefs() order
    Values captureValues() const;
    void applyValues (const Values& v, bool keepLevels, bool keepDial);
    void applyPresetValues (const std::vector<std::pair<std::string, float>>& v);
    void pushUndo (Values before, juce::String beforeName = {});
    juce::ValueTree snapshotTree (int i, bool create);

    void handleMidi (const juce::MidiBuffer&);
    juce::ValueTree midiMapTree() const;
    void loadMidiMap (const juce::ValueTree&);

    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int index, bool starting) override;

    ckt::Engine engine;
    std::unordered_map<std::string, std::atomic<float>*> paramMap;
    std::vector<juce::RangedAudioParameter*> rangedParams;
    std::atomic<float>* p (const std::string& id) const { return paramMap.at (id); }

    std::vector<PresetInfo> presets;
    struct UndoEntry { Values values; juce::String name; };
    std::vector<UndoEntry> undoStack, redoStack;
    Values gestureStart;
    int gestureDepth = 0;
    bool applyingBulk = false;
    juce::Random random;

    static constexpr int numCcSlots = 16 * 128;   // channel x controller, holding a parameter index or -1
    std::array<std::atomic<int>, numCcSlots> ccMap;
    std::atomic<int> learnParam { -1 }, lastLearnedParam { -1 }, learnSerial { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CktAudioProcessor)
};
