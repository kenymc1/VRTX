#pragma once
// VRTX - the PERFORM pads: STUTTER, HALF-TIME, TAPE STOP and REVERSE.
// All four read from one shared history of the incoming sound. The pad pressed last plays;
// letting go crossfades back (4 ms) to the next pad still held, or to the live sound.
#include "Common.h"
#include "EngineParams.h"

namespace ckt
{
struct Perform
{
    double sr = 44100.0;
    std::vector<float> hist[2];
    int64_t size = 1, now = 0;          // `now` = index of the sample being written this tick
    struct PadState
    {
        bool held = false;              // the parameter is on
        bool pending = false;           // pressed, waiting for the quantise grid
        bool engaged = false;
        double startPpq = 0.0;
        int64_t t0 = 0;                 // history index where it engaged
        int64_t order = 0;              // engage order, newest plays
        Smoother weight;
    };
    std::array<PadState, kNumPads> pads;
    Smoother dryWeight;
    int64_t engageCounter = 0;
    int xfade = 192;
    std::array<double, kNumPads> lenQ { 0.25, 4.0, 1.0, 2.0 };
    double quantQ = 1.0;
    std::array<float, kNumPads> activity {};

    void prepare (double rate)
    {
        sr = rate;
        size = (int64_t) (rate * 8.0) + 8;
        for (auto& h : hist) h.assign ((size_t) size, 0.0f);
        xfade = std::max (8, (int) (rate * 0.004));
        for (auto& p : pads) p.weight.prepare (rate, 1.3f);
        dryWeight.prepare (rate, 1.3f);
        reset();
    }
    void reset()
    {
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f);
        now = 0;
        for (auto& p : pads) { p.held = p.pending = p.engaged = false; p.weight.reset (0.0f); }
        dryWeight.reset (1.0f);
        activity.fill (0.0f);
    }
    static double quantInQuarters (int i, double barQ)
    {
        switch (std::clamp (i, 0, 4)) { case 0: return 0.0; case 1: return 0.25; case 2: return 0.5; case 3: return 1.0; default: return barQ; }
    }
    void setParams (const EngineParams& p, double barQ)
    {
        static const double stut[] = { 1.0, 0.5, 0.25, 0.125 };
        lenQ[kStutter] = stut[std::clamp (p.stutterRate, 0, 3)];
        lenQ[kHalf]    = p.halfRate == 0 ? 0.5 * barQ : p.halfRate == 1 ? barQ : 2.0 * barQ;
        lenQ[kStop]    = p.stopRate == 0 ? 1.0 : p.stopRate == 1 ? 2.0 : barQ;
        lenQ[kReverse] = p.reverseRate == 0 ? 1.0 : p.reverseRate == 1 ? 0.5 * barQ : barQ;
        quantQ = quantInQuarters (p.padQuant, barQ);
        for (int i = 0; i < kNumPads; ++i)
        {
            auto& s = pads[(size_t) i];
            if (p.pad[(size_t) i] && ! s.held) { s.held = true; s.pending = true; s.engaged = false; s.startPpq = -1.0; }
            if (! p.pad[(size_t) i] && s.held) { s.held = false; s.pending = false; s.engaged = false; }
        }
    }
    bool anyActive() const noexcept
    {
        for (auto& p : pads) if (p.held || p.weight.value > 0.0f) return true;
        return dryWeight.value < 1.0f;
    }

    inline float readAt (int c, double pos) const noexcept
    {
        pos = std::clamp (pos, (double) (now - size + 4), (double) now);
        const double fl = std::floor (pos);
        const float f = (float) (pos - fl);
        const int64_t i0 = (int64_t) fl;
        const auto& h = hist[c];
        const float a = h[(size_t) (((i0 % size) + size) % size)];
        if (f <= 0.0f) return a;
        const int64_t i1 = i0 + 1;
        const float b = h[(size_t) (((i1 % size) + size) % size)];
        return a + f * (b - a);
    }

    /** Where pad p reads, `e` samples after it engaged (window k, offset `local` inside it). */
    inline double posFor (int p, int64_t t0, int64_t k, double local, double L) const noexcept
    {
        switch (p)
        {
            case kStutter: return (double) t0 + local;
            case kHalf:    return (double) t0 + (double) k * L + 0.5 * local;
            default:       return (double) t0 + (double) k * L - local;   // reverse
        }
    }

    inline void readPad (int p, const PadState& s, double spq, float& l, float& r) const noexcept
    {
        const double L = std::max (16.0, lenQ[(size_t) p] * spq);
        const double e = (double) (now - s.t0);
        if (p == kStop)
        {
            const double T = L;
            const double el = std::min (e, T);
            const double pos = (double) s.t0 + el - el * el / (2.0 * T);
            const float speed = (float) std::max (0.0, 1.0 - e / T);
            const float g = std::sqrt (speed);
            l = g * readAt (0, pos); r = g * readAt (1, pos);
            return;
        }
        const int64_t k = (int64_t) std::floor (e / L);
        const double local = e - (double) k * L;
        double pos = posFor (p, s.t0, k, local, L);
        float nl = readAt (0, pos), nr = readAt (1, pos);
        if (k > 0 && local < (double) xfade)
        {
            const double prev = posFor (p, s.t0, k - 1, local + L, L);
            const float t = (float) (local / (double) xfade);
            nl = readAt (0, prev) + t * (nl - readAt (0, prev));
            nr = readAt (1, prev) + t * (nr - readAt (1, prev));
        }
        l = nl; r = nr;
    }

    /** One stereo sample through the pads. ppq is the song position of this sample. */
    inline void process (float& l, float& r, double ppq, double spq) noexcept
    {
        hist[0][(size_t) (now % size)] = l;
        hist[1][(size_t) (now % size)] = r;
        if (! anyActive()) { ++now; return; }

        // start pads that were waiting for the grid
        for (auto& s : pads)
        {
            if (! s.pending) continue;
            if (s.startPpq < 0.0)
                s.startPpq = quantQ <= 0.0 ? ppq : std::ceil ((ppq - 1.0e-9) / quantQ) * quantQ;
            if (ppq >= s.startPpq - 1.0e-9 || s.startPpq - ppq > 2.0 * std::max (quantQ, 1.0))   // also start if the song jumped
            {
                s.pending = false; s.engaged = true; s.t0 = now; s.order = ++engageCounter;
            }
        }
        int top = -1; int64_t best = -1;
        for (int i = 0; i < kNumPads; ++i)
            if (pads[(size_t) i].engaged && pads[(size_t) i].order > best) { best = pads[(size_t) i].order; top = i; }
        for (int i = 0; i < kNumPads; ++i) pads[(size_t) i].weight.setTarget (i == top ? 1.0f : 0.0f);
        dryWeight.setTarget (top < 0 ? 1.0f : 0.0f);

        const float dw = dryWeight.next();
        float ol = l * dw, orr = r * dw;
        for (int i = 0; i < kNumPads; ++i)
        {
            auto& s = pads[(size_t) i];
            const float w = s.weight.next();
            if (w <= 0.0f) continue;
            float pl = 0, pr = 0;
            readPad (i, s, spq, pl, pr);
            ol += w * pl; orr += w * pr;
        }
        l = ol; r = orr;
        for (int i = 0; i < kNumPads; ++i) activity[(size_t) i] = pads[(size_t) i].weight.value;
        ++now;
    }
};
} // namespace ckt
