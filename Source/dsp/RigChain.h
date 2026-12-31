#pragma once

#include "DspUtil.h"
#include "StringVoice.h"

#include <array>
#include <vector>

namespace anthem
{

struct RigParams
{
    PickupId pickup = PickupId::BridgeHighOutput;
    float inputTrimDb = 0.0f;
    float wah = 0.46f;          // parked wah position
    float wahMix = 0.72f;
    float bass = 0.52f;
    float mid = 0.58f;
    float treble = 0.46f;
    float delayTime = 0.38f;    // 0..1 mapped to tape time
    float delayFeedback = 0.28f;
    float delayMix = 0.26f;
    float ampGain = 0.62f;
    float ampMaster = 0.50f;
    float soak = 0.58f;         // higher = more attenuation, more preamp character
    float cab = 1.0f;
    bool diMode = false;
    bool doubleOn = false;
    float doubleMix = 0.35f;
    float doubleWidth = 0.70f;
    float doubleTime = 0.40f;
    float doubleDetune = 0.30f;
    std::array<float, 7> eqDb {};
    bool limiterOn = true;
    float outputTrimDb = 0.0f;
};

class RigChain
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const RigParams& params);
    void process (float* left, float* right, int numSamples);

    float inputPeak() const noexcept { return inPeak; }
    float outputPeak() const noexcept { return outPeak; }

private:
    void updateFilters();
    float processWah (float x, int ch) noexcept;
    float processTone (float x, int ch) noexcept;
    float processAmp (float x, int ch) noexcept;
    float processCab (float x, int ch) noexcept;
    float readDelay (int ch, float delaySamples) const noexcept;

    double sr = 48000.0;
    RigParams params;

    Biquad wahBp[2];
    Biquad wahPeak[2];
    Biquad toneBass[2];
    Biquad toneMid[2];
    Biquad toneTreble[2];
    Biquad ampHp[2];
    Biquad ampMid[2];
    Biquad ampRound[2];
    Biquad cabHp[2];
    Biquad cabBody[2];
    Biquad cabPresence[2];
    Biquad cabLp[2];
    Biquad eq[2][7];
    OnePole delayLp[2];
    OnePole delayHp[2];

    std::vector<float> delayBuf[2];
    std::vector<float> dblBuf[2];
    int dblWrite[2] { 0, 0 };
    int dblSize = 0;
    float dblPhase = 0.0f;
    int delayWrite[2] { 0, 0 };
    int delaySize = 0;
    float wowPhase = 0.0f;
    float flutterPhase = 0.0f;

    float limGain = 1.0f;
    float compEnv = 0.0f;
    float compGain = 1.0f;
    float inPeak = 0.0f;
    float outPeak = 0.0f;
    float dcX[2] { 0, 0 };
    float dcY[2] { 0, 0 };
};

} // namespace anthem
