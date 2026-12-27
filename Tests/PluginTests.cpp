#include "../Source/PluginProcessor.h"
#include "../Source/Parameters.h"
#include "../Source/Presets.h"
#include "../Source/dsp/GuitarEngine.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace
{
int gFails = 0;

void expect (bool cond, const juce::String& msg)
{
    if (! cond)
    {
        std::cerr << "FAIL: " << msg << std::endl;
        ++gFails;
    }
    else
    {
        std::cout << "PASS: " << msg << std::endl;
    }
}

bool finiteBounded (const juce::AudioBuffer<float>& b, float limit = 1.5f)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float s = b.getSample (c, i);
            if (! std::isfinite (s) || std::abs (s) > limit)
                return false;
        }
    return true;
}

float rms (const juce::AudioBuffer<float>& b, int start, int count)
{
    double acc = 0.0;
    int n = 0;
    const int end = std::min (b.getNumSamples(), start + count);
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = std::max (0, start); i < end; ++i)
        {
            const float s = b.getSample (c, i);
            acc += static_cast<double> (s) * static_cast<double> (s);
            ++n;
        }
    return n > 0 ? static_cast<float> (std::sqrt (acc / n)) : 0.0f;
}

float stereoDiff (const juce::AudioBuffer<float>& b, int start, int count)
{
    if (b.getNumChannels() < 2)
        return 0.0f;
    double acc = 0.0;
    int n = 0;
    const int end = std::min (b.getNumSamples(), start + count);
    for (int i = std::max (0, start); i < end; ++i)
    {
        const float d = b.getSample (0, i) - b.getSample (1, i);
        acc += static_cast<double> (d) * static_cast<double> (d);
        ++n;
    }
    return n > 0 ? static_cast<float> (std::sqrt (acc / n)) : 0.0f;
}

float estimateF0 (const juce::AudioBuffer<float>& b, double sr, float fmin, float fmax)
{
    const int start = static_cast<int> (0.08 * sr);
    const int end = std::min (b.getNumSamples(), static_cast<int> (0.40 * sr));
    const int n = end - start;
    if (n < 256)
        return 0.0f;

    int order = 1;
    while ((1 << order) < n * 4)
        ++order;
    const int nfft = 1 << order;
    std::vector<float> re (static_cast<size_t> (nfft), 0.0f), im (static_cast<size_t> (nfft), 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * static_cast<float> (i) / static_cast<float> (n - 1));
        re[static_cast<size_t> (i)] = b.getSample (0, start + i) * w;
    }

    for (int i = 1, j = 0; i < nfft; ++i)
    {
        int bit = nfft >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
        {
            std::swap (re[static_cast<size_t> (i)], re[static_cast<size_t> (j)]);
            std::swap (im[static_cast<size_t> (i)], im[static_cast<size_t> (j)]);
        }
    }
    for (int len = 2; len <= nfft; len <<= 1)
    {
        const float ang = -2.0f * juce::MathConstants<float>::pi / static_cast<float> (len);
        const float wlenRe = std::cos (ang);
        const float wlenIm = std::sin (ang);
        for (int i = 0; i < nfft; i += len)
        {
            float wr = 1.0f, wi = 0.0f;
            for (int j = 0; j < len / 2; ++j)
            {
                const int u = i + j;
                const int v = i + j + len / 2;
                const float vr = re[static_cast<size_t> (v)] * wr - im[static_cast<size_t> (v)] * wi;
                const float vi = re[static_cast<size_t> (v)] * wi + im[static_cast<size_t> (v)] * wr;
                re[static_cast<size_t> (v)] = re[static_cast<size_t> (u)] - vr;
                im[static_cast<size_t> (v)] = im[static_cast<size_t> (u)] - vi;
                re[static_cast<size_t> (u)] += vr;
                im[static_cast<size_t> (u)] += vi;
                const float nwr = wr * wlenRe - wi * wlenIm;
                wi = wr * wlenIm + wi * wlenRe;
                wr = nwr;
            }
        }
    }

    const int kMin = std::max (1, static_cast<int> (std::floor (fmin * nfft / sr)));
    const int kMax = std::min (nfft / 2 - 2, static_cast<int> (std::ceil (fmax * nfft / sr)));
    int bestK = kMin;
    float bestMag = -1.0f;
    for (int k = kMin; k <= kMax; ++k)
    {
        const float mag = re[static_cast<size_t> (k)] * re[static_cast<size_t> (k)] + im[static_cast<size_t> (k)] * im[static_cast<size_t> (k)];
        if (mag > bestMag)
        {
            bestMag = mag;
            bestK = k;
        }
    }
    auto magAt = [&] (int k)
    {
        return std::sqrt (re[static_cast<size_t> (k)] * re[static_cast<size_t> (k)] + im[static_cast<size_t> (k)] * im[static_cast<size_t> (k)]);
    };
    const float a = magAt (bestK - 1);
    const float c = magAt (bestK);
    const float d = magAt (bestK + 1);
    const float denom = a - 2.0f * c + d;
    const float shift = std::abs (denom) < 1.0e-12f ? 0.0f : 0.5f * (a - d) / denom;
    return (static_cast<float> (bestK) + shift) * static_cast<float> (sr) / static_cast<float> (nfft);
}

float brightness (const juce::AudioBuffer<float>& b, double sr)
{
    const int start = static_cast<int> (0.10 * sr);
    const int end = std::min (b.getNumSamples(), static_cast<int> (0.40 * sr));
    int crossings = 0;
    for (int i = start + 1; i < end; ++i)
    {
        const float a = b.getSample (0, i - 1);
        const float c = b.getSample (0, i);
        if ((a < 0.0f && c >= 0.0f) || (a >= 0.0f && c < 0.0f))
            ++crossings;
    }
    return static_cast<float> (crossings);
}

void setParam (AnthematorProcessor& proc, const juce::String& id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

juce::AudioBuffer<float> renderNotes (AnthematorProcessor& proc, double sr,
                                      const std::vector<int>& notes, int vel,
                                      double noteSeconds, double totalSeconds, bool noteOff,
                                      int bend = 8192, int mod = 0, bool pedal = false)
{
    const int n = static_cast<int> (totalSeconds * sr);
    juce::AudioBuffer<float> out (2, n);
    out.clear();
    const int block = 256;
    const int offAt = static_cast<int> (noteSeconds * sr);
    int done = 0;
    bool sentOn = false;
    bool sentOff = false;
    while (done < n)
    {
        const int chunk = std::min (block, n - done);
        juce::AudioBuffer<float> buf (2, chunk);
        juce::MidiBuffer midiBuf;
        if (! sentOn)
        {
            midiBuf.addEvent (juce::MidiMessage::pitchWheel (1, bend), 0);
            midiBuf.addEvent (juce::MidiMessage::controllerEvent (1, 1, mod), 0);
            if (pedal)
                midiBuf.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            for (int note : notes)
                midiBuf.addEvent (juce::MidiMessage::noteOn (1, note, static_cast<juce::uint8> (vel)), 0);
            sentOn = true;
        }
        if (noteOff && ! sentOff && done + chunk > offAt)
        {
            for (int note : notes)
                midiBuf.addEvent (juce::MidiMessage::noteOff (1, note), juce::jlimit (0, chunk - 1, offAt - done));
            sentOff = true;
        }
        proc.processBlock (buf, midiBuf);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, done, buf, c, 0, chunk);
        done += chunk;
    }
    return out;
}

juce::File snapshotFile (int argc, char** argv)
{
    if (argc > 1 && juce::String (argv[1]).isNotEmpty())
        return juce::File (juce::String (argv[1]));
    if (auto* env = std::getenv ("ANTHEMATOR_SNAPSHOT_PATH"))
        if (juce::String (env).isNotEmpty())
            return juce::File (juce::String (env));

    const juce::File artifacts ("/opt/cursor/artifacts");
    if (artifacts.isDirectory() && artifacts.hasWriteAccess())
        return artifacts.getChildFile ("anthemator-ui.png");

    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("anthemator-ui.png");
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;

    AnthematorProcessor proc;
    proc.prepareToPlay (sr, 256);
    expect (proc.acceptsMidi() && ! proc.isMidiEffect(), "plugin accepts MIDI as an instrument");

    const char* originalNames[] = {
        "Wide Anthem", "Long Ring", "Neck Single-Coil", "Both Pickups",
        "Dry DI Bridge", "Dry DI Neck", "Tight Rhythm", "Tape Echo Wash"
    };
    expect (proc.getNumPrograms() >= 17, "factory presets include the new chord and solo patches");
    for (int i = 0; i < 8; ++i)
        expect (proc.getProgramName (i) == originalNames[i],
                juce::String ("original preset order kept: ") + originalNames[i]);
    expect (proc.getProgramName (8).startsWith ("Chord "), "new chord presets follow the original bank");
    expect (proc.getProgramName (13).startsWith ("Solo "), "solo presets follow the chord presets");

    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        proc.setCurrentProgram (i);
        proc.prepareToPlay (sr, 256);
        auto audio = renderNotes (proc, sr, { 50, 57, 62 }, 104, 0.5, 0.9, true);
        expect (finiteBounded (audio) && rms (audio, 0, audio.getNumSamples()) > 0.0004f,
                juce::String ("preset finite/bounded: ") + proc.getProgramName (i));
        float peak = 0.0f;
        for (int c = 0; c < audio.getNumChannels(); ++c)
            peak = std::max (peak, audio.getMagnitude (c, 0, audio.getNumSamples()));
        expect (peak <= 1.0f, juce::String ("preset stays under full scale: ") + proc.getProgramName (i));
    }

    // Existing presets keep vibrato and the doubler off, matching earlier sessions.
    for (int i = 0; i < 8; ++i)
    {
        proc.setCurrentProgram (i);
        expect (proc.apvts.getRawParameterValue (anthem::Param::vibAmount)->load() < 0.02f,
                juce::String ("original preset vibrato off: ") + proc.getProgramName (i));
        expect (proc.apvts.getRawParameterValue (anthem::Param::doubleOn)->load() < 0.5f,
                juce::String ("original preset doubler off: ") + proc.getProgramName (i));
    }
    proc.setCurrentProgram (13);
    expect (proc.apvts.getRawParameterValue (anthem::Param::vibAmount)->load() > 0.15f,
            "Solo Singing Lead uses vibrato");
    proc.setCurrentProgram (12);
    expect (proc.apvts.getRawParameterValue (anthem::Param::doubleOn)->load() > 0.5f,
            "Chord Tape Double uses the doubler");

    // Dry DI bridge and neck stay finite and audibly different.
    {
        auto renderDry = [&] (int preset)
        {
            proc.setCurrentProgram (preset);
            setParam (proc, anthem::Param::diMode, 1.0f);
            setParam (proc, anthem::Param::humanize, 0.0f);
            setParam (proc, anthem::Param::pickAttack, 0.0f);
            setParam (proc, anthem::Param::strum, 0.0f);
            proc.prepareToPlay (sr, 256);
            return renderNotes (proc, sr, { 52 }, 110, 0.6, 0.7, false);
        };
        auto bridge = renderDry (4);
        auto neck = renderDry (5);
        expect (finiteBounded (bridge) && finiteBounded (neck), "dry pickup renders stay finite");
        const float bridgeZ = brightness (bridge, sr);
        const float neckZ = brightness (neck, sr);
        expect (std::abs (bridgeZ - neckZ) > 4.0f, "neck and bridge dry plucks are distinct");
    }

    // Open strings land near the expected pitch in Dry DI.
    proc.setCurrentProgram (4);
    setParam (proc, anthem::Param::diMode, 1.0f);
    setParam (proc, anthem::Param::humanize, 0.0f);
    setParam (proc, anthem::Param::strum, 0.0f);
    setParam (proc, anthem::Param::pickAttack, 0.0f);
    for (int midi : { 40, 45, 50, 55, 59, 64 })
    {
        proc.prepareToPlay (sr, 256);
        auto audio = renderNotes (proc, sr, { midi }, 110, 0.6, 0.7, false);
        const float expectHz = anthem::midiHz (midi);
        const float f0 = estimateF0 (audio, sr, expectHz * 0.85f, expectHz * 1.15f);
        const float cents = (f0 > 0.0f) ? 1200.0f * std::log2 (f0 / expectHz) : 999.0f;
        expect (finiteBounded (audio), "open string finite midi=" + juce::String (midi));
        expect (std::abs (cents) < 40.0f, "open string pitch midi=" + juce::String (midi) + " cents=" + juce::String (cents, 1));
    }

    // Held chord keeps ringing.
    proc.setCurrentProgram (0);
    proc.prepareToPlay (sr, 256);
    auto held = renderNotes (proc, sr, { 50, 57, 62, 66 }, 104, 2.2, 2.3, false);
    const float heldLate = rms (held, static_cast<int> (1.6 * sr), static_cast<int> (0.3 * sr));
    const float heldEarly = rms (held, static_cast<int> (0.08 * sr), static_cast<int> (0.2 * sr));
    expect (heldEarly > 0.002f && heldLate > heldEarly * 0.08f, "held chord still sings after 1.6 s");

    // Note-off reaches a quiet tail. Check the dry string, not the tape-delay tail.
    proc.setCurrentProgram (4);
    setParam (proc, anthem::Param::diMode, 1.0f);
    setParam (proc, anthem::Param::release, 0.15f);
    proc.prepareToPlay (sr, 256);
    auto stopped = renderNotes (proc, sr, { 52 }, 110, 0.25, 0.9, true);
    const float tail = rms (stopped, static_cast<int> (0.75 * sr), static_cast<int> (0.12 * sr));
    expect (tail < 0.02f, "note-off reaches a quiet tail");

    // Sustain pedal holds the note after key-up.
    proc.setCurrentProgram (1);
    proc.prepareToPlay (sr, 256);
    auto pedalled = renderNotes (proc, sr, { 52 }, 110, 0.20, 1.0, true, 8192, 0, true);
    const float pedalLate = rms (pedalled, static_cast<int> (0.70 * sr), static_cast<int> (0.15 * sr));
    expect (pedalLate > 0.002f, "sustain pedal holds the note after key-up");

    // Pitch bend raises pitch.
    proc.setCurrentProgram (4);
    setParam (proc, anthem::Param::diMode, 1.0f);
    setParam (proc, anthem::Param::strum, 0.0f);
    setParam (proc, anthem::Param::humanize, 0.0f);
    proc.prepareToPlay (sr, 256);
    auto bent = renderNotes (proc, sr, { 52 }, 110, 0.6, 0.7, false, 16383, 0, false);
    const float bentHz = estimateF0 (bent, sr, 140.0f, 200.0f);
    expect (bentHz > 170.0f, "pitch bend raises E3, hz=" + juce::String (bentHz, 1));

    // Width creates a stereo difference.
    proc.setCurrentProgram (0);
    setParam (proc, anthem::Param::width, 0.95f);
    setParam (proc, anthem::Param::detune, 0.5f);
    proc.prepareToPlay (sr, 256);
    auto wide = renderNotes (proc, sr, { 50, 57, 62 }, 104, 0.8, 1.0, false);
    setParam (proc, anthem::Param::width, 0.0f);
    setParam (proc, anthem::Param::detune, 0.0f);
    proc.prepareToPlay (sr, 256);
    auto narrow = renderNotes (proc, sr, { 50, 57, 62 }, 104, 0.8, 1.0, false);
    expect (stereoDiff (wide, static_cast<int> (0.2 * sr), static_cast<int> (0.4 * sr))
                > stereoDiff (narrow, static_cast<int> (0.2 * sr), static_cast<int> (0.4 * sr)) * 1.4f,
            "width control increases stereo difference");

    // Chord change damps the previous chord.
    {
        proc.setCurrentProgram (0);
        setParam (proc, anthem::Param::delayMix, 0.0f);
        proc.prepareToPlay (sr, 256);
        const int n = static_cast<int> (1.6 * sr);
        juce::AudioBuffer<float> out (2, n);
        out.clear();
        int done = 0;
        while (done < n)
        {
            const int chunk = std::min (256, n - done);
            juce::AudioBuffer<float> buf (2, chunk);
            juce::MidiBuffer midi;
            auto addChord = [&] (int at, const std::vector<int>& notes, bool on)
            {
                if (at >= done && at < done + chunk)
                    for (int note : notes)
                        midi.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 104)
                                          : juce::MidiMessage::noteOff (1, note),
                                       at - done);
            };
            addChord (0, { 50, 57, 62, 66 }, true);
            addChord (static_cast<int> (0.55 * sr), { 50, 57, 62, 66 }, false);
            addChord (static_cast<int> (0.58 * sr), { 43, 50, 55, 59 }, true);
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                out.copyFrom (c, done, buf, c, 0, chunk);
            done += chunk;
        }
        expect (finiteBounded (out), "chord change stays finite");
        const float after = rms (out, static_cast<int> (0.70 * sr), static_cast<int> (0.2 * sr));
        expect (after > 0.002f, "second chord speaks after the change");
    }

    // Pick attack changes the first milliseconds.
    {
        proc.setCurrentProgram (4);
        setParam (proc, anthem::Param::diMode, 1.0f);
        setParam (proc, anthem::Param::humanize, 0.0f);
        setParam (proc, anthem::Param::strum, 0.0f);
        setParam (proc, anthem::Param::pickAttack, 1.0f);
        proc.prepareToPlay (sr, 256);
        auto on = renderNotes (proc, sr, { 40 }, 110, 0.25, 0.30, false);
        setParam (proc, anthem::Param::pickAttack, 0.0f);
        proc.prepareToPlay (sr, 256);
        auto off = renderNotes (proc, sr, { 40 }, 110, 0.25, 0.30, false);
        double diff = 0.0;
        const int attackN = static_cast<int> (0.008 * sr);
        for (int i = 0; i < attackN; ++i)
            diff += std::abs (on.getSample (0, i) - off.getSample (0, i));
        expect (diff > 0.005, "pick attack changes the first milliseconds");
    }

    // Mod wheel message stays finite.
    {
        juce::MidiBuffer cc;
        juce::AudioBuffer<float> buf (2, 256);
        cc.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 0);
        proc.processBlock (buf, cc);
        expect (finiteBounded (buf), "mod wheel message stays finite");
    }

    // State restore.
    proc.setCurrentProgram (2);
    setParam (proc, anthem::Param::ampGain, 0.81f);
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    AnthematorProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const float gain = restored.apvts.getRawParameterValue (anthem::Param::ampGain)->load();
    expect (std::abs (gain - 0.81f) < 0.02f, "state restore recovers amp gain");
    expect (restored.getCurrentProgram() == 2, "state restore recovers program");

    // User preset round trip.
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("anthemator-preset-test");
        dir.deleteRecursively();
        dir.createDirectory();
        anthem::setUserPresetDirectoryOverride (dir);
        proc.setCurrentProgram (1);
        setParam (proc, anthem::Param::outputTrim, -3.5f);
        auto file = dir.getChildFile ("RoundTrip.anthempreset");
        expect (proc.saveUserPresetFile (file), "user preset saved");
        proc.setCurrentProgram (0);
        expect (proc.loadUserPresetFile (file), "user preset loaded");
        const float trim = proc.apvts.getRawParameterValue (anthem::Param::outputTrim)->load();
        expect (std::abs (trim + 3.5f) < 0.05f, "user preset restores output trim");
        anthem::setUserPresetDirectoryOverride ({});
        dir.deleteRecursively();
    }

    // Vibrato amount changes a held note, and the mod wheel still adds vibrato by default.
    {
        proc.setCurrentProgram (4);
        setParam (proc, anthem::Param::diMode, 1.0f);
        setParam (proc, anthem::Param::strum, 0.0f);
        setParam (proc, anthem::Param::humanize, 0.0f);
        setParam (proc, anthem::Param::pickAttack, 0.0f);
        setParam (proc, anthem::Param::vibAmount, 0.0f);
        setParam (proc, anthem::Param::doubleOn, 0.0f);
        proc.prepareToPlay (sr, 256);
        auto plain = renderNotes (proc, sr, { 52 }, 110, 0.7, 0.8, false);
        setParam (proc, anthem::Param::vibAmount, 0.85f);
        setParam (proc, anthem::Param::vibSpeed, 0.7f);
        proc.prepareToPlay (sr, 256);
        auto sung = renderNotes (proc, sr, { 52 }, 110, 0.7, 0.8, false);
        double diff = 0.0;
        const int n = std::min (plain.getNumSamples(), sung.getNumSamples());
        for (int i = static_cast<int> (0.25 * sr); i < n; ++i)
            diff += std::abs (plain.getSample (0, i) - sung.getSample (0, i));
        expect (diff > 0.5, "vibrato amount changes a held note");
        expect (std::abs (proc.apvts.getRawParameterValue (anthem::Param::vibWheel)->load() - 1.0f) < 0.02f,
                "mod wheel vibrato defaults to full");
    }

    // Doubler changes the stereo image when enabled.
    {
        proc.setCurrentProgram (0);
        setParam (proc, anthem::Param::doubleOn, 0.0f);
        proc.prepareToPlay (sr, 256);
        auto dryish = renderNotes (proc, sr, { 50, 57, 62 }, 104, 0.6, 0.8, false);
        setParam (proc, anthem::Param::doubleOn, 1.0f);
        setParam (proc, anthem::Param::doubleMix, 0.7f);
        setParam (proc, anthem::Param::doubleWidth, 1.0f);
        proc.prepareToPlay (sr, 256);
        auto doubled = renderNotes (proc, sr, { 50, 57, 62 }, 104, 0.6, 0.8, false);
        expect (finiteBounded (doubled), "doubler stays finite");
        expect (stereoDiff (doubled, static_cast<int> (0.2 * sr), static_cast<int> (0.3 * sr))
                    > stereoDiff (dryish, static_cast<int> (0.2 * sr), static_cast<int> (0.3 * sr)) * 1.05f
                || std::abs (rms (doubled, 0, doubled.getNumSamples()) - rms (dryish, 0, dryish.getNumSamples())) > 0.002f,
                "doubler changes the rendered chord");
    }

    // Older sessions without the new controls keep the previous defaults.
    {
        proc.setCurrentProgram (0);
        setParam (proc, anthem::Param::vibAmount, 0.6f);
        setParam (proc, anthem::Param::doubleOn, 1.0f);
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize())))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            for (int i = tree.getNumChildren(); --i >= 0;)
            {
                const auto id = tree.getChild (i).getProperty ("id").toString();
                if (id == anthem::Param::vibAmount || id == anthem::Param::vibSpeed || id == anthem::Param::vibDelay
                    || id == anthem::Param::vibWheel || id == anthem::Param::doubleOn || id == anthem::Param::doubleMix
                    || id == anthem::Param::doubleWidth || id == anthem::Param::doubleTime || id == anthem::Param::doubleDetune)
                    tree.removeChild (i, nullptr);
            }
            juce::MemoryBlock oldState;
            if (auto oldXml = tree.createXml())
                juce::AudioProcessor::copyXmlToBinary (*oldXml, oldState);
            AnthematorProcessor restored;
            restored.setStateInformation (oldState.getData(), static_cast<int> (oldState.getSize()));
            expect (restored.apvts.getRawParameterValue (anthem::Param::vibAmount)->load() < 0.02f,
                    "old session restores vibrato amount off");
            expect (restored.apvts.getRawParameterValue (anthem::Param::doubleOn)->load() < 0.5f,
                    "old session restores doubler off");
            expect (std::abs (restored.apvts.getRawParameterValue (anthem::Param::vibWheel)->load() - 1.0f) < 0.02f,
                    "old session restores mod wheel vibrato");
        }
    }

    // UI snapshot.
    {
        proc.setCurrentProgram (0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        expect (editor != nullptr, "editor created");
        editor->setSize (1360, 1080);
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        expect (image.isValid() && image.getWidth() == 1360 && image.getHeight() == 1080, "UI snapshot valid");
        juce::File out = snapshotFile (argc, argv);
        out.getParentDirectory().createDirectory();
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        expect (stream.openedOk() && png.writeImageToStream (image, stream), "wrote UI snapshot");
        stream.flush();
        std::cout << "UI snapshot: " << out.getFullPathName() << std::endl;
        auto local = juce::File::getCurrentWorkingDirectory().getChildFile ("anthemator-ui.png");
        local.deleteFile();
        out.copyFileTo (local);
    }

    proc.releaseResources();
    if (gFails > 0)
    {
        std::cerr << gFails << " test(s) failed\n";
        return 1;
    }
    std::cout << "All tests passed\n";
    return 0;
}
