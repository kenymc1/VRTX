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
};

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
