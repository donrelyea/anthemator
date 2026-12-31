#pragma once

#include "DspUtil.h"

#include <array>
#include <vector>

namespace anthem
{

enum class PickupId : int
{
    BridgeHighOutput = 0,
    NeckWideSingleCoil,
    BothPickups,
    Count
};

struct PluckParams
{
    float frequencyHz = 82.41f;
    float inharmonicityB = 0.00012f;
    float t60Low = 9.0f;
    float t60High = 3.2f;
    float pickPosition = 0.13f;
    float velocity = 0.8f;
    float hardness = 0.62f;
    float humanize = 0.0f;
    uint32_t seed = 1;
    PickupId pickup = PickupId::BridgeHighOutput;
    bool pickAttack = true;
    int stringIndex = 0;
    int fret = 0;
};

// Digital waveguide of one picked steel string, observed by a magnetic pickup.
class StringVoice
{
public:
    void prepare (double sampleRate);
    void reset();
    void pluck (const PluckParams& params);
    void release (float seconds);
    void damp (float seconds);
    void setFrequency (float hz);
    float process();
    bool isActive() const noexcept { return active; }
    float energy() const noexcept { return energyState; }
    int midiNote() const noexcept { return midi; }
    void setMidiNote (int n) noexcept { midi = n; }

private:
    static constexpr int kDispersionStages = 6;
    static constexpr int kMaxDelay = 8192;

    float readDelay (float delaySamples) const noexcept;
    void writeDelay (float x) noexcept;
    float processDispersion (float x) noexcept;
    float processLoss (float x) noexcept;
    float processPickup (float x, PickupId pickup) noexcept;
    void configureLoop (const PluckParams& params);
    void designDispersion (float f0, float B);
    float loopPhaseDelay (float freq) const noexcept;
    float allpassPhaseDelay (float coeff, float freq) const noexcept;
    void injectExcitation (const PluckParams& params);
    float nextExcitation() noexcept;
    float nextPickAttack() noexcept;
    void retuneFundamental() noexcept;
    void applyDecay() noexcept;

    double sr = 48000.0;
    std::vector<float> delay;
    int writePos = 0;
    int delaySize = 0;

    float delaySamples = 100.0f;
    float apZ = 0.0f;
    float apA = 0.0f;

    std::array<float, kDispersionStages> dispA {};
    std::array<float, kDispersionStages> dispZ {};

    float lossState = 0.0f;
    float lossCoeff = 0.35f;
    float loopGain = 0.999f;
    float loopGainTarget = 0.999f;
    float baseT60Low = 9.0f;
    float baseT60High = 3.2f;

    struct PickupPath
    {
        std::vector<float> delay;
        int write = 0;
        float delaySamples = 8.0f;
        float apZ = 0.0f;
        Biquad resonance;
        Biquad presence;
        Biquad lowShelf;
        OnePole air;
    };

    PickupPath bridge;
    PickupPath neck;
    PickupId pickup = PickupId::BridgeHighOutput;
    int stringIndex = 0;

    std::vector<float> excitation;
    int excIndex = 0;
    int excLength = 0;

    bool attackOn = false;
    int attackLeft = 0;
    int attackLength = 0;
    float attackGain = 0.0f;
    float attackLp = 0.0f;
    float attackHp = 0.0f;
    float attackLpCoeff = 0.2f;
    float attackHpCoeff = 0.08f;
    Rng attackRng;

    float dcX = 0, dcY = 0;
    float energyState = 0;
    float releaseDamp = 1.0f;
    float releaseCoeff = 1.0f;
    bool releasing = false;
    bool active = false;
    int midi = -1;
    int samplesSounding = 0;
    float twoStage = 0.0f;
    float freqHz = 82.41f;
    float tunedHz = 82.41f;
    Rng rng;
};

} // namespace anthem
