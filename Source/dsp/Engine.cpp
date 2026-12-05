#include "Engine.h"

namespace ckt
{
void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    filter.prepare (sr); echo.prepare (sr); wash.prepare (sr); crush.prepare (sr); phase.prepare (sr); gate.prepare (sr);
    perform.prepare (sr);
    repeat.prepare (sr); drive.prepare (sr); widener.prepare (sr);
    duckEnv.setTimes (5.0f, 250.0f, sr);
    for (auto& d : depth) d.prepare (sr, 8.0f);
    macroSm.prepare (sr, 15.0f);
    mixSm.prepare (sr, 20.0f); inSm.prepare (sr, 20.0f); outSm.prepare (sr, 20.0f);
    reset();
}

void Engine::reset()
{
    filter.reset(); echo.reset(); wash.reset(); crush.reset(); phase.reset(); gate.reset();
    perform.reset(); duckEnv.reset();
    repeat.reset(); drive.reset(); widener.reset();
    for (auto& d : depth) d.reset (0.0f);
    macroSm.reset (0.0f);
    firstBlock = true;
    internalPpq = 0.0;
    for (auto& a : slotDepth) a = 0.0f;
}

void Engine::process (juce::AudioBuffer<float>& buffer, const EngineParams& p, const Transport& t)
{
    const int n = buffer.getNumSamples();
    const int numCh = std::min (2, buffer.getNumChannels());
    if (numCh == 0 || n == 0) return;
    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    // ---- tempo and song position
    const double tempo = std::clamp (t.bpm > 1.0 ? t.bpm : 120.0, 30.0, 300.0);
    const double spq = sr * 60.0 / tempo;
    const double qPerSample = 1.0 / spq;
    const double barQ = std::max (0.5, t.numerator * 4.0 / std::max (1, t.denominator));
    const bool synced = t.hasHost && t.playing;
    const double ppq0 = synced ? t.ppq : internalPpq;
    internalPpq = ppq0 + n * qPerSample;
    bpm = (float) tempo; sigNum = t.numerator; sigDen = t.denominator; hostSync = synced; songPpq = ppq0;

    // ---- block settings
    if (firstBlock)
    {
        inSm.reset (dbToGain (p.inGainDb)); outSm.reset (dbToGain (p.outGainDb)); mixSm.reset (p.mix);
        macroSm.reset (p.dial);
    }
    inSm.setTarget (dbToGain (p.inGainDb));
    outSm.setTarget (dbToGain (p.outGainDb));
    mixSm.setTarget (p.mix);
    filter.setParams (p); echo.setParams (p, spq, firstBlock); wash.setParams (p); crush.setParams (p);
    phase.setParams (p, barQ); gate.setParams (p);
    perform.setParams (p, barQ);
    repeat.setParams (p.stutterRate, p.repeatAmt); drive.setParams (p.driveAmt); widener.setParams (p.widen);
    firstBlock = false;

    const float in0 = inSm.value;
    float inPk[2] {}, outPk[2] {};
    FxContext ctx;
    ctx.spq = spq; ctx.barQ = barQ; ctx.tails = p.tails;
    const bool duckOn = p.duck > 0.001f;
    int fw = fifoWrite.load (std::memory_order_relaxed);
    juce::ignoreUnused (in0);

    for (int i = 0; i < n; ++i)
    {
        const double ppq = ppq0 + i * qPerSample;
        ctx.ppq = ppq;

        macroSm.setTarget (p.dial);
        const float m = macroSm.next();

        // ---- input
        const float gIn = inSm.next();
        float l = L[i] * gIn;
        float r = R != nullptr ? R[i] * gIn : l;
        inPk[0] = std::max (inPk[0], std::abs (l)); inPk[1] = std::max (inPk[1], std::abs (r));

        // ---- pads
        perform.process (l, r, ppq, spq);
        const float dryL = l, dryR = r;
        repeat.process (l, r, ppq, spq);          // CHOP's beat repeat (off at 0)

        // ---- the ring
        if (duckOn)
        {
            const float env = duckEnv.process (std::max (std::abs (l), std::abs (r)));
            const float amt = clamp01 ((gainToDb (env) + 36.0f) / 36.0f);
            ctx.duckGain = dbToGain (-24.0f * p.duck * amt);
        }
        else ctx.duckGain = 1.0f;

        for (int j = 0; j < kNumSlots; ++j)
        {
            const int s = p.order[(size_t) j];
            const float ring = p.slotOn[(size_t) s] ? ringIntensity (p.ringStyle, j, m) * p.slotAmount[(size_t) s] : 0.0f;
            const float want = std::max (ring, p.direct[(size_t) s]);   // the FX row and big knobs set a floor
            depth[(size_t) s].setTarget (want);
            const float d = depth[(size_t) s].next();
            switch (s)
            {
                case kFilter: filter.process (l, r, d); break;
                case kEcho:   echo.process (l, r, d, ctx); break;
                case kWash:   wash.process (l, r, d, ctx); break;
                case kCrush:  crush.process (l, r, d); break;
                case kPhase:  phase.process (l, r, d, ctx); break;
                default:      gate.process (l, r, d, ctx); break;
            }
        }

        drive.process (l, r);                     // DIRT
        widener.process (l, r);                   // WIDTH

        // ---- master
        const float mx = mixSm.next();
        const float gOut = outSm.next();
        l = (dryL + mx * (l - dryL)) * gOut;
        r = (dryR + mx * (r - dryR)) * gOut;
        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        outPk[0] = std::max (outPk[0], std::abs (l)); outPk[1] = std::max (outPk[1], std::abs (r));
        L[i] = l;
        if (R != nullptr) R[i] = r;
        fifo[fw] = 0.5f * (l + r);
        fw = (fw + 1) & (fifoSize - 1);
    }
    fifoWrite.store (fw, std::memory_order_release);

    for (int c = 0; c < 2; ++c) { inPeak[c] = inPk[c]; outPeak[c] = R != nullptr ? outPk[c] : outPk[0]; }
    macro = macroSm.value;
    for (int s = 0; s < kNumSlots; ++s) slotDepth[s] = depth[(size_t) s].value;
    for (int k = 0; k < kNumPads; ++k) padLevel[k] = perform.activity[(size_t) k];
}
} // namespace ckt
