// CKT - DSP tests. Run: ./CktDspTests  (exit code 0 = all passed)
#include "dsp/Engine.h"
#include <cstdio>
#include <random>

// the tests compare floats exactly on purpose: "untouched" means bit-exact
JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")

using namespace ckt;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("   [line %d]\n", __LINE__); } else { std::printf ("  ok: " __VA_ARGS__); std::printf ("\n"); } } while (0)

// ---- a synthetic loop: kick, snare, hats and a chord, 120 bpm
static juce::AudioBuffer<float> makeLoop (double sr, double seconds)
{
    const int n = (int) (sr * seconds);
    juce::AudioBuffer<float> b (2, n);
    b.clear();
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    const int beat = (int) (sr * 0.5);
    for (int start = 0; start < n; start += beat / 2)
    {
        const int step = start / (beat / 2);
        for (int i = 0; i < (int) (sr * 0.4) && start + i < n; ++i)
        {
            const float t = (float) i / (float) sr;
            float s = 0.0f;
            if (step % 4 == 0) s += 0.7f * std::sin (kTwoPi * 55.0f * (1.0f + 2.0f * std::exp (-t / 0.03f)) * t) * std::exp (-t / 0.18f);
            if (step % 4 == 2 && t < 0.2f) s += 0.4f * u (rng) * std::exp (-t / 0.06f);
            if (t < 0.04f) s += 0.12f * u (rng) * std::exp (-t / 0.01f);
            b.addSample (0, start + i, s); b.addSample (1, start + i, s * 0.95f);
        }
    }
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) sr;
        const float pad = 0.08f * (std::sin (kTwoPi * 220.0f * t) + std::sin (kTwoPi * 277.2f * t) + std::sin (kTwoPi * 329.6f * t));
        b.addSample (0, i, pad); b.addSample (1, i, pad);
    }
    return b;
}

struct Run
{
    double sr = 48000.0;
    int block = 512;
    Transport t;
    Run() { t.hasHost = true; t.playing = true; t.bpm = 120.0; t.ppq = 0.0; }
};

/** Renders `in` through a fresh engine. onBlock may change the settings between blocks. */
template <typename F>
static juce::AudioBuffer<float> render (Engine& e, const juce::AudioBuffer<float>& in, EngineParams p, Run run, F&& onBlock)
{
    e.prepare (run.sr, run.block);
    juce::AudioBuffer<float> out (in);
    const double qps = run.t.bpm / 60.0 / run.sr;
    for (int pos = 0; pos < out.getNumSamples(); pos += run.block)
    {
        const int len = std::min (run.block, out.getNumSamples() - pos);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, len);
        Transport t = run.t;
        t.ppq = run.t.ppq + pos * qps;
        onBlock (p, pos, t);
        e.process (view, p, t);
    }
    return out;
}
static juce::AudioBuffer<float> render (Engine& e, const juce::AudioBuffer<float>& in, const EngineParams& p, Run run = {})
{
    return render (e, in, p, run, [] (EngineParams&, int, Transport&) {});
}

static float maxDiff (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int from = 0, int to = -1)
{
    if (to < 0) to = a.getNumSamples();
    float m = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int i = from; i < to; ++i) m = std::max (m, std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return m;
}
static float rms (const juce::AudioBuffer<float>& a, int from = 0, int to = -1)
{
    if (to < 0) to = a.getNumSamples();
    double s = 0.0;
    for (int c = 0; c < 2; ++c) for (int i = from; i < to; ++i) s += (double) a.getSample (c, i) * a.getSample (c, i);
    return (float) std::sqrt (s / std::max (1, 2 * (to - from)));
}
static bool finite (const juce::AudioBuffer<float>& a)
{
    for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) if (! std::isfinite (a.getSample (c, i))) return false;
    return true;
}
static EngineParams onlySlot (int s)
{
    EngineParams p;
    for (int k = 0; k < kNumSlots; ++k) p.slotOn[(size_t) k] = k == s;
    return p;
}

int main()
{
    juce::ScopedNoDenormals nd;
    Engine e;

    std::printf ("Untouched when nothing is turned up\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 1, 64, 512, 1000 })
        {
            Run run; run.sr = sr; run.block = block;
            const auto in = makeLoop (sr, block == 1 ? 0.5 : 3.0);
            EngineParams p;
            p.riserOn = true;          // risers at dial 0 are silent
            const auto out = render (e, in, p, run);
            CHECK (maxDiff (in, out) == 0.0f, "dial at 0 is bit-exact dry at %.0f Hz, %d-sample blocks", sr, block);
        }

    const auto loop = makeLoop (48000.0, 4.0);
    std::printf ("Each slot passes the sound untouched at depth 0\n");
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto p = onlySlot (s);
        p.dial = 1.0f; p.slotAmount[(size_t) s] = 0.0f;
        const auto out = render (e, loop, p);
        CHECK (maxDiff (loop, out) == 0.0f, "%s at amount 0 with the dial full up: bit-exact dry", slotTitle (s));
    }
    std::printf ("Each slot changes the sound when the dial is up\n");
    for (int s = 0; s < kNumSlots; ++s)
    {
        auto p = onlySlot (s);
        p.dial = 1.0f;
        const auto out = render (e, loop, p);
        const float diff = rms (out) > 0 ? maxDiff (loop, out, 48000) : 0.0f;
        CHECK (finite (out) && diff > 0.05f, "%s at full: changes the sound (max difference %.3f), output finite", slotTitle (s), diff);
        const float db = gainToDb (rms (out, 48000) / rms (loop, 48000));
        CHECK (db > -20.0f && db < 6.0f, "%s at full: level %+.1f dB against the dry track", slotTitle (s), db);
    }
    {
        EngineParams p; p.dial = 1.0f; p.mix = 0.0f;
        const auto out = render (e, loop, p);
        CHECK (maxDiff (loop, out) == 0.0f, "MIX at 0 with every slot full up: bit-exact dry");
    }
    {
        // the dial walks the ring: at 0.2 only the first slot is in
        EngineParams p; p.dial = 0.2f;
        render (e, loop, p);
        const int first = p.order[0], last = p.order[5];
        CHECK (e.slotDepth[first].load() > 0.4f && e.slotDepth[last].load() == 0.0f, "IN TURN: first slot in (%.2f), last still out (%.2f) at 20%%",
               e.slotDepth[first].load(), e.slotDepth[last].load());
        p.ringStyle = 1;
        render (e, loop, p);
        CHECK (std::abs (e.slotDepth[last].load() - 0.2f) < 0.01f, "TOGETHER: every slot at the dial's 20%% (last slot %.2f)", e.slotDepth[last].load());
        p.ringStyle = 0; p.dial = 1.0f;
        render (e, loop, p);
        bool all = true; for (int s = 0; s < kNumSlots; ++s) all = all && e.slotDepth[s].load() > 0.99f;
        CHECK (all, "every slot fully in at 100%%");
    }
    {
        // ring order changes the sound (crush before echo is not echo before crush)
        auto p = EngineParams(); p.dial = 1.0f;
        for (int s : { kFilter, kWash, kPhase, kGate }) p.slotOn[(size_t) s] = false;
        const auto a = render (e, loop, p);
        p.order = orderFromIndex (719);
        const auto b = render (e, loop, p);
        CHECK (maxDiff (a, b) > 0.01f, "reordering the ring changes the sound");
        bool roundTrip = true;
        for (int i = 0; i < 720; ++i) roundTrip = roundTrip && indexFromOrder (orderFromIndex (i)) == i;
        CHECK (roundTrip, "all 720 ring orders store and restore");
    }

    std::printf ("Stays stable with extreme settings\n");
    {
        std::mt19937 rng (3);
        std::uniform_real_distribution<float> u (0, 1);
        bool ok = true; float peak = 0.0f;
        for (int k = 0; k < 24; ++k)
        {
            EngineParams p;
            p.dial = u (rng); p.ringStyle = k % 2; p.order = orderFromIndex ((int) (u (rng) * 719));
            p.filterType = k % 3; p.filterReso = 1.0f; p.filterDrive = 1.0f;
            p.echoTime = k % 7; p.echoFeedback = 0.95f; p.echoWidth = u (rng);
            p.washType = k % 4; p.washSize = 1.0f;
            p.crushType = k % 3; p.crushBits = 2.0f; p.crushRate = 40.0f;
            p.phaseType = k % 3; p.phaseFeedback = 0.9f; p.phaseRate = k % 6; p.phaseDepth = 1.0f;
            p.gateRate = k % 5; p.gateShape = u (rng); p.gateDuty = 0.1f + 0.8f * u (rng);
            p.riserOn = true; p.riserNoise = p.riserUp = p.riserDown = p.riserCymbal = true; p.riserLevelDb = 6.0f;
            p.duck = u (rng); p.tails = k % 3 != 0;
            p.inGainDb = 12.0f;
            Run run; run.block = 1 + (int) (u (rng) * 900); run.t.bpm = 40.0 + 220.0 * u (rng);
            const auto out = render (e, loop, p, run, [&] (EngineParams& pp, int pos, Transport&) { pp.dial = 0.5f + 0.5f * std::sin ((float) pos * 0.0002f); });
            ok = ok && finite (out);
            peak = std::max (peak, out.getMagnitude (0, out.getNumSamples()));
        }
        CHECK (ok && peak < 16.0f, "24 random extreme settings: always finite, peak %.2f", peak);
    }
    {
        // the same settings give the same sound at any block size
        EngineParams p; p.dial = 0.8f; p.riserOn = true;
        Run a; a.block = 37; Run b; b.block = 1024;
        const auto x = render (e, loop, p, a), y = render (e, loop, p, b);
        CHECK (maxDiff (x, y) < 1.0e-5f, "37- and 1024-sample blocks sound the same (max difference %g)", maxDiff (x, y));
    }

    std::printf ("TRANSITION builds to the drop on the bar\n");
    {
        juce::AudioBuffer<float> silence (2, 48000 * 6); silence.clear();
        EngineParams p; p.mode = 1; p.transBars = 0; p.transTrigger = 0;   // 1 bar = 2 s at 120 bpm
        p.impactOn = true;
        Run run; run.block = 128; run.t.ppq = 0.5;                      // pressed half a beat in: waits for bar 2 (ppq 4)
        int armedBlocks = 0, dropAtSample = -1; float macroAtHalf = -1.0f; int buildingAt = -1;
        const int dropBefore = e.dropCount.load();
        auto out = render (e, silence, p, run, [&] (EngineParams& pp, int pos, Transport& t)
        {
            pp.transGo = true;   // left on, the way an automation lane might be
            if (e.buildState.load() == (int) Engine::Build::armed) ++armedBlocks;
            if (buildingAt < 0 && e.buildState.load() == (int) Engine::Build::building) buildingAt = pos;
            if (macroAtHalf < 0 && t.ppq >= 6.0) macroAtHalf = e.macro.load();
            if (dropAtSample < 0 && e.dropCount.load() > dropBefore) dropAtSample = pos;
        });
        const double drop = (8.0 - 0.5) * 24000.0;   // ppq 8 is 7.5 beats in, 24000 samples per beat
        CHECK (armedBlocks > 0 && std::abs (buildingAt - (4.0 - 0.5) * 24000.0) <= 256, "GO waits for the next bar (build began at sample %d)", buildingAt);
        CHECK (dropAtSample >= 0 && std::abs (dropAtSample - drop) <= 256, "drop lands on the bar after one bar (sample %d, expected %.0f)", dropAtSample, drop);
        CHECK (macroAtHalf > 0.1f && macroAtHalf < 0.4f, "exponential build is at %.2f halfway (curve says %.2f)", macroAtHalf, buildCurve (1, 0.5f));
        const int d0 = (int) drop;
        CHECK (rms (out, 0, d0 - 10) == 0.0f && rms (out, d0, d0 + 4800) > 0.02f, "impact plays on the drop and nothing before it (risers off)");
        CHECK (e.dropCount.load() - dropBefore == 1, "GO left on gives one build and one drop, not a new build every bar (%d drops)", e.dropCount.load() - dropBefore);
        CHECK (out.getMagnitude (0, d0, 48000) < 1.2f && out.getMagnitude (0, d0, 48000) > 0.2f, "impact peak %.2f", out.getMagnitude (0, d0, 48000));
        CHECK (e.macro.load() < 0.01f, "dial snaps back after the drop");
    }
    {
        // GO is a trigger: switching it off does nothing, switching it on again during the build stops it
        juce::AudioBuffer<float> silence (2, 48000 * 6); silence.clear();
        EngineParams p; p.mode = 1; p.transBars = 0; p.impactOn = true;
        int before = e.dropCount.load();
        auto out = render (e, silence, p, Run(), [&] (EngineParams& pp, int pos, Transport&) { pp.transGo = pos < 512 * 2; });
        CHECK (e.dropCount.load() - before == 1, "a short GO pulse is enough: the build still drops (%d drop)", e.dropCount.load() - before);
        before = e.dropCount.load();
        out = render (e, silence, p, Run(), [&] (EngineParams& pp, int pos, Transport&) { pp.transGo = pos < 24000 || pos >= 72000; });
        CHECK (e.dropCount.load() == before && rms (out) == 0.0f, "switching GO on again mid-build stops it: no drop");
    }
    {
        // drawn on the bar line, automation reaches the plugin a block late: the build still starts on that bar
        juce::AudioBuffer<float> silence (2, 48000 * 4); silence.clear();
        EngineParams p; p.mode = 1; p.transBars = 0; p.impactOn = true;
        Run run; run.block = 256; run.t.ppq = 4.0 + 600.0 / 24000.0;   // 600 samples after bar 2
        int buildingAt = -1, dropAt = -1; const int before = e.dropCount.load();
        render (e, silence, p, run, [&] (EngineParams& pp, int pos, Transport&)
        {
            pp.transGo = pos < 256 * 3;
            if (buildingAt < 0 && e.buildState.load() == (int) Engine::Build::building) buildingAt = pos;
            if (dropAt < 0 && e.dropCount.load() > before) dropAt = pos;
        });
        const double drop = 4.0 * 24000.0 - 600.0;   // bar 3 (ppq 8)
        CHECK (buildingAt >= 0 && buildingAt <= 256 && dropAt >= 0 && std::abs (dropAt - drop) <= 256,
               "GO a hair after the bar line builds from that bar and drops one bar later (build at %d, drop at %d, expected %.0f)", buildingAt, dropAt, drop);
    }
    {
        // the song jumps (Ableton loops back, or you click somewhere else): the build in progress stops
        juce::AudioBuffer<float> silence (2, 48000 * 6); silence.clear();
        EngineParams p; p.mode = 1; p.transBars = 0; p.impactOn = true;
        const int before = e.dropCount.load();
        Run run; run.t.ppq = 4.0;   // build from bar 2 to bar 3, the song jumps back halfway
        render (e, silence, p, run, [&] (EngineParams& pp, int pos, Transport& t) { pp.transGo = pos < 512; if (pos >= 48000) t.ppq -= 3.0; });
        CHECK (e.dropCount.load() == before, "a jump in the song during a build stops it: no drop in the wrong place");
    }
    {
        // loop: drops every N bars, on the bar
        juce::AudioBuffer<float> silence (2, 48000 * 9); silence.clear();
        EngineParams p; p.mode = 1; p.transBars = 1; p.transTrigger = 1;   // 2 bars = 4 s
        const int before = e.dropCount.load();
        render (e, silence, p, Run());
        CHECK (e.dropCount.load() - before == 2, "LOOP drops every 2 bars (%d drops in 9 s)", e.dropCount.load() - before);
    }
    {
        // risers rise with the build
        juce::AudioBuffer<float> silence (2, 48000 * 4); silence.clear();
        EngineParams p; p.mode = 1; p.transBars = 1; p.transTrigger = 1; p.transCurve = 0; p.riserOn = true; p.impactOn = false;
        const auto out = render (e, silence, p, Run());
        const float early = rms (out, 12000, 36000), late = rms (out, 168000, 190000);
        CHECK (late > early * 4.0f && late > 0.01f, "risers are louder near the drop (%.4f) than at the start (%.4f)", late, early);
        p.mode = 0; p.dial = 0.0f;
        CHECK (rms (render (e, silence, p, Run())) == 0.0f, "FX mode: risers silent with the dial down");
        p.dial = 0.9f;
        CHECK (rms (render (e, silence, p, Run())) > 0.01f, "FX mode: risers follow the dial up");
        for (int k = 0; k < 4; ++k)
        {
            EngineParams q; q.dial = 1.0f; q.riserOn = true; q.riserNoise = k == 0; q.riserUp = k == 1; q.riserDown = k == 2; q.riserCymbal = k == 3;
            const auto o = render (e, silence, q, Run());
            const float db = gainToDb (rms (o, 24000));
            static const char* nm[] = { "noise sweep", "up-lifter", "down-lifter", "reverse cymbal" };
            CHECK (db > -30.0f && db < -3.0f, "%s at the top of the rise: %.1f dB RMS at the default level", nm[k], db);
        }
    }

    std::printf ("PERFORM pads\n");
    {
        juce::AudioBuffer<float> ramp (2, 48000 * 3);
        for (int i = 0; i < ramp.getNumSamples(); ++i) { const float v = std::sin ((float) i * 0.013f) * 0.5f + 0.3f * std::sin ((float) i * 0.00071f); ramp.setSample (0, i, v); ramp.setSample (1, i, v); }
        EngineParams p; p.padQuant = 0;
        Run pr; pr.block = 128;   // presses land exactly on the sample asked for
        // STUTTER 1/16 = 6000 samples at 120 bpm; pressed at sample 48000
        p.stutterRate = 2;
        auto out = render (e, ramp, p, pr, [&] (EngineParams& pp, int pos, Transport&) { pp.pad[kStutter] = pos >= 48000; });
        float rep = 0.0f; for (int i = 54400; i < 60000; ++i) rep = std::max (rep, std::abs (out.getSample (0, i) - out.getSample (0, i + 6000)));
        CHECK (rep < 1.0e-4f, "STUTTER repeats its 1/16 slice (difference between repeats %g)", rep);
        // REVERSE 1 beat = 24000 samples: plays the beat before the press backwards
        p.reverseRate = 0;
        out = render (e, ramp, p, pr, [&] (EngineParams& pp, int pos, Transport&) { pp.pad[kReverse] = pos >= 48000; });
        float rev = 0.0f; for (int k = 400; k < 20000; ++k) rev = std::max (rev, std::abs (out.getSample (0, 48000 + k) - ramp.getSample (0, 48000 - k)));
        CHECK (rev < 1.0e-3f, "REVERSE plays the last beat backwards (max error %g)", rev);
        // HALF-TIME reads at half speed
        p.halfRate = 1;
        out = render (e, ramp, p, pr, [&] (EngineParams& pp, int pos, Transport&) { pp.pad[kHalf] = pos >= 48000; });
        float half = 0.0f; for (int k = 1200; k < 40000; k += 2) half = std::max (half, std::abs (out.getSample (0, 48000 + k) - ramp.getSample (0, 48000 + k / 2)));
        CHECK (half < 1.0e-3f, "HALF-TIME plays at half speed (max error %g)", half);
        // TAPE STOP fades to silence within its time, and letting go brings the track straight back
        p.stopRate = 0;
        out = render (e, ramp, p, pr, [&] (EngineParams& pp, int pos, Transport&) { pp.pad[kStop] = pos >= 48000 && pos < 96000; });
        CHECK (rms (out, 48000 + 24000, 48000 + 46000) < 1.0e-4f && maxDiff (ramp, out, 97000, 140000) == 0.0f,
               "TAPE STOP stops within a beat, and the track is bit-exact again after letting go");
        // QUANTISE: pressed at ppq 0.3 with 1/4 grid starts on beat 2 (ppq 1.0 = 24000 samples)
        p.padQuant = 3;
        int startedAt = -1;
        render (e, ramp, p, Run(), [&] (EngineParams& pp, int pos, Transport&)
        {
            pp.pad[kStutter] = pos >= 7200;
            if (startedAt < 0 && e.padLevel[kStutter].load() > 0.0f) startedAt = pos;
        });
        CHECK (startedAt >= 24000 && startedAt <= 24000 + 512, "QUANT 1/4: a pad pressed off the beat starts on the next beat (block at %d)", startedAt);
    }

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
