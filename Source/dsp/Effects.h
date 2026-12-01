#pragma once
// VRTX - the six effects in the ring. Each one takes a depth d (0..1) every sample and passes the sound
// through untouched when d is exactly 0.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Common.h"
#include "EngineParams.h"

namespace ckt
{
/** What every effect may need for one sample. */
struct FxContext
{
    double ppq = 0.0;        // song position in quarter notes
    double spq = 22050.0;    // samples per quarter note
    double barQ = 4.0;       // quarter notes per bar
    float duckGain = 1.0f;   // for ECHO and WASH returns
    bool tails = true;
};

/** LO CUT / HI CUT for an effect return or the risers. */
struct ReturnCut
{
    Biquad hp, lp;
    bool useHp = false, useLp = false;
    float lastLo = -1.0f, lastHi = -1.0f;
    void reset() noexcept { hp.reset(); lp.reset(); }
    void set (double sr, float lo, float hi) noexcept
    {
        if (std::abs (lo - lastLo) > 1.0e-4f) { lastLo = lo; useHp = lo > 20.5f; hp.design (Biquad::Type::highpass, sr, lo, 0.707); }
        if (std::abs (hi - lastHi) > 1.0e-4f) { lastHi = hi; useLp = hi < 19900.0f; lp.design (Biquad::Type::lowpass, sr, hi, 0.707); }
    }
    inline float process (float x, int ch) noexcept
    {
        if (useHp) x = hp.process (x, ch);
        if (useLp) x = lp.process (x, ch);
        return x;
    }
};

// ============================================================================ FILTER
struct FilterFx
{
    double sr = 44100.0;
    Svf svf;
    int type = 0; float reso = 0.3f, drive = 0.2f;
    float lastD = -1.0f;
    void prepare (double rate) { sr = rate; reset(); }
    void reset() { svf.reset(); lastD = -1.0f; }
    void setParams (const EngineParams& p) { type = p.filterType; reso = p.filterReso; drive = p.filterDrive; lastD = -1.0f; }
    static float cutoff (int type, float d) noexcept
    {
        switch (type)
        {
            case 0:  return 20.0f * std::pow (400.0f, d);                  // high-pass climbs 20 Hz -> 8 kHz
            case 1:  return 20000.0f * std::pow (150.0f / 20000.0f, d);    // low-pass falls 20 kHz -> 150 Hz
            default: return 200.0f * std::pow (40.0f, d);                  // band-pass climbs 200 Hz -> 8 kHz
        }
    }
    inline void process (float& l, float& r, float d) noexcept
    {
        if (std::abs (d - lastD) > 1.0e-5f)
        {
            lastD = d;
            const float q = 0.707f * std::pow (16.0f, reso * std::min (1.0f, 2.0f * d));
            svf.set (sr, cutoff (type, d), q);
        }
        const float blend = std::min (1.0f, 10.0f * d);
        const float dr = drive * d;
        float* io[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float x = *io[c];
            const float xin = dr > 0.0f ? (1.0f - dr) * x + dr * std::tanh (2.5f * x) * 0.62f : x;
            const auto o = svf.process (xin, c);
            const float wet = type == 0 ? o.hp : type == 1 ? o.lp : svf.k * o.bp;
            *io[c] = x + blend * (wet - x);
        }
    }
};

// ============================================================================ ECHO
struct EchoFx
{
    double sr = 44100.0;
    DelayLine line;
    OnePoleLP toneLp;
    OnePoleHP fbHp;
    ReturnCut cut;
    Smoother time;
    float feedback = 0.45f, width = 0.7f;
    double quarters = 0.75;
    float y[2] {};
    void prepare (double rate)
    {
        sr = rate;
        line.prepare ((int) (rate * 4.5));
        time.prepare (rate, 120.0f);
        fbHp.setCutoff (rate, 90.0);
        reset();
    }
    void reset() { line.reset(); toneLp.reset(); fbHp.reset(); cut.reset(); y[0] = y[1] = 0.0f; time.reset ((float) (quarters * sr * 0.5)); }
    static double timeInQuarters (int i) { static const double q[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 1.0 / 3.0 }; return q[std::clamp (i, 0, 6)]; }
    void setParams (const EngineParams& p, double spq, bool firstBlock)
    {
        quarters = timeInQuarters (p.echoTime);
        feedback = p.echoFeedback;
        width = p.echoWidth;
        toneLp.setCutoff (sr, 1200.0 * std::pow (14.0, (double) p.echoTone));
        cut.set (sr, p.loCut, p.hiCut);
        const float target = (float) std::min (quarters * spq, sr * 4.2);
        time.setTarget (target);
        if (firstBlock) time.reset (target);
    }
    inline void process (float& l, float& r, float d, const FxContext& ctx) noexcept
    {
        const float dt = time.next();
        const float send = d;
        const float sl = l * send, sr2 = r * send, mono = 0.5f * (sl + sr2);
        const float live = ctx.tails ? 1.0f : std::min (1.0f, 4.0f * d);
        const float fb = feedback * live;
        const float yl = line.read (0, dt), yr = line.read (1, dt);
        const float inL = lerpf (sl, mono, width) + fb * lerpf (yl, yr, width);
        const float inR = lerpf (sr2, 0.0f, width) + fb * lerpf (yr, yl, width);
        auto shape = [this] (float x, int c) { return std::tanh (toneLp.process (fbHp.process (x, c), c)); };
        line.write (shape (inL, 0), shape (inR, 1));
        line.advance();
        const float g = live * ctx.duckGain;
        l += g * cut.process (yl, 0);
        r += g * cut.process (yr, 1);
    }
};

// ============================================================================ WASH
struct WashFx
{
    double sr = 44100.0;
    juce::Reverb verb;
    OnePoleHP preHp;
    OnePoleLP postLp;
    ReturnCut cut;
    DelayLine pre;
    float preDelay = 0.0f;
    int type = 1;
    void prepare (double rate)
    {
        sr = rate;
        juce::Reverb::Parameters rp;   // dry level 0 before the sample rate, so no dry signal ever leaks out of the reverb
        rp.dryLevel = 0.0f; rp.wetLevel = 0.33f;
        verb.setParameters (rp);
        verb.setSampleRate (rate);
        pre.prepare ((int) (rate * 0.12));
        reset();
    }
    void reset() { verb.reset(); preHp.reset(); postLp.reset(); cut.reset(); pre.reset(); }
    void setParams (const EngineParams& p)
    {
        type = p.washType;
        juce::Reverb::Parameters rp;
        const float s = p.washSize, t = p.washTone;
        float room = 0.5f, damp = 0.4f, hp = 150.0f;
        switch (type)
        {
            case 0:  room = 0.30f + 0.35f * s; damp = 0.55f; hp = 180.0f; preDelay = 0.004f; break;   // Room
            case 1:  room = 0.62f + 0.33f * s; damp = 0.40f; hp = 140.0f; preDelay = 0.022f; break;   // Hall
            case 2:  room = 0.50f + 0.40f * s; damp = 0.15f; hp = 300.0f; preDelay = 0.0f;   break;   // Plate
            default: room = 0.85f + 0.14f * s; damp = 0.30f; hp = 220.0f; preDelay = 0.060f; break;   // Cloud
        }
        rp.roomSize = clamp01 (room);
        rp.damping = clamp01 (damp + 0.45f * (0.5f - t));
        rp.wetLevel = 0.33f;
        rp.dryLevel = 0.0f;
        rp.width = p.washWidth;
        rp.freezeMode = 0.0f;
        verb.setParameters (rp);
        preHp.setCutoff (sr, hp);
        postLp.setCutoff (sr, 2000.0 * std::pow (9.0, (double) t));
        cut.set (sr, p.loCut, p.hiCut);
    }
    inline void process (float& l, float& r, float d, const FxContext& ctx) noexcept
    {
        float sl = preHp.process (l * d, 0), sr2 = preHp.process (r * d, 1);
        if (preDelay > 0.0f)
        {
            const float dly = preDelay * (float) sr;
            const float pl = pre.read (0, dly), pr = pre.read (1, dly);
            pre.write (sl, sr2); pre.advance();
            sl = pl; sr2 = pr;
        }
        verb.processStereo (&sl, &sr2, 1);
        const float live = ctx.tails ? 1.0f : std::min (1.0f, 4.0f * d);
        const float g = live * ctx.duckGain;
        l += g * cut.process (postLp.process (sl, 0), 0);
        r += g * cut.process (postLp.process (sr2, 1), 1);
    }
};

// ============================================================================ CRUSH
struct CrushFx
{
    double sr = 44100.0;
    OnePoleLP tone;
    int type = 0; float bits = 6.0f, rate = 12.0f;
    double holdPhase = 1.0; float held[2] {};
    void prepare (double r) { sr = r; reset(); }
    void reset() { tone.reset(); holdPhase = 1.0; held[0] = held[1] = 0.0f; }
    void setParams (const EngineParams& p)
    {
        type = p.crushType; bits = p.crushBits; rate = p.crushRate;
        tone.setCutoff (sr, 20000.0 * std::pow (3000.0 / 20000.0, (double) p.crushTone));
    }
    inline void process (float& l, float& r, float d) noexcept
    {
        const bool useBits = type != 2, useRate = type != 1;
        const float hold = useRate ? 1.0f + (rate - 1.0f) * d : 1.0f;
        holdPhase += 1.0 / hold;
        const bool take = holdPhase >= 1.0;
        if (take) holdPhase -= std::floor (holdPhase);
        const float b = useBits ? 16.0f + (bits - 16.0f) * d : 16.0f;
        const float step = std::pow (2.0f, 1.0f - b);
        const float blend = std::min (1.0f, 6.0f * d);
        float* io[2] = { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            const float x = *io[c];
            if (take) held[c] = x;
            const float q = std::round (held[c] / step) * step;
            const float wet = tone.process (q, c);
            *io[c] = x + blend * (wet - x);
        }
    }
};

// ============================================================================ PHASE (phaser, flanger, jet)
struct PhaseFx
{
    double sr = 44100.0;
    static constexpr int stages = 6;
    float apZ[2][stages] {};
    float fbState[2] {};
    DelayLine flange;
    int type = 2; double periodQ = 2.0; float depth = 0.7f, fbAmt = 0.5f;
    void prepare (double r) { sr = r; flange.prepare ((int) (r * 0.025)); reset(); }
    void reset()
    {
        for (auto& ch : apZ) for (auto& z : ch) z = 0.0f;
        fbState[0] = fbState[1] = 0.0f;
        flange.reset();
    }
    static double rateInQuarters (int i, double barQ)
    {
        switch (std::clamp (i, 0, 5)) { case 0: return 2.0 * barQ; case 1: return barQ; case 2: return 2.0; case 3: return 1.0; case 4: return 0.5; default: return 0.25; }
    }
    void setParams (const EngineParams& p, double barQ)
    {
        type = p.phaseType; periodQ = rateInQuarters (p.phaseRate, barQ);
        depth = p.phaseDepth; fbAmt = p.phaseFeedback / 0.9f;
    }
    inline void process (float& l, float& r, float d, const FxContext& ctx) noexcept
    {
        const double ph = wrap01 (ctx.ppq / periodQ);
        float* io[2] = { &l, &r };
        float delayed[2] {};
        float in[2] { l, r };
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = 0.5f - 0.5f * std::cos (kTwoPi * (float) wrap01 (ph + (c == 1 ? 0.25 : 0.0)));
            if (type == 0)
            {
                const float f = 150.0f * std::pow (60.0f, depth * lfo);
                const float t = std::tan (kPi * std::min (f, (float) sr * 0.45f) / (float) sr);
                const float a = (t - 1.0f) / (t + 1.0f);
                float x = in[c] + 0.85f * fbAmt * fbState[c];
                for (int s = 0; s < stages; ++s)
                {
                    const float y = a * x + apZ[c][s];
                    apZ[c][s] = x - a * y;
                    x = y;
                }
                fbState[c] = std::tanh (x);
                *io[c] = in[c] + d * (0.5f * (in[c] + x) - in[c]);
            }
            else
            {
                const bool jet = type == 2;
                const float ms = jet ? 0.2f + 7.0f * depth * lfo : 0.3f + 5.0f * depth * lfo;
                delayed[c] = flange.read (c, std::max (1.0f, ms * 0.001f * (float) sr));
            }
        }
        if (type != 0)
        {
            const bool jet = type == 2;
            const float fb = jet ? 0.55f + 0.4f * fbAmt : 0.85f * fbAmt;
            flange.write (std::tanh (in[0] + fb * delayed[0]), std::tanh (in[1] + fb * delayed[1]));
            flange.advance();
            for (int c = 0; c < 2; ++c) *io[c] = in[c] + d * (0.5f * (in[c] + delayed[c]) - in[c]);
        }
    }
};

// ============================================================================ GATE
struct GateFx
{
    double sr = 44100.0;
    double stepQ = 0.25; float shape = 0.4f, duty = 0.5f;
    void prepare (double r) { sr = r; }
    void reset() {}
    static double stepInQuarters (int i) { static const double q[] = { 0.5, 0.25, 0.125, 1.0 / 6.0, 0.75 }; return q[std::clamp (i, 0, 4)]; }
    void setParams (const EngineParams& p) { stepQ = stepInQuarters (p.gateRate); shape = p.gateShape; duty = p.gateDuty; }
    /** Gate level (0..1) at a song position, for the screen as well as the sound. */
    static float level (double ppq, double stepQ, float shape, float duty, double minRampPhase) noexcept
    {
        const float ph = (float) wrap01 (ppq / stepQ);
        const float s = std::max ((float) minRampPhase, shape * std::min (duty, 1.0f - duty));
        if (ph < s) return ph / s;
        if (ph < duty) return 1.0f;
        if (ph < duty + s) return 1.0f - (ph - duty) / s;
        return 0.0f;
    }
    inline void process (float& l, float& r, float d, const FxContext& ctx) noexcept
    {
        const double minRamp = (0.0015 * sr) / (stepQ * ctx.spq);
        const float g = level (ctx.ppq, stepQ, shape, duty, minRamp);
        const float gain = 1.0f - d * (1.0f - g);
        l *= gain; r *= gain;
    }
};
} // namespace ckt
