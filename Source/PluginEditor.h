#pragma once

#include "PluginProcessor.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

class AnthematorLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AnthematorLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

class MeterBar : public juce::Component, private juce::Timer
{
public:
    explicit MeterBar (std::function<float()> source);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    std::function<float()> source;
    float shown = 0.0f;
};

class AnthematorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AnthematorEditor (AnthematorProcessor&);
    ~AnthematorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void addKnob (juce::Slider& slider, juce::Label& label, const juce::String& text, const juce::String& paramId);
    void refreshPresetBox();

    AnthematorProcessor& proc;
    AnthematorLookAndFeel lnf;

    juce::Label title, subtitle, presetLabel;
    juce::ComboBox presetBox, pickupBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, saveButton { "Save" }, loadButton { "Load" };
    juce::TextButton auditionButton { "Audition Chords" };
    juce::ToggleButton attackButton { "Pick Attack" };
    juce::ToggleButton diButton { "Dry DI" };
    juce::ToggleButton limiterButton { "Limiter" };
    juce::ToggleButton doubleButton { "Doubler" };

    juce::Slider pickPos, pickHard, humanize, strum, width, detune, sustain, release;
    juce::Slider inputTrim, wah, wahMix, bass, mid, treble;
    juce::Slider delayTime, delayFb, delayMix, ampGain, ampMaster, soak, cab, outputTrim;
    juce::Slider vibAmount, vibSpeed, vibDelay, vibWheel;
    juce::Slider doubleMix, doubleWidth, doubleTime, doubleDetune;
    juce::Slider eq[7];
    juce::Label pickPosL, pickHardL, humanL, strumL, widthL, detuneL, sustainL, releaseL;
    juce::Label inTrimL, wahL, wahMixL, bassL, midL, trebleL;
    juce::Label timeL, fbL, mixL, gainL, masterL, soakL, cabL, outL;
    juce::Label vibAmountL, vibSpeedL, vibDelayL, vibWheelL;
    juce::Label doubleMixL, doubleWidthL, doubleTimeL, doubleDetuneL;
    juce::Label eqL[7];
    juce::Label pickupL, guitarL, chainL, eqTitle, exprTitle, keysL, doubleNote;

    MeterBar inputMeter, outputMeter;
    juce::MidiKeyboardComponent keyboard;

    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::vector<std::unique_ptr<Attachment>> sliderAttachments;
    std::unique_ptr<BoxAttachment> pickupAttach;
    std::unique_ptr<ButtonAttachment> attackAttach, diAttach, limAttach, doubleAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnthematorEditor)
};
