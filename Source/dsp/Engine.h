#pragma once
// VRTX - the whole sound engine: input -> pads -> the six-slot ring -> master -> output.
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>
#include "Effects.h"
#include "Perform.h"
#include "Simple.h"

namespace ckt
{
class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t);

    // ---- read by the screen (written once per block)
    std::atomic<float> inPeak[2] {}, outPeak[2] {};
    std::atomic<float> macro { 0.0f };                 // the dial value right now (0..1)
    std::atomic<float> slotDepth[kNumSlots] {};        // how hard each slot works right now
    std::atomic<float> padLevel[kNumPads] {};
    std::atomic<float> bpm { 120.0f };
    std::atomic<int> sigNum { 4 }, sigDen { 4 };
    std::atomic<bool> hostSync { false };
    std::atomic<double> songPpq { 0.0 };

    static constexpr int fifoSize = 4096;
    float fifo[fifoSize] {};
    std::atomic<int> fifoWrite { 0 };

    double getSampleRate() const { return sr; }

private:
    double sr = 44100.0;
    FilterFx filter; EchoFx echo; WashFx wash; CrushFx crush; PhaseFx phase; GateFx gate;
    Perform perform;
    BeatRepeat repeat; Drive drive; Widener widener;
    EnvFollower duckEnv;
    std::array<Smoother, kNumSlots> depth;
    Smoother macroSm, mixSm, inSm, outSm;

    double internalPpq = 0.0;
    bool firstBlock = true;
};
} // namespace ckt
