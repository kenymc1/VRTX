#pragma once
// VRTX - every parameter, its range, default and the plain-language tooltip shown when you hover it.
// One table drives the plugin, the screen, presets and ROLL.
#include <array>
#include <string>
#include <vector>
#include <algorithm>

namespace ckt
{
enum Slot { kFilter = 0, kEcho, kWash, kCrush, kPhase, kGate, kNumSlots };
enum Pad { kStutter = 0, kHalf, kStop, kReverse, kNumPads };

struct ParamDef
{
    enum Kind { Float, Bool, Choice, Int };
    std::string id, name;
    Kind kind = Float;
    float min = 0, max = 1, def = 0, centre = 0;   // centre != 0 gives a skewed knob
    std::string unit;
    std::vector<std::string> choices;
    std::string tip;
    bool perform = false;   // played live (the pads): left out of presets, snapshots, undo and ROLL
};

inline const char* slotKey (int s)   { static const char* k[] = { "filter", "echo", "wash", "crush", "phase", "gate" }; return k[s]; }
inline const char* slotTitle (int s) { static const char* k[] = { "FILTER", "ECHO", "WASH", "CRUSH", "PHASE", "GATE" }; return k[s]; }
inline const char* slotName (int s)  { static const char* k[] = { "Filter", "Echo", "Wash", "Crush", "Phase", "Gate" }; return k[s]; }
inline const char* slotBlurb (int s)
{
    static const char* k[] = {
        "Sweeps a filter as you turn: high-pass thins the track out for a build, low-pass muffles it, band-pass squeezes it to a telephone.",
        "Tempo-synced echo. The dial sends more into it, and with TAILS on the repeats keep ringing after you let go.",
        "Reverb wash, from a small room to a huge cloud. Turn up to drown the track before a drop.",
        "Bit crusher and sample-rate reducer. Turn up for grit, then for full 8-bit destruction.",
        "Phaser and flanger, swept in time with the track. Jet is the classic jet-plane whoosh.",
        "Rhythmic volume gate in time with the track. Turn up and the sound chops into 1/16 notes." };
    return k[s];
}
inline const char* padKey (int p)   { static const char* k[] = { "stutter", "half", "stop", "reverse" }; return k[p]; }
inline const char* padTitle (int p) { static const char* k[] = { "STUTTER", "HALF-TIME", "TAPE STOP", "REVERSE" }; return k[p]; }

inline std::string sid (int s, const char* suffix) { return std::string (slotKey (s)) + "_" + suffix; }

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        using P = ParamDef;
        std::vector<P> d;
        auto F = [&] (std::string id, std::string name, float mn, float mx, float df, std::string unit, std::string tip, float centre = 0)
        { P p; p.id = id; p.name = name; p.min = mn; p.max = mx; p.def = df; p.unit = unit; p.tip = tip; p.centre = centre; d.push_back (p); };
        auto B = [&] (std::string id, std::string name, bool df, std::string tip, bool perform = false)
        { P p; p.id = id; p.name = name; p.kind = P::Bool; p.max = 1; p.def = df ? 1.0f : 0.0f; p.tip = tip; p.perform = perform; d.push_back (p); };
        auto C = [&] (std::string id, std::string name, std::vector<std::string> ch, int df, std::string tip)
        { P p; p.id = id; p.name = name; p.kind = P::Choice; p.max = (float) ch.size() - 1; p.def = (float) df; p.choices = ch; p.tip = tip; d.push_back (p); };

        // ---- global
        F ("dial", "Dial", 0, 100, 0, "%",
           "The big dial. Turn it up and the effect slots come in one after another around the ring.");
        C ("ring_style", "Ring Style", { "In Turn", "Together" }, 0,
           "IN TURN: slots come in one after another as you turn. TOGETHER: every slot rises at once.");
        { P p; p.id = "ring_order"; p.name = "Ring Order"; p.kind = P::Int; p.max = 719; p.def = 0; p.tip = "The order of the six slots around the ring. Drag a slot onto another to swap them."; d.push_back (p); }
        F ("in_gain", "Input", -24, 24, 0, "dB", "Level going into VRTX.");
        F ("out_gain", "Output", -24, 12, 0, "dB", "Level coming out of VRTX.");
        F ("mix", "Mix", 0, 100, 100, "%", "Whole plugin, wet and dry. 100% is all VRTX, 0% is your track untouched.");
        F ("lo_cut", "Lo Cut", 20, 1000, 20, "Hz", "Cuts low end from the effects. All the way down is off.", 120);
        F ("hi_cut", "Hi Cut", 1000, 20000, 20000, "Hz", "Cuts top end from the effects. All the way up is off.", 6000);
        F ("duck", "Duck", 0, 100, 0, "%", "Pulls the echo and reverb down while your track is loud, so the tails fill the gaps.");
        B ("tails", "Tails", true, "On: echoes and reverb ring out after you turn the dial down. Off: they stop with the dial.");

        // ---- the six slots
        for (int s = 0; s < kNumSlots; ++s)
        {
            const std::string n = slotName (s);
            B (sid (s, "on"), n + " On", true, std::string (slotBlurb (s)));
            F (sid (s, "amount"), n + " Amount", 0, 100, 100, "%", "How strongly " + n + " comes in when the dial reaches it.");
            switch (s)
            {
                case kFilter:
                    C ("filter_type", "Filter Type", { "High-Pass", "Low-Pass", "Band-Pass" }, 0, "Which filter sweeps.");
                    F ("filter_reso", "Filter Reso", 0, 100, 30, "%", "Resonance: a whistling peak at the cutoff.");
                    F ("filter_drive", "Filter Drive", 0, 100, 20, "%", "Warm overdrive into the filter.");
                    break;
                case kEcho:
                    C ("echo_time", "Echo Time", { "1/16", "1/8", "1/8 Dotted", "1/4", "1/4 Dotted", "1/2", "1/8 Triplet" }, 2, "Time between repeats, in time with the track.");
                    F ("echo_feedback", "Echo Feedback", 0, 95, 45, "%", "How many repeats.");
                    F ("echo_tone", "Echo Tone", 0, 100, 60, "%", "Darker to brighter repeats.");
                    F ("echo_width", "Echo Width", 0, 100, 70, "%", "Straight repeats to ping-pong left and right.");
                    break;
                case kWash:
                    C ("wash_type", "Wash Type", { "Room", "Hall", "Plate", "Cloud" }, 1, "The kind of space.");
                    F ("wash_size", "Wash Size", 0, 100, 70, "%", "How big and long the reverb is.");
                    F ("wash_tone", "Wash Tone", 0, 100, 55, "%", "Darker to brighter reverb.");
                    F ("wash_width", "Wash Width", 0, 100, 100, "%", "Mono to wide reverb.");
                    break;
                case kCrush:
                    C ("crush_type", "Crush Type", { "Bits + Rate", "Bits", "Rate" }, 0, "Lower bits (grit), lower sample rate (aliasing), or both.");
                    F ("crush_bits", "Crush Bits", 2, 12, 6, "bit", "Bits left at full crush. Fewer is dirtier.");
                    F ("crush_rate", "Crush Rate", 1, 40, 12, "x", "How far the sample rate drops at full crush.", 8);
                    F ("crush_tone", "Crush Tone", 0, 100, 70, "%", "Smooths the fizz off the crushed sound.");
                    break;
                case kPhase:
                    C ("phase_type", "Phase Type", { "Phaser", "Flanger", "Jet" }, 2, "Phaser swirl, flanger comb, or the jet-plane whoosh.");
                    C ("phase_rate", "Phase Rate", { "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16" }, 2, "How fast it sweeps, in time with the track.");
                    F ("phase_depth", "Phase Depth", 0, 100, 70, "%", "How far it sweeps.");
                    F ("phase_feedback", "Phase Feedback", 0, 90, 50, "%", "Sharper, more metallic sweep.");
                    break;
                case kGate:
                    C ("gate_rate", "Gate Rate", { "1/8", "1/16", "1/32", "1/16 Triplet", "1/8 Dotted" }, 1, "How fast the gate chops.");
                    F ("gate_shape", "Gate Shape", 0, 100, 40, "%", "Hard chops to soft pulses.");
                    F ("gate_duty", "Gate Length", 10, 90, 50, "%", "How long each chop stays open.");
                    break;
                default: break;
            }
        }

        // ---- PERFORM pads
        B ("pad_stutter", "Stutter", false, "Hold to repeat a slice of the track.", true);
        B ("pad_half", "Half-Time", false, "Hold to play the track at half speed, an octave down, staying in time.", true);
        B ("pad_stop", "Tape Stop", false, "Hold to slow the track to a stop like a turntable losing power.", true);
        B ("pad_reverse", "Reverse", false, "Hold to play the track backwards, in time.", true);
        C ("stutter_rate", "Stutter Rate", { "1/4", "1/8", "1/16", "1/32" }, 2, "Length of the repeated slice.");
        C ("half_rate", "Half-Time Rate", { "1/2 Bar", "1 Bar", "2 Bars" }, 1, "How often half-time catches up with the track.");
        C ("stop_rate", "Tape Stop Time", { "1 Beat", "2 Beats", "1 Bar" }, 0, "How long the tape takes to stop.");
        C ("reverse_rate", "Reverse Rate", { "1 Beat", "1/2 Bar", "1 Bar" }, 1, "Length of each reversed piece.");
        B ("pad_latch", "Latch", false, "On: a pad stays on after you let go. Click it again to stop.");
        C ("pad_quant", "Quantise", { "Off", "1/16", "1/8", "1/4", "1 Bar" }, 3, "Pads wait for this note before they start, so they land in time.");

        // ---- MACROS: four knobs, each turning up to eight knobs you assign to it (right-click a knob)
        for (int k = 1; k <= 4; ++k)
            F ("macro" + std::to_string (k), "Macro " + std::to_string (k), 0, 100, 0, "%",
               "MACRO " + std::to_string (k) + ": turns every knob you assigned to it at once. Right-click any knob and pick Assign to Macro.");

        // ---- the FX row: one knob per effect that brings it in right away, wherever the dial is (added in 0.4)
        {
            static const char* const fxTips[kNumSlots] = {
                "Brings the FILTER in right away, wherever the big dial is. RESO beside it sets the whistle.",
                "Brings the ECHO in right away, wherever the big dial is.",
                "Brings the WASH reverb in right away, wherever the big dial is.",
                "Brings the CRUSH in right away, wherever the big dial is.",
                "Brings the PHASE swirl in right away, wherever the big dial is.",
                "Brings the GATE in right away, wherever the big dial is: the sound chops in time. The menu beside it sets how fast." };
            for (int s = 0; s < kNumSlots; ++s)
                F (std::string ("fx_") + slotKey (s), std::string ("FX ") + slotName (s), 0, 100, 0, "%", fxTips[s]);
        }

        // ---- SIMPLE: five big knobs, each turning several effects at once (added in 0.4)
        F ("simple_chop", "Chop", 0, 100, 0, "%",
           "CHOP: gate, stutter and echo together. Turn it up on the last bar before a drop for a choppy, stuttering fill.");
        F ("simple_sweep", "Sweep", 0, 100, 0, "%",
           "SWEEP: opens the filter, adds resonance and a little phaser. Turn up slowly to build tension, pull down fast to kill the energy.");
        F ("simple_space", "Space", 0, 100, 0, "%",
           "SPACE: reverb and echo that duck under the beat, so the drums stay clear. Push it at the end of a phrase for a wash-out.");
        F ("simple_dirt", "Dirt", 0, 100, 0, "%",
           "DIRT: drive and bit crush. A quick twist gives a gritty hit, holding it up makes a dirty section.");
        F ("simple_width", "Width", 0, 100, 0, "%",
           "WIDTH: ping-pong echo and stereo widening. Push it to open up a chorus, pull it back to keep a verse tight. Bass stays in the middle.");

        // The first eight land on a controller's eight knobs in the host's device view
        // (Ableton Live's first macro page, an S49's knobs): the FX row, 1 to 8.
        // Saved sets find parameters by id, so the order is free to change.
        static const char* const firstEight[] = { "dial", "fx_filter", "filter_reso", "fx_echo", "fx_wash", "fx_crush", "fx_phase", "fx_gate" };
        auto rank = [] (const P& p)
        {
            for (int i = 0; i < 8; ++i) if (p.id == firstEight[i]) return i;
            return 8;
        };
        std::stable_sort (d.begin(), d.end(), [&] (const P& a, const P& b) { return rank (a) < rank (b); });
        return d;
    }();
    return defs;
}

constexpr int kNumMacros = 4, kMacroSlots = 8;
enum Simple { kChop = 0, kSweep, kSpace, kDirt, kWidth, kNumSimple };
inline const char* simpleKey (int i)   { static const char* k[] = { "simple_chop", "simple_sweep", "simple_space", "simple_dirt", "simple_width" }; return k[i]; }
inline const char* simpleTitle (int i) { static const char* k[] = { "CHOP", "SWEEP", "SPACE", "DIRT", "WIDTH" }; return k[i]; }
/** The FX row, 1 to 8 on a controller: what each knob drives. */
inline const char* fxRowId (int i)    { static const char* k[] = { "dial", "fx_filter", "filter_reso", "fx_echo", "fx_wash", "fx_crush", "fx_phase", "fx_gate" }; return k[i]; }
inline const char* fxRowTitle (int i) { static const char* k[] = { "DIAL", "FILTER", "RESO", "ECHO", "WASH", "CRUSH", "PHASE", "GATE" }; return k[i]; }
inline bool isMacroId (const std::string& id) { return id.rfind ("macro", 0) == 0; }

inline const ParamDef* findDef (const std::string& id)
{
    for (auto& p : paramDefs()) if (p.id == id) return &p;
    return nullptr;
}

inline int paramIndex (const std::string& id)
{
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i) if (d[i].id == id) return (int) i;
    return -1;
}

// ---- ring order: one of the 720 orders of the six slots, stored as a number
inline std::array<int, kNumSlots> orderFromIndex (int index)
{
    std::array<int, kNumSlots> out {};
    std::vector<int> pool { 0, 1, 2, 3, 4, 5 };
    index = std::clamp (index, 0, 719);
    int fact = 120;
    for (int i = 0; i < kNumSlots; ++i)
    {
        const int k = index / fact; index %= fact;
        out[(size_t) i] = pool[(size_t) k]; pool.erase (pool.begin() + k);
        if (i < kNumSlots - 1) fact /= (kNumSlots - 1 - i);
    }
    return out;
}
inline int indexFromOrder (const std::array<int, kNumSlots>& order)
{
    std::vector<int> pool { 0, 1, 2, 3, 4, 5 };
    int index = 0, fact = 120;
    for (int i = 0; i < kNumSlots; ++i)
    {
        const int k = (int) (std::find (pool.begin(), pool.end(), order[(size_t) i]) - pool.begin());
        index += k * fact; pool.erase (pool.begin() + k);
        if (i < kNumSlots - 1) fact /= (kNumSlots - 1 - i);
    }
    return index;
}
} // namespace ckt
