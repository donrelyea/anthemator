#include "Presets.h"
#include "Parameters.h"

namespace anthem
{
namespace
{
juce::File gPresetOverride;

void setFloat (juce::AudioProcessorValueTreeState& state, const juce::String& id, float value)
{
    if (auto* p = state.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void setChoice (juce::AudioProcessorValueTreeState& state, const juce::String& id, int index)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id)))
        p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (index)));
}

void setBool (juce::AudioProcessorValueTreeState& state, const juce::String& id, bool on)
{
    setFloat (state, id, on ? 1.0f : 0.0f);
}

struct Patch
{
    int pickup = 0;
    float pickPos = 0.32f;
    float hard = 0.58f;
    float human = 0.22f;
    float strum = 0.42f;
    float width = 0.78f;
    float detune = 0.38f;
    float sustain = 0.72f;
    float release = 0.45f;
    bool attack = true;
    float inTrim = 0.0f;
    float wah = 0.46f;
    float wahMix = 0.72f;
    float bass = 0.52f;
    float mid = 0.62f;
    float treble = 0.42f;
    float delayTime = 0.38f;
    float delayFb = 0.28f;
    float delayMix = 0.26f;
    float gain = 0.62f;
    float master = 0.50f;
    float soak = 0.58f;
    float cab = 1.0f;
    bool di = false;
    float eq[7] { 0, 0, 0, 0, 0, 0, 0 };
    bool lim = true;
    float outTrim = -1.0f;
    float vibAmount = 0.0f;
    float vibSpeed = 0.48f;
    float vibDelay = 0.0f;
    float vibWheel = 1.0f;
    bool doubleOn = false;
    float doubleMix = 0.35f;
    float doubleWidth = 0.70f;
    float doubleTime = 0.40f;
    float doubleDetune = 0.30f;
};
} // namespace

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets {
        { "Wide Anthem", "Chords" },
        { "Long Ring", "Chords" },
        { "Neck Single-Coil", "Guitar" },
        { "Both Pickups", "Guitar" },
        { "Dry DI Bridge", "Utility" },
        { "Dry DI Neck", "Utility" },
        { "Tight Rhythm", "Chords" },
        { "Tape Echo Wash", "Chords" },
        { "Chord Power Stack", "Chords" },
        { "Chord Neck Wash", "Chords" },
        { "Chord Open Ring", "Chords" },
        { "Chord Mid Bark", "Chords" },
        { "Chord Tape Double", "Chords" },
        { "Solo Singing Lead", "Solo" },
        { "Solo Neck Melody", "Solo" },
        { "Solo Wide Lead", "Solo" },
        { "Solo Fast Run", "Solo" },
    };
    return presets;
}

void applyFactoryPreset (juce::AudioProcessorValueTreeState& state, int index)
{
    if (index < 0 || index >= static_cast<int> (factoryPresets().size()))
        return;

    Patch p;
    switch (index)
    {
        case 0: // Wide Anthem: bridge, thick mids, wide layers
            p.pickup = 0; p.width = 0.86f; p.detune = 0.42f; p.strum = 0.40f;
            p.sustain = 0.90f; p.mid = 0.68f; p.treble = 0.38f; p.bass = 0.54f;
            p.gain = 0.64f; p.soak = 0.60f; p.wah = 0.44f; p.delayMix = 0.24f;
            p.eq[2] = 1.5f; p.eq[3] = 2.0f; p.eq[5] = -1.5f; p.eq[6] = -2.5f;
            break;
        case 1: // Long Ring
            p.pickup = 0; p.sustain = 0.96f; p.release = 0.62f; p.width = 0.80f;
            p.detune = 0.34f; p.gain = 0.70f; p.soak = 0.52f; p.delayMix = 0.32f;
            p.delayFb = 0.36f; p.mid = 0.64f; p.treble = 0.36f;
            p.eq[3] = 1.5f; p.eq[6] = -2.0f;
            break;
        case 2: // Neck Single-Coil
            p.pickup = 1; p.pickPos = 0.40f; p.hard = 0.50f; p.width = 0.70f; p.sustain = 0.88f;
            p.mid = 0.50f; p.treble = 0.58f; p.bass = 0.44f; p.gain = 0.52f;
            p.wah = 0.55f; p.delayMix = 0.20f; p.eq[4] = 1.5f; p.eq[5] = 1.0f;
            break;
        case 3: // Both Pickups
            p.pickup = 2; p.width = 0.76f; p.mid = 0.56f; p.treble = 0.48f; p.sustain = 0.88f;
            p.gain = 0.58f; p.delayMix = 0.22f;
            break;
        case 4: // Dry DI Bridge
            p.pickup = 0; p.di = true; p.width = 0.0f; p.detune = 0.0f; p.strum = 0.18f;
            p.delayMix = 0.0f; p.cab = 0.0f; p.outTrim = 0.0f; p.human = 0.08f;
            break;
        case 5: // Dry DI Neck
            p.pickup = 1; p.di = true; p.width = 0.0f; p.detune = 0.0f; p.strum = 0.18f;
            p.delayMix = 0.0f; p.cab = 0.0f; p.outTrim = 0.0f; p.human = 0.08f;
            break;
        case 6: // Tight Rhythm
            p.pickup = 0; p.strum = 0.22f; p.width = 0.55f; p.detune = 0.22f;
            p.sustain = 0.48f; p.release = 0.28f; p.gain = 0.56f; p.delayMix = 0.12f;
            p.mid = 0.60f; p.eq[0] = -1.5f;
            break;
        case 7: // Tape Echo Wash
            p.pickup = 0; p.width = 0.90f; p.detune = 0.40f; p.sustain = 0.94f;
            p.delayTime = 0.52f; p.delayFb = 0.42f; p.delayMix = 0.40f;
            p.gain = 0.60f; p.mid = 0.60f; p.treble = 0.36f;
            p.eq[6] = -2.0f;
            break;
        case 8: // Chord Power Stack: tighter bridge chords, short strum, focused mids
            p.pickup = 0; p.pickPos = 0.28f; p.hard = 0.66f; p.human = 0.16f;
            p.strum = 0.16f; p.width = 0.58f; p.detune = 0.24f;
            p.sustain = 0.68f; p.release = 0.30f;
            p.wah = 0.42f; p.wahMix = 0.70f; p.bass = 0.56f; p.mid = 0.70f; p.treble = 0.40f;
            p.delayTime = 0.28f; p.delayFb = 0.16f; p.delayMix = 0.10f;
            p.gain = 0.66f; p.master = 0.50f; p.soak = 0.54f;
            p.eq[0] = -1.0f; p.eq[2] = 1.0f; p.eq[3] = 2.0f; p.eq[4] = 1.0f; p.eq[6] = -1.5f;
            break;
        case 9: // Chord Neck Wash: neck pickup, slower strum, tape and a light doubler
            p.pickup = 1; p.pickPos = 0.42f; p.hard = 0.46f; p.human = 0.26f;
            p.strum = 0.50f; p.width = 0.82f; p.detune = 0.34f;
            p.sustain = 0.92f; p.release = 0.58f;
            p.wah = 0.56f; p.wahMix = 0.62f; p.bass = 0.42f; p.mid = 0.48f; p.treble = 0.56f;
            p.delayTime = 0.46f; p.delayFb = 0.32f; p.delayMix = 0.32f;
            p.gain = 0.50f; p.master = 0.52f; p.soak = 0.62f; p.outTrim = 0.2f;
            p.eq[4] = 1.5f; p.eq[5] = 1.0f; p.eq[6] = -1.0f;
            p.doubleOn = true; p.doubleMix = 0.38f; p.doubleWidth = 0.76f;
            p.doubleTime = 0.46f; p.doubleDetune = 0.26f;
            break;
        case 10: // Chord Open Ring: both pickups, long open-chord sustain, mild doubling
            p.pickup = 2; p.pickPos = 0.36f; p.hard = 0.48f; p.human = 0.28f;
            p.strum = 0.52f; p.width = 0.84f; p.detune = 0.30f;
            p.sustain = 0.94f; p.release = 0.62f;
            p.wah = 0.50f; p.wahMix = 0.64f; p.bass = 0.48f; p.mid = 0.54f; p.treble = 0.50f;
            p.delayTime = 0.40f; p.delayFb = 0.24f; p.delayMix = 0.18f;
            p.gain = 0.54f; p.master = 0.52f; p.soak = 0.60f;
            p.eq[3] = 1.0f; p.eq[5] = 0.5f; p.eq[6] = -1.0f;
            p.doubleOn = true; p.doubleMix = 0.30f; p.doubleWidth = 0.70f;
            p.doubleTime = 0.42f; p.doubleDetune = 0.24f;
            break;
        case 11: // Chord Mid Bark: cocked wah and heavy mids for crunch rhythm
            p.pickup = 0; p.pickPos = 0.26f; p.hard = 0.64f; p.human = 0.18f;
            p.strum = 0.26f; p.width = 0.68f; p.detune = 0.28f;
            p.sustain = 0.76f; p.release = 0.36f;
            p.wah = 0.64f; p.wahMix = 0.86f; p.bass = 0.44f; p.mid = 0.76f; p.treble = 0.34f;
            p.delayTime = 0.30f; p.delayFb = 0.18f; p.delayMix = 0.12f;
            p.gain = 0.70f; p.master = 0.48f; p.soak = 0.50f;
            p.eq[1] = -1.0f; p.eq[3] = 1.5f; p.eq[4] = 2.5f; p.eq[5] = 1.0f; p.eq[6] = -2.0f;
            break;
        case 12: // Chord Tape Double: wide layers, tape echo, and the doubler together
            p.pickup = 0; p.pickPos = 0.32f; p.hard = 0.56f; p.human = 0.24f;
            p.strum = 0.44f; p.width = 0.92f; p.detune = 0.42f;
            p.sustain = 0.93f; p.release = 0.56f;
            p.wah = 0.44f; p.bass = 0.52f; p.mid = 0.64f; p.treble = 0.36f;
            p.delayTime = 0.48f; p.delayFb = 0.34f; p.delayMix = 0.30f;
            p.gain = 0.60f; p.master = 0.50f; p.soak = 0.58f;
            p.eq[2] = 1.0f; p.eq[3] = 1.5f; p.eq[6] = -2.0f;
            p.doubleOn = true; p.doubleMix = 0.46f; p.doubleWidth = 0.88f;
            p.doubleTime = 0.52f; p.doubleDetune = 0.34f;
            break;
        case 13: // Solo Singing Lead: narrow bridge lead, delayed vibrato, light double
            p.pickup = 0; p.pickPos = 0.28f; p.hard = 0.64f; p.human = 0.14f;
            p.strum = 0.06f; p.width = 0.26f; p.detune = 0.14f;
            p.sustain = 0.86f; p.release = 0.50f;
            p.wah = 0.46f; p.wahMix = 0.70f; p.bass = 0.50f; p.mid = 0.66f; p.treble = 0.42f;
            p.delayTime = 0.32f; p.delayFb = 0.22f; p.delayMix = 0.18f;
            p.gain = 0.68f; p.master = 0.52f; p.soak = 0.56f;
            p.eq[3] = 1.5f; p.eq[4] = 1.0f; p.eq[6] = -1.5f;
            p.vibAmount = 0.36f; p.vibSpeed = 0.50f; p.vibDelay = 0.40f; p.vibWheel = 1.0f;
            p.doubleOn = true; p.doubleMix = 0.26f; p.doubleWidth = 0.52f;
            p.doubleTime = 0.34f; p.doubleDetune = 0.20f;
            break;
        case 14: // Solo Neck Melody: smoother neck lead, slower vibrato, little doubling
            p.pickup = 1; p.pickPos = 0.44f; p.hard = 0.44f; p.human = 0.16f;
            p.strum = 0.05f; p.width = 0.20f; p.detune = 0.10f;
            p.sustain = 0.84f; p.release = 0.56f;
            p.wah = 0.58f; p.wahMix = 0.58f; p.bass = 0.40f; p.mid = 0.46f; p.treble = 0.58f;
            p.delayTime = 0.36f; p.delayFb = 0.20f; p.delayMix = 0.16f;
            p.gain = 0.48f; p.master = 0.54f; p.soak = 0.64f; p.outTrim = -0.4f;
            p.eq[4] = 1.5f; p.eq[5] = 1.0f;
            p.vibAmount = 0.30f; p.vibSpeed = 0.36f; p.vibDelay = 0.48f; p.vibWheel = 1.0f;
            break;
        case 15: // Solo Wide Lead: bridge lead with tape slap and a wide doubler
            p.pickup = 0; p.pickPos = 0.30f; p.hard = 0.60f; p.human = 0.16f;
            p.strum = 0.08f; p.width = 0.38f; p.detune = 0.18f;
            p.sustain = 0.88f; p.release = 0.52f;
            p.wah = 0.48f; p.bass = 0.48f; p.mid = 0.62f; p.treble = 0.44f;
            p.delayTime = 0.26f; p.delayFb = 0.24f; p.delayMix = 0.26f;
            p.gain = 0.64f; p.master = 0.50f; p.soak = 0.56f; p.outTrim = 0.0f;
            p.eq[3] = 1.0f; p.eq[6] = -1.5f;
            p.vibAmount = 0.26f; p.vibSpeed = 0.56f; p.vibDelay = 0.34f; p.vibWheel = 1.0f;
            p.doubleOn = true; p.doubleMix = 0.48f; p.doubleWidth = 0.86f;
            p.doubleTime = 0.42f; p.doubleDetune = 0.32f;
            break;
        case 16: // Solo Fast Run: tight release, dry-ish amp, vibrato mostly from the wheel
            p.pickup = 0; p.pickPos = 0.24f; p.hard = 0.72f; p.human = 0.12f;
            p.strum = 0.03f; p.width = 0.16f; p.detune = 0.08f;
            p.sustain = 0.60f; p.release = 0.28f;
            p.wah = 0.40f; p.wahMix = 0.66f; p.bass = 0.50f; p.mid = 0.68f; p.treble = 0.46f;
            p.delayTime = 0.22f; p.delayFb = 0.12f; p.delayMix = 0.08f;
            p.gain = 0.70f; p.master = 0.50f; p.soak = 0.52f;
            p.eq[0] = -0.5f; p.eq[3] = 1.0f; p.eq[4] = 1.5f; p.eq[6] = -1.0f;
            p.vibAmount = 0.06f; p.vibSpeed = 0.62f; p.vibDelay = 0.52f; p.vibWheel = 0.88f;
            break;
    }

    setChoice (state, Param::pickup, p.pickup);
    setFloat (state, Param::pickPos, p.pickPos);
    setFloat (state, Param::pickHard, p.hard);
    setFloat (state, Param::humanize, p.human);
    setFloat (state, Param::strum, p.strum);
    setFloat (state, Param::width, p.width);
    setFloat (state, Param::detune, p.detune);
    setFloat (state, Param::sustain, p.sustain);
    setFloat (state, Param::release, p.release);
    setBool (state, Param::pickAttack, p.attack);
    setFloat (state, Param::vibAmount, p.vibAmount);
    setFloat (state, Param::vibSpeed, p.vibSpeed);
    setFloat (state, Param::vibDelay, p.vibDelay);
    setFloat (state, Param::vibWheel, p.vibWheel);
    setBool (state, Param::doubleOn, p.doubleOn);
    setFloat (state, Param::doubleMix, p.doubleMix);
    setFloat (state, Param::doubleWidth, p.doubleWidth);
    setFloat (state, Param::doubleTime, p.doubleTime);
    setFloat (state, Param::doubleDetune, p.doubleDetune);
    setFloat (state, Param::inputTrim, p.inTrim);
    setFloat (state, Param::wah, p.wah);
    setFloat (state, Param::wahMix, p.wahMix);
    setFloat (state, Param::bass, p.bass);
    setFloat (state, Param::mid, p.mid);
    setFloat (state, Param::treble, p.treble);
    setFloat (state, Param::delayTime, p.delayTime);
    setFloat (state, Param::delayFeedback, p.delayFb);
    setFloat (state, Param::delayMix, p.delayMix);
    setFloat (state, Param::ampGain, p.gain);
    setFloat (state, Param::ampMaster, p.master);
    setFloat (state, Param::soak, p.soak);
    setFloat (state, Param::cab, p.cab);
    setBool (state, Param::diMode, p.di);
    for (int i = 0; i < 7; ++i)
        setFloat (state, eqParamId (i), p.eq[i]);
    setBool (state, Param::limiter, p.lim);
    setFloat (state, Param::outputTrim, p.outTrim);
}

juce::File userPresetDirectory()
{
    if (gPresetOverride != juce::File())
        return gPresetOverride;
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Relyea")
        .getChildFile ("Anthemator")
        .getChildFile ("Presets");
}

void setUserPresetDirectoryOverride (const juce::File& dir)
{
    gPresetOverride = dir;
}

juce::Array<juce::File> scanUserPresets()
{
    auto dir = userPresetDirectory();
    dir.createDirectory();
    return dir.findChildFiles (juce::File::findFiles, false, "*.anthempreset");
}

bool saveUserPreset (juce::AudioProcessorValueTreeState& state, const juce::File& file)
{
    auto xml = state.copyState().createXml();
    if (xml == nullptr)
        return false;
    file.getParentDirectory().createDirectory();
    return xml->writeTo (file);
}

bool loadUserPreset (juce::AudioProcessorValueTreeState& state, const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType()))
        return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    const bool hasNewControls = tree.getChildWithProperty ("id", Param::vibAmount).isValid();
    state.replaceState (tree);
    if (! hasNewControls)
    {
        auto setDefault = [&state] (const char* id, float value)
        {
            if (auto* p = state.getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 (value));
        };
        setDefault (Param::vibAmount, 0.0f);
        setDefault (Param::vibSpeed, 0.48f);
        setDefault (Param::vibDelay, 0.0f);
        setDefault (Param::vibWheel, 1.0f);
        setDefault (Param::doubleOn, 0.0f);
        setDefault (Param::doubleMix, 0.35f);
        setDefault (Param::doubleWidth, 0.70f);
        setDefault (Param::doubleTime, 0.40f);
        setDefault (Param::doubleDetune, 0.30f);
    }
    return true;
}

} // namespace anthem
