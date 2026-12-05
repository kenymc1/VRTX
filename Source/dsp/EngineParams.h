#pragma once
// VRTX - every setting the engine needs for one block, in plain values (read from the parameters once per block).
#include <array>
#include "../ParamDefs.h"

namespace ckt
{
struct EngineParams
{
    float dial = 0.0f;            // 0..1
    int ringStyle = 0;            // 0 in turn, 1 together
    std::array<int, kNumSlots> order { 0, 1, 2, 3, 4, 5 };   // slot index at each ring position

    float inGainDb = 0.0f, outGainDb = 0.0f;
    float mix = 1.0f;             // 0..1
    float loCut = 20.0f, hiCut = 20000.0f;
    float duck = 0.0f;            // 0..1
    bool tails = true;

    std::array<bool, kNumSlots> slotOn { true, true, true, true, true, true };
    std::array<float, kNumSlots> slotAmount { 1, 1, 1, 1, 1, 1 };

    int filterType = 0; float filterReso = 0.3f, filterDrive = 0.2f;
    int echoTime = 2; float echoFeedback = 0.45f, echoTone = 0.6f, echoWidth = 0.7f;
    int washType = 1; float washSize = 0.7f, washTone = 0.55f, washWidth = 1.0f;
    int crushType = 0; float crushBits = 6.0f, crushRate = 12.0f, crushTone = 0.7f;
    int phaseType = 2; int phaseRate = 2; float phaseDepth = 0.7f, phaseFeedback = 0.5f;
    int gateRate = 1; float gateShape = 0.4f, gateDuty = 0.5f;

    std::array<bool, kNumPads> pad { false, false, false, false };
    int stutterRate = 2, halfRate = 1, stopRate = 0, reverseRate = 1;
    int padQuant = 3;

    // ---- the FX row (eight knobs at the bottom): each slot's depth set by hand, on top of the dial
    std::array<float, kNumSlots> fxDirect { 0, 0, 0, 0, 0, 0 };
    // ---- the SIMPLE page's five big knobs (0..1)
    float chop = 0.0f, sweep = 0.0f, space = 0.0f, dirt = 0.0f, width = 0.0f;
    // ---- worked out by applySimple()
    std::array<float, kNumSlots> direct { 0, 0, 0, 0, 0, 0 };   // the depth each slot gets at least
    float repeatAmt = 0.0f;       // CHOP's beat repeat
    float driveAmt = 0.0f;        // DIRT's drive
    float widen = 0.0f;           // WIDTH's stereo widening
};

/** Turns the FX row and the five big knobs into slot depths and effect settings.
    With every one of them at 0 nothing changes, so the sound stays exactly as before. */
inline void applySimple (EngineParams& e) noexcept
{
    auto soft = [] (float a, float b) { return 1.0f - (1.0f - a) * (1.0f - b); };
    auto toward = [] (float& v, float target, float amt) { v += (target - v) * amt; };
    auto& d = e.direct;
    d = e.fxDirect;
    const float c = std::clamp (e.chop, 0.0f, 1.0f), w = std::clamp (e.sweep, 0.0f, 1.0f),
                s = std::clamp (e.space, 0.0f, 1.0f), t = std::clamp (e.dirt, 0.0f, 1.0f),
                wd = std::clamp (e.width, 0.0f, 1.0f);
    if (c > 0.0f)   // CHOP: gate, stutter and echo together
    {
        d[kGate] = soft (d[kGate], c);
        d[kEcho] = soft (d[kEcho], 0.45f * c);
        toward (e.gateDuty, 0.3f, 0.5f * c);
        e.gateShape *= 1.0f - 0.6f * c;
        toward (e.echoFeedback, 0.7f, c);
        e.repeatAmt = std::clamp ((c - 0.5f) / 0.4f, 0.0f, 1.0f);
    }
    if (w > 0.0f)   // SWEEP: filter opens, resonance, a little phaser
    {
        d[kFilter] = soft (d[kFilter], w);
        if (e.filterReso < 0.85f) toward (e.filterReso, 0.85f, w);
        d[kPhase] = soft (d[kPhase], 0.35f * w);
    }
    if (s > 0.0f)   // SPACE: reverb and echo that duck under the beat
    {
        d[kWash] = soft (d[kWash], s);
        d[kEcho] = soft (d[kEcho], 0.6f * s);
        e.duck = std::max (e.duck, 0.25f + 0.45f * s);
        toward (e.washSize, 1.0f, 0.3f * s);
    }
    if (t > 0.0f)   // DIRT: bitcrush and drive
    {
        d[kCrush] = soft (d[kCrush], 0.85f * t);
        e.driveAmt = t;
    }
    if (wd > 0.0f)  // WIDTH: ping-pong echo and stereo widening
    {
        toward (e.echoWidth, 1.0f, wd);
        toward (e.washWidth, 1.0f, wd);
        d[kEcho] = soft (d[kEcho], 0.3f * wd);
        e.widen = wd;
    }
}

/** Where the host's song is, for one block. */
struct Transport
{
    bool hasHost = false;         // a host gave us a playhead with a position
    bool playing = false;
    double bpm = 120.0;
    double ppq = 0.0;             // quarter notes since the song start, at the block's first sample
    int numerator = 4, denominator = 4;
};

/** How strongly each ring position comes in at macro value m (0..1). */
inline float ringIntensity (int style, int position, float m) noexcept
{
    if (style == 1) return std::clamp (m, 0.0f, 1.0f);
    return std::clamp ((m - 0.13f * (float) position) / 0.35f, 0.0f, 1.0f);
}
} // namespace ckt
