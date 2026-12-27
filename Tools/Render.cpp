#include "../Source/PluginProcessor.h"
#include "../Source/Parameters.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <iostream>
#include <vector>

namespace
{
void setParam (AnthematorProcessor& proc, const juce::String& id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sr)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        return false;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sr, static_cast<unsigned> (buffer.getNumChannels()), 24, {}, 0));
    if (writer == nullptr)
        return false;
    stream.release();
    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

juce::AudioBuffer<float> renderChord (AnthematorProcessor& proc, const std::vector<int>& notes,
                                      int velocity, double holdSeconds, double totalSeconds, double sr)
{
    const int n = static_cast<int> (totalSeconds * sr);
    juce::AudioBuffer<float> out (2, n);
    out.clear();
    const int block = 256;
    int done = 0;
    bool onSent = false;
    bool offSent = false;
    const int offAt = static_cast<int> (holdSeconds * sr);
    while (done < n)
    {
        const int chunk = std::min (block, n - done);
        juce::AudioBuffer<float> buf (2, chunk);
        juce::MidiBuffer midi;
        if (! onSent)
        {
            for (int note : notes)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, static_cast<juce::uint8> (velocity)), 0);
            onSent = true;
        }
        if (! offSent && done + chunk > offAt)
        {
            for (int note : notes)
                midi.addEvent (juce::MidiMessage::noteOff (1, note), juce::jlimit (0, chunk - 1, offAt - done));
            offSent = true;
        }
        proc.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, done, buf, c, 0, chunk);
        done += chunk;
    }
    return out;
}

void prepareDry (AnthematorProcessor& proc, int pickup, double sr)
{
    proc.setCurrentProgram (pickup == 1 ? 5 : 4);
    setParam (proc, anthem::Param::pickup, static_cast<float> (pickup));
    setParam (proc, anthem::Param::diMode, 1.0f);
    setParam (proc, anthem::Param::humanize, 0.0f);
    setParam (proc, anthem::Param::strum, 0.12f);
    setParam (proc, anthem::Param::width, 0.0f);
    setParam (proc, anthem::Param::detune, 0.0f);
    setParam (proc, anthem::Param::pickAttack, 1.0f);
    proc.prepareToPlay (sr, 256);
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    const bool presetDemos = argc > 1 && juce::String (argv[1]) == "--preset-demos";
    const juce::File outDir = presetDemos
        ? (argc > 2 ? juce::File (argv[2]) : juce::File::getCurrentWorkingDirectory())
        : (argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();

    if (presetDemos)
    {
        const double sr = 48000.0;
        AnthematorProcessor proc;
        auto writeNamed = [&] (const juce::String& name, const juce::AudioBuffer<float>& audio)
        {
            const auto file = outDir.getChildFile (name);
            if (! writeWav (file, audio, sr))
                std::cerr << "failed to write " << file.getFullPathName() << "\n";
            else
                std::cout << "wrote " << file.getFullPathName() << "\n";
        };

        auto append = [] (juce::AudioBuffer<float>& dest, const juce::AudioBuffer<float>& src)
        {
            const int at = dest.getNumSamples();
            dest.setSize (2, at + src.getNumSamples(), true, false, true);
            for (int c = 0; c < 2; ++c)
                dest.copyFrom (c, at, src, c, 0, src.getNumSamples());
        };

        auto renderPhrase = [&] (const std::vector<std::vector<int>>& notes, int velocity,
                                 double noteSeconds, double gapSeconds)
        {
            juce::AudioBuffer<float> out (2, 0);
            for (const auto& chord : notes)
            {
                auto part = renderChord (proc, chord, velocity, noteSeconds, noteSeconds + gapSeconds, sr);
                append (out, part);
            }
            return out;
        };

        juce::AudioBuffer<float> chords (2, 0);
        juce::AudioBuffer<float> solos (2, 0);
        const std::vector<std::vector<int>> chordHits {
            { 45, 52, 57, 61, 64 },
            { 50, 57, 62, 66, 69 },
            { 43, 50, 55, 59, 62, 67 },
        };
        const std::vector<std::vector<int>> soloLine {
            { 64 }, { 67 }, { 69 }, { 71 }, { 69 }, { 67 }, { 64 },
        };

        for (int i = 8; i <= 12; ++i)
        {
            proc.setCurrentProgram (i);
            proc.prepareToPlay (sr, 256);
            append (chords, renderPhrase (chordHits, 104, 1.35, 0.35));
            juce::AudioBuffer<float> gap (2, static_cast<int> (0.45 * sr));
            gap.clear();
            append (chords, gap);
        }
        for (int i = 13; i <= 16; ++i)
        {
            proc.setCurrentProgram (i);
            proc.prepareToPlay (sr, 256);
            append (solos, renderPhrase (soloLine, 108, 0.55, 0.08));
            juce::AudioBuffer<float> gap (2, static_cast<int> (0.55 * sr));
            gap.clear();
            append (solos, gap);
        }

        writeNamed ("new_chord_presets_demo.wav", chords);
        writeNamed ("new_solo_presets_demo.wav", solos);
        return 0;
    }

    const double sr = 48000.0;
    AnthematorProcessor proc;

    auto writeNamed = [&] (const juce::String& name, const juce::AudioBuffer<float>& audio)
    {
        const auto file = outDir.getChildFile (name);
        if (! writeWav (file, audio, sr))
            std::cerr << "failed to write " << file.getFullPathName() << "\n";
        else
            std::cout << "wrote " << file.getFullPathName() << "\n";
    };

    for (int pickup : { 0, 1 })
    {
        prepareDry (proc, pickup, sr);
        const juce::String tag = pickup == 0 ? "bridge" : "neck";
        for (int midi : { 40, 45, 50, 55, 59, 64 })
            writeNamed ("dry-" + tag + "-open-" + juce::String (midi) + ".wav",
                        renderChord (proc, { midi }, 110, 2.4, 2.6, sr));

        writeNamed ("dry-" + tag + "-chord-E.wav",
                    renderChord (proc, { 40, 47, 52, 56, 59, 64 }, 104, 3.2, 3.5, sr));
        writeNamed ("dry-" + tag + "-chord-A.wav",
                    renderChord (proc, { 45, 52, 57, 61, 64 }, 104, 3.2, 3.5, sr));
        writeNamed ("dry-" + tag + "-chord-G.wav",
                    renderChord (proc, { 43, 50, 55, 59, 62, 67 }, 104, 3.2, 3.5, sr));
        writeNamed ("dry-" + tag + "-heldout-B3.wav",
                    renderChord (proc, { 59 }, 110, 2.4, 2.6, sr));
        writeNamed ("dry-" + tag + "-heldout-Am.wav",
                    renderChord (proc, { 45, 52, 57, 60, 64 }, 104, 3.0, 3.3, sr));
        writeNamed ("dry-" + tag + "-triad-A.wav",
                    renderChord (proc, { 45, 49, 52 }, 104, 2.8, 3.1, sr));
    }

    // Full-effects original progression.
    proc.setCurrentProgram (0);
    proc.prepareToPlay (sr, 256);
    {
        const double bpm = 72.0;
        const int beats = 16;
        const int n = static_cast<int> (sr * 60.0 / bpm * beats) + static_cast<int> (sr * 2.0);
        juce::AudioBuffer<float> out (2, n);
        out.clear();
        const int block = 256;
        const double spb = sr * 60.0 / bpm;
        struct Hit { int beat; std::vector<int> notes; int vel; int len; };
        const std::vector<Hit> hits {
            { 0, { 50, 57, 62, 66, 69 }, 104, 2 },
            { 2, { 45, 52, 57, 61, 64 }, 100, 2 },
            { 4, { 47, 54, 59, 62, 66 }, 102, 2 },
            { 6, { 43, 50, 55, 59, 62, 67 }, 108, 2 },
            { 8, { 48, 55, 60, 64, 67 }, 100, 2 },
            { 10, { 45, 52, 57, 60, 64 }, 102, 2 },
            { 12, { 50, 57, 62, 66, 69 }, 110, 4 },
        };
        int done = 0;
        while (done < n)
        {
            const int chunk = std::min (block, n - done);
            juce::AudioBuffer<float> buf (2, chunk);
            juce::MidiBuffer midi;
            for (const auto& h : hits)
            {
                const int on = static_cast<int> (std::llround (h.beat * spb));
                const int off = static_cast<int> (std::llround ((h.beat + h.len) * spb)) - 16;
                for (int note : h.notes)
                {
                    if (on >= done && on < done + chunk)
                        midi.addEvent (juce::MidiMessage::noteOn (1, note, static_cast<juce::uint8> (h.vel)), on - done);
                    if (off >= done && off < done + chunk)
                        midi.addEvent (juce::MidiMessage::noteOff (1, note), off - done);
                }
            }
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                out.copyFrom (c, done, buf, c, 0, chunk);
            done += chunk;
        }
        writeNamed ("demo-wide-sustain-chords.wav", out);
    }

    proc.setCurrentProgram (2);
    proc.prepareToPlay (sr, 256);
    writeNamed ("demo-neck-chord.wav", renderChord (proc, { 43, 50, 55, 59, 62, 67 }, 104, 3.0, 3.6, sr));
    proc.setCurrentProgram (7);
    proc.prepareToPlay (sr, 256);
    writeNamed ("demo-tape-wash.wav", renderChord (proc, { 50, 57, 62, 66, 69 }, 108, 3.4, 4.2, sr));

    // Vibrato and doubler demonstration.
    proc.setCurrentProgram (1);
    setParam (proc, anthem::Param::vibAmount, 0.0f);
    setParam (proc, anthem::Param::doubleOn, 0.0f);
    proc.prepareToPlay (sr, 256);
    writeNamed ("demo-vibrato-off.wav", renderChord (proc, { 64 }, 108, 2.4, 2.8, sr));
    setParam (proc, anthem::Param::vibAmount, 0.72f);
    setParam (proc, anthem::Param::vibSpeed, 0.55f);
    setParam (proc, anthem::Param::vibDelay, 0.28f);
    proc.prepareToPlay (sr, 256);
    writeNamed ("demo-vibrato-on.wav", renderChord (proc, { 64 }, 108, 2.4, 2.8, sr));
    setParam (proc, anthem::Param::vibAmount, 0.0f);
    setParam (proc, anthem::Param::doubleOn, 1.0f);
    setParam (proc, anthem::Param::doubleMix, 0.62f);
    setParam (proc, anthem::Param::doubleWidth, 0.9f);
    setParam (proc, anthem::Param::doubleTime, 0.45f);
    setParam (proc, anthem::Param::doubleDetune, 0.4f);
    proc.prepareToPlay (sr, 256);
    writeNamed ("demo-doubler-on.wav", renderChord (proc, { 50, 57, 62, 66, 69 }, 108, 2.6, 3.2, sr));
    return 0;
}
