#pragma once
// VRTX - the extra sound behind the SIMPLE page's big knobs:
//   CHOP's beat repeat, DIRT's drive and WIDTH's stereo widening.
// Each one passes the sound through untouched while its amount is 0.
#include "Common.h"

namespace ckt
{
/** CHOP's beat repeat. On the song grid it plays the first slice of each window live,
    then repeats that slice until the window ends (window = 2 slices, at least one beat). */
struct BeatRepeat
{
    std::vector<float> hist[2];
    int64_t size = 1, now = 0;
    int xfade = 192;
    double sliceQ = 0.25;
    Smoother amt;

    void prepare (double sr)
    {
        size = (int64_t) (sr * 8.0) + 8;
        for (auto& h : hist) h.assign ((size_t) size, 0.0f);
        xfade = std::max (8, (int) (sr * 0.004));
        amt.prepare (sr, 15.0f);
        reset();
    }
    void reset()
    {
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f);
        now = 0;
        amt.reset (0.0f);
    }
    void setParams (int stutterRate, float amount)
    {
        static const double q[] = { 1.0, 0.5, 0.25, 0.125 };
        sliceQ = q[std::clamp (stutterRate, 0, 3)];
        amt.setTarget (clamp01 (amount));
    }
    inline float readAt (int c, double pos) const noexcept
    {
        pos = std::clamp (pos, (double) (now - size + 4), (double) now);
        const double fl = std::floor (pos);
        const float f = (float) (pos - fl);
        const int64_t i0 = (int64_t) fl, i1 = i0 + 1;
        const auto& h = hist[c];
        const float a = h[(size_t) (((i0 % size) + size) % size)];
        const float b = h[(size_t) (((i1 % size) + size) % size)];
        return a + f * (b - a);
    }
    inline void process (float& l, float& r, double ppq, double spq) noexcept
    {
        hist[0][(size_t) (now % size)] = l;
        hist[1][(size_t) (now % size)] = r;
        const float a = amt.next();
        if (a > 0.0f)
        {
            const double winQ = std::max (1.0, 2.0 * sliceQ);
            double eQ = ppq - std::floor (ppq / winQ) * winQ;      // quarters into this window
            if (eQ < 0.0) eQ = 0.0;
            const double E = eQ * spq, Ls = std::max (16.0, sliceQ * spq), Ws = winQ * spq;
            const double local = std::fmod (E, Ls);
            const int64_t k = (int64_t) std::floor (E / Ls);
            const double ws = (double) now - E;                       // where this window started
            const double pos = ws + local;                             // slice 0 reads the live sample
            float nl = readAt (0, pos), nr = readAt (1, pos);
            if (local < (double) xfade)
            {
                // crossfade from where the last read would have gone on
                const double prev = k > 0 ? ws + Ls + local : ws - Ws + local;
                const float t = (float) (local / (double) xfade);
                const float pl = readAt (0, prev), pr = readAt (1, prev);
                nl = pl + t * (nl - pl); nr = pr + t * (nr - pr);
            }
            l += a * (nl - l); r += a * (nr - r);
        }
        ++now;
    }
};

/** DIRT's drive: a soft clip, blended in as DIRT comes up. */
struct Drive
{
    Smoother amt;
    void prepare (double sr) { amt.prepare (sr, 20.0f); amt.reset (0.0f); }
    void reset() { amt.reset (0.0f); }
    void setParams (float t) { amt.setTarget (clamp01 (t)); }
    inline void process (float& l, float& r) noexcept
    {
        const float t = amt.next();
        if (t <= 0.0f) return;
        const float g = 1.0f + 4.0f * t;
        const float makeup = 1.0f / (1.0f + 0.45f * (g - 1.0f));
        const float blend = std::min (1.0f, 3.0f * t);
        const float wl = std::tanh (g * l) * makeup, wr = std::tanh (g * r) * makeup;
        l += blend * (wl - l); r += blend * (wr - r);
    }
};

/** WIDTH's widening: more side, plus a short delayed highpassed copy pushed apart (the mono sum is unchanged). */
struct Widener
{
    DelayLine dl;
    OnePoleHP hp;
    Smoother amt;
    float delaySamples = 500.0f;
    void prepare (double sr)
    {
        dl.prepare ((int) (sr * 0.03));
        hp.setCutoff (sr, 200.0);
        delaySamples = (float) (sr * 0.012);
        amt.prepare (sr, 20.0f);
        reset();
    }
    void reset() { dl.reset(); hp.reset(); amt.reset (0.0f); }
    void setParams (float w) { amt.setTarget (clamp01 (w)); }
    inline void process (float& l, float& r) noexcept
    {
        const float mono = 0.5f * (l + r);
        dl.write (mono, 0.0f);
        dl.advance();
        const float w = amt.next();
        if (w <= 0.0f) return;
        const float m = mono, s = 0.5f * (l - r) * (1.0f + w);
        const float add = w * 0.3f * hp.process (dl.read (0, delaySamples), 0);
        l = m + s + add;
        r = m - s - add;
    }
};
} // namespace ckt
