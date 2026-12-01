// CKT - loads the built CKT.vst3 the way a DAW does and exercises it.
// Usage: CktHostTest /path/to/CKT.vst3
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <random>

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

static void fillDrums (juce::AudioBuffer<float>& b, double sr, int offset)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = std::fmod ((offset + i) / sr, 0.5);
        const float s = (float) (0.6 * std::sin (2.0 * 3.14159265 * 55.0 * (1.0 + 2.0 * std::exp (-t / 0.03)) * t) * std::exp (-t / 0.15));
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, s);
    }
}

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

// played live, so never stored: they come back switched off
static bool perform (const juce::String& n)
{
    return n == "Bypass" || n == "Go" || n == "Stutter" || n == "Half-Time" || n == "Tape Stop" || n == "Reverse";
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: CktHostTest CKT.vst3\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI gui;
    juce::AudioPluginFormatManager fm;
    fm.addFormat (new juce::VST3PluginFormat());

    juce::OwnedArray<juce::PluginDescription> types;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (types, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName());
    CHECK (types.size() == 1, "VST3 bundle scanned (%d plugin found)", types.size());
    if (types.isEmpty()) return 1;
    std::printf ("  plugin: %s by %s, category %s\n", types[0]->name.toRawUTF8(), types[0]->manufacturerName.toRawUTF8(), types[0]->category.toRawUTF8());
    CHECK (types[0]->manufacturerName == "McEastlandAudio", "made by McEastlandAudio");

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        juce::String err;
        auto inst = fm.createPluginInstance (*types[0], sr, 512, err);
        CHECK (inst != nullptr, "instantiated at %.0f Hz %s", sr, err.toRawUTF8());
        if (! inst) return 1;

        auto& params = inst->getParameters();
        if (sr == 44100.0)
        {
            CHECK (params.size() >= 70, "%d parameters exposed to the host", params.size());
            int automatable = 0;
            for (auto* p : params) automatable += p->isAutomatable() ? 1 : 0;
            std::printf ("  %d automatable in Live\n", automatable);
            CHECK (inst->getName() == "CKT", "name is CKT");
        }

        for (int block : { 32, 441, 1024 })
        {
            inst->setPlayConfigDetails (2, 2, sr, block);
            inst->prepareToPlay (sr, block);
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            float peak = 0.0f; bool ok = true;
            std::mt19937 rng (block);
            for (int k = 0; k < (int) (sr * 3) / block; ++k)
            {
                fillDrums (buf, sr, k * block);
                if (k % 7 == 0) // host-style automation of a random parameter
                {
                    auto* p = params[(int) (rng() % (unsigned) params.size())];
                    const auto nm = p->getName (64);
                    // level controls are left alone so the peak check measures stability, not gain
                    const bool level = nm == "Input" || nm == "Output" || nm.endsWith (" Level") || nm == "Bypass";
                    if (p->isAutomatable() && ! level) p->setValue (std::uniform_real_distribution<float> (0, 1) (rng));
                }
                inst->processBlock (buf, midi);
                ok = ok && finite (buf);
                peak = std::max (peak, buf.getMagnitude (0, block));
            }
            CHECK (ok && peak > 0.001f && peak < 4.0f, "%.0f Hz / %d-sample blocks with automation: finite, peak %.3f", sr, block, peak);
            inst->releaseResources();
        }

        if (sr == 48000.0)
        {
            // TRANSITION in a playing host, the way it is used in Ableton: GO is drawn on at the bar
            // where the build starts (and reaches the plugin a little late), the drop lands one build length later.
            {
                struct Head final : juce::AudioPlayHead
                {
                    double ppq = 0.0;
                    juce::Optional<PositionInfo> getPosition() const override
                    {
                        PositionInfo i; i.setIsPlaying (true); i.setBpm (120.0); i.setPpqPosition (ppq);
                        i.setTimeSignature (TimeSignature { 4, 4 }); return i;
                    }
                } head;
                auto find = [&] (const char* n) -> juce::AudioProcessorParameter* { for (auto* p : params) if (p->getName (64) == n) return p; return nullptr; };
                auto* mode = find ("Mode"); auto* bars = find ("Build Length"); auto* go = find ("Go"); auto* trig = find ("Build Trigger");
                CHECK (mode && bars && go && trig, "TRANSITION parameters found");
                if (mode && bars && go && trig)
                {
                    for (auto* p : params) p->setValueNotifyingHost (p->getDefaultValue());   // undo the random automation above
                    inst->setPlayHead (&head);
                    inst->prepareToPlay (sr, 512);
                    mode->setValueNotifyingHost (1.0f); bars->setValueNotifyingHost (0.0f); trig->setValueNotifyingHost (0.0f);
                    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
                    const double start = 4.0 + 300.0 / sr * 2.0;   // GO drawn on bar 2, arriving 300 samples late
                    head.ppq = start;
                    int firstSound = -1; bool ok = true;
                    for (int k = 0; k < (int) (sr * 3.0) / 512; ++k)
                    {
                        go->setValueNotifyingHost (k < 2 ? 1.0f : 0.0f);   // a short automation pulse
                        buf.clear();
                        inst->processBlock (buf, midi);
                        ok = ok && finite (buf);
                        for (int i = 0; i < 512 && firstSound < 0; ++i) if (std::abs (buf.getSample (0, i)) > 1.0e-4f) firstSound = k * 512 + i;
                        head.ppq += 512.0 / sr * 2.0;
                    }
                    const double expected = (8.0 - start) * sr / 2.0;   // bar 3
                    CHECK (ok && firstSound >= 0 && std::abs (firstSound - expected) < 0.01 * sr,
                           "GO drawn on bar 2 drops with an impact on bar 3 (at %.3f s, expected %.3f s)", firstSound / sr, expected / sr);
                    CHECK (go->getValue() < 0.5f, "the plugin never moves GO itself, so it doesn't fight Ableton's automation");
                    inst->setPlayHead (nullptr);
                    mode->setValueNotifyingHost (0.0f);
                }
            }

            // state round trip (what Live saves in a set or preset)
            // Set everything to an odd value, let the change reach the plugin, then save.
            // Switches and choices snap to their nearest step inside the plugin, so the
            // reference values are read back after one restore of the saved state.
            // switches go to exact on/off values: the host only hears about a switch when it really flips
            for (auto* p : params) if (p->isAutomatable()) p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 1.0f : 0.37f);
            pump (200);
            { juce::AudioBuffer<float> b (2, 512); b.clear(); juce::MidiBuffer m; inst->processBlock (b, m); }
            juce::MemoryBlock state; inst->getStateInformation (state);
            inst->setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            std::vector<float> saved; for (auto* p : params) saved.push_back (p->getValue());
            for (auto* p : params) if (p->isAutomatable()) p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 0.0f : 0.9f);
            pump (200);
            inst->setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            int changedFromDefault = 0;
            for (int i = 0; i < params.size(); ++i) if (std::abs (saved[(size_t) i] - 0.9f) > 1.0e-3f) ++changedFromDefault;
            float maxDiff = 0;
            for (int i = 0; i < params.size(); ++i)
            {
                const float d = std::abs (params[i]->getValue() - saved[(size_t) i]);
                if (d > 1.0e-3f && ! perform (params[i]->getName (64))) std::printf ("    differs: %s (%g vs %g)\n", params[i]->getName (64).toRawUTF8(), params[i]->getValue(), saved[(size_t) i]);
                if (! perform (params[i]->getName (64))) maxDiff = std::max (maxDiff, d);
            }
            CHECK (maxDiff < 1.0e-3f && changedFromDefault > 40, "save and reload restores every parameter (max diff %g, %d params checked, %zu bytes)", maxDiff, changedFromDefault, state.getSize());

            // editor opens and closes
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            CHECK (ed != nullptr && ed->getWidth() > 300, "editor opens (%d x %d)", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
            if (ed) { ed->setSize (800, 560); pump (300); ed.reset(); }
            inst->releaseResources();
        }
        inst.reset();
        pump (50);
    }
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
