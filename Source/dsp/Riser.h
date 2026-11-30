#pragma once
// CKT - built-in riser sounds (noise sweep, up-lifter, down-lifter, reverse cymbal) and the impact on the drop.
#include "Common.h"
#include "EngineParams.h"
#include "Effects.h"

namespace ckt
{
/** Six square waves at awkward ratios: the metallic body of a cymbal. */
struct Metal
{
    std::array<BlepSquare, 6> osc;
    inline float next (double base, double sr) noexcept
    {
        static const double r[] = { 1.0, 1.4836, 1.8048, 2.5516, 2.6355, 3.9003 };
        float s = 0.0f;
        for (size_t i = 0; i < osc.size(); ++i) s += osc[i].next (base * r[i], sr);
        return s * (1.0f / 6.0f);
    }
};

struct Riser
{
    double sr = 44100.0;
    FastRandom rnd, rnd2;
    Svf noiseBp;
    std::array<BlepSaw, 3> up;
    std::array<BlepSaw, 2> down;
    Svf upLp, downLp;
    Metal cymMetal;
    OnePoleHP cymHp1;
    ReturnCut cut;
    float lastP = -1.0f, lastQ = -1.0f;

    // impact
    bool hitActive = false; int hitType = 0; double hitT = 0.0, hitPhase = 0.0;
    Metal hitMetal; OnePoleHP hitHp; OnePoleLP hitLp;

    // settings for this block
    bool on = false, nNoise = true, nUp = true, nDown = false, nCym = false;
    float level = 0.5f, tone = 0.5f, width = 0.8f;

    void prepare (double rate)
    {
        sr = rate;
        cymHp1.setCutoff (rate, 5000.0);
        hitHp.setCutoff (rate, 3500.0);
        reset();
    }
    void reset()
    {
        noiseBp.reset(); upLp.reset(); downLp.reset(); cymHp1.reset(); cut.reset();
        hitHp.reset(); hitLp.reset();
        hitActive = false; lastP = lastQ = -1.0f;
        rnd.state = 0x12345678u; rnd2.state = 0x9e3779b9u;
        for (auto& o : up) o.phase = 0.0;
        for (auto& o : down) o.phase = 0.0;
        for (auto& o : cymMetal.osc) o.phase = 0.0;
        for (auto& o : hitMetal.osc) o.phase = 0.0;
        up[1].phase = 0.33; up[2].phase = 0.71;
        down[1].phase = 0.5;
    }
    void setParams (const EngineParams& p)
    {
        on = p.riserOn; nNoise = p.riserNoise; nUp = p.riserUp; nDown = p.riserDown; nCym = p.riserCymbal;
        level = dbToGain (p.riserLevelDb); tone = p.riserTone; width = p.riserWidth;
        cut.set (sr, p.loCut, p.hiCut);
        hitLp.setCutoff (sr, 2500.0 * std::pow (6.0, (double) tone));
    }
    void triggerImpact (int type)
    {
        hitActive = true; hitType = type; hitT = 0.0; hitPhase = 0.0;
    }

    /** Riser sounds for one sample.
        p: how far the rise is (0..1). amp: overall level for the up sounds (fades on the drop's tail).
        q: the down-lifter's position (0..1, falling) and downAmp its level. */
    inline void process (float& outL, float& outR, float p, float amp, float q, float downAmp) noexcept
    {
        float l = 0.0f, r = 0.0f;
        bool any = false;
        if (on && amp > 0.0f && p > 0.0f)
        {
            any = true;
            if (std::abs (p - lastP) > 1.0e-4f)
            {
                lastP = p;
                const double bright = std::pow (2.0, (tone - 0.5) * 2.0);
                noiseBp.set (sr, 250.0 * std::pow (48.0, (double) p) * bright, 1.6);
                upLp.set (sr, std::min (18000.0, 110.0 * std::pow (2.0, 3.3 * p) * (2.0 + 8.0 * tone)), 0.9);
            }
            if (nNoise)
            {
                const float a = amp * std::pow (p, 1.2f) * 0.9f;
                const float nl = rnd.nextBipolar(), nr = rnd2.nextBipolar();
                l += a * noiseBp.k * noiseBp.process (nl, 0).bp;
                r += a * noiseBp.k * noiseBp.process (nr, 1).bp;
            }
            if (nUp)
            {
                const float a = amp * std::pow (p, 1.5f) * 0.35f;
                const double f = 110.0 * std::pow (2.0, 3.3 * p);
                const double det = 1.0 + 0.007 * (0.5 + p);
                const float s0 = up[0].next (f / det, sr), s1 = up[1].next (f, sr), s2 = up[2].next (f * det, sr);
                l += a * upLp.process (s0 + 0.6f * s1, 0).lp;
                r += a * upLp.process (s2 + 0.6f * s1, 1).lp;
            }
            if (nCym)
            {
                const float a = amp * (std::exp (5.0f * p) - 1.0f) / (std::exp (5.0f) - 1.0f) * 0.9f;
                const float metal = cymMetal.next (420.0 + 120.0 * tone, sr);
                const float n = rnd.nextBipolar();
                const float hiss = 0.6f * n + 0.5f * metal;
                l += a * cymHp1.process (hiss, 0);
                r += a * cymHp1.process (0.6f * rnd2.nextBipolar() + 0.5f * metal, 1);
            }
        }
        if (on && nDown && downAmp > 0.0f)
        {
            any = true;
            if (std::abs (q - lastQ) > 1.0e-4f)
            {
                lastQ = q;
                downLp.set (sr, std::min (18000.0, 880.0 * std::pow (2.0, -3.3 * q) * (2.0 + 8.0 * tone)), 0.9);
            }
            const double f = 880.0 * std::pow (2.0, -3.3 * q);
            const float s0 = down[0].next (f * 0.995, sr), s1 = down[1].next (f * 1.005, sr);
            const float a = downAmp * 0.35f;
            l += a * downLp.process (s0, 0).lp;
            r += a * downLp.process (s1, 1).lp;
        }
        if (hitActive)
        {
            any = true;
            const float t = (float) hitT;
            float hl = 0.0f, hr = 0.0f;
            if (hitType == 0)            // Sub Boom
            {
                const double f = 40.0 + 80.0 * std::exp (-t / 0.06);
                hitPhase += f / sr;
                const float body = std::sin (kTwoPi * (float) wrap01 (hitPhase)) * std::exp (-t / 0.9f);
                const float click = t < 0.004f ? rnd.nextBipolar() * (1.0f - t / 0.004f) * 0.5f : 0.0f;
                hl = hr = std::tanh (1.6f * (body + click)) * 0.9f;
                if (t > 3.0f) hitActive = false;
            }
            else if (hitType == 1)       // Big Hit
            {
                const double f = 55.0 + 60.0 * std::exp (-t / 0.03);
                hitPhase += f / sr;
                const float body = std::sin (kTwoPi * (float) wrap01 (hitPhase)) * std::exp (-t / 0.25f);
                const float nl = hitLp.process (rnd.nextBipolar(), 0), nr = hitLp.process (rnd2.nextBipolar(), 1);
                const float env = std::exp (-t / 0.12f) + 0.25f * std::exp (-t / 0.6f);
                hl = std::tanh (1.4f * (0.8f * body + 0.9f * env * nl));
                hr = std::tanh (1.4f * (0.8f * body + 0.9f * env * nr));
                if (t > 2.5f) hitActive = false;
            }
            else                         // Crash
            {
                const float metal = hitMetal.next (480.0 + 160.0 * tone, sr);
                const float env = std::exp (-t / 0.9f) * (1.0f - std::exp (-t / 0.002f));
                hl = env * hitHp.process (0.7f * rnd.nextBipolar() + 0.6f * metal, 0);
                hr = env * hitHp.process (0.7f * rnd2.nextBipolar() + 0.6f * metal, 1);
                if (t > 5.0f) hitActive = false;
            }
            l += hl; r += hr;
            hitT += 1.0 / sr;
        }
        if (! any) return;
        // width: mid / side
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
        l = cut.process ((mid + side) * level, 0);
        r = cut.process ((mid - side) * level, 1);
        outL += l; outR += r;
    }
};
} // namespace ckt
