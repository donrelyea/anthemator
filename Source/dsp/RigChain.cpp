#include "RigChain.h"

#include <cmath>

namespace anthem
{
namespace
{
constexpr float kEqHz[7] = { 80.0f, 160.0f, 320.0f, 640.0f, 1600.0f, 3200.0f, 6400.0f };

float vintageSaturate (float x, float drive) noexcept
{
    const float g = x * drive;
    // Soft, slightly asymmetric clip: even harmonics, rounded peaks.
    const float pos = std::tanh (g);
    const float neg = std::tanh (g * 0.88f);
    const float y = g >= 0.0f ? pos : neg;
    return y * 0.92f + 0.08f * std::tanh (g * 0.45f);
}
} // namespace

void RigChain::prepare (double sampleRate)
{
    sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
    delaySize = std::max (2048, static_cast<int> (sr * 1.2));
    dblSize = std::max (2048, static_cast<int> (sr * 0.12));
    for (int c = 0; c < 2; ++c)
    {
        delayBuf[c].assign (static_cast<size_t> (delaySize), 0.0f);
        dblBuf[c].assign (static_cast<size_t> (dblSize), 0.0f);
    }
    updateFilters();
    reset();
}

void RigChain::reset()
{
    for (int c = 0; c < 2; ++c)
    {
        wahBp[c].reset();
        wahPeak[c].reset();
        toneBass[c].reset();
        toneMid[c].reset();
        toneTreble[c].reset();
        ampHp[c].reset();
        ampMid[c].reset();
        ampRound[c].reset();
        cabHp[c].reset();
        cabBody[c].reset();
        cabPresence[c].reset();
        cabLp[c].reset();
        delayLp[c].reset();
        delayHp[c].reset();
        for (auto& band : eq[c])
            band.reset();
        std::fill (delayBuf[c].begin(), delayBuf[c].end(), 0.0f);
        delayWrite[c] = 0;
        std::fill (dblBuf[c].begin(), dblBuf[c].end(), 0.0f);
        dblWrite[c] = 0;
        dcX[c] = dcY[c] = 0.0f;
    }
    wowPhase = 0.0f;
    flutterPhase = 0.0f;
    dblPhase = 0.0f;
    limGain = 1.0f;
    compEnv = 0.0f;
    compGain = 1.0f;
    inPeak = outPeak = 0.0f;
}

void RigChain::setParams (const RigParams& next)
{
    params = next;
    updateFilters();
}

void RigChain::updateFilters()
{
    const float srf = static_cast<float> (sr);
    const bool neck = params.pickup == PickupId::NeckWideSingleCoil;
    const bool both = params.pickup == PickupId::BothPickups;

    // Parked wah: a resonant mid filter. Bridge sits a little lower and thicker.
    const float wahHz = neck ? (620.0f + 980.0f * params.wah)
                             : (480.0f + 820.0f * params.wah);
    const float wahQ = neck ? 2.4f : 2.8f;
    for (int c = 0; c < 2; ++c)
    {
        wahBp[c].setLowpass (srf, wahHz * 1.8f, 0.7f);
        wahPeak[c].setPeak (srf, wahHz, wahQ, 7.5f + 3.0f * params.wahMix);
        toneBass[c].setLowShelf (srf, 140.0f, (params.bass - 0.5f) * 12.0f);
        toneMid[c].setPeak (srf, neck ? 900.0f : 780.0f, 0.75f, (params.mid - 0.5f) * 12.0f);
        toneTreble[c].setHighShelf (srf, 2800.0f, (params.treble - 0.5f) * 12.0f);
        ampHp[c].setHighpass (srf, neck ? 85.0f : 68.0f, 0.7f);

        // Bridge through the amp: heavy mid push and a rounder top.
        // Neck stays more open and upper-mid forward.
        if (neck)
        {
            ampMid[c].setPeak (srf, 1250.0f, 0.85f, 2.2f);
            ampRound[c].setLowpass (srf, 5200.0f, 0.72f);
        }
        else if (both)
        {
            ampMid[c].setPeak (srf, 980.0f, 0.80f, 4.0f);
            ampRound[c].setLowpass (srf, 4300.0f, 0.75f);
        }
        else
        {
            ampMid[c].setPeak (srf, 860.0f, 0.78f, 6.2f);
            ampRound[c].setLowpass (srf, 3600.0f, 0.78f);
        }

        cabHp[c].setHighpass (srf, neck ? 90.0f : 75.0f, 0.75f);
        cabBody[c].setPeak (srf, c == 0 ? 118.0f : 126.0f, 1.05f, neck ? 2.2f : 3.6f);
        cabPresence[c].setPeak (srf, c == 0 ? 2300.0f : 2450.0f, 0.95f, neck ? 3.2f : 1.4f);
        cabLp[c].setLowpass (srf, neck ? 5600.0f : 4300.0f, 0.78f);
        delayLp[c].setCutoff (srf, 3800.0f);
        delayHp[c].setCutoff (srf, 140.0f);
        for (int b = 0; b < 7; ++b)
            eq[c][b].setPeak (srf, kEqHz[b], 1.05f, params.eqDb[static_cast<size_t> (b)]);
    }
}

float RigChain::processWah (float x, int ch) noexcept
{
    const float filtered = wahPeak[ch].process (wahBp[ch].process (x));
    return x + params.wahMix * (filtered - x);
}

float RigChain::processTone (float x, int ch) noexcept
{
    x = toneBass[ch].process (x);
    x = toneMid[ch].process (x);
    x = toneTreble[ch].process (x);
    return x;
}

float RigChain::processAmp (float x, int ch) noexcept
{
    const bool neck = params.pickup == PickupId::NeckWideSingleCoil;
    // High-output bridge drives the amp harder. Neck P-90 stays cleaner and punchier.
    const float pickupDrive = neck ? 0.82f : (params.pickup == PickupId::BothPickups ? 1.05f : 1.22f);
    x = ampHp[ch].process (x);
    const float pre = 2.2f + 9.5f * params.ampGain;
    float y = vintageSaturate (x * pickupDrive, pre * 0.55f);
    y = vintageSaturate (y, pre);
    y = ampMid[ch].process (y);
    y = ampRound[ch].process (y);

    // Power soak: keep the preamp working, reduce the power-amp push into the cabinet.
    const float soak = clamp (params.soak, 0.0f, 1.0f);
    const float power = (0.28f + 0.85f * params.ampMaster) * (1.0f - 0.62f * soak);
    y = vintageSaturate (y, 1.15f + 1.4f * (1.0f - soak));
    y *= power * (neck ? 1.05f : 0.96f);
    return y;
}

float RigChain::processCab (float x, int ch) noexcept
{
    if (params.cab <= 0.001f)
        return x;
    float cab = cabHp[ch].process (x);
    cab = cabBody[ch].process (cab);
    cab = cabPresence[ch].process (cab);
    cab = cabLp[ch].process (cab);
    return x + params.cab * (cab - x);
}

float RigChain::readDelay (int ch, float delaySamples) const noexcept
{
    const float d = clamp (delaySamples, 2.0f, static_cast<float> (delaySize - 3));
    const int i = static_cast<int> (d);
    const float frac = d - static_cast<float> (i);
    int i0 = delayWrite[ch] - i;
    int i1 = i0 - 1;
    while (i0 < 0) i0 += delaySize;
    while (i1 < 0) i1 += delaySize;
    return delayBuf[ch][static_cast<size_t> (i0)] * (1.0f - frac)
        + delayBuf[ch][static_cast<size_t> (i1)] * frac;
}

void RigChain::process (float* left, float* right, int numSamples)
{
    const float timeNorm = clamp (params.delayTime, 0.0f, 1.0f);
    const float baseMs = 90.0f + 280.0f * timeNorm;
    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right != nullptr ? right[i] : l;
        l *= dbToGain (params.inputTrimDb);
        r *= dbToGain (params.inputTrimDb);
        inPeak = std::max (inPeak * 0.9992f, std::max (std::abs (l), std::abs (r)));

        if (! params.diMode)
        {
            l = processTone (processWah (l, 0), 0);
            r = processTone (processWah (r, 1), 1);

            wowPhase += 0.35f / static_cast<float> (sr);
            flutterPhase += 6.2f / static_cast<float> (sr);
            if (wowPhase >= 1.0f) wowPhase -= 1.0f;
            if (flutterPhase >= 1.0f) flutterPhase -= 1.0f;
            const float wow = 1.0f + 0.012f * std::sin (2.0f * 3.14159265f * wowPhase)
                + 0.004f * std::sin (2.0f * 3.14159265f * flutterPhase);

            const float delayL = (baseMs * wow) * 0.001f * static_cast<float> (sr);
            const float delayR = ((baseMs + 18.0f) * wow) * 0.001f * static_cast<float> (sr);
            float echoL = readDelay (0, delayL);
            float echoR = readDelay (1, delayR);
            echoL = delayLp[0].process (echoL - delayHp[0].process (echoL));
            echoR = delayLp[1].process (echoR - delayHp[1].process (echoR));
            echoL = vintageSaturate (echoL, 1.25f);
            echoR = vintageSaturate (echoR, 1.25f);

            const float fb = clamp (params.delayFeedback, 0.0f, 0.72f);
            delayBuf[0][static_cast<size_t> (delayWrite[0])] = l + echoL * fb;
            delayBuf[1][static_cast<size_t> (delayWrite[1])] = r + echoR * fb;
            if (++delayWrite[0] >= delaySize) delayWrite[0] = 0;
            if (++delayWrite[1] >= delaySize) delayWrite[1] = 0;

            const float mix = clamp (params.delayMix, 0.0f, 1.0f);
            l = l * (1.0f - 0.15f * mix) + echoL * mix;
            r = r * (1.0f - 0.15f * mix) + echoR * mix;

            l = processCab (processAmp (l, 0), 0);
            r = processCab (processAmp (r, 1), 1);

            // Gentle amp compression keeps held chords singing after the dry pluck settles.
            const float peak = std::max (std::abs (l), std::abs (r));
            const float envCoeff = peak > compEnv ? 0.20f : 0.0018f;
            compEnv += envCoeff * (peak - compEnv);
            const float thresh = 0.16f;
            float want = 1.0f;
            if (compEnv > thresh)
                want = std::pow (thresh / compEnv, 0.45f);
            const float gainCoeff = want < compGain ? 0.08f : 0.004f;
            compGain += gainCoeff * (want - compGain);
            l *= compGain * 1.35f;
            r *= compGain * 1.35f;
        }

        for (int c = 0; c < 2; ++c)
        {
            float& s = c == 0 ? l : r;
            const float dc = s - dcX[c] + 0.995f * dcY[c];
            dcX[c] = s;
            dcY[c] = dc;
            s = dc;
        }

        // Doubler sits after the amp and layered takes, and just before the graphic EQ.
        // It is a separate copy of the finished sound, not another guitar take.
        if (params.doubleOn && dblSize > 8)
        {
            dblPhase += 0.7f / static_cast<float> (sr);
            if (dblPhase >= 1.0f)
                dblPhase -= 1.0f;
            const float timeMs = 8.0f + 32.0f * clamp (params.doubleTime, 0.0f, 1.0f);
            const float detune = clamp (params.doubleDetune, 0.0f, 1.0f);
            const float mod = detune * 0.0018f * std::sin (2.0f * 3.14159265f * dblPhase);
            auto readDbl = [&] (int ch, float delaySamples) noexcept
            {
                const float d = clamp (delaySamples, 2.0f, static_cast<float> (dblSize - 3));
                const int di = static_cast<int> (d);
                const float frac = d - static_cast<float> (di);
                int i0 = dblWrite[ch] - di;
                int i1 = i0 - 1;
                while (i0 < 0) i0 += dblSize;
                while (i1 < 0) i1 += dblSize;
                return dblBuf[ch][static_cast<size_t> (i0)] * (1.0f - frac)
                    + dblBuf[ch][static_cast<size_t> (i1)] * frac;
            };
            dblBuf[0][static_cast<size_t> (dblWrite[0])] = l;
            dblBuf[1][static_cast<size_t> (dblWrite[1])] = r;
            const float dL = readDbl (0, (timeMs * 0.001f + mod) * static_cast<float> (sr));
            const float dR = readDbl (1, ((timeMs + 7.0f) * 0.001f - mod) * static_cast<float> (sr));
            if (++dblWrite[0] >= dblSize) dblWrite[0] = 0;
            if (++dblWrite[1] >= dblSize) dblWrite[1] = 0;

            const float width = clamp (params.doubleWidth, 0.0f, 1.0f);
            const float mix = clamp (params.doubleMix, 0.0f, 1.0f);
            const float sideL = dL * (0.5f + 0.5f * width) + dR * (0.5f - 0.5f * width);
            const float sideR = dR * (0.5f + 0.5f * width) + dL * (0.5f - 0.5f * width);
            l = l * (1.0f - 0.35f * mix) + sideL * mix;
            r = r * (1.0f - 0.35f * mix) + sideR * mix;
        }

        // Graphic EQ, limiter, and output trim stay at the end of the chain,
        // including Dry DI, so the raw pluck can still be levelled safely.
        for (int b = 0; b < 7; ++b)
        {
            l = eq[0][b].process (l);
            r = eq[1][b].process (r);
        }

        l *= dbToGain (params.outputTrimDb);
        r *= dbToGain (params.outputTrimDb);

        if (params.limiterOn)
        {
            const float peak = std::max (std::abs (l), std::abs (r));
            const float ceiling = 0.89f;
            const float want = peak > ceiling ? ceiling / peak : 1.0f;
            const float coeff = want < limGain ? 0.2f : 0.002f;
            limGain += coeff * (want - limGain);
            l *= limGain;
            r *= limGain;
        }

        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        left[i] = l;
        if (right != nullptr)
            right[i] = r;
        outPeak = std::max (outPeak * 0.9992f, std::max (std::abs (l), std::abs (r)));
    }
}

} // namespace anthem
