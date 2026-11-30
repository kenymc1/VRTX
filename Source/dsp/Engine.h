#pragma once
// CKT - the whole sound engine: input -> pads -> the six-slot ring -> risers -> master -> output.
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Effects.h"
#include "Perform.h"
#include "Riser.h"

namespace ckt
{
class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t);

    enum class Build { idle = 0, armed, building, tail };

    // ---- read by the screen (written once per block)
    std::atomic<float> inPeak[2] {}, outPeak[2] {};
    std::atomic<float> macro { 0.0f };                 // the dial value right now (0..1)
    std::atomic<float> slotDepth[kNumSlots] {};        // how hard each slot works right now
    std::atomic<float> padLevel[kNumPads] {};
    std::atomic<float> buildProgress { 0.0f };         // 0..1 through the build
    std::atomic<int> buildState { 0 };
    std::atomic<int> dropCount { 0 };                  // goes up on every drop
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> sigNum { 4 }, sigDen { 4 };
    std::atomic<bool> hostSync { false };
    std::atomic<double> songPpq { 0.0 };

    static constexpr int fifoSize = 4096;
    float fifo[fifoSize] {};
    std::atomic<int> fifoWrite { 0 };

    double getSampleRate() const { return sr; }

private:
    void drop (const EngineParams& p, double ppq);

    double sr = 44100.0;
    FilterFx filter; EchoFx echo; WashFx wash; CrushFx crush; PhaseFx phase; GateFx gate;
    Perform perform;
    Riser riser;
    EnvFollower duckEnv;
    std::array<Smoother, kNumSlots> depth;
    Smoother macroSm, mixSm, inSm, outSm;

    double internalPpq = 0.0;
    bool firstBlock = true;

    // build clock
    Build state = Build::idle;
    bool lastGo = false, lastSynced = false;
    static constexpr double kLateStartQ = 0.25;   // GO up to a 1/16 note after the bar line still starts on that bar
    double armPpq = 0.0, startPpq = 0.0, tailStartPpq = -1.0e9, lastLoopPos = -1.0;
    float frozenP = 0.0f;
    float lastCurve = 0.0f;
};
} // namespace ckt
