#include "Engine.h"

namespace ckt
{
void Engine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    filter.prepare (sr); echo.prepare (sr); wash.prepare (sr); crush.prepare (sr); phase.prepare (sr); gate.prepare (sr);
    perform.prepare (sr);
    riser.prepare (sr);
    duckEnv.setTimes (5.0f, 250.0f, sr);
    for (auto& d : depth) d.prepare (sr, 8.0f);
    macroSm.prepare (sr, 15.0f);
    mixSm.prepare (sr, 20.0f); inSm.prepare (sr, 20.0f); outSm.prepare (sr, 20.0f);
    reset();
}

void Engine::reset()
{
    filter.reset(); echo.reset(); wash.reset(); crush.reset(); phase.reset(); gate.reset();
    perform.reset(); riser.reset(); duckEnv.reset();
    for (auto& d : depth) d.reset (0.0f);
    macroSm.reset (0.0f);
    firstBlock = true;
    state = Build::idle; lastGo = false; lastSynced = false; lastLoopPos = -1.0; tailStartPpq = -1.0e9;
    internalPpq = 0.0;
    for (auto& a : slotDepth) a = 0.0f;
}

void Engine::drop (const EngineParams& p, double ppq)
{
    if (p.impactOn) riser.triggerImpact (p.impactType);
    tailStartPpq = ppq;
    frozenP = lastCurve;
    ++dropCount;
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
    // the song jumped (a loop, a locate, play from somewhere else): any build in progress no longer fits
    const bool jumped = synced != lastSynced || std::abs (ppq0 - internalPpq) > 0.25;
    lastSynced = synced;
    internalPpq = ppq0 + n * qPerSample;
    bpm = (float) tempo; sigNum = t.numerator; sigDen = t.denominator; hostSync = synced; songPpq = ppq0;

    // ---- block settings
    if (firstBlock)
    {
        inSm.reset (dbToGain (p.inGainDb)); outSm.reset (dbToGain (p.outGainDb)); mixSm.reset (p.mix);
        macroSm.reset (p.mode == 0 ? p.dial : 0.0f);
    }
    inSm.setTarget (dbToGain (p.inGainDb));
    outSm.setTarget (dbToGain (p.outGainDb));
    mixSm.setTarget (p.mix);
    filter.setParams (p); echo.setParams (p, spq, firstBlock); wash.setParams (p); crush.setParams (p);
    phase.setParams (p, barQ); gate.setParams (p);
    perform.setParams (p, barQ);
    riser.setParams (p);
    firstBlock = false;

    // ---- build clock: GO presses and releases
    const bool transition = p.mode == 1;
    const double buildQ = buildBars (p.transBars) * barQ;
    if (! transition)
    {
        if (state != Build::idle && state != Build::tail) state = Build::idle;
    }
    else if (p.transTrigger == 0)
    {
        // GO is a trigger, so it works the same tapped live or drawn in a DAW's automation:
        // switching it on starts a build at the bar, switching it on again during a build stops it.
        // Switching it off does nothing, so an automation pulse of any length starts exactly one build.
        if (jumped && (state == Build::armed || state == Build::building)) state = Build::idle;
        if (p.transGo && ! lastGo)
        {
            if (state == Build::armed || state == Build::building) state = Build::idle;
            else
            {
                // drawn on the bar line, automation reaches us a block or so late: still start from that bar
                const double bar = std::floor ((ppq0 + 1.0e-6) / barQ) * barQ;
                armPpq = ppq0 - bar < kLateStartQ ? bar : bar + barQ;
                state = Build::armed;
            }
        }
    }
    else
    {
        const bool running = t.playing || ! t.hasHost;
        if (! running && state == Build::building) state = Build::idle;
        if (running && (state == Build::idle || state == Build::armed)) { state = Build::building; lastLoopPos = -1.0; }
    }
    lastGo = p.transGo;

    const float tailQ = p.riserTail == 0 ? 0.0f : (float) (barQ * (p.riserTail == 1 ? 0.25 : p.riserTail == 2 ? 0.5 : 1.0));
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

        // ---- build clock, per sample so the drop lands on the bar
        float curve = 0.0f;
        if (transition)
        {
            if (state == Build::armed)
            {
                if (ppq >= armPpq) { state = Build::building; startPpq = armPpq; }
            }
            if (state == Build::building)
            {
                if (p.transTrigger == 0)
                {
                    double prog = (ppq - startPpq) / buildQ;
                    if (prog >= 1.0) { lastCurve = buildCurve (p.transCurve, 1.0f); drop (p, ppq); state = Build::tail; }
                    else { curve = buildCurve (p.transCurve, (float) prog); lastCurve = curve; buildProgress = (float) prog; }
                }
                else
                {
                    const double pos = wrap01 (ppq / buildQ);
                    if (lastLoopPos >= 0.0 && pos + 0.5 < lastLoopPos) { lastCurve = buildCurve (p.transCurve, 1.0f); drop (p, ppq); }
                    lastLoopPos = pos;
                    curve = buildCurve (p.transCurve, (float) pos);
                    if (ppq - tailStartPpq > tailQ) lastCurve = curve;
                    buildProgress = (float) pos;
                }
            }
        }
        if (state == Build::tail && ppq - tailStartPpq > std::max ((double) tailQ, barQ)) state = Build::idle;

        const float target = transition ? (state == Build::building ? curve * p.transPeak : 0.0f) : p.dial;
        macroSm.setTarget (target);
        const float m = macroSm.next();

        // ---- input
        const float gIn = inSm.next();
        float l = L[i] * gIn;
        float r = R != nullptr ? R[i] * gIn : l;
        inPk[0] = std::max (inPk[0], std::abs (l)); inPk[1] = std::max (inPk[1], std::abs (r));

        // ---- pads
        perform.process (l, r, ppq, spq);
        const float dryL = l, dryR = r;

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
            const float want = p.slotOn[(size_t) s] ? ringIntensity (p.ringStyle, j, m) * p.slotAmount[(size_t) s] : 0.0f;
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

        // ---- risers and the impact
        {
            float rp = 0.0f, amp = 0.0f, q = 0.0f, downAmp = 0.0f;
            if (! transition)
            {
                rp = m; amp = 1.0f; q = m; downAmp = m;
            }
            else
            {
                const double sinceDrop = ppq - tailStartPpq;
                const bool inTail = sinceDrop >= 0.0 && sinceDrop < tailQ;
                if (state == Build::building && ! inTail) { rp = curve; amp = 1.0f; }
                else if (inTail) { rp = frozenP; amp = 1.0f - (float) (sinceDrop / tailQ); }
                if (sinceDrop >= 0.0 && sinceDrop < barQ)
                {
                    q = (float) (sinceDrop / barQ);
                    downAmp = (1.0f - q) * (1.0f - q);
                }
            }
            riser.process (l, r, rp, amp, q, downAmp);
        }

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
    buildState = (int) state;
    if (state == Build::idle || state == Build::armed) buildProgress = 0.0f;
}
} // namespace ckt
