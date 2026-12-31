#include "GuitarEngine.h"

#include <cmath>

namespace anthem
{
namespace
{
// Light hybrid set: flexible top strings, fuller bass strings.
constexpr float kOpenB[6] = { 0.000150f, 0.000128f, 0.000058f, 0.000028f, 0.000018f, 0.000012f };

float inharmonicityFor (int stringIndex, int fret) noexcept
{
    const float base = kOpenB[std::min (std::max (stringIndex, 0), 5)];
    const float fretScale = std::pow (2.0f, static_cast<float> (fret) / 6.0f);
    return base * fretScale;
}

constexpr float kLayerDetune[4] = { 0.0f, -1.0f, 0.82f, -0.46f };
constexpr float kLayerDelayMs[4] = { 0.0f, 7.5f, 11.0f, 16.5f };
constexpr float kLayerPan[4] = { -0.22f, -0.92f, 0.88f, 0.28f };
} // namespace

void GuitarEngine::prepare (double sampleRate)
{
    sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
    for (auto& layer : layers)
        for (auto& slot : layer.strings)
            slot.voice.prepare (sr);
    reset();
}

void GuitarEngine::reset()
{
    for (auto& layer : layers)
    {
        for (auto& slot : layer.strings)
        {
            slot.voice.reset();
            slot.midi = -1;
            slot.held = false;
            slot.sounding = false;
        }
    }
    pendingCount = 0;
    chordCount = 0;
    chordWait = 0;
    chordOpen = false;
    keyDown.fill (false);
    noteString.fill (-1);
    vibratoPhase = 0.0f;
    vibratoAge = 0.0f;
    bodyL = 0.0f;
    bodyR = 0.0f;
}

void GuitarEngine::setParams (const GuitarParams& next)
{
    const bool pickupChanged = next.pickup != params.pickup;
    params = next;
    params.pickPosition = clamp (params.pickPosition, 0.05f, 0.32f);
    params.pickHardness = clamp (params.pickHardness, 0.0f, 1.0f);
    params.humanize = clamp (params.humanize, 0.0f, 1.0f);
    params.strum = clamp (params.strum, 0.0f, 1.0f);
    params.width = clamp (params.width, 0.0f, 1.0f);
    params.detune = clamp (params.detune, 0.0f, 1.0f);
    params.sustain = clamp (params.sustain, 0.0f, 1.0f);
    params.release = clamp (params.release, 0.0f, 1.0f);
    params.modWheel = clamp (params.modWheel, 0.0f, 1.0f);
    params.pitchBendSemis = clamp (params.pitchBendSemis, -2.0f, 2.0f);
    params.vibAmount = clamp (params.vibAmount, 0.0f, 1.0f);
    params.vibSpeed = clamp (params.vibSpeed, 0.0f, 1.0f);
    params.vibDelay = clamp (params.vibDelay, 0.0f, 1.0f);
    params.vibWheel = clamp (params.vibWheel, 0.0f, 1.0f);
    params.vibDelay = clamp (params.vibDelay, 0.0f, 1.0f);
    params.vibWheel = clamp (params.vibWheel, 0.0f, 1.0f);
    activeLayerCount = params.dryMono ? 1 : kLayers;
    if (pickupChanged)
    {
        // Pickup changes take effect on the next pluck. Sounding notes keep their current voice
        // until the next chord so a switch does not click.
    }
    updateSoundingPitch();
}

void GuitarEngine::setPitchBend (float semis)
{
    params.pitchBendSemis = clamp (semis, -2.0f, 2.0f);
    updateSoundingPitch();
}

void GuitarEngine::setModWheel (float value01)
{
    params.modWheel = clamp (value01, 0.0f, 1.0f);
}

void GuitarEngine::setSustainPedal (bool down)
{
    const bool was = params.sustainPedal;
    params.sustainPedal = down;
    if (was && ! down)
    {
        const float rel = 0.10f + 0.28f * params.release;
        for (int midi = 0; midi < 128; ++midi)
        {
            if (! keyDown[static_cast<size_t> (midi)] && noteString[static_cast<size_t> (midi)] >= 0)
            {
                const int stringIndex = noteString[static_cast<size_t> (midi)];
                for (int layer = 0; layer < kLayers; ++layer)
                    releaseString (layer, stringIndex, rel);
                noteString[static_cast<size_t> (midi)] = -1;
            }
        }
    }
}

int GuitarEngine::foldMidi (int midi) const
{
    int note = midi;
    while (note < 40)
        note += 12;
    while (note > 86)
        note -= 12;
    if (note < 40)
        note = 40;
    if (note > 86)
        note = 86;
    return note;
}

int GuitarEngine::chooseString (int midi, const std::array<bool, kStrings>& used) const
{
    int best = -1;
    int bestFret = 99;
    for (int s = 0; s < kStrings; ++s)
    {
        if (used[static_cast<size_t> (s)])
            continue;
        const int fret = midi - kOpenMidi[s];
        if (fret < 0 || fret > 22)
            continue;
        // Prefer the lowest playable fret, then the lower string, which is how
        // open and barre chords usually sit.
        if (fret < bestFret || (fret == bestFret && (best < 0 || s < best)))
        {
            bestFret = fret;
            best = s;
        }
    }
    if (best >= 0)
        return best;

    int nearest = -1;
    int nearestDist = 999;
    for (int s = 0; s < kStrings; ++s)
    {
        if (used[static_cast<size_t> (s)])
            continue;
        const int dist = std::abs (midi - kOpenMidi[s]);
        if (dist < nearestDist)
        {
            nearestDist = dist;
            nearest = s;
        }
    }
    return nearest;
}

float GuitarEngine::currentHz (int midi) const
{
    const float delaySec = params.vibDelay * 1.5f;
    float env = 1.0f;
    if (delaySec > 0.001f)
        env = clamp ((vibratoAge - delaySec) / 0.18f, 0.0f, 1.0f);
    const float depth = (params.vibAmount * 0.70f + params.modWheel * params.vibWheel * 0.22f) * env;
    const float vib = depth * std::sin (2.0f * 3.14159265f * vibratoPhase);
    const float semis = params.pitchBendSemis + vib;
    return midiHz (midi) * std::pow (2.0f, semis / 12.0f);
}

void GuitarEngine::updateSoundingPitch()
{
    for (int layer = 0; layer < kLayers; ++layer)
    {
        const float cents = params.dryMono ? 0.0f : (kLayerDetune[layer] * params.detune * 11.0f);
        const float detuneRatio = std::pow (2.0f, cents / 1200.0f);
        for (auto& slot : layers[static_cast<size_t> (layer)].strings)
        {
            if (slot.voice.isActive() && slot.midi >= 0)
                slot.voice.setFrequency (currentHz (slot.midi) * detuneRatio);
        }
    }
}

void GuitarEngine::assignChordStrings (std::array<int, kMaxChord>& assigned) const
{
    assigned.fill (-1);
    if (chordCount <= 0)
        return;

    if (chordCount == 1)
    {
        std::array<bool, kStrings> used {};
        assigned[0] = chooseString (chord[0].midi, used);
        return;
    }

    // Prefer a guitar shape: notes rise across neighbouring strings, with a
    // compact fret span. Lowest-fret greed puts close triads on the wrong strings.
    float bestCost = 1.0e9f;
    std::array<int, kMaxChord> best {};
    best.fill (-1);

    std::array<int, kMaxChord> trial {};
    trial.fill (-1);

    struct Search
    {
        const GuitarEngine* self;
        float& bestCost;
        std::array<int, kMaxChord>& best;
        std::array<int, kMaxChord>& trial;

        void run (int index, int minString, int fretLo, int fretHi)
        {
            if (index >= self->chordCount)
            {
                float cost = static_cast<float> (fretHi - fretLo) * 3.0f;
                for (int i = 0; i < self->chordCount; ++i)
                {
                    const int stringIndex = trial[static_cast<size_t> (i)];
                    const int fret = self->chord[static_cast<size_t> (i)].midi - kOpenMidi[stringIndex];
                    cost += static_cast<float> (fret);
                    if (i > 0 && stringIndex != trial[static_cast<size_t> (i - 1)] + 1)
                        cost += 5.0f;
                }
                if (cost < bestCost)
                {
                    bestCost = cost;
                    best = trial;
                }
                return;
            }

            const int midi = self->chord[static_cast<size_t> (index)].midi;
            for (int s = minString; s < kStrings; ++s)
            {
                const int fret = midi - kOpenMidi[s];
                if (fret < 0 || fret > 17)
                    continue;
                trial[static_cast<size_t> (index)] = s;
                const int nextLo = index == 0 ? fret : std::min (fretLo, fret);
                const int nextHi = index == 0 ? fret : std::max (fretHi, fret);
                run (index + 1, s + 1, nextLo, nextHi);
            }
        }
    };

    Search search { this, bestCost, best, trial };
    search.run (0, 0, 0, 0);

    if (bestCost < 1.0e8f)
    {
        assigned = best;
        return;
    }

    std::array<bool, kStrings> used {};
    for (int i = 0; i < chordCount; ++i)
    {
        assigned[static_cast<size_t> (i)] = chooseString (chord[static_cast<size_t> (i)].midi, used);
        if (assigned[static_cast<size_t> (i)] >= 0)
            used[static_cast<size_t> (assigned[static_cast<size_t> (i)])] = true;
    }
}

PluckParams GuitarEngine::makePluck (int layer, int stringIndex, int midi, int velocity, uint32_t seed) const
{
    const int fret = std::max (0, midi - kOpenMidi[stringIndex]);
    const float cents = params.dryMono ? 0.0f : (kLayerDetune[layer] * params.detune * 11.0f);
    PluckParams p;
    p.frequencyHz = currentHz (midi) * std::pow (2.0f, cents / 1200.0f);
    p.inharmonicityB = inharmonicityFor (stringIndex, fret);
    // Dry decay is fitted to the DI references at the default sustain setting.
    // Higher Sustain lengthens the ring for the full-effects presets.
    const bool neck = params.pickup == PickupId::NeckWideSingleCoil;
    constexpr float kBridgeT60[6] = { 4.3f, 6.2f, 6.4f, 6.0f, 6.2f, 6.0f };
    constexpr float kNeckT60[6] = { 18.0f, 16.5f, 18.5f, 11.0f, 11.5f, 10.0f };
    // Full-effects presets sit above the dry reference sustain and ring longer.
    const float sustainScale = std::pow (2.0f, (params.sustain - 0.72f) * 2.4f);
    const float baseT60 = neck ? kNeckT60[stringIndex] : kBridgeT60[stringIndex];
    p.t60Low = baseT60 * sustainScale * (1.0f - 0.012f * static_cast<float> (fret));
    // Highs fall faster than the fundamental, but they stay audible through the first second.
    // Keep upper partials alive longer so the dry tail does not go dull after the first half second.
    p.t60High = p.t60Low * (neck ? 0.98f : (stringIndex >= 4 ? 0.97f : 0.93f));
    p.pickPosition = params.pickPosition + (neck ? 0.03f : 0.0f);
    const float v = clamp (static_cast<float> (velocity) / 127.0f, 0.02f, 1.0f);
    p.velocity = 0.20f + 0.80f * std::pow (v, 0.88f);
    p.hardness = params.pickHardness;
    p.humanize = params.humanize;
    p.pickAttack = params.pickAttack;
    p.stringIndex = stringIndex;
    p.fret = fret;
    p.seed = seed;
    p.pickup = params.pickup;

    Rng local (seed ^ 0xA5A5u);
    const float amount = 0.30f + 0.70f * params.humanize;
    p.pickPosition = clamp (p.pickPosition + amount * 0.010f * local.bipolar(), 0.06f, 0.30f);
    p.hardness = clamp (p.hardness + amount * 0.030f * local.bipolar(), 0.0f, 1.0f);
    p.velocity = clamp (p.velocity * (1.0f + amount * 0.040f * local.bipolar()), 0.05f, 1.0f);
    p.t60Low *= 1.0f + amount * 0.030f * local.bipolar();
    p.t60High *= 1.0f + amount * 0.035f * local.bipolar();
    return p;
}

void GuitarEngine::queuePending (int samples, int midi, int velocity, int layer, int stringIndex, bool off)
{
    if (pendingCount >= kMaxPending)
        return;
    pending[static_cast<size_t> (pendingCount++)] = {
        std::max (0, samples), midi, velocity, layer, stringIndex, off
    };
}

void GuitarEngine::startString (int layer, int stringIndex, int midi, int velocity)
{
    auto& slot = layers[static_cast<size_t> (layer)].strings[static_cast<size_t> (stringIndex)];
    const uint32_t seed = noteCounter * 747796405u
        + static_cast<uint32_t> (midi * 17 + velocity + layer * 31 + stringIndex * 13);
    auto pluck = makePluck (layer, stringIndex, midi, velocity, seed);
    slot.voice.setMidiNote (midi);
    slot.voice.pluck (pluck);
    slot.midi = midi;
    slot.held = true;
    slot.sounding = true;
}

void GuitarEngine::releaseString (int layer, int stringIndex, float seconds)
{
    auto& slot = layers[static_cast<size_t> (layer)].strings[static_cast<size_t> (stringIndex)];
    if (slot.voice.isActive())
        slot.voice.release (seconds);
    slot.held = false;
}

void GuitarEngine::dampUnused (const std::array<bool, kStrings>& used)
{
    // Chord changes stay clear: strings that are not in the new shape are damped
    // faster than a normal key release, without a hard mute.
    const float dampSec = 0.045f + 0.040f * params.release;
    for (int layer = 0; layer < kLayers; ++layer)
    {
        for (int s = 0; s < kStrings; ++s)
        {
            auto& slot = layers[static_cast<size_t> (layer)].strings[static_cast<size_t> (s)];
            if (! used[static_cast<size_t> (s)] && slot.voice.isActive())
            {
                slot.voice.damp (dampSec);
                slot.held = false;
                if (slot.midi >= 0 && slot.midi < 128)
                    noteString[static_cast<size_t> (slot.midi)] = -1;
                slot.midi = -1;
            }
        }
    }
}

void GuitarEngine::collectNote (int midi, int velocity)
{
    const int folded = foldMidi (midi);
    keyDown[static_cast<size_t> (folded)] = true;
    if (chordCount < kMaxChord)
        chord[static_cast<size_t> (chordCount++)] = { folded, velocity };

    // Gather notes that arrive together, then strum them as one gesture.
    const int window = static_cast<int> ((0.006 + 0.010 * params.strum) * sr);
    if (! chordOpen)
    {
        chordOpen = true;
        chordWait = std::max (1, window);
    }
}

void GuitarEngine::assignChord()
{
    if (chordCount <= 0)
        return;

    // Sort low to high for a natural downstroke.
    for (int i = 0; i < chordCount; ++i)
        for (int j = i + 1; j < chordCount; ++j)
            if (chord[static_cast<size_t> (j)].midi < chord[static_cast<size_t> (i)].midi)
                std::swap (chord[static_cast<size_t> (i)], chord[static_cast<size_t> (j)]);

    std::array<bool, kStrings> used {};
    std::array<int, kMaxChord> assigned {};
    assignChordStrings (assigned);
    for (int i = 0; i < chordCount; ++i)
        if (assigned[static_cast<size_t> (i)] >= 0)
            used[static_cast<size_t> (assigned[static_cast<size_t> (i)])] = true;

    if (chordCount >= 2)
        dampUnused (used);

    const float strumMs = params.strum <= 0.001f ? 0.0f : (4.0f + 38.0f * params.strum);
    const int layersNow = activeLayerCount;
    int playable = 0;
    for (int i = 0; i < chordCount; ++i)
        if (assigned[static_cast<size_t> (i)] >= 0)
            ++playable;

    int order = 0;
    for (int i = 0; i < chordCount; ++i)
    {
        const int stringIndex = assigned[static_cast<size_t> (i)];
        if (stringIndex < 0)
            continue;
        const int midi = chord[static_cast<size_t> (i)].midi;
        const int velocity = chord[static_cast<size_t> (i)].velocity;
        noteString[static_cast<size_t> (midi)] = stringIndex;
        const float spread = playable <= 1 ? 0.0f : strumMs * static_cast<float> (order) / static_cast<float> (playable - 1);
        ++order;
        const bool alreadyUp = ! keyDown[static_cast<size_t> (midi)] && ! params.sustainPedal;
        for (int layer = 0; layer < layersNow; ++layer)
        {
            float delayMs = spread;
            if (! params.dryMono)
            {
                delayMs += kLayerDelayMs[layer] * (0.35f + 0.65f * params.width);
                delayMs += params.humanize * 2.4f * rng.uni();
            }
            const int delay = static_cast<int> (delayMs * 0.001 * sr);
            if (delay <= 0)
                startString (layer, stringIndex, midi, velocity);
            else
                queuePending (delay, midi, velocity, layer, stringIndex, false);
            if (alreadyUp)
                queuePending (delay + static_cast<int> (0.04 * sr), midi, velocity, layer, stringIndex, true);
        }
        if (alreadyUp)
            noteString[static_cast<size_t> (midi)] = -1;
    }

    ++noteCounter;
    chordCount = 0;
    chordOpen = false;
    chordWait = 0;
    vibratoAge = 0.0f;
}

void GuitarEngine::flushChord()
{
    if (chordOpen)
        assignChord();
}

void GuitarEngine::noteOn (int midi, int velocity)
{
    if (velocity <= 0)
    {
        noteOff (midi);
        return;
    }
    collectNote (midi, velocity);
}

void GuitarEngine::noteOff (int midi)
{
    const int folded = foldMidi (midi);
    keyDown[static_cast<size_t> (folded)] = false;
    if (params.sustainPedal)
        return;

    const int stringIndex = noteString[static_cast<size_t> (folded)];
    if (stringIndex < 0)
        return;
    const float rel = 0.09f + 0.26f * params.release;
    for (int layer = 0; layer < kLayers; ++layer)
        releaseString (layer, stringIndex, rel);
    noteString[static_cast<size_t> (folded)] = -1;
}

void GuitarEngine::allNotesOff()
{
    flushChord();
    for (int layer = 0; layer < kLayers; ++layer)
        for (int s = 0; s < kStrings; ++s)
            releaseString (layer, s, 0.05f);
    pendingCount = 0;
    keyDown.fill (false);
    noteString.fill (-1);
}

void GuitarEngine::process (float* left, float* right, int numSamples)
{
    const int layersNow = activeLayerCount;
    for (int i = 0; i < numSamples; ++i)
    {
        if (chordOpen)
        {
            if (--chordWait <= 0)
                assignChord();
        }

        for (int p = 0; p < pendingCount;)
        {
            auto& ev = pending[static_cast<size_t> (p)];
            if (--ev.samples <= 0)
            {
                if (ev.off)
                    releaseString (ev.layer, ev.stringIndex, 0.12f);
                else
                    startString (ev.layer, ev.stringIndex, ev.midi, ev.velocity);
                pending[static_cast<size_t> (p)] = pending[static_cast<size_t> (pendingCount - 1)];
                --pendingCount;
            }
            else
            {
                ++p;
            }
        }

        const float vibHz = 3.0f + 5.0f * params.vibSpeed;
        vibratoPhase += vibHz / static_cast<float> (sr);
        if (vibratoPhase >= 1.0f)
            vibratoPhase -= 1.0f;
        vibratoAge += 1.0f / static_cast<float> (sr);
        if ((i & 15) == 0)
            updateSoundingPitch();

        float mixL = 0.0f;
        float mixR = 0.0f;
        for (int layer = 0; layer < layersNow; ++layer)
        {
            float mono = 0.0f;
            for (int s = 0; s < kStrings; ++s)
            {
                // Wound strings speak a little louder so chord fundamentals stay present.
                const float stringGain = s <= 1 ? 1.55f : (s == 2 ? 1.22f : (s >= 4 ? 0.88f : 1.0f));
                mono += stringGain * layers[static_cast<size_t> (layer)].strings[static_cast<size_t> (s)].voice.process();
            }

            float pan = 0.0f;
            if (! params.dryMono)
                pan = kLayerPan[layer] * params.width;
            const float angle = (pan + 1.0f) * 0.25f * 3.14159265f;
            const float gL = std::cos (angle);
            const float gR = std::sin (angle);
            const float layerGain = params.dryMono ? 1.0f : (layer == 0 ? 0.78f : 0.62f);
            mixL += mono * gL * layerGain;
            mixR += mono * gR * layerGain;
        }

        const float outGain = params.pickup == PickupId::NeckWideSingleCoil ? 0.20f
            : (params.pickup == PickupId::BothPickups ? 0.17f : 0.19f);
        // Keep chord fundamentals audible. The bridge model otherwise lets upper partials dominate.
        float dryL = mixL * outGain;
        float dryR = mixR * outGain;
        bodyL += 0.045f * (dryL - bodyL);
        bodyR += 0.045f * (dryR - bodyR);
        left[i] = dryL + 0.28f * bodyL;
        if (right != nullptr)
            right[i] = dryR + 0.28f * bodyR;
    }
}

int GuitarEngine::activeStrings() const
{
    int n = 0;
    for (const auto& slot : layers[0].strings)
        if (slot.voice.isActive())
            ++n;
    return n;
}

} // namespace anthem
