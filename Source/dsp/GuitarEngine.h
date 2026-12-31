#pragma once

#include "StringVoice.h"

#include <array>
#include <cstdint>

namespace anthem
{

struct GuitarParams
{
    PickupId pickup = PickupId::BridgeHighOutput;
    float pickPosition = 0.14f;
    float pickHardness = 0.58f;
    float humanize = 0.22f;
    float strum = 0.42f;      // 0 instant .. 1 slow strum
    float width = 0.78f;
    float detune = 0.38f;     // 0..1
    float sustain = 0.72f;    // length of ringing while held
    float release = 0.45f;    // natural release time
    bool pickAttack = true;
    bool dryMono = false;     // Dry DI: one unlayered guitar
    float pitchBendSemis = 0.0f;
    float modWheel = 0.0f;
    bool sustainPedal = false;
    float vibAmount = 0.0f;   // always-on depth, 0..1
    float vibSpeed = 0.48f;   // 0..1 maps to about 3..8 Hz
    float vibDelay = 0.0f;    // 0..1 maps to 0..1.5 s
    float vibWheel = 1.0f;    // how much the mod wheel adds
};

class GuitarEngine
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const GuitarParams& params);
    void noteOn (int midi, int velocity);
    void noteOff (int midi);
    void allNotesOff();
    void setPitchBend (float semis);
    void setModWheel (float value01);
    void setSustainPedal (bool down);
    void process (float* left, float* right, int numSamples);

    int activeStrings() const;
    static constexpr int kOpenMidi[6] = { 40, 45, 50, 55, 59, 64 };

private:
    static constexpr int kLayers = 4;
    static constexpr int kStrings = 6;
    static constexpr int kMaxPending = 24;
    static constexpr int kMaxChord = 8;

    struct StringSlot
    {
        StringVoice voice;
        int midi = -1;
        bool held = false;
        bool sounding = false;
    };

    struct Layer
    {
        std::array<StringSlot, kStrings> strings;
        float pan = 0.0f;
        float detuneCents = 0.0f;
        int delaySamples = 0;
    };

    struct PendingNote
    {
        int samples = 0;
        int midi = 0;
        int velocity = 0;
        int layer = 0;
        int stringIndex = 0;
        bool off = false;
    };

    struct ChordNote
    {
        int midi = 0;
        int velocity = 0;
    };

    void collectNote (int midi, int velocity);
    void flushChord();
    void assignChord();
    int chooseString (int midi, const std::array<bool, kStrings>& used) const;
    void assignChordStrings (std::array<int, kMaxChord>& assigned) const;
    int foldMidi (int midi) const;
    void startString (int layer, int stringIndex, int midi, int velocity);
    void releaseString (int layer, int stringIndex, float seconds);
    void dampUnused (const std::array<bool, kStrings>& used);
    PluckParams makePluck (int layer, int stringIndex, int midi, int velocity, uint32_t seed) const;
    float currentHz (int midi) const;
    void updateSoundingPitch();
    void queuePending (int samples, int midi, int velocity, int layer, int stringIndex, bool off);

    double sr = 48000.0;
    GuitarParams params;
    std::array<Layer, kLayers> layers;
    std::array<PendingNote, kMaxPending> pending {};
    int pendingCount = 0;

    std::array<ChordNote, kMaxChord> chord {};
    int chordCount = 0;
    int chordWait = 0;
    bool chordOpen = false;

    std::array<bool, 128> keyDown {};
    std::array<int, 128> noteString {};
    uint32_t noteCounter = 1;
    Rng rng { 0xA17E4E11u };
    float vibratoPhase = 0.0f;
    float vibratoAge = 0.0f;
    float bodyL = 0.0f;
    float bodyR = 0.0f;
    int activeLayerCount = 4;
};

} // namespace anthem
