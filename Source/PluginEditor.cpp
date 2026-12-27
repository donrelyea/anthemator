#include "PluginEditor.h"
#include "Parameters.h"
#include "Presets.h"

namespace
{
const juce::Colour kBg { 0xff14110e };
const juce::Colour kPanel { 0xff221c16 };
const juce::Colour kLine { 0xff4a3b2c };
const juce::Colour kText { 0xfff6efe4 };
const juce::Colour kDim { 0xffc2b09a };
const juce::Colour kAccent { 0xffc9923a };
const juce::Colour kAccentHot { 0xffe8c27a };
}

AnthematorLookAndFeel::AnthematorLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kText);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::backgroundColourId, kPanel);
    setColour (juce::ComboBox::outlineColourId, kLine);
    setColour (juce::PopupMenu::backgroundColourId, kPanel);
    setColour (juce::PopupMenu::textColourId, kText);
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, kAccentHot);
}

void AnthematorLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                static_cast<float> (width), static_cast<float> (height)).reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    g.setColour (juce::Colour (0xff2c241c));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    g.setColour (kLine);
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.4f);

    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f, 0.0f, startAngle, angle, true);
    g.setColour (kAccent);
    g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float kx = centre.x + std::sin (angle) * (radius - 10.0f);
    const float ky = centre.y - std::cos (angle) * (radius - 10.0f);
    g.setColour (kAccentHot);
    g.drawLine (centre.x, centre.y, kx, ky, 2.0f);
}

void AnthematorLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                          int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, static_cast<float> (width), static_cast<float> (height));
    g.setColour (kPanel);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) ? kAccent : kLine);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.2f);
    juce::Path arrow;
    const float cx = static_cast<float> (width) - 14.0f;
    const float cy = static_cast<float> (height) * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (kDim);
    g.fillPath (arrow);
}

void AnthematorLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                  bool highlighted, bool down)
{
    auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? kAccent : (highlighted ? juce::Colour (0xff3a2e22) : kPanel));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (kLine);
    g.drawRoundedRectangle (r, 4.0f, 1.1f);
}

juce::Font AnthematorLookAndFeel::getLabelFont (juce::Label&)
{
    return juce::Font (juce::FontOptions (13.0f));
}

juce::Font AnthematorLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (14.0f));
}

juce::Font AnthematorLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return juce::Font (juce::FontOptions (13.0f, juce::Font::bold));
}

MeterBar::MeterBar (std::function<float()> s) : source (std::move (s))
{
    startTimerHz (24);
}

void MeterBar::timerCallback()
{
    const float peak = source ? source() : 0.0f;
    shown = std::max (peak, shown * 0.82f);
    repaint();
}

void MeterBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff100e0c));
    g.fillRoundedRectangle (r, 3.0f);
    const float db = juce::Decibels::gainToDecibels (shown, -60.0f);
    const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    auto fill = r.reduced (2.0f);
    fill = fill.removeFromBottom (fill.getHeight() * norm);
    g.setColour (shown > 0.89f ? juce::Colour (0xffd24a3a) : kAccent);
    g.fillRoundedRectangle (fill, 2.0f);
}

AnthematorEditor::AnthematorEditor (AnthematorProcessor& p)
    : AudioProcessorEditor (p),
      proc (p),
      inputMeter ([&p] { return p.getInputPeak(); }),
      outputMeter ([&p] { return p.getOutputPeak(); }),
      keyboard (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lnf);
    setSize (1360, 1080);
    setResizable (false, false);

    auto styleLabel = [this] (juce::Label& lab, const juce::String& text, float size, juce::Colour colour, juce::Justification just)
    {
        lab.setText (text, juce::dontSendNotification);
        lab.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold)));
        lab.setColour (juce::Label::textColourId, colour);
        lab.setJustificationType (just);
        addAndMakeVisible (lab);
    };

    styleLabel (title, "ANTHEMATOR", 26.0f, kText, juce::Justification::centredLeft);
    styleLabel (subtitle, "Relyea  ·  sustained wide-chord guitar", 14.0f, kDim, juce::Justification::centredLeft);
    styleLabel (presetLabel, "Preset", 13.0f, kDim, juce::Justification::centredLeft);
    styleLabel (pickupL, "Pickup", 13.0f, kDim, juce::Justification::centredLeft);
    styleLabel (guitarL, "Guitar", 14.0f, kText, juce::Justification::centredLeft);
    styleLabel (chainL, "Signal chain", 14.0f, kText, juce::Justification::centredLeft);
    styleLabel (eqTitle, "Graphic EQ", 14.0f, kText, juce::Justification::centredLeft);
    styleLabel (exprTitle, "Vibrato and doubler", 14.0f, kText, juce::Justification::centredLeft);
    styleLabel (doubleNote, "Doubler copies the finished sound. Guitar Width and Detune still control the four layered takes.", 12.5f, kDim, juce::Justification::centredLeft);
    styleLabel (keysL, "Keyboard", 13.0f, kDim, juce::Justification::centredLeft);

    addAndMakeVisible (presetBox);
    addAndMakeVisible (pickupBox);
    addAndMakeVisible (prevPreset);
    addAndMakeVisible (nextPreset);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (loadButton);
    addAndMakeVisible (auditionButton);
    addAndMakeVisible (attackButton);
    addAndMakeVisible (diButton);
    addAndMakeVisible (limiterButton);
    addAndMakeVisible (doubleButton);
    addAndMakeVisible (inputMeter);
    addAndMakeVisible (outputMeter);
    addAndMakeVisible (keyboard);

    keyboard.setAvailableRange (28, 88);
    keyboard.setKeyWidth (36.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xfff3eadc));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff2a221c));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, kLine);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, kAccent.withAlpha (0.35f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, kAccent.withAlpha (0.55f));

    addKnob (pickPos, pickPosL, "Pick Position", anthem::Param::pickPos);
    addKnob (pickHard, pickHardL, "Pick Hardness", anthem::Param::pickHard);
    addKnob (humanize, humanL, "Humanize", anthem::Param::humanize);
    addKnob (strum, strumL, "Strum", anthem::Param::strum);
    addKnob (width, widthL, "Width", anthem::Param::width);
    addKnob (detune, detuneL, "Detune", anthem::Param::detune);
    addKnob (sustain, sustainL, "Sustain", anthem::Param::sustain);
    addKnob (release, releaseL, "Release", anthem::Param::release);
    addKnob (inputTrim, inTrimL, "Input Trim", anthem::Param::inputTrim);
    addKnob (wah, wahL, "Wah Position", anthem::Param::wah);
    addKnob (wahMix, wahMixL, "Wah Mix", anthem::Param::wahMix);
    addKnob (bass, bassL, "Bass", anthem::Param::bass);
    addKnob (mid, midL, "Mid", anthem::Param::mid);
    addKnob (treble, trebleL, "Treble", anthem::Param::treble);
    addKnob (delayTime, timeL, "Tape Time", anthem::Param::delayTime);
    addKnob (delayFb, fbL, "Tape Feedback", anthem::Param::delayFeedback);
    addKnob (delayMix, mixL, "Tape Mix", anthem::Param::delayMix);
    addKnob (ampGain, gainL, "Amp Gain", anthem::Param::ampGain);
    addKnob (ampMaster, masterL, "Amp Master", anthem::Param::ampMaster);
    addKnob (soak, soakL, "Attenuator", anthem::Param::soak);
    addKnob (cab, cabL, "Cabinet", anthem::Param::cab);
    addKnob (outputTrim, outL, "Output Trim", anthem::Param::outputTrim);
    addKnob (vibAmount, vibAmountL, "Vib Amount", anthem::Param::vibAmount);
    addKnob (vibSpeed, vibSpeedL, "Vib Speed", anthem::Param::vibSpeed);
    addKnob (vibDelay, vibDelayL, "Vib Delay", anthem::Param::vibDelay);
    addKnob (vibWheel, vibWheelL, "Wheel Vib", anthem::Param::vibWheel);
    addKnob (doubleMix, doubleMixL, "Dbl Mix", anthem::Param::doubleMix);
    addKnob (doubleWidth, doubleWidthL, "Dbl Width", anthem::Param::doubleWidth);
    addKnob (doubleTime, doubleTimeL, "Dbl Time", anthem::Param::doubleTime);
    addKnob (doubleDetune, doubleDetuneL, "Dbl Detune", anthem::Param::doubleDetune);
    const char* eqNames[7] = { "80", "160", "320", "640", "1.6k", "3.2k", "6.4k" };
    for (int i = 0; i < 7; ++i)
        addKnob (eq[i], eqL[i], eqNames[i], anthem::eqParamId (i));

    pickupBox.addItem ("Bridge High-Output", 1);
    pickupBox.addItem ("Neck Wide Single-Coil", 2);
    pickupBox.addItem ("Both Pickups", 3);
    pickupAttach = std::make_unique<BoxAttachment> (proc.apvts, anthem::Param::pickup, pickupBox);
    attackAttach = std::make_unique<ButtonAttachment> (proc.apvts, anthem::Param::pickAttack, attackButton);
    diAttach = std::make_unique<ButtonAttachment> (proc.apvts, anthem::Param::diMode, diButton);
    limAttach = std::make_unique<ButtonAttachment> (proc.apvts, anthem::Param::limiter, limiterButton);
    doubleAttach = std::make_unique<ButtonAttachment> (proc.apvts, anthem::Param::doubleOn, doubleButton);

    refreshPresetBox();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id <= proc.getNumPrograms())
            proc.setCurrentProgram (id - 1);
    };
    prevPreset.onClick = [this]
    {
        proc.setCurrentProgram ((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms());
        refreshPresetBox();
    };
    nextPreset.onClick = [this]
    {
        proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms());
        refreshPresetBox();
    };
    auditionButton.onClick = [this]
    {
        if (proc.isAuditioning())
            proc.stopAudition();
        else
            proc.startAudition();
    };
    saveButton.onClick = [this]
    {
        auto dir = anthem::userPresetDirectory();
        dir.createDirectory();
        auto chooser = std::make_shared<juce::FileChooser> ("Save Anthemator preset", dir.getChildFile ("My Anthem.anthempreset"), "*.anthempreset");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, chooser] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file != juce::File())
                                  {
                                      if (! file.hasFileExtension ("anthempreset"))
                                          file = file.withFileExtension ("anthempreset");
                                      proc.saveUserPresetFile (file);
                                  }
                              });
    };
    loadButton.onClick = [this]
    {
        auto dir = anthem::userPresetDirectory();
        dir.createDirectory();
        auto chooser = std::make_shared<juce::FileChooser> ("Load Anthemator preset", dir, "*.anthempreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, chooser] (const juce::FileChooser& fc)
                              {
                                  auto file = fc.getResult();
                                  if (file.existsAsFile())
                                      proc.loadUserPresetFile (file);
                              });
    };

    startTimerHz (12);
}

AnthematorEditor::~AnthematorEditor()
{
    setLookAndFeel (nullptr);
}

void AnthematorEditor::addKnob (juce::Slider& slider, juce::Label& label, const juce::String& text, const juce::String& paramId)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
    slider.setColour (juce::Slider::textBoxTextColourId, kText);
    addAndMakeVisible (slider);
    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::Font (juce::FontOptions (12.5f)));
    label.setColour (juce::Label::textColourId, kText);
    addAndMakeVisible (label);
    sliderAttachments.push_back (std::make_unique<Attachment> (proc.apvts, paramId, slider));
}

void AnthematorEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void AnthematorEditor::timerCallback()
{
    auditionButton.setButtonText (proc.isAuditioning() ? "Stop Audition" : "Audition Chords");
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        refreshPresetBox();
}

void AnthematorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kPanel);
    g.fillRoundedRectangle (16.0f, 64.0f, 1328.0f, 92.0f, 8.0f);
    g.fillRoundedRectangle (16.0f, 168.0f, 1328.0f, 150.0f, 8.0f);
    g.fillRoundedRectangle (16.0f, 330.0f, 1328.0f, 168.0f, 8.0f);
    g.fillRoundedRectangle (16.0f, 510.0f, 1328.0f, 168.0f, 8.0f);
    g.fillRoundedRectangle (16.0f, 690.0f, 1328.0f, 168.0f, 8.0f);
    g.setColour (kLine);
    g.drawRoundedRectangle (16.0f, 64.0f, 1328.0f, 92.0f, 8.0f, 1.0f);
    g.drawRoundedRectangle (16.0f, 168.0f, 1328.0f, 150.0f, 8.0f, 1.0f);
    g.drawRoundedRectangle (16.0f, 330.0f, 1328.0f, 168.0f, 8.0f, 1.0f);
    g.drawRoundedRectangle (16.0f, 510.0f, 1328.0f, 168.0f, 8.0f, 1.0f);
    g.drawRoundedRectangle (16.0f, 690.0f, 1328.0f, 168.0f, 8.0f, 1.0f);
}

void AnthematorEditor::resized()
{
    title.setBounds (24, 10, 280, 30);
    subtitle.setBounds (24, 38, 380, 20);
    presetLabel.setBounds (420, 16, 58, 22);
    presetBox.setBounds (480, 14, 180, 28);
    prevPreset.setBounds (668, 14, 32, 28);
    nextPreset.setBounds (704, 14, 32, 28);
    saveButton.setBounds (748, 14, 64, 28);
    loadButton.setBounds (818, 14, 64, 28);
    auditionButton.setBounds (896, 14, 150, 28);
    diButton.setBounds (1060, 14, 100, 28);
    limiterButton.setBounds (1168, 14, 100, 28);

    pickupL.setBounds (32, 74, 90, 18);
    pickupBox.setBounds (32, 96, 250, 30);
    attackButton.setBounds (300, 96, 140, 30);
    guitarL.setBounds (32, 176, 120, 18);

    auto placeKnob = [] (juce::Label& lab, juce::Slider& sl, int x, int y)
    {
        lab.setBounds (x, y, 108, 18);
        sl.setBounds (x, y + 18, 108, 96);
    };

    placeKnob (pickPosL, pickPos, 36, 196);
    placeKnob (pickHardL, pickHard, 156, 196);
    placeKnob (humanL, humanize, 276, 196);
    placeKnob (strumL, strum, 396, 196);
    placeKnob (widthL, width, 516, 196);
    placeKnob (detuneL, detune, 636, 196);
    placeKnob (sustainL, sustain, 756, 196);
    placeKnob (releaseL, release, 876, 196);

    chainL.setBounds (32, 338, 160, 18);
    inputMeter.setBounds (28, 376, 22, 108);
    placeKnob (inTrimL, inputTrim, 52, 358);
    placeKnob (wahL, wah, 156, 358);
    placeKnob (wahMixL, wahMix, 260, 358);
    placeKnob (bassL, bass, 364, 358);
    placeKnob (midL, mid, 468, 358);
    placeKnob (trebleL, treble, 572, 358);
    placeKnob (timeL, delayTime, 676, 358);
    placeKnob (fbL, delayFb, 780, 358);
    placeKnob (mixL, delayMix, 884, 358);
    placeKnob (gainL, ampGain, 988, 358);
    placeKnob (masterL, ampMaster, 1092, 358);
    placeKnob (outL, outputTrim, 1196, 358);
    outputMeter.setBounds (1310, 376, 22, 108);

    // Second chain row sits in the EQ panel's left side? Keep soak/cab with EQ row start.
    eqTitle.setBounds (32, 522, 140, 20);
    placeKnob (soakL, soak, 36, 546);
    placeKnob (cabL, cab, 148, 546);
    for (int i = 0; i < 7; ++i)
        placeKnob (eqL[i], eq[i], 280 + i * 112, 546);

    exprTitle.setBounds (32, 702, 220, 20);
    doubleButton.setBounds (260, 698, 110, 26);
    doubleNote.setBounds (384, 700, 920, 22);
    placeKnob (vibAmountL, vibAmount, 36, 726);
    placeKnob (vibSpeedL, vibSpeed, 156, 726);
    placeKnob (vibDelayL, vibDelay, 276, 726);
    placeKnob (vibWheelL, vibWheel, 396, 726);
    placeKnob (doubleMixL, doubleMix, 560, 726);
    placeKnob (doubleWidthL, doubleWidth, 680, 726);
    placeKnob (doubleTimeL, doubleTime, 800, 726);
    placeKnob (doubleDetuneL, doubleDetune, 920, 726);

    keysL.setBounds (32, 876, 120, 18);
    keyboard.setBounds (32, 898, 1296, 160);
    keyboard.setKeyWidth (36.0f);
}
