#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace ckt;

static juce::String formatValue (const ParamDef& d, float v)
{
    if (d.id == "lo_cut" && v < 20.5f) return "Off";
    if (d.id == "hi_cut" && v > 19900.0f) return "Off";
    if (d.unit == "%")   return juce::String (juce::roundToInt (v)) + "%";
    if (d.unit == "dB")  return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (d.unit == "Hz")  return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    if (d.unit == "bit") return juce::String (v, 1) + " bit";
    if (d.unit == "x")   return juce::String (v, 1) + "x";
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout CktAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID id { d.id, 1 };
        switch (d.kind)
        {
            case ParamDef::Float:
            {
                juce::NormalisableRange<float> range (d.min, d.max);
                if (d.centre > 0.0f) range.setSkewForCentre (d.centre);
                auto def = d;
                layout.add (std::make_unique<juce::AudioParameterFloat> (id, d.name, range, d.def,
                    juce::AudioParameterFloatAttributes()
                        .withLabel (d.unit)
                        .withStringFromValueFunction ([def] (float v, int) { return formatValue (def, v); })));
                break;
            }
            case ParamDef::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (id, d.name, d.def > 0.5f));
                break;
            case ParamDef::Choice:
            {
                juce::StringArray items;
                for (auto& c : d.choices) items.add (c);
                layout.add (std::make_unique<juce::AudioParameterChoice> (id, d.name, items, (int) d.def));
                break;
            }
            case ParamDef::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (id, d.name, (int) d.min, (int) d.max, (int) d.def));
                break;
        }
    }
    return layout;
}

CktAudioProcessor::CktAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CKT", createLayout())
{
    for (const auto& d : paramDefs())
    {
        rangedParams.push_back (apvts.getParameter (d.id));
        paramMap[d.id] = apvts.getRawParameterValue (d.id);
        apvts.getParameter (d.id)->addListener (this);
    }
    for (auto& a : ccMap) a.store (-1);
    refreshUserPresets();
}

CktAudioProcessor::~CktAudioProcessor()
{
    for (const auto& d : paramDefs()) apvts.getParameter (d.id)->removeListener (this);
}

bool CktAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void CktAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, std::max (32, samplesPerBlock));
}

bool CktAudioProcessor::isPerform (const std::string& id)
{
    if (auto* d = findDef (id)) return d->perform;
    return false;
}

EngineParams CktAudioProcessor::readParams() const
{
    auto v = [this] (const char* id) { return p (id)->load(); };
    auto b = [&v] (const char* id) { return v (id) > 0.5f; };
    auto i = [&v] (const char* id) { return (int) std::lround (v (id)); };
    EngineParams e;
    e.dial = v ("dial") * 0.01f;
    e.ringStyle = i ("ring_style");
    e.order = orderFromIndex (i ("ring_order"));
    e.inGainDb = v ("in_gain"); e.outGainDb = v ("out_gain");
    e.mix = v ("mix") * 0.01f;
    e.loCut = v ("lo_cut"); e.hiCut = v ("hi_cut");
    e.duck = v ("duck") * 0.01f;
    e.tails = b ("tails");
    for (int s = 0; s < kNumSlots; ++s)
    {
        e.slotOn[(size_t) s] = p (sid (s, "on"))->load() > 0.5f;
        e.slotAmount[(size_t) s] = p (sid (s, "amount"))->load() * 0.01f;
    }
    e.filterType = i ("filter_type"); e.filterReso = v ("filter_reso") * 0.01f; e.filterDrive = v ("filter_drive") * 0.01f;
    e.echoTime = i ("echo_time"); e.echoFeedback = v ("echo_feedback") * 0.01f; e.echoTone = v ("echo_tone") * 0.01f; e.echoWidth = v ("echo_width") * 0.01f;
    e.washType = i ("wash_type"); e.washSize = v ("wash_size") * 0.01f; e.washTone = v ("wash_tone") * 0.01f; e.washWidth = v ("wash_width") * 0.01f;
    e.crushType = i ("crush_type"); e.crushBits = v ("crush_bits"); e.crushRate = v ("crush_rate"); e.crushTone = v ("crush_tone") * 0.01f;
    e.phaseType = i ("phase_type"); e.phaseRate = i ("phase_rate"); e.phaseDepth = v ("phase_depth") * 0.01f; e.phaseFeedback = v ("phase_feedback") * 0.01f;
    e.gateRate = i ("gate_rate"); e.gateShape = v ("gate_shape") * 0.01f; e.gateDuty = v ("gate_duty") * 0.01f;
    for (int k = 0; k < kNumPads; ++k) e.pad[(size_t) k] = p (std::string ("pad_") + padKey (k))->load() > 0.5f;
    e.stutterRate = i ("stutter_rate"); e.halfRate = i ("half_rate"); e.stopRate = i ("stop_rate"); e.reverseRate = i ("reverse_rate");
    e.padQuant = i ("pad_quant");
    return e;
}

void CktAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    handleMidi (midi);
    midi.clear();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());

    Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            t.hasHost = wrapperType != wrapperType_Standalone;
            t.playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto q = pos->getPpqPosition()) t.ppq = *q; else t.playing = false;
            if (auto sig = pos->getTimeSignature()) { t.numerator = std::max (1, sig->numerator); t.denominator = std::max (1, sig->denominator); }
        }
    engine.process (buffer, readParams(), t);
}

//==============================================================================
// MIDI. A learned CC moves its parameter like the host's own automation would; notes C1 to D#1 play the pads.
void CktAudioProcessor::handleMidi (const juce::MidiBuffer& midi)
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController())
        {
            const int slot = (m.getChannel() - 1) * 128 + m.getControllerNumber();
            if (slot < 0 || slot >= numCcSlots) continue;
            const int learning = learnParam.exchange (-1);
            if (learning >= 0 && learning < (int) rangedParams.size())
            {
                for (auto& a : ccMap) { int expected = learning; a.compare_exchange_strong (expected, -1); }
                ccMap[(size_t) slot].store (learning);
                lastLearnedParam.store (learning);
                ++learnSerial;
            }
            const int idx = ccMap[(size_t) slot].load();
            if (idx >= 0 && idx < (int) rangedParams.size())
            {
                auto* prm = rangedParams[(size_t) idx];
                const float v = (float) m.getControllerValue() / 127.0f;
                if (std::abs (prm->getValue() - v) > 1.0e-4f) prm->setValueNotifyingHost (v);
            }
        }
        else if (m.isNoteOn() || m.isNoteOff())
        {
            const int k = m.getNoteNumber() - padNoteBase;
            if (k < 0 || k >= kNumPads) continue;
            auto* prm = apvts.getParameter (juce::String ("pad_") + padKey (k));
            const bool latch = p ("pad_latch")->load() > 0.5f;
            if (m.isNoteOn())
                prm->setValueNotifyingHost (latch ? (prm->getValue() > 0.5f ? 0.0f : 1.0f) : 1.0f);
            else if (! latch)
                prm->setValueNotifyingHost (0.0f);
        }
    }
}

void CktAudioProcessor::forgetMidi (const std::string& id)
{
    const int idx = paramIndex (id);
    if (idx < 0) return;
    for (auto& a : ccMap) { int expected = idx; a.compare_exchange_strong (expected, -1); }
    if (learnParam.load() == idx) learnParam.store (-1);
}

juce::String CktAudioProcessor::midiLabel (const std::string& id) const
{
    const int idx = paramIndex (id);
    if (idx < 0) return {};
    for (int s = 0; s < numCcSlots; ++s)
        if (ccMap[(size_t) s].load() == idx)
            return "CC " + juce::String (s % 128) + ", channel " + juce::String (s / 128 + 1);
    return {};
}

std::string CktAudioProcessor::learningParam() const
{
    const int idx = learnParam.load();
    return idx >= 0 && idx < (int) paramDefs().size() ? paramDefs()[(size_t) idx].id : std::string();
}

std::string CktAudioProcessor::lastLearned() const
{
    const int idx = lastLearnedParam.load();
    return idx >= 0 && idx < (int) paramDefs().size() ? paramDefs()[(size_t) idx].id : std::string();
}

juce::ValueTree CktAudioProcessor::midiMapTree() const
{
    juce::ValueTree t ("MIDIMAP");
    for (int s = 0; s < numCcSlots; ++s)
    {
        const int idx = ccMap[(size_t) s].load();
        if (idx < 0 || idx >= (int) paramDefs().size()) continue;
        juce::ValueTree c ("CC");
        c.setProperty ("channel", s / 128 + 1, nullptr);
        c.setProperty ("cc", s % 128, nullptr);
        c.setProperty ("param", juce::String (paramDefs()[(size_t) idx].id), nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

void CktAudioProcessor::loadMidiMap (const juce::ValueTree& t)
{
    for (auto& a : ccMap) a.store (-1);
    learnParam.store (-1);
    if (! t.isValid()) return;
    for (const auto& c : t)
    {
        const int ch = (int) c.getProperty ("channel", 0), cc = (int) c.getProperty ("cc", -1);
        const int idx = paramIndex (c.getProperty ("param").toString().toStdString());
        if (ch >= 1 && ch <= 16 && cc >= 0 && cc < 128 && idx >= 0)
            ccMap[(size_t) ((ch - 1) * 128 + cc)].store (idx);
    }
}

//==============================================================================
void CktAudioProcessor::setParamPlain (const juce::String& id, float plain)
{
    if (auto* param = apvts.getParameter (id))
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
        param->endChangeGesture();
    }
}


//==============================================================================
// Undo and redo keep whole settings, so one step puts back a knob move, a preset, ROLL or a snapshot.
CktAudioProcessor::Values CktAudioProcessor::captureValues() const
{
    Values v;
    v.reserve (paramDefs().size());
    for (const auto& d : paramDefs()) v.push_back (p (d.id)->load());
    return v;
}

void CktAudioProcessor::applyValues (const Values& v, bool keepLevels, bool keepDial)
{
    const auto& defs = paramDefs();
    if (v.size() != defs.size()) return;
    applyingBulk = true;
    for (size_t i = 0; i < defs.size(); ++i)
    {
        const auto& d = defs[i];
        if (d.perform) continue;
        if (keepLevels && (d.id == "in_gain" || d.id == "out_gain")) continue;
        if (keepDial && d.id == "dial") continue;
        if (std::abs (p (d.id)->load() - v[i]) > 1.0e-6f) setParamPlain (d.id, v[i]);
    }
    applyingBulk = false;
}

void CktAudioProcessor::applyPresetValues (const std::vector<std::pair<std::string, float>>& values)
{
    Values v;
    for (const auto& d : paramDefs())
    {
        float x = d.def;
        for (const auto& [id, val] : values) if (id == d.id) x = val;
        v.push_back (x);
    }
    applyValues (v, true, true);
}

void CktAudioProcessor::pushUndo (Values before, juce::String beforeName)
{
    if (before == captureValues()) return;
    undoStack.push_back ({ std::move (before), beforeName.isNotEmpty() ? beforeName : getPresetName() });
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void CktAudioProcessor::parameterGestureChanged (int index, bool starting)
{
    if (applyingBulk || ! juce::MessageManager::existsAndIsCurrentThread()) return;
    if (index >= 0 && index < (int) paramDefs().size() && paramDefs()[(size_t) index].perform) return;
    if (starting)
    {
        if (gestureDepth++ == 0) gestureStart = captureValues();
    }
    else if (gestureDepth > 0 && --gestureDepth == 0)
        pushUndo (std::move (gestureStart));
}

void CktAudioProcessor::undo()
{
    if (undoStack.empty()) return;
    redoStack.push_back ({ captureValues(), getPresetName() });
    auto e = std::move (undoStack.back());
    undoStack.pop_back();
    applyValues (e.values, false, false);
    apvts.state.setProperty ("presetName", e.name, nullptr);
}

void CktAudioProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back ({ captureValues(), getPresetName() });
    auto e = std::move (redoStack.back());
    redoStack.pop_back();
    applyValues (e.values, false, false);
    apvts.state.setProperty ("presetName", e.name, nullptr);
}

//==============================================================================
static juce::File presetFolderFor (const juce::String& company, const juce::String& product)
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/" + company + "/" + product);
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (company + "/" + product + "/Presets");
   #endif
}

juce::File CktAudioProcessor::presetFolder()
{
    const auto folder = presetFolderFor ("McEastlandAudio", "VRTX");
    // presets saved while the plugin was called CKT are copied across once, under the new file ending
    if (! folder.isDirectory())
    {
        for (const auto& old : { presetFolderFor ("McEastlandAudio", "CKT"), presetFolderFor ("McEastland Media Group", "CKT") })
        {
            if (! old.isDirectory()) continue;
            folder.createDirectory();
            for (const auto& f : old.findChildFiles (juce::File::findFiles, false, "*.cktpreset"))
            {
                const auto dest = folder.getChildFile (f.getFileNameWithoutExtension() + ".vrtxpreset");
                if (! dest.exists()) f.copyFileTo (dest);
            }
        }
    }
    return folder;
}

void CktAudioProcessor::refreshUserPresets()
{
    presets.clear();
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        presets.push_back ({ f[(size_t) i].name, f[(size_t) i].category, f[(size_t) i].tag, i, {} });
    auto files = presetFolder().findChildFiles (juce::File::findFiles, false, "*.vrtxpreset;*.cktpreset");
    files.sort();
    for (const auto& file : files)
        if (auto xml = juce::XmlDocument::parse (file))
            presets.push_back ({ xml->getStringAttribute ("name", file.getFileNameWithoutExtension()), "YOURS",
                                 xml->getStringAttribute ("tag", "YOUR PRESET"), -1, file });
}

int CktAudioProcessor::getPresetIndex() const
{
    const auto name = getPresetName();
    for (int i = 0; i < (int) presets.size(); ++i) if (presets[(size_t) i].name == name) return i;
    return -1;
}

juce::String CktAudioProcessor::getPresetTag() const
{
    const int i = getPresetIndex();
    if (i >= 0) return presets[(size_t) i].tag;
    return getPresetName().startsWith ("ROLL") ? "ROLLED" : "EDITED";
}

void CktAudioProcessor::loadPreset (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& pr = presets[(size_t) index];
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    if (pr.factoryIndex >= 0)
        applyPresetValues (factoryPresets()[(size_t) pr.factoryIndex].values);
    else if (auto xml = juce::XmlDocument::parse (pr.file))
    {
        std::vector<std::pair<std::string, float>> vals;
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            vals.emplace_back (e->getStringAttribute ("id").toStdString(), (float) e->getDoubleAttribute ("value"));
        applyPresetValues (vals);
    }
    apvts.state.setProperty ("presetName", pr.name, nullptr);
    pushUndo (before, beforeName);
}

void CktAudioProcessor::stepPreset (int delta)
{
    if (presets.empty()) return;
    const int n = (int) presets.size();
    int i = getPresetIndex();
    i = i < 0 ? (delta > 0 ? 0 : n - 1) : ((i + delta) % n + n) % n;
    loadPreset (i);
}

juce::String CktAudioProcessor::saveUserPreset (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty()) return "Give the preset a name first.";
    const auto folder = presetFolder();
    if (! folder.createDirectory()) return "Couldn't create the preset folder " + folder.getFullPathName();
    juce::XmlElement xml ("CktPreset");
    xml.setAttribute ("name", name);
    xml.setAttribute ("tag", "YOUR FX");
    xml.setAttribute ("version", JucePlugin_VersionString);
    for (const auto& d : paramDefs())
    {
        if (d.perform || d.id == "in_gain" || d.id == "out_gain" || d.id == "dial") continue;
        auto* e = xml.createNewChildElement ("PARAM");
        e->setAttribute ("id", juce::String (d.id));
        e->setAttribute ("value", (double) p (d.id)->load());
    }
    const auto file = folder.getChildFile (juce::File::createLegalFileName (name) + ".vrtxpreset");
    if (! xml.writeTo (file)) return "Couldn't write " + file.getFullPathName();
    refreshUserPresets();
    apvts.state.setProperty ("presetName", name, nullptr);
    return {};
}

void CktAudioProcessor::rollPreset()
{
    // a random factory preset as a starting point, then the slot knobs nudged and the ring shuffled a little
    const auto before = captureValues();
    const auto beforeName = getPresetName();
    const auto& f = factoryPresets();
    std::vector<int> pool;
    for (int i = 1; i < (int) f.size(); ++i)
        if (juce::String (f[(size_t) i].name) != getPresetName())
            pool.push_back (i);
    if (pool.empty()) return;
    const int pick = pool[(size_t) random.nextInt ((int) pool.size())];
    applyPresetValues (f[(size_t) pick].values);
    applyingBulk = true;
    for (const auto& d : paramDefs())
    {
        if (d.perform || d.kind != ParamDef::Float) continue;
        const bool slotKnob = d.id.find ("filter_") == 0 || d.id.find ("echo_") == 0 || d.id.find ("wash_") == 0
                           || d.id.find ("crush_") == 0 || d.id.find ("phase_") == 0 || d.id.find ("gate_") == 0;
        if (! slotKnob || d.id.find ("_amount") != std::string::npos) continue;
        const float range = d.max - d.min;
        setParamPlain (d.id, juce::jlimit (d.min, d.max, p (d.id)->load() + range * 0.15f * (random.nextFloat() * 2.0f - 1.0f)));
    }
    auto order = getOrder();
    const int a = random.nextInt (kNumSlots), b = random.nextInt (kNumSlots);
    std::swap (order[(size_t) a], order[(size_t) b]);
    setOrder (order);
    applyingBulk = false;
    apvts.state.setProperty ("presetName", juce::String ("ROLL from ") + f[(size_t) pick].name, nullptr);
    pushUndo (before, beforeName);
}

//==============================================================================
// Snapshots: four complete settings you can flip between. The active one follows your edits.
juce::ValueTree CktAudioProcessor::snapshotTree (int i, bool create)
{
    auto snaps = apvts.state.getChildWithName ("SNAPSHOTS");
    if (! snaps.isValid())
    {
        if (! create) return {};
        snaps = juce::ValueTree ("SNAPSHOTS");
        apvts.state.appendChild (snaps, nullptr);
    }
    for (auto c : snaps) if ((int) c.getProperty ("slot", -1) == i) return c;
    if (! create) return {};
    juce::ValueTree c ("SNAP");
    c.setProperty ("slot", i, nullptr);
    snaps.appendChild (c, nullptr);
    return c;
}

bool CktAudioProcessor::snapshotHasData (int i) const
{
    return const_cast<CktAudioProcessor*> (this)->snapshotTree (i, false).isValid();
}

static void storeSnapshot (juce::ValueTree t, int slot, const std::vector<float>& v, const juce::String& presetName)
{
    t.removeAllProperties (nullptr);
    t.setProperty ("slot", slot, nullptr);
    const auto& defs = paramDefs();
    for (size_t i = 0; i < defs.size(); ++i)
        if (! defs[i].perform) t.setProperty (juce::Identifier (defs[i].id), v[i], nullptr);
    t.setProperty ("presetName", presetName, nullptr);
}

void CktAudioProcessor::selectSnapshot (int i)
{
    i = juce::jlimit (0, 3, i);
    const int cur = getActiveSnapshot();
    if (i == cur) return;
    const auto now = captureValues();
    const auto nowName = getPresetName();
    storeSnapshot (snapshotTree (cur, true), cur, now, nowName);
    auto t = snapshotTree (i, false);
    apvts.state.setProperty ("snapshot", i, nullptr);
    if (! t.isValid()) return;   // an empty snapshot starts as a copy of what you have now
    Values v = now;
    const auto& defs = paramDefs();
    for (size_t k = 0; k < defs.size(); ++k)
        if (t.hasProperty (juce::Identifier (defs[k].id))) v[k] = (float) t.getProperty (juce::Identifier (defs[k].id));
    applyValues (v, false, false);
    apvts.state.setProperty ("presetName", t.getProperty ("presetName", nowName), nullptr);
    pushUndo (now, nowName);
}

void CktAudioProcessor::copySnapshotTo (int i)
{
    i = juce::jlimit (0, 3, i);
    storeSnapshot (snapshotTree (i, true), i, captureValues(), getPresetName());
}

//==============================================================================
void CktAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    state.removeChild (state.getChildWithName ("MIDIMAP"), nullptr);
    state.appendChild (midiMapTree(), nullptr);   // your MIDI learn travels with the session
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void CktAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto map = tree.getChildWithName ("MIDIMAP");
            loadMidiMap (map);
            tree.removeChild (map, nullptr);
            apvts.replaceState (tree);
            // the pads are played live: a saved session never comes back with one held down
            for (const auto& d : paramDefs())
                if (d.perform) if (auto* param = apvts.getParameter (d.id)) param->setValueNotifyingHost (0.0f);
            undoStack.clear(); redoStack.clear();
        }
}

juce::AudioProcessorEditor* CktAudioProcessor::createEditor() { return new CktAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CktAudioProcessor(); }
