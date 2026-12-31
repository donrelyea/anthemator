#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace anthem
{

namespace Param
{
inline constexpr const char* pickup = "pickup";
inline constexpr const char* pickPos = "pickPos";
inline constexpr const char* pickHard = "pickHard";
inline constexpr const char* humanize = "humanize";
inline constexpr const char* strum = "strum";
inline constexpr const char* width = "width";
inline constexpr const char* detune = "detune";
inline constexpr const char* sustain = "sustain";
inline constexpr const char* release = "release";
inline constexpr const char* pickAttack = "pickAttack";
inline constexpr const char* vibAmount = "vibAmount";
inline constexpr const char* vibSpeed = "vibSpeed";
inline constexpr const char* vibDelay = "vibDelay";
inline constexpr const char* vibWheel = "vibWheel";
inline constexpr const char* doubleOn = "doubleOn";
inline constexpr const char* doubleMix = "doubleMix";
inline constexpr const char* doubleWidth = "doubleWidth";
inline constexpr const char* doubleTime = "doubleTime";
inline constexpr const char* doubleDetune = "doubleDetune";
inline constexpr const char* inputTrim = "inputTrim";
inline constexpr const char* wah = "wah";
inline constexpr const char* wahMix = "wahMix";
inline constexpr const char* bass = "bass";
inline constexpr const char* mid = "mid";
inline constexpr const char* treble = "treble";
inline constexpr const char* delayTime = "delayTime";
inline constexpr const char* delayFeedback = "delayFeedback";
inline constexpr const char* delayMix = "delayMix";
inline constexpr const char* ampGain = "ampGain";
inline constexpr const char* ampMaster = "ampMaster";
inline constexpr const char* soak = "soak";
inline constexpr const char* cab = "cab";
inline constexpr const char* diMode = "diMode";
inline constexpr const char* limiter = "limiter";
inline constexpr const char* outputTrim = "outputTrim";
inline constexpr const char* eqPrefix = "eq";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
juce::String eqParamId (int index);

} // namespace anthem
