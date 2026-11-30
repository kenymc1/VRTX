#pragma once
// CKT - factory presets. Each one lists only what differs from the defaults.
#include "ParamDefs.h"

namespace ckt
{
struct FactoryPreset
{
    const char* name;
    const char* category;   // FX or TRANSITION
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

        // ---------------------------------------------------------------- TRANSITION: the build rides the dial
        v.push_back ({ "Festival Build", "TRANSITION", "8-BAR RISER", {
            { "mode", 1 }, { "trans_bars", 3 }, { "trans_curve", 1 },
            { "riser_on", 1 }, { "riser_noise", 1 }, { "riser_up", 1 }, { "impact_on", 1 }, { "impact_type", 0 },
            { "riser_tone", 65 }, { "lo_cut", 40 }, { "duck", 40 }, { "crush_amount", 40 }, { "crush_bits", 8 } } });
        v.push_back ({ "Quick Lift", "TRANSITION", "2-BAR LIFT", {
            { "mode", 1 }, { "trans_bars", 1 }, { "trans_curve", 0 },
            { "riser_on", 1 }, { "riser_noise", 1 }, { "riser_up", 0 }, { "impact_type", 1 },
            { "wash_amount", 60 }, { "crush_on", 0 }, { "gate_on", 0 }, { "riser_tail", 1 } } });
        v.push_back ({ "Wash Out", "TRANSITION", "8-BAR WASH", {
            { "mode", 1 }, { "trans_bars", 3 }, { "trans_curve", 2 },
            { "ring_order", ringOrder ({ kWash, kFilter, kEcho, kPhase, kCrush, kGate }) },
            { "wash_type", 3 }, { "wash_size", 95 }, { "filter_type", 1 }, { "riser_on", 1 }, { "riser_noise", 0 }, { "riser_up", 0 },
            { "riser_cymbal", 1 }, { "impact_type", 2 }, { "riser_tail", 3 }, { "crush_on", 0 }, { "gate_on", 0 } } });
        v.push_back ({ "Glitch Drop", "TRANSITION", "4-BAR GLITCH", {
            { "mode", 1 }, { "trans_bars", 2 }, { "trans_curve", 1 },
            { "ring_order", ringOrder ({ kGate, kCrush, kFilter, kEcho, kPhase, kWash }) },
            { "gate_rate", 2 }, { "gate_shape", 5 }, { "crush_bits", 5 }, { "crush_rate", 16 }, { "filter_type", 2 },
            { "riser_on", 1 }, { "riser_noise", 0 }, { "riser_up", 1 }, { "impact_type", 1 }, { "wash_on", 0 } } });
        v.push_back ({ "Tape Fall", "TRANSITION", "4-BAR DOWN", {
            { "mode", 1 }, { "trans_bars", 2 }, { "trans_curve", 0 },
            { "filter_type", 1 }, { "filter_reso", 55 }, { "phase_type", 1 }, { "riser_on", 1 }, { "riser_noise", 1 },
            { "riser_up", 0 }, { "riser_down", 1 }, { "impact_type", 0 }, { "riser_tail", 3 }, { "gate_on", 0 } } });
        v.push_back ({ "Loop Builder", "TRANSITION", "LOOPS EVERY 4", {
            { "mode", 1 }, { "trans_bars", 2 }, { "trans_trigger", 1 }, { "trans_peak", 75 }, { "trans_curve", 1 },
            { "riser_on", 1 }, { "riser_noise", 1 }, { "riser_up", 0 }, { "impact_on", 0 }, { "crush_on", 0 } } });
        v.push_back ({ "Echo Exit", "TRANSITION", "2-BAR EXIT", {
            { "mode", 1 }, { "trans_bars", 1 }, { "trans_curve", 2 },
            { "ring_order", ringOrder ({ kEcho, kFilter, kWash, kPhase, kCrush, kGate }) },
            { "echo_time", 3 }, { "echo_feedback", 85 }, { "echo_width", 100 }, { "impact_on", 0 }, { "tails", 1 },
            { "crush_on", 0 }, { "gate_on", 0 } } });
        v.push_back ({ "Breakdown Swell", "TRANSITION", "8-BAR SWELL", {
            { "mode", 1 }, { "trans_bars", 3 }, { "trans_curve", 2 }, { "ring_style", 1 },
            { "phase_type", 0 }, { "phase_rate", 0 }, { "wash_type", 1 }, { "wash_size", 90 },
            { "riser_on", 1 }, { "riser_noise", 1 }, { "riser_up", 0 }, { "riser_cymbal", 1 }, { "impact_type", 2 },
            { "crush_on", 0 }, { "gate_on", 0 }, { "riser_tail", 3 } } });
        return v;
    }();
    return list;
}
} // namespace ckt
