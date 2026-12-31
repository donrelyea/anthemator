#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
float raw (juce::AudioProcessorValueTreeState& s, const char* id)
{
    if (auto* v = s.getRawParameterValue (id))
        return v->load();
    return 0.0f;
}
}

AnthematorProcessor::AnthematorProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Anthemator", anthem::createParameterLayout())
{
    anthem::applyFactoryPreset (apvts, currentProgram);
}

void AnthematorProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr > 8000.0 ? sr : 48000.0;
    guitar.prepare (sampleRate);
    rig.prepare (sampleRate);
    dry.setSize (2, std::max (samplesPerBlock, 32));
    pullParams();
}

void AnthematorProcessor::releaseResources()
{
    guitar.reset();
    rig.reset();
}

bool AnthematorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void AnthematorProcessor::pullParams()
{
    anthem::GuitarParams g;
    g.pickup = static_cast<anthem::PickupId> (juce::jlimit (0, 2, juce::roundToInt (raw (apvts, anthem::Param::pickup))));
    g.pickPosition = 0.08f + raw (apvts, anthem::Param::pickPos) * 0.16f;
    g.pickHardness = raw (apvts, anthem::Param::pickHard);
    g.humanize = raw (apvts, anthem::Param::humanize);
    g.strum = raw (apvts, anthem::Param::strum);
    g.width = raw (apvts, anthem::Param::width);
    g.detune = raw (apvts, anthem::Param::detune);
    g.sustain = raw (apvts, anthem::Param::sustain);
    g.release = raw (apvts, anthem::Param::release);
    g.pickAttack = raw (apvts, anthem::Param::pickAttack) > 0.5f;
    g.dryMono = raw (apvts, anthem::Param::diMode) > 0.5f;
    g.pitchBendSemis = pitchBend.load();
    g.modWheel = modWheel.load();
    g.sustainPedal = sustainPedal.load();
    g.vibAmount = raw (apvts, anthem::Param::vibAmount);
    g.vibSpeed = raw (apvts, anthem::Param::vibSpeed);
    g.vibDelay = raw (apvts, anthem::Param::vibDelay);
    g.vibWheel = raw (apvts, anthem::Param::vibWheel);
    guitar.setParams (g);

    anthem::RigParams r;
    r.pickup = g.pickup;
    r.inputTrimDb = raw (apvts, anthem::Param::inputTrim);
    r.wah = raw (apvts, anthem::Param::wah);
    r.wahMix = raw (apvts, anthem::Param::wahMix);
    r.bass = raw (apvts, anthem::Param::bass);
    r.mid = raw (apvts, anthem::Param::mid);
    r.treble = raw (apvts, anthem::Param::treble);
    r.delayTime = raw (apvts, anthem::Param::delayTime);
    r.delayFeedback = raw (apvts, anthem::Param::delayFeedback);
    r.delayMix = raw (apvts, anthem::Param::delayMix);
    r.ampGain = raw (apvts, anthem::Param::ampGain);
    r.ampMaster = raw (apvts, anthem::Param::ampMaster);
    r.soak = raw (apvts, anthem::Param::soak);
    r.cab = raw (apvts, anthem::Param::cab);
    r.diMode = g.dryMono;
    r.doubleOn = raw (apvts, anthem::Param::doubleOn) > 0.5f;
    r.doubleMix = raw (apvts, anthem::Param::doubleMix);
    r.doubleWidth = raw (apvts, anthem::Param::doubleWidth);
    r.doubleTime = raw (apvts, anthem::Param::doubleTime);
    r.doubleDetune = raw (apvts, anthem::Param::doubleDetune);
    for (int i = 0; i < 7; ++i)
    {
        const auto id = anthem::eqParamId (i);
        r.eqDb[static_cast<size_t> (i)] = raw (apvts, id.toRawUTF8());
    }
    r.limiterOn = raw (apvts, anthem::Param::limiter) > 0.5f;
    r.outputTrimDb = raw (apvts, anthem::Param::outputTrim);
    rig.setParams (r);
}

void AnthematorProcessor::handleMidi (const juce::MidiMessage& msg)
{
    if (msg.isNoteOn())
        guitar.noteOn (msg.getNoteNumber(), msg.getVelocity());
    else if (msg.isNoteOff())
        guitar.noteOff (msg.getNoteNumber());
    else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        guitar.allNotesOff();
    else if (msg.isPitchWheel())
    {
        const float norm = (static_cast<float> (msg.getPitchWheelValue()) - 8192.0f) / 8192.0f;
        pitchBend.store (norm * 2.0f);
        guitar.setPitchBend (pitchBend.load());
    }
    else if (msg.isController() && msg.getControllerNumber() == 1)
    {
        modWheel.store (static_cast<float> (msg.getControllerValue()) / 127.0f);
        guitar.setModWheel (modWheel.load());
    }
    else if (msg.isController() && msg.getControllerNumber() == 64)
    {
        sustainPedal.store (msg.getControllerValue() >= 64);
        guitar.setSustainPedal (sustainPedal.load());
    }
}

void AnthematorProcessor::renderAudition (int numSamples, juce::MidiBuffer& generated)
{
    if (! auditioning.load())
        return;

    // Original progression: D, A, Bm, G, then a held D. Not a transcription of any song.
    const double bpm = 76.0;
    const double samplesPerBeat = sampleRate * 60.0 / bpm;
    const int start = auditionSample.load();

    struct ChordHit
    {
        int beat;
        int notes[6];
        int count;
        int vel;
        int lenBeats;
    };
    const ChordHit hits[] = {
        { 0, { 50, 57, 62, 66, 69, -1 }, 5, 104, 2 },
        { 2, { 45, 52, 57, 61, 64, -1 }, 5, 100, 2 },
        { 4, { 47, 54, 59, 62, 66, -1 }, 5, 102, 2 },
        { 6, { 43, 50, 55, 59, 62, 67 }, 6, 108, 2 },
        { 8, { 50, 57, 62, 66, 69, -1 }, 5, 110, 4 },
    };

    for (const auto& h : hits)
    {
        const int on = static_cast<int> (std::llround (h.beat * samplesPerBeat));
        const int off = static_cast<int> (std::llround ((h.beat + h.lenBeats) * samplesPerBeat)) - 12;
        for (int n = 0; n < h.count; ++n)
        {
            if (on >= start && on < start + numSamples)
                generated.addEvent (juce::MidiMessage::noteOn (1, h.notes[n], static_cast<juce::uint8> (h.vel)), on - start);
            if (off >= start && off < start + numSamples)
                generated.addEvent (juce::MidiMessage::noteOff (1, h.notes[n]), off - start);
        }
    }

    const int end = static_cast<int> (std::llround (12.0 * samplesPerBeat)) + static_cast<int> (sampleRate * 1.2);
    const int next = start + numSamples;
    auditionSample.store (next);
    if (next >= end)
    {
        auditioning.store (false);
        guitar.allNotesOff();
    }
}

void AnthematorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    pullParams();

    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    juce::MidiBuffer audition;
    renderAudition (buffer.getNumSamples(), audition);
    for (const auto metadata : audition)
        midi.addEvent (metadata.getMessage(), metadata.samplePosition);

    if (dry.getNumSamples() < buffer.getNumSamples())
        dry.setSize (2, buffer.getNumSamples(), false, false, true);

    auto* dryL = dry.getWritePointer (0);
    auto* dryR = dry.getWritePointer (1);
    int sample = 0;
    for (const auto metadata : midi)
    {
        const int eventTime = juce::jlimit (0, buffer.getNumSamples(), metadata.samplePosition);
        if (eventTime > sample)
        {
            guitar.process (dryL + sample, dryR + sample, eventTime - sample);
            sample = eventTime;
        }
        handleMidi (metadata.getMessage());
    }
    if (sample < buffer.getNumSamples())
        guitar.process (dryL + sample, dryR + sample, buffer.getNumSamples() - sample);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        left[i] = dryL[i];
        if (right != nullptr)
            right[i] = dryR[i];
    }
    rig.process (left, right, buffer.getNumSamples());

    inputPeak.store (rig.inputPeak());
    outputPeak.store (rig.outputPeak());
}

void AnthematorProcessor::startAudition()
{
    guitar.allNotesOff();
    auditionSample.store (0);
    auditioning.store (true);
}

void AnthematorProcessor::stopAudition()
{
    auditioning.store (false);
    guitar.allNotesOff();
}

void AnthematorProcessor::noteOnFromUi (int midi, int velocity)
{
    keyboardState.noteOn (1, midi, static_cast<float> (velocity) / 127.0f);
}

void AnthematorProcessor::noteOffFromUi (int midi)
{
    keyboardState.noteOff (1, midi, 0.0f);
}

int AnthematorProcessor::getNumPrograms()
{
    return static_cast<int> (anthem::factoryPresets().size());
}

void AnthematorProcessor::setCurrentProgram (int index)
{
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, index);
    anthem::applyFactoryPreset (apvts, currentProgram);
}

const juce::String AnthematorProcessor::getProgramName (int index)
{
    const auto& presets = anthem::factoryPresets();
    if (index < 0 || index >= static_cast<int> (presets.size()))
        return {};
    return presets[static_cast<size_t> (index)].name;
}

void AnthematorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AnthematorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (tree.isValid())
        {
            currentProgram = juce::jlimit (0, getNumPrograms() - 1,
                                           static_cast<int> (tree.getProperty ("program", currentProgram)));
            const bool hasNewControls = tree.getChildWithProperty ("id", anthem::Param::vibAmount).isValid();
            apvts.replaceState (tree);
            // Older sessions do not contain the new controls. Keep their previous sound.
            if (! hasNewControls)
            {
                auto setDefault = [this] (const char* id, float value)
                {
                    if (auto* p = apvts.getParameter (id))
                        p->setValueNotifyingHost (p->convertTo0to1 (value));
                };
                setDefault (anthem::Param::vibAmount, 0.0f);
                setDefault (anthem::Param::vibSpeed, 0.48f);
                setDefault (anthem::Param::vibDelay, 0.0f);
                setDefault (anthem::Param::vibWheel, 1.0f);
                setDefault (anthem::Param::doubleOn, 0.0f);
                setDefault (anthem::Param::doubleMix, 0.35f);
                setDefault (anthem::Param::doubleWidth, 0.70f);
                setDefault (anthem::Param::doubleTime, 0.40f);
                setDefault (anthem::Param::doubleDetune, 0.30f);
            }
        }
    }
}

bool AnthematorProcessor::saveUserPresetFile (const juce::File& file)
{
    return anthem::saveUserPreset (apvts, file);
}

bool AnthematorProcessor::loadUserPresetFile (const juce::File& file)
{
    return anthem::loadUserPreset (apvts, file);
}

juce::AudioProcessorEditor* AnthematorProcessor::createEditor()
{
    return new AnthematorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AnthematorProcessor();
}
