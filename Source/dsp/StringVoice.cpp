#include "StringVoice.h"

#include <cmath>
#include <unordered_map>

namespace anthem
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;

float lagrange3 (float ym1, float y0, float y1, float y2, float frac) noexcept
{
    const float d = frac;
    const float c0 = y0;
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * d + c2) * d + c1) * d + c0;
}

struct LoopTune
{
    float delaySamples = 100.0f;
    float apA = 0.0f;
    std::array<float, 6> dispA {};
    float lossCoeff = 0.35f;
};

// Cache waveguide tuning. Dispersion fitting is too expensive to repeat for
// every layer of every chord tone.
std::unordered_map<uint64_t, LoopTune>& tuneCache()
{
    static std::unordered_map<uint64_t, LoopTune> cache;
    return cache;
}

uint64_t tuneKey (double sr, float freq, float B, float loss, int stringIndex, int pickup) noexcept
{
    const auto qf = static_cast<uint32_t> (std::lround (freq * 20.0f));
    const auto qb = static_cast<uint32_t> (std::lround (B * 1.0e7f));
    const auto ql = static_cast<uint32_t> (std::lround (loss * 200.0f));
    const auto qs = static_cast<uint32_t> (std::lround (sr));
    return (static_cast<uint64_t> (qs) << 42)
        ^ (static_cast<uint64_t> (qf) << 22)
        ^ (static_cast<uint64_t> (qb) << 10)
        ^ (static_cast<uint64_t> (ql) << 3)
        ^ (static_cast<uint64_t> (stringIndex & 7) << 1)
        ^ static_cast<uint64_t> (pickup & 1);
}
} // namespace

void StringVoice::prepare (double sampleRate)
{
    sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
    delay.assign (static_cast<size_t> (kMaxDelay), 0.0f);
    bridge.delay.assign (static_cast<size_t> (kMaxDelay), 0.0f);
    neck.delay.assign (static_cast<size_t> (kMaxDelay), 0.0f);
    excitation.assign (static_cast<size_t> (static_cast<int> (sr / 18.0) + 8), 0.0f);
    delaySize = kMaxDelay;
    reset();
}

void StringVoice::reset()
{
    std::fill (delay.begin(), delay.end(), 0.0f);
    std::fill (bridge.delay.begin(), bridge.delay.end(), 0.0f);
    std::fill (neck.delay.begin(), neck.delay.end(), 0.0f);
    writePos = 0;
    bridge.write = 0;
    neck.write = 0;
    apZ = 0;
    bridge.apZ = 0;
    neck.apZ = 0;
    dispZ.fill (0.0f);
    lossState = 0;
    bridge.resonance.reset();
    bridge.presence.reset();
    bridge.lowShelf.reset();
    bridge.air.reset();
    neck.resonance.reset();
    neck.presence.reset();
    neck.lowShelf.reset();
    neck.air.reset();
    dcX = dcY = 0;
    energyState = 0;
    active = false;
    releasing = false;
    releaseDamp = 1.0f;
    excIndex = excLength = 0;
    attackLeft = 0;
    attackOn = false;
    midi = -1;
    samplesSounding = 0;
    twoStage = 0;
}

float StringVoice::readDelay (float delaySamplesIn) const noexcept
{
    const float d = clamp (delaySamplesIn, 2.0f, static_cast<float> (delaySize - 4));
    const int i = static_cast<int> (d);
    const float frac = d - static_cast<float> (i);
    auto at = [&] (int behind) noexcept
    {
        int idx = writePos - behind;
        while (idx < 0)
            idx += delaySize;
        return delay[static_cast<size_t> (idx)];
    };
    return lagrange3 (at (i - 1), at (i), at (i + 1), at (i + 2), frac);
}

void StringVoice::writeDelay (float x) noexcept
{
    delay[static_cast<size_t> (writePos)] = x;
    if (++writePos >= delaySize)
        writePos = 0;
}

float StringVoice::allpassPhaseDelay (float coeff, float freq) const noexcept
{
    const float w = 2.0f * kPi * freq / static_cast<float> (sr);
    const float c = std::cos (w);
    const float s = std::sin (w);
    const float re = coeff + c;
    const float im = -s;
    const float reD = 1.0f + coeff * c;
    const float imD = -coeff * s;
    const float phase = std::atan2 (im, re) - std::atan2 (imD, reD);
    if (w < 1.0e-6f)
        return (1.0f - coeff) / (1.0f + coeff);
    return -phase / w;
}

float StringVoice::loopPhaseDelay (float freq) const noexcept
{
    float d = delaySamples;
    d += allpassPhaseDelay (apA, freq);
    for (float a : dispA)
        d += allpassPhaseDelay (a, freq);
    const float w = 2.0f * kPi * freq / static_cast<float> (sr);
    const float pole = 1.0f - lossCoeff;
    const float reD = 1.0f - pole * std::cos (w);
    const float imD = pole * std::sin (w);
    const float phase = -std::atan2 (imD, reD);
    const float lossDelay = (w < 1.0e-6f) ? (pole / std::max (1.0e-4f, lossCoeff)) : (-phase / w);
    return d + lossDelay;
}

void StringVoice::designDispersion (float f0, float B)
{
    dispA.fill (0.0f);
    if (B < 1.0e-7f || f0 < 20.0f)
        return;

    auto targetDelay = [&] (float freq) noexcept
    {
        const float k = freq / f0;
        const float stretch = std::sqrt ((1.0f + B * k * k) / (1.0f + B));
        const float fk = freq * stretch;
        return static_cast<float> (sr) * k / std::max (1.0f, fk);
    };

    for (int i = 0; i < kDispersionStages; ++i)
        dispA[static_cast<size_t> (i)] = clamp (-0.12f - 0.07f * static_cast<float> (i) * B * 4000.0f, -0.92f, 0.2f);

    const float fundTarget = static_cast<float> (sr) / f0;

    for (int iter = 0; iter < 8; ++iter)
    {
        for (int stage = 0; stage < kDispersionStages; ++stage)
        {
            float bestA = dispA[static_cast<size_t> (stage)];
            float bestErr = 1.0e9f;
            for (int step = -8; step <= 8; ++step)
            {
                const float trial = clamp (bestA + 0.04f * static_cast<float> (step) / static_cast<float> (iter + 1), -0.95f, 0.6f);
                dispA[static_cast<size_t> (stage)] = trial;
                float err = 0.0f;
                const float dFund = loopPhaseDelay (f0);
                for (int k = 2; k <= 10; ++k)
                {
                    const float harmonic = f0 * static_cast<float> (k);
                    if (harmonic > static_cast<float> (sr) * 0.42f)
                        break;
                    const float want = targetDelay (harmonic) - fundTarget;
                    const float got = loopPhaseDelay (harmonic) - dFund;
                    const float e = got - want;
                    err += e * e * (k <= 6 ? 1.4f : 0.7f);
                }
                if (err < bestErr)
                {
                    bestErr = err;
                    bestA = trial;
                }
            }
            dispA[static_cast<size_t> (stage)] = bestA;
        }
    }
}

void StringVoice::applyDecay() noexcept
{
    const float period = 1.0f / std::max (20.0f, freqHz);
    const float loopsPerT60 = std::max (1.0f, baseT60Low / period);
    loopGainTarget = std::pow (10.0f, -3.0f / loopsPerT60);
    loopGain = loopGainTarget;
    const float highRatio = clamp (baseT60High / std::max (0.05f, baseT60Low), 0.18f, 1.0f);
    // Higher lossCoeff keeps more upper partials. Low bridge strings and the neck
    // pickup stay darker; the top strings keep more air.
    const bool neckVoice = pickup == PickupId::NeckWideSingleCoil;
    float bright = 0.55f;
    if (neckVoice)
        bright = stringIndex >= 4 ? 0.62f : (stringIndex >= 2 ? 0.42f : 0.32f);
    else
        bright = stringIndex >= 4 ? 0.92f : (stringIndex >= 2 ? 0.64f : 0.40f);
    lossCoeff = clamp ((neckVoice ? 0.40f : 0.46f) + 0.36f * bright * (0.40f + 0.60f * highRatio), 0.34f, 0.94f);
    if (stringIndex >= 3)
        lossCoeff = std::max (lossCoeff, neckVoice ? 0.72f : 0.84f);
    if (stringIndex >= 5)
        lossCoeff = std::max (lossCoeff, neckVoice ? 0.86f : 0.90f);
}

void StringVoice::configureLoop (const PluckParams& params)
{
    freqHz = clamp (params.frequencyHz, 27.0f, static_cast<float> (sr) * 0.2f);
    tunedHz = freqHz;
    const float B = clamp (params.inharmonicityB, 0.0f, 0.0025f);
    stringIndex = params.stringIndex;
    pickup = params.pickup;
    baseT60Low = std::max (0.6f, params.t60Low);
    baseT60High = std::max (0.25f, params.t60High);
    applyDecay();
    lossState = 0.0f;

    const int pickupKey = pickup == PickupId::NeckWideSingleCoil ? 1 : 0;
    const uint64_t key = tuneKey (sr, freqHz, B, lossCoeff, stringIndex, pickupKey);
    auto& cache = tuneCache();
    auto found = cache.find (key);
    if (found != cache.end())
    {
        delaySamples = found->second.delaySamples;
        apA = found->second.apA;
        dispA = found->second.dispA;
        lossCoeff = found->second.lossCoeff;
    }
    else
    {
        delaySamples = static_cast<float> (sr) / freqHz;
        apA = 0.0f;
        designDispersion (freqHz, B);

        const float target = static_cast<float> (sr) / freqHz;
        delaySamples = target;
        apA = 0.0f;
        const float filterDelay = std::max (0.0f, loopPhaseDelay (freqHz) - delaySamples);
        const float centre = clamp (target - filterDelay, 3.0f, static_cast<float> (delaySize - 8));
        float bestDelay = centre;
        float bestA = 0.0f;
        float bestErr = 1.0e9f;
        for (int n = 0; n < 40; ++n)
        {
            delaySamples = clamp (centre - 3.0f + 0.15f * static_cast<float> (n), 3.0f, static_cast<float> (delaySize - 8));
            for (int k = 0; k < 21; ++k)
            {
                apA = -0.85f + 1.45f * static_cast<float> (k) / 20.0f;
                const float err = std::abs (loopPhaseDelay (freqHz) - target);
                if (err < bestErr)
                {
                    bestErr = err;
                    bestDelay = delaySamples;
                    bestA = apA;
                }
            }
        }
        delaySamples = bestDelay;
        apA = bestA;
        retuneFundamental();
        for (int pass = 0; pass < 6; ++pass)
        {
            const float step = 0.02f / static_cast<float> (pass + 1);
            for (float delta : { -step, step })
            {
                const float trial = clamp (apA + delta, -0.95f, 0.75f);
                apA = trial;
                const float err = std::abs (loopPhaseDelay (freqHz) - target);
                if (err < bestErr)
                    bestErr = err;
                else
                    apA -= delta;
            }
        }

        LoopTune stored;
        stored.delaySamples = delaySamples;
        stored.apA = apA;
        stored.dispA = dispA;
        stored.lossCoeff = lossCoeff;
        if (cache.size() < 512)
            cache.emplace (key, stored);
    }

    const float periodSamples = static_cast<float> (sr) / freqHz;
    // Bridge high-output humbucker sits close to the bridge. Neck P-90 sits farther up the string.
    const float bridgePos = 0.078f + 0.0035f * static_cast<float> (stringIndex);
    const float neckPos = 0.205f + 0.006f * static_cast<float> (stringIndex);
    bridge.delaySamples = clamp (2.0f * bridgePos * periodSamples, 1.5f, periodSamples * 0.45f);
    neck.delaySamples = clamp (2.0f * neckPos * periodSamples, 2.0f, periodSamples * 0.48f);

    const float srf = static_cast<float> (sr);
    // Dry bridge: humbucker low end, a mid peak a little higher than a vintage PAF,
    // and a rounded top. Ceramic brightness is kept modest so the dry pluck stays
    // close to the bridge DI references.
    const float bridgeRes = (stringIndex >= 4 ? 5200.0f : (stringIndex <= 1 ? 2200.0f : 3000.0f))
        + (stringIndex >= 4 ? 6.5f : 2.8f) * freqHz;
    bridge.resonance.setLowpass (srf, clamp (bridgeRes, 1800.0f, 9800.0f), stringIndex <= 1 ? 0.84f : 0.70f);
    bridge.presence.setPeak (srf, 980.0f + 40.0f * static_cast<float> (stringIndex), 0.82f,
                             stringIndex <= 1 ? 1.4f : (stringIndex >= 4 ? 3.4f : 2.2f));
    bridge.lowShelf.setLowShelf (srf, 150.0f, stringIndex <= 1 ? 3.0f : 1.6f);
    const float bridgeAir = (stringIndex >= 4 ? 12000.0f : (stringIndex <= 1 ? 3000.0f : 5200.0f))
        + (stringIndex >= 4 ? 7.0f : 3.2f) * freqHz;
    bridge.air.setCutoff (srf, clamp (bridgeAir, 2600.0f, 16000.0f));

    // Dry neck: darker than the bridge, closer to the light-string neck references.
    // A little upper-mid remains so the neck pickup stays distinct from the bridge.
    const float neckRes = (stringIndex >= 5 ? 4200.0f : (stringIndex >= 4 ? 3000.0f : 1900.0f)) + 2.4f * freqHz;
    neck.resonance.setLowpass (srf, clamp (neckRes, 1500.0f, 7200.0f), 0.78f);
    neck.presence.setPeak (srf, 780.0f + 30.0f * static_cast<float> (stringIndex), 0.82f,
                           stringIndex >= 5 ? 1.6f : (stringIndex >= 4 ? 0.4f : 0.6f));
    neck.lowShelf.setLowShelf (srf, 140.0f, stringIndex <= 1 ? 2.2f : 0.8f);
    const float neckAir = (stringIndex >= 5 ? 7600.0f : (stringIndex >= 4 ? 5200.0f : 2500.0f)) + 2.6f * freqHz;
    neck.air.setCutoff (srf, clamp (neckAir, 1800.0f, 9800.0f));

    bridge.resonance.reset();
    bridge.presence.reset();
    bridge.lowShelf.reset();
    bridge.air.reset();
    neck.resonance.reset();
    neck.presence.reset();
    neck.lowShelf.reset();
    neck.air.reset();
}

void StringVoice::injectExcitation (const PluckParams& params)
{
    rng = Rng (params.seed ? params.seed : 1u);
    const float vel = clamp (params.velocity, 0.02f, 1.0f);
    const float hard = clamp (params.hardness, 0.0f, 1.0f);
    const bool lightTop = stringIndex >= 3;

    // Light top strings leave the pick sooner. Bass strings keep a slightly fuller attack.
    const float contactMs = ((lightTop ? 1.28f : 1.55f) - 0.70f * hard) * (1.0f + 0.22f * (1.0f - vel));
    const int contact = std::max (6, static_cast<int> (contactMs * 0.001 * sr));
    const int scrape = std::max (contact + 2, static_cast<int> ((0.0026f + 0.0022f * (1.0f - hard)) * sr));
    const int period = std::max (scrape + 4, static_cast<int> (std::round (static_cast<float> (sr) / freqHz)));
    if (static_cast<int> (excitation.size()) < period + 4)
        excitation.resize (static_cast<size_t> (period + 4), 0.0f);
    excLength = std::min (static_cast<int> (excitation.size()) - 1, period);
    excIndex = 0;

    const float beta = clamp (params.pickPosition, 0.07f, 0.24f);
    const int comb = std::max (1, static_cast<int> (std::round (beta * static_cast<float> (sr) / freqHz)));

    std::vector<float> raw (static_cast<size_t> (excLength), 0.0f);
    OnePole scrapeLp;
    OnePole bodyLp;
    const bool neckVoice = params.pickup == PickupId::NeckWideSingleCoil;
    const float scrapeHz = neckVoice
        ? ((lightTop ? 1800.0f : 1100.0f) + 900.0f * hard + 280.0f * vel)
        : ((lightTop ? 3200.0f : (stringIndex <= 1 ? 1200.0f : 2000.0f)) + 1400.0f * hard + 360.0f * vel);
    const float bodyHz = neckVoice
        ? ((lightTop ? 1600.0f : 900.0f) + 700.0f * hard + 1.2f * freqHz)
        : ((lightTop ? 3600.0f : (stringIndex <= 1 ? 1100.0f : 1800.0f)) + 1000.0f * hard + 2.0f * freqHz);
    scrapeLp.setCutoff (static_cast<float> (sr), scrapeHz);
    bodyLp.setCutoff (static_cast<float> (sr), bodyHz);

    for (int i = 0; i < excLength; ++i)
    {
        float pulse = 0.0f;
        if (i < contact)
        {
            const float phase = static_cast<float> (i) / static_cast<float> (contact);
            pulse = std::sin (kPi * phase);
        }
        const float noiseAmt = (lightTop ? 0.020f : 0.014f) + 0.028f * hard;
        const float n = scrapeLp.process (rng.bipolar()) * noiseAmt * (0.40f + 0.60f * vel) * (i < scrape ? 1.0f : 0.0f);
        const float amp = (0.22f + 0.78f * vel) * (0.80f + 0.24f * hard);
        float body = 0.0f;
        if (i >= contact)
        {
            const float decay = std::exp (-4.6f * static_cast<float> (i - contact) / static_cast<float> (std::max (1, excLength - contact)));
            const int shapePeriod = std::max (contact, period / 3);
            const float phase = static_cast<float> (i % shapePeriod) / static_cast<float> (shapePeriod);
            body = (lightTop ? 0.12f : 0.18f) * amp * decay * std::sin (kPi * phase);
        }
        raw[static_cast<size_t> (i)] = bodyLp.process (pulse * amp + body + n);
    }

    for (int i = 0; i < excLength; ++i)
    {
        const float delayed = (i >= comb) ? raw[static_cast<size_t> (i - comb)] : 0.0f;
        excitation[static_cast<size_t> (i)] = raw[static_cast<size_t> (i)] - 0.80f * delayed;
    }

    if (params.humanize > 0.0f)
    {
        const float g = 1.0f + params.humanize * 0.05f * rng.bipolar();
        for (int i = 0; i < excLength; ++i)
            excitation[static_cast<size_t> (i)] *= g;
    }
}

float StringVoice::nextExcitation() noexcept
{
    if (excIndex >= excLength)
        return 0.0f;
    return excitation[static_cast<size_t> (excIndex++)];
}

float StringVoice::nextPickAttack() noexcept
{
    if (! attackOn || attackLeft <= 0 || attackLength <= 0)
        return 0.0f;
    const int i = attackLength - attackLeft;
    --attackLeft;
    const float t = static_cast<float> (i) / static_cast<float> (attackLength);
    const float rise = clamp (static_cast<float> (i) / std::max (1.0f, 0.00035f * static_cast<float> (sr)), 0.0f, 1.0f);
    const float env = rise * std::exp (-4.0f * t);
    const float noise = attackRng.bipolar();
    attackLp += attackLpCoeff * (noise - attackLp);
    attackHp += attackHpCoeff * (attackLp - attackHp);
    return (attackLp - attackHp) * env * attackGain;
}

void StringVoice::pluck (const PluckParams& params)
{
    if (active)
    {
        // A new pick replaces most of the old vibration so chord changes stay clear.
        const float keep = 0.06f;
        for (float& s : delay)
            s *= keep;
        for (float& s : bridge.delay)
            s *= keep;
        for (float& s : neck.delay)
            s *= keep;
        lossState *= keep;
        energyState *= keep;
    }
    else
    {
        std::fill (delay.begin(), delay.end(), 0.0f);
        std::fill (bridge.delay.begin(), bridge.delay.end(), 0.0f);
        std::fill (neck.delay.begin(), neck.delay.end(), 0.0f);
        lossState = 0;
        energyState = 0;
    }

    configureLoop (params);
    injectExcitation (params);

    attackOn = params.pickAttack;
    attackRng = Rng ((params.seed ? params.seed : 1u) ^ 0x51ed270bu);
    const float hard = clamp (params.hardness, 0.0f, 1.0f);
    const float vel = clamp (params.velocity, 0.02f, 1.0f);
    const float attackMs = 3.4f + 1.6f * attackRng.uni();
    attackLength = std::max (8, static_cast<int> (attackMs * 0.001 * sr));
    attackLeft = attackOn ? attackLength : 0;
    attackGain = attackOn ? (0.028f + 0.022f * hard) * (0.55f + 0.45f * vel) * (0.82f + 0.30f * attackRng.uni()) : 0.0f;
    const float attackHz = 4200.0f + 1400.0f * hard + (stringIndex >= 3 ? 600.0f : 0.0f);
    attackLpCoeff = clamp (1.0f - std::exp (-2.0f * kPi * attackHz / static_cast<float> (sr)), 0.05f, 0.95f);
    attackHpCoeff = clamp (1.0f - std::exp (-2.0f * kPi * (1400.0f + 400.0f * hard) / static_cast<float> (sr)), 0.02f, 0.6f);
    attackHp = 0.0f;
    attackLp = 0.0f;

    dispZ.fill (0.0f);
    apZ = 0;
    bridge.apZ = 0;
    neck.apZ = 0;
    dcX = dcY = 0;
    releasing = false;
    releaseDamp = 1.0f;
    releaseCoeff = 1.0f;
    active = true;
    samplesSounding = 0;
    twoStage = 0.0f;
}

void StringVoice::release (float seconds)
{
    if (! active)
        return;
    releasing = true;
    const float samples = std::max (8.0f, std::max (0.04f, seconds) * static_cast<float> (sr));
    releaseCoeff = std::pow (0.001f, 1.0f / samples);
}

void StringVoice::damp (float seconds)
{
    release (seconds);
}

void StringVoice::retuneFundamental() noexcept
{
    const float target = static_cast<float> (sr) / std::max (20.0f, freqHz);
    delaySamples = clamp (delaySamples + (target - loopPhaseDelay (freqHz)), 3.0f, static_cast<float> (delaySize - 8));
}

void StringVoice::setFrequency (float hz)
{
    const float next = clamp (hz, 27.0f, static_cast<float> (sr) * 0.2f);
    if (! active)
    {
        freqHz = next;
        return;
    }
    if (std::abs (next - freqHz) < 0.01f)
        return;
    const float ratio = freqHz / next;
    freqHz = next;
    delaySamples = clamp (delaySamples * ratio, 3.0f, static_cast<float> (delaySize - 8));
    const float periodSamples = static_cast<float> (sr) / freqHz;
    const float bridgePos = 0.078f + 0.0035f * static_cast<float> (stringIndex);
    const float neckPos = 0.205f + 0.006f * static_cast<float> (stringIndex);
    bridge.delaySamples = clamp (2.0f * bridgePos * periodSamples, 1.5f, periodSamples * 0.45f);
    neck.delaySamples = clamp (2.0f * neckPos * periodSamples, 2.0f, periodSamples * 0.48f);
    applyDecay();
    retuneFundamental();
}

float StringVoice::processDispersion (float x) noexcept
{
    for (int i = 0; i < kDispersionStages; ++i)
    {
        const float a = dispA[static_cast<size_t> (i)];
        const float y = a * x + dispZ[static_cast<size_t> (i)];
        dispZ[static_cast<size_t> (i)] = x - a * y;
        x = y;
    }
    return x;
}

float StringVoice::processLoss (float x) noexcept
{
    lossState += lossCoeff * (x - lossState);
    return lossState;
}

float StringVoice::processPickup (float x, PickupId which) noexcept
{
    PickupPath& path = which == PickupId::NeckWideSingleCoil ? neck : bridge;
    path.delay[static_cast<size_t> (path.write)] = x;
    const float d = clamp (path.delaySamples, 1.2f, static_cast<float> (delaySize - 4));
    const int i = static_cast<int> (d);
    const float frac = d - static_cast<float> (i);
    auto at = [&] (int behind) noexcept
    {
        int idx = path.write - behind;
        while (idx < 0)
            idx += delaySize;
        return path.delay[static_cast<size_t> (idx)];
    };
    float delayed = lagrange3 (at (i - 1), at (i), at (i + 1), at (i + 2), frac);
    if (++path.write >= delaySize)
        path.write = 0;

    const float a = which == PickupId::NeckWideSingleCoil ? -0.18f : -0.25f;
    const float y = a * delayed + path.apZ;
    path.apZ = delayed - a * y;
    delayed = y;

    float comb = x - (which == PickupId::NeckWideSingleCoil ? 0.74f : 0.90f) * delayed;
    comb = path.lowShelf.process (comb);
    comb = path.presence.process (comb);
    comb = path.resonance.process (comb);
    comb = path.air.process (comb);
    return comb;
}

float StringVoice::process()
{
    if (! active)
        return 0.0f;

    float wave = readDelay (delaySamples);
    {
        const float y = apA * wave + apZ;
        apZ = wave - apA * y;
        wave = y;
    }

    wave = processDispersion (wave);
    wave = processLoss (wave);

    // Early decay is a little faster, then the fundamental settles into a long tail.
    twoStage += (1.0f - twoStage) * (1.0f - std::exp (-1.0f / (0.18f * static_cast<float> (sr))));
    const float early = 0.99915f + 0.00075f * twoStage;
    float g = loopGainTarget * early;

    if (releasing)
    {
        releaseDamp *= releaseCoeff;
        g *= releaseDamp;
    }

    wave *= g;
    wave = flushDenorm (wave);

    const float exc = nextExcitation();
    writeDelay (wave + exc);

    float out = 0.0f;
    if (pickup == PickupId::NeckWideSingleCoil)
        out = processPickup (wave + exc, PickupId::NeckWideSingleCoil) * 0.92f;
    else if (pickup == PickupId::BothPickups)
    {
        const float b = processPickup (wave + exc, PickupId::BridgeHighOutput);
        const float n = processPickup (wave + exc, PickupId::NeckWideSingleCoil);
        out = 0.58f * b + 0.50f * n;
    }
    else
        out = processPickup (wave + exc, PickupId::BridgeHighOutput) * 1.08f;

    out += nextPickAttack();

    const float dc = out - dcX + 0.995f * dcY;
    dcX = out;
    dcY = dc;
    out = dc;

    energyState = 0.995f * energyState + 0.005f * std::abs (out);
    ++samplesSounding;

    if (releasing && releaseDamp < 0.0008f)
    {
        active = false;
        midi = -1;
    }
    else if (! releasing && samplesSounding > static_cast<int> (sr * 0.08) && energyState < 1.0e-5f && excIndex >= excLength)
    {
        active = false;
        midi = -1;
    }

    if (! std::isfinite (out))
    {
        reset();
        return 0.0f;
    }
    return out;
}

} // namespace anthem
