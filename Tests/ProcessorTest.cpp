// VRTX - drives the processor itself: MIDI learn from start to finish, the macros, and the touches a DAW records.
// Run under a display (xvfb-run on Linux).
#include "PluginProcessor.h"
#include <cstdio>

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

#if JUCE_LINUX
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }
static void waitMs (int ms)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (juce::Time::getMillisecondCounter() < end)
        if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
            juce::Thread::sleep (2);
}
#else
static void waitMs (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
#endif

// counts the touches the host would see on one parameter
struct TouchSpy final : juce::AudioProcessorParameter::Listener
{
    explicit TouchSpy (juce::AudioProcessorParameter& p) : param (p) { param.addListener (this); }
    ~TouchSpy() override { param.removeListener (this); }
    void parameterValueChanged (int, float v) override { if (open && juce::MessageManager::existsAndIsCurrentThread()) { ++movesInTouch; lastInTouch = v; } }
    void parameterGestureChanged (int, bool starting) override { if (starting) { ++begins; open = true; } else { ++ends; open = false; } }
    juce::AudioProcessorParameter& param;
    int begins = 0, ends = 0, movesInTouch = 0;
    bool open = false;
    float lastInTouch = -1.0f;
};

static void block (CktAudioProcessor& p, juce::MidiBuffer m)
{
    juce::AudioBuffer<float> b (2, 512);
    b.clear();
    p.processBlock (b, m);
}
static juce::MidiBuffer cc (int ch, int num, int val) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (ch, num, val), 0); return m; }
static juce::MidiBuffer noteOn (int n)  { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0); return m; }
static juce::MidiBuffer noteOff (int n) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOff (1, n), 0); return m; }

static juce::MemoryBlock save (CktAudioProcessor& p) { juce::MemoryBlock m; p.getStateInformation (m); return m; }
static void load (CktAudioProcessor& p, const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), (int) m.getSize()); }

static float rms (const juce::AudioBuffer<float>& b) { return b.getRMSLevel (0, 0, b.getNumSamples()); }

// a loud chord, so the effects have something to chew on
static float render (CktAudioProcessor& p)
{
    juce::AudioBuffer<float> b (2, 512);
    double phase = 0.0;
    float total = 0.0f;
    juce::AudioBuffer<float> out (2, 512 * 40);
    for (int k = 0; k < 40; ++k)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float s = (float) (0.3 * (std::sin (phase) + std::sin (phase * 1.26) + std::sin (phase * 1.5)));
            phase += 2.0 * juce::MathConstants<double>::pi * 110.0 / 48000.0;
            b.setSample (0, i, s); b.setSample (1, i, s);
        }
        juce::MidiBuffer m;
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, k * 512, b, c, 0, 512);
    }
    total = rms (out);
    return total;
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 48000.0;

    std::printf ("MIDI LEARN\n");
    juce::MemoryBlock learnedSet;
    {
        CktAudioProcessor p;
        p.setPlayConfigDetails (2, 2, sr, 512);
        p.prepareToPlay (sr, 512);
        auto* dial = p.apvts.getParameter ("dial");
        auto* mix = p.apvts.getParameter ("mix");

        p.startMidiLearn ("dial");
        CHECK (p.learningParam() == "dial", "right-click > MIDI Learn waits for a controller");
        block (p, cc (1, 74, 100));
        CHECK (p.learningParam().empty() && p.midiLabel ("dial") == "CC 74, channel 1", "the next knob you turn is learned (%s)", p.midiLabel ("dial").toRawUTF8());
        CHECK (std::abs (dial->getValue() - 100.0f / 127.0f) < 0.01f, "and the dial jumps to it");
        block (p, cc (1, 74, 20));
        CHECK (std::abs (dial->getValue() - 20.0f / 127.0f) < 0.01f, "turning it moves the dial");
        block (p, cc (1, 75, 127));
        CHECK (std::abs (dial->getValue() - 20.0f / 127.0f) < 0.01f, "another knob leaves it alone");

        p.startMidiLearn ("mix");
        block (p, cc (1, 74, 64));
        CHECK (p.midiLabel ("mix") == "CC 74, channel 1" && p.midiLabel ("dial").isEmpty(), "learning the same knob on MIX moves it over from the dial");
        p.startMidiLearn ("dial");
        p.cancelMidiLearn();
        block (p, cc (2, 10, 5));
        CHECK (p.midiLabel ("dial").isEmpty(), "Cancel MIDI learn learns nothing");
        p.startMidiLearn ("pad_stutter");
        block (p, cc (1, 20, 127));
        CHECK (p.midiLabel ("pad_stutter") == "CC 20, channel 1" && p.apvts.getParameter ("pad_stutter")->getValue() > 0.5f, "a controller button can be learned on a pad");
        block (p, cc (1, 20, 0));
        p.startMidiLearn ("macro2");
        block (p, cc (1, 21, 90));
        CHECK (p.midiLabel ("macro2") == "CC 21, channel 1", "a macro knob can be learned too");
        waitMs (500);
        CHECK (! p.canUndo(), "playing a controller doesn't fill UNDO");
        juce::ignoreUnused (mix);
        learnedSet = save (p);
        p.releaseResources();
    }
    {
        CktAudioProcessor p;
        p.setPlayConfigDetails (2, 2, sr, 512);
        p.prepareToPlay (sr, 512);
        load (p, learnedSet);
        CHECK (p.midiLabel ("mix") == "CC 74, channel 1" && p.midiLabel ("macro2") == "CC 21, channel 1", "a reopened set comes back with its learned knobs");
        block (p, cc (1, 74, 0));
        CHECK (p.apvts.getParameter ("mix")->getValue() < 0.01f, "and they work straight away");
        p.forgetMidi ("mix");
        block (p, cc (1, 74, 127));
        CHECK (p.midiLabel ("mix").isEmpty() && p.apvts.getParameter ("mix")->getValue() < 0.01f, "Forget MIDI lets go of the knob");
        CktAudioProcessor q;
        load (q, save (p));
        CHECK (q.midiLabel ("mix").isEmpty() && q.midiLabel ("macro2") == "CC 21, channel 1", "and stays forgotten after saving and reopening");
        p.releaseResources();
    }

    std::printf ("\nRECORDING A PERFORMANCE (the touches the host records)\n");
    {
        CktAudioProcessor p;
        p.setPlayConfigDetails (2, 2, sr, 512);
        p.prepareToPlay (sr, 512);
        auto* stutter = p.apvts.getParameter ("pad_stutter");
        auto* dial = p.apvts.getParameter ("dial");
        TouchSpy spyPad (*stutter), spyDial (*dial);

        block (p, noteOn (36));
        waitMs (100);
        CHECK (spyPad.begins == 1 && spyPad.open && spyPad.lastInTouch > 0.5f, "a key on C1 starts a touch on STUTTER, on the message thread, with the pad on");
        block (p, juce::MidiBuffer());
        waitMs (600);
        CHECK (spyPad.open, "the touch stays open while the key is held (%d ends)", spyPad.ends);
        block (p, noteOff (36));
        waitMs (100);
        CHECK (! spyPad.open && spyPad.ends == 1 && stutter->getValue() < 0.5f, "letting go of the key ends it, with the pad off");

        p.apvts.getParameter ("pad_latch")->setValueNotifyingHost (1.0f);
        block (p, noteOn (36)); block (p, noteOff (36));
        waitMs (300);
        CHECK (spyPad.open && stutter->getValue() > 0.5f, "with LATCH, the touch stays open while the pad is latched on");
        block (p, noteOn (36)); block (p, noteOff (36));
        waitMs (100);
        CHECK (! spyPad.open && spyPad.begins == spyPad.ends && stutter->getValue() < 0.5f, "and the next press ends it");
        p.apvts.getParameter ("pad_latch")->setValueNotifyingHost (0.0f);

        p.setPad (1, true);
        auto* half = p.apvts.getParameter ("pad_half");
        TouchSpy spyHalf (*half);
        p.setPad (1, false);
        CHECK (spyHalf.ends == 1 && half->getValue() < 0.5f, "a clicked pad's touch ends when the mouse lets go");

        p.startMidiLearn ("dial");
        block (p, cc (1, 1, 10));
        waitMs (100);
        const int b0 = spyDial.begins;
        for (int v = 10; v <= 120; v += 10) { block (p, cc (1, 1, v)); waitMs (20); }
        CHECK (spyDial.begins == b0 && spyDial.open, "turning the learned knob is one touch on the dial, not one per step");
        CHECK (std::abs (spyDial.lastInTouch - 120.0f / 127.0f) < 0.01f && spyDial.movesInTouch >= 10, "every step reaches the host inside the touch (%d moves)", spyDial.movesInTouch);
        waitMs (600);
        CHECK (! spyDial.open, "the touch ends once the knob is still, like letting go of the mouse");
        CHECK (spyPad.begins == spyPad.ends && spyDial.begins == spyDial.ends, "every touch that began has ended");
        p.releaseResources();
    }

    std::printf ("\nMACROS\n");
    {
        CktAudioProcessor p;
        p.setPlayConfigDetails (2, 2, sr, 512);
        p.prepareToPlay (sr, 512);
        CHECK (p.macroTargets (0).size() == 3 && p.macroTargets (3).size() == 2, "each macro starts with a ready-made set of knobs");
        CHECK (! CktAudioProcessor::canAssignToMacro ("pad_stutter") && ! CktAudioProcessor::canAssignToMacro ("out_gain")
               && ! CktAudioProcessor::canAssignToMacro ("macro1") && ! CktAudioProcessor::canAssignToMacro ("filter_type")
               && CktAudioProcessor::canAssignToMacro ("dial") && CktAudioProcessor::canAssignToMacro ("echo_feedback"),
               "knobs can go on a macro; pads, switches, levels and the macros themselves can't");
        CHECK (p.assignMacro (1, "dial", 1.0f) && p.macroOf ("dial") == 1, "Assign to Macro 2 puts the dial on it");
        CHECK (p.assignMacro (2, "dial", 0.8f) && p.macroOf ("dial") == 2 && p.macroTargets (1).size() == 3, "a knob follows one macro at a time");
        for (const char* id : { "filter_amount", "echo_amount", "wash_amount", "crush_amount", "phase_amount" }) p.assignMacro (2, id, 0.5f);
        // Macro 3 starts with three; with the dial and four of these it is full
        CHECK ((int) p.macroTargets (2).size() == ckt::kMacroSlots, "fill it up to eight");
        CHECK (! p.assignMacro (2, "gate_amount", 0.5f), "a macro holds eight knobs at most");
        p.unassignMacro ("dial");
        CHECK (p.macroOf ("dial") < 0, "Remove from Macro takes it off");

        p.resetMacros();
        p.apvts.getParameter ("dial")->setValueNotifyingHost (1.0f);
        p.assignMacro (0, "filter_amount", -1.0f);
        const float plainBefore = p.modulatedPlain ("crush_bits");
        const float dry = render (p);
        p.apvts.getParameter ("macro1")->setValueNotifyingHost (1.0f);
        const float wet = render (p);
        CHECK (p.modulatedPlain ("crush_bits") < plainBefore - 1.0f && p.getPlain ("crush_bits") == plainBefore,
               "turning Macro 1 up lowers Crush Bits as the sound hears it, without moving the knob (%.1f to %.1f)", plainBefore, p.modulatedPlain ("crush_bits"));
        CHECK (std::abs (wet - dry) > 1.0e-4f, "and the sound changes (%.4f to %.4f)", dry, wet);

        p.setMacroDepth (0, p.macroTargets (0)[0].slot, -0.25f);
        const auto set = save (p);
        CktAudioProcessor q;
        load (q, set);
        bool same = q.macroTargets (0).size() == p.macroTargets (0).size();
        for (size_t i = 0; same && i < q.macroTargets (0).size(); ++i)
            same = q.macroTargets (0)[i].id == p.macroTargets (0)[i].id && std::abs (q.macroTargets (0)[i].depth - p.macroTargets (0)[i].depth) < 1.0e-4f;
        CHECK (same && q.getPlain ("macro1") > 99.0f, "your macros and how far each knob goes are saved with the set");

        // a set from VRTX 0.2 has no macros: it gets the standard set with every macro at 0, so it sounds the same
        auto xml = juce::AudioProcessor::getXmlFromBinary (set.getData(), (int) set.getSize());
        xml->deleteAllChildElementsWithTagName ("MACROS");
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (e->getStringAttribute ("id").startsWith ("macro")) e->setAttribute ("value", 0.0);
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        CktAudioProcessor r;
        load (r, old);
        CHECK (r.macroTargets (0).size() == 3 && r.getPlain ("macro1") == 0.0f && r.modulatedPlain ("crush_bits") == r.getPlain ("crush_bits"),
               "an older set opens with the standard macros, all at 0, so nothing changes");
        p.releaseResources();
    }


    std::printf ("SIMPLE and FULL view\n");
    {
        CktAudioProcessor p;
        CHECK (p.isSimpleView(), "a new VRTX opens on SIMPLE");
        p.setSimpleView (false);
        const auto set = save (p);
        CktAudioProcessor q; load (q, set);
        CHECK (! q.isSimpleView(), "the view is saved with the set (FULL comes back FULL)");
        q.setSimpleView (true);
        CktAudioProcessor q2; load (q2, save (q));
        CHECK (q2.isSimpleView(), "and SIMPLE comes back SIMPLE");
        auto xml = juce::AudioProcessor::getXmlFromBinary (set.getData(), (int) set.getSize());
        xml->removeAttribute ("uiView");
        juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*xml, old);
        CktAudioProcessor r; load (r, old);
        CHECK (! r.isSimpleView(), "a set saved before 0.4 opens on FULL, the way it looked");
        CHECK (r.getPlain ("simple_chop") == 0.0f && r.getPlain ("fx_gate") == 0.0f, "and its new knobs sit at 0, so it sounds the same");
        // the big knobs reach the sound through the processor
        p.setParamPlain ("simple_dirt", 100.0f);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512);
        float dry = 0.0f, wet = 0.0f;
        for (int b = 0; b < 40; ++b)
        {
            for (int i = 0; i < 512; ++i) { const float v = 0.4f * std::sin ((float) (b * 512 + i) * 0.03f); buf.setSample (0, i, v); buf.setSample (1, i, v); dry = std::max (dry, std::abs (v)); }
            juce::MidiBuffer m; p.processBlock (buf, m);
        }
        float diff = 0.0f;
        for (int i = 0; i < 512; ++i) diff = std::max (diff, std::abs (buf.getSample (0, i) - 0.4f * std::sin ((float) (39 * 512 + i) * 0.03f)));
        wet = diff;
        CHECK (wet > 0.01f, "DIRT turned up on the processor changes the sound (max difference %.3f)", wet);
        p.releaseResources();
    }
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
