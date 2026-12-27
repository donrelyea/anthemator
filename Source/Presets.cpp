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
    };
    return presets;
}

void applyFactoryPreset (juce::AudioProcessorValueTreeState& state, int index)
{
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
        default:
            p.pickup = 0; p.width = 0.90f; p.detune = 0.40f; p.sustain = 0.94f;
            p.delayTime = 0.52f; p.delayFb = 0.42f; p.delayMix = 0.40f;
            p.gain = 0.60f; p.mid = 0.60f; p.treble = 0.36f;
            p.eq[6] = -2.0f;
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
    setFloat (state, Param::vibAmount, 0.0f);
    setFloat (state, Param::vibSpeed, 0.48f);
    setFloat (state, Param::vibDelay, 0.0f);
    setFloat (state, Param::vibWheel, 1.0f);
    setBool (state, Param::doubleOn, false);
    setFloat (state, Param::doubleMix, 0.35f);
    setFloat (state, Param::doubleWidth, 0.70f);
    setFloat (state, Param::doubleTime, 0.40f);
    setFloat (state, Param::doubleDetune, 0.30f);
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
