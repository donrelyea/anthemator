#include "Parameters.h"

namespace anthem
{

juce::String eqParamId (int index)
{
    return juce::String (Param::eqPrefix) + juce::String (index);
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<juce::AudioParameterChoice> (
        Param::pickup, "Pickup",
        juce::StringArray { "Bridge High-Output", "Neck Wide Single-Coil", "Both Pickups" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::pickPos, "Pick Position", 0.0f, 1.0f, 0.32f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::pickHard, "Pick Hardness", 0.0f, 1.0f, 0.58f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::humanize, "Humanize", 0.0f, 1.0f, 0.22f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::strum, "Strum", 0.0f, 1.0f, 0.42f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::width, "Width", 0.0f, 1.0f, 0.78f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::detune, "Detune", 0.0f, 1.0f, 0.38f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::sustain, "Sustain", 0.0f, 1.0f, 0.72f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::release, "Release", 0.0f, 1.0f, 0.45f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (Param::pickAttack, "Pick Attack", true));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::vibAmount, "Vibrato Amount", 0.0f, 1.0f, 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::vibSpeed, "Vibrato Speed", 0.0f, 1.0f, 0.48f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::vibDelay, "Vibrato Delay", 0.0f, 1.0f, 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::vibWheel, "Mod Wheel Vibrato", 0.0f, 1.0f, 1.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (Param::doubleOn, "Doubler", false));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::doubleMix, "Doubler Mix", 0.0f, 1.0f, 0.35f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::doubleWidth, "Doubler Width", 0.0f, 1.0f, 0.70f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::doubleTime, "Doubler Time", 0.0f, 1.0f, 0.40f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::doubleDetune, "Doubler Detune", 0.0f, 1.0f, 0.30f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        Param::inputTrim, "Input Trim", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::wah, "Wah Position", 0.0f, 1.0f, 0.46f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::wahMix, "Wah Mix", 0.0f, 1.0f, 0.72f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::bass, "Bass", 0.0f, 1.0f, 0.52f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::mid, "Mid", 0.0f, 1.0f, 0.58f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::treble, "Treble", 0.0f, 1.0f, 0.46f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::delayTime, "Tape Time", 0.0f, 1.0f, 0.38f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::delayFeedback, "Tape Feedback", 0.0f, 1.0f, 0.28f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::delayMix, "Tape Mix", 0.0f, 1.0f, 0.26f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::ampGain, "Amp Gain", 0.0f, 1.0f, 0.62f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::ampMaster, "Amp Master", 0.0f, 1.0f, 0.50f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::soak, "Attenuator", 0.0f, 1.0f, 0.58f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (Param::cab, "Cabinet", 0.0f, 1.0f, 1.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (Param::diMode, "Dry DI", false));
    const char* eqNames[7] = { "EQ 80", "EQ 160", "EQ 320", "EQ 640", "EQ 1.6k", "EQ 3.2k", "EQ 6.4k" };
    for (int i = 0; i < 7; ++i)
        p.push_back (std::make_unique<juce::AudioParameterFloat> (
            eqParamId (i), eqNames[i], juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    p.push_back (std::make_unique<juce::AudioParameterBool> (Param::limiter, "Limiter", true));
    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        Param::outputTrim, "Output Trim", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    return { p.begin(), p.end() };
}

} // namespace anthem
