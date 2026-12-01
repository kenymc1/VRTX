#pragma once
// VRTX - factory presets. Each one lists only what differs from the defaults.
#include "ParamDefs.h"

namespace ckt
{
struct FactoryPreset
{
    const char* name;
    const char* category;   // FX
    const char* tag;        // short line next to the name
    std::vector<std::pair<std::string, float>> values;
};

inline float ringOrder (std::array<int, kNumSlots> o) { return (float) indexFromOrder (o); }

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list = []
    {
        std::vector<FactoryPreset> v;
        v.push_back ({ "Init", "FX", "CLEAN SLATE", {} });

        // ---------------------------------------------------------------- FX: you ride the dial
        v.push_back ({ "Club Sweep", "FX", "FILTER + SPACE", {
            { "filter_reso", 45 }, { "filter_drive", 30 }, { "echo_amount", 70 }, { "wash_amount", 60 },
            { "crush_amount", 35 }, { "crush_bits", 8 }, { "phase_type", 0 }, { "phase_amount", 60 }, { "gate_on", 0 } } });
        v.push_back ({ "Dub Throw", "FX", "ECHO THROWS", {
            { "ring_order", ringOrder ({ kEcho, kFilter, kWash, kPhase, kCrush, kGate }) },
            { "echo_time", 4 }, { "echo_feedback", 72 }, { "echo_tone", 38 }, { "echo_width", 90 },
            { "filter_type", 1 }, { "filter_reso", 35 }, { "wash_type", 2 }, { "wash_amount", 45 },
            { "crush_on", 0 }, { "gate_on", 0 }, { "duck", 50 } } });
        v.push_back ({ "Lo-Fi Melt", "FX", "GRIT", {
            { "ring_order", ringOrder ({ kCrush, kFilter, kPhase, kWash, kEcho, kGate }) },
            { "crush_bits", 7 }, { "crush_rate", 6 }, { "crush_tone", 55 }, { "filter_type", 1 }, { "filter_reso", 20 },
            { "phase_type", 1 }, { "phase_rate", 0 }, { "phase_depth", 50 }, { "wash_type", 0 }, { "wash_amount", 50 },
            { "echo_amount", 40 }, { "gate_on", 0 } } });
        v.push_back ({ "Jet Stream", "FX", "WHOOSH", {
            { "ring_order", ringOrder ({ kPhase, kFilter, kEcho, kWash, kGate, kCrush }) },
            { "phase_type", 2 }, { "phase_rate", 1 }, { "phase_depth", 90 }, { "phase_feedback", 80 },
            { "filter_reso", 40 }, { "echo_amount", 50 }, { "crush_on", 0 }, { "gate_on", 0 } } });
        v.push_back ({ "Chopper", "FX", "RHYTHM", {
            { "ring_order", ringOrder ({ kGate, kFilter, kCrush, kEcho, kPhase, kWash }) },
            { "gate_rate", 1 }, { "gate_shape", 10 }, { "gate_duty", 40 }, { "filter_type", 2 }, { "filter_reso", 50 },
            { "crush_bits", 9 }, { "crush_amount", 60 }, { "echo_time", 1 }, { "echo_feedback", 30 }, { "wash_on", 0 }, { "phase_on", 0 } } });
        v.push_back ({ "Underwater", "FX", "DEEP", {
            { "ring_order", ringOrder ({ kFilter, kPhase, kWash, kEcho, kCrush, kGate }) },
            { "filter_type", 1 }, { "filter_reso", 60 }, { "phase_type", 0 }, { "phase_rate", 0 }, { "phase_depth", 80 },
            { "wash_type", 3 }, { "wash_size", 85 }, { "wash_tone", 35 }, { "echo_tone", 25 }, { "crush_on", 0 }, { "gate_on", 0 } } });
        v.push_back ({ "Space Out", "FX", "AMBIENT", {
            { "ring_style", 1 }, { "ring_order", ringOrder ({ kWash, kEcho, kFilter, kPhase, kCrush, kGate }) },
            { "wash_type", 3 }, { "wash_size", 100 }, { "wash_width", 100 }, { "echo_time", 5 }, { "echo_feedback", 80 },
            { "echo_width", 100 }, { "filter_amount", 50 }, { "phase_type", 0 }, { "phase_amount", 40 },
            { "crush_on", 0 }, { "gate_on", 0 }, { "duck", 35 } } });

        return v;
    }();
    return list;
}
} // namespace ckt
