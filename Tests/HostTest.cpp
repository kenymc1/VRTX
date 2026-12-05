// VRTX - loads the built VRTX.vst3 the way a DAW does and exercises it.
// Usage: CktHostTest /path/to/VRTX.vst3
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

// The VST3 host wraps VRTX's own saved XML in base64 inside its own XML. These two unwrap and rewrap it,
// so the tests can edit what VRTX really saved, the way an old set or a learn map would look.
static std::unique_ptr<juce::XmlElement> pluginXml (const juce::MemoryBlock& hostState)
{
    auto head = juce::AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
    auto* comp = head ? head->getChildByName ("IComponent") : nullptr;
    juce::MemoryBlock mem;
    if (comp == nullptr || ! mem.fromBase64Encoding (comp->getAllSubText())) return {};
    return juce::AudioProcessor::getXmlFromBinary (mem.getData(), (int) mem.getSize());
}
static juce::MemoryBlock withPluginXml (const juce::MemoryBlock& hostState, const juce::XmlElement& xml)
{
    auto head = juce::AudioProcessor::getXmlFromBinary (hostState.getData(), (int) hostState.getSize());
    juce::MemoryBlock out;
    auto* comp = head ? head->getChildByName ("IComponent") : nullptr;
    if (comp == nullptr) return out;
    juce::MemoryBlock mem; juce::AudioProcessor::copyXmlToBinary (xml, mem);
    comp->deleteAllTextElements();
    comp->addTextElement (mem.toBase64Encoding());
    juce::AudioProcessor::copyXmlToBinary (*head, out);
    return out;
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

// what a DAW sees: touches (begin and end edit) and the moves inside them, which is what it records as automation
struct TouchSpy final : juce::AudioProcessorParameter::Listener
{
    explicit TouchSpy (juce::AudioProcessorParameter& p) : param (p) { param.addListener (this); }
    ~TouchSpy() override { param.removeListener (this); }
    void parameterValueChanged (int, float v) override { if (open) { ++moves; last = v; } }
    void parameterGestureChanged (int, bool starting) override { if (starting) { ++begins; open = true; } else { ++ends; open = false; } }
    juce::AudioProcessorParameter& param;
    int begins = 0, ends = 0, moves = 0;
    bool open = false;
    float last = -1.0f;
};

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: CktHostTest VRTX.vst3\n"); return 2; }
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
            CHECK (params.size() >= 50, "%d parameters exposed to the host", params.size());
            int automatable = 0;
            for (auto* p : params) automatable += p->isAutomatable() ? 1 : 0;
            std::printf ("  %d automatable in Live\n", automatable);
            CHECK (inst->getName() == "VRTX", "name is VRTX");
            // the first eight land on a controller's eight knobs in Live's device view
            const char* firstEight[] = { "Dial", "Mix", "Filter Amount", "Echo Amount", "Wash Amount", "Crush Amount", "Phase Amount", "Gate Amount" };
            bool order = params.size() >= 8;
            for (int i = 0; i < 8 && order; ++i) order = params[i]->getName (64) == firstEight[i];
            juce::String got; for (int i = 0; i < std::min (8, params.size()); ++i) got << params[i]->getName (64) << (i < 7 ? ", " : "");
            CHECK (order, "first eight parameters are the performance knobs (%s)", got.toRawUTF8());
            CHECK (inst->acceptsMidi(), "takes MIDI in, for the pads and MIDI learn");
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

            // a Live set saved with CKT (which still had TRANSITION) loads: its old settings are skipped, the rest come back
            {
                auto xml = pluginXml (state);
                CHECK (xml != nullptr && xml->hasTagName ("CKT"), "saved state reads back as VRTX's own XML (%s)", xml ? xml->getTagName().toRawUTF8() : "none");
                if (xml != nullptr)
                {
                    for (auto* old : { "mode", "trans_go", "trans_bars", "riser_on", "impact_type" })
                    {
                        auto* e = xml->createNewChildElement ("PARAM");
                        e->setAttribute ("id", old); e->setAttribute ("value", 1.0);
                    }
                    auto oldState = withPluginXml (state, *xml);
                    for (auto* p : params) if (p->isAutomatable()) p->setValueNotifyingHost ((p->isBoolean() || p->getNumSteps() == 2) ? 0.0f : 0.5f);
                    pump (200);
                    inst->setStateInformation (oldState.getData(), (int) oldState.getSize());
                    pump (200);
                    float d = 0;
                    for (int i = 0; i < params.size(); ++i)
                        if (! perform (params[i]->getName (64)))
                        {
                            const float di = std::abs (params[i]->getValue() - saved[(size_t) i]);
                            if (di > 1.0e-3f) std::printf ("    differs: %s (%g vs %g)\n", params[i]->getName (64).toRawUTF8(), params[i]->getValue(), saved[(size_t) i]);
                            d = std::max (d, di);
                        }
                    CHECK (d < 1.0e-3f, "a set saved with the old TRANSITION settings still loads every VRTX setting (max diff %g)", d);
                }
            }

            // MIDI: pads from notes C1 to D#1, a learned CC moves its knob, and the learn map is saved with the set
            {
                auto find = [&] (const juce::String& n) -> juce::AudioProcessorParameter*
                { for (auto* p : params) if (p->getName (64) == n) return p; return nullptr; };
                auto run = [&] (juce::MidiBuffer m)
                {
                    juce::AudioBuffer<float> b (2, 512); b.clear();
                    inst->processBlock (b, m);
                    pump (50);
                };
                inst->setPlayConfigDetails (2, 2, sr, 512);
                inst->prepareToPlay (sr, 512);
                auto* stutter = find ("Stutter"); auto* latch = find ("Latch"); auto* echo = find ("Echo Amount");
                CHECK (stutter && latch && echo, "pad, latch and echo parameters found");
                if (stutter && latch && echo)
                {
                    latch->setValueNotifyingHost (0.0f); pump (50);
                    juce::MidiBuffer on;  on.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 100), 0);
                    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 36), 0);
                    run (on);  const float held = stutter->getValue();
                    run (off); const float released = stutter->getValue();
                    CHECK (held > 0.5f && released < 0.5f, "note C1 holds STUTTER while the key is down (%g then %g)", held, released);
                    auto* rev = find ("Reverse");
                    juce::MidiBuffer revOn; revOn.addEvent (juce::MidiMessage::noteOn (3, 39, (juce::uint8) 90), 0);
                    juce::MidiBuffer revOff; revOff.addEvent (juce::MidiMessage::noteOff (3, 39), 0);
                    run (revOn); const float r1 = rev ? rev->getValue() : 0.0f; run (revOff);
                    CHECK (r1 > 0.5f, "note D#1 on any channel plays REVERSE");
                    latch->setValueNotifyingHost (1.0f); pump (50);
                    run (on); run (off); const float latched = stutter->getValue();
                    run (on); run (off); const float unlatched = stutter->getValue();
                    CHECK (latched > 0.5f && unlatched < 0.5f, "with LATCH on, C1 turns STUTTER on, then off (%g then %g)", latched, unlatched);
                    latch->setValueNotifyingHost (0.0f); pump (50);

                    // recording: a key held on C1 reaches the DAW as one touch for the whole hold, so Live writes it as automation
                    {
                        TouchSpy spy (*stutter);
                        run (on);
                        pump (300);
                        const bool openWhileHeld = spy.open && spy.begins == 1 && spy.last > 0.5f;
                        run (off);
                        pump (100);
                        CHECK (openWhileHeld && ! spy.open && spy.ends == 1 && spy.last < 0.5f,
                               "a held key reaches the DAW as one touch (begin, on ... off, end) it can record (%d begin, %d end)", spy.begins, spy.ends);
                    }

                    // a set saved with CC 21 on channel 1 mapped to Echo Amount
                    juce::MemoryBlock st; inst->getStateInformation (st);
                    auto xml = pluginXml (st);
                    auto* map = xml->getChildByName ("MIDIMAP");
                    if (map == nullptr) map = xml->createNewChildElement ("MIDIMAP");
                    auto* cc = map->createNewChildElement ("CC");
                    cc->setAttribute ("channel", 1); cc->setAttribute ("cc", 21); cc->setAttribute ("param", "echo_amount");
                    auto withMap = withPluginXml (st, *xml);
                    inst->setStateInformation (withMap.getData(), (int) withMap.getSize());
                    pump (100);
                    juce::MidiBuffer low;  low.addEvent (juce::MidiMessage::controllerEvent (1, 21, 0), 0);
                    juce::MidiBuffer high; high.addEvent (juce::MidiMessage::controllerEvent (1, 21, 127), 0);
                    juce::MidiBuffer mid;  mid.addEvent (juce::MidiMessage::controllerEvent (1, 21, 64), 0);
                    TouchSpy echoSpy (*echo);
                    run (low); const float e0 = echo->getValue();
                    run (high); const float e1 = echo->getValue();
                    run (mid); const float e2 = echo->getValue();
                    pump (600);
                    CHECK (echoSpy.begins >= 1 && echoSpy.begins == echoSpy.ends && echoSpy.moves >= 3,
                           "turning the learned knob reaches the DAW inside a touch it can record (%d touches, %d moves)", echoSpy.begins, echoSpy.moves);
                    CHECK (e0 < 0.01f && e1 > 0.99f && std::abs (e2 - 64.0f / 127.0f) < 0.01f, "a learned CC 21 moves Echo Amount (%g, %g, %g)", e0, e1, e2);
                    juce::MidiBuffer other; other.addEvent (juce::MidiMessage::controllerEvent (2, 21, 0), 0);
                    run (other);
                    CHECK (echo->getValue() > 0.4f, "the same CC on another channel leaves it alone");

                    juce::MemoryBlock again; inst->getStateInformation (again);
                    auto x2 = pluginXml (again);
                    auto* m2 = x2 ? x2->getChildByName ("MIDIMAP") : nullptr;
                    auto* c2 = m2 ? m2->getChildByName ("CC") : nullptr;
                    CHECK (c2 && c2->getIntAttribute ("cc") == 21 && c2->getIntAttribute ("channel") == 1 && c2->getStringAttribute ("param") == "echo_amount",
                           "the MIDI learn map is saved with the set");

                    // a set with no map (or from CKT) starts with nothing learned
                    inst->setStateInformation (state.getData(), (int) state.getSize());
                    pump (100);
                    const float before = echo->getValue();
                    run (low);
                    CHECK (std::abs (echo->getValue() - before) < 1.0e-4f, "a set with no MIDI map leaves the CC unmapped");
                }
                inst->releaseResources();
            }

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
