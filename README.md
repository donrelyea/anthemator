# Anthemator

Anthemator is a guitar instrument by Relyea for long, sustained, wide chords. Version 1 focuses on rhythm chords. The dry guitar is synthesized from a physical model of a picked steel string and magnetic pickups. No guitar samples are played back.

Formats: VST3, AU, and Standalone. macOS builds are universal (`arm64` + `x86_64`). The AU is a music device, so hosts such as Reason can load it as an instrument. The plugin ID is unique, so Anthemator can be installed beside Chugginator.

## Sound

The target is the early classic-rock rhythm sound: a late-1960s single-cutaway guitar, very light top strings over fuller bass strings, standard tuning, and layered takes. Each MIDI chord is assigned to strings and frets, then strummed. Width, detune, and strum control four slightly different takes, two toward the left and two toward the right.

Pickups:

- **Bridge High-Output** — default. Dry, this is a close-miked high-output bridge humbucker: fuller low end, a mid peak, and a rounded top. Through the amp the target is thicker, vintage-leaning saturation with a heavy midrange push and a rounder top end.
- **Neck Wide Single-Coil** — tighter bass, more upper-mid bark, and less output than the bridge pickup.
- **Both Pickups** — a blend of the two.

**Dry DI** bypasses the wah, tone stack, tape delay, amp, and cabinet, and plays one unlayered guitar so the raw synthesized plucks can be compared.

**Pick Attack** is on by default. It adds a short, randomized pick scrape to the first few milliseconds of each note.

Pitch bend, vibrato, and the sustain pedal are supported. Vibrato Amount, Speed, Delay, and Mod Wheel Vibrato set how wide, how fast, and how soon the pitch moves. The mod wheel still adds vibrato on top of the Amount control. Held keys keep the strings ringing. Chord changes damp unused strings so the next shape stays clear.

## Signal chain

Guitar, input trim, parked wah used as a midrange filter, EQ, tape delay, cranked amp, attenuator, cabinet, doubler, graphic EQ, limiter, then output trim.

The four layered takes are separate guitar performances, controlled by Width, Detune, and Strum. The Doubler is a later copy of the finished sound, with its own mix, width, time, and detune. It sits just before the graphic EQ.

## Presets

Factory presets keep the original order, then add chord and solo patches: Wide Anthem, Long Ring, Neck Single-Coil, Both Pickups, Dry DI Bridge, Dry DI Neck, Tight Rhythm, Tape Echo Wash, Chord Power Stack, Chord Neck Wash, Chord Open Ring, Chord Mid Bark, Chord Tape Double, Solo Singing Lead, Solo Neck Melody, Solo Wide Lead, and Solo Fast Run.

Chord presets stay in the sustained classic-rock rhythm character, with different pickup, strum, width, tape, and doubler settings. Solo presets narrow the layered takes, shorten the strum, and use vibrato on held notes. Solo Fast Run keeps vibrato mostly on the mod wheel so quicker lines stay in tune.

User presets save as `.anthempreset` files in:

- macOS: `~/Library/Application Support/Relyea/Anthemator/Presets/`
- Other platforms: the user application-data folder under `Relyea/Anthemator/Presets/`

## Calibration

Dry plucks were tuned against openly licensed DI recordings used only for analysis. Those recordings are not in this repository. No dry recording of the exact target guitar or its bridge pickup was available, so the bridge model combines the closest DI references with published pickup traits. The neck model uses the available P-90 DI chords plus a light-string neck-pickup set. See `docs/calibration.md`.

## Build

Requirements: CMake 3.22+, a C++20 compiler. JUCE 8 is fetched automatically.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build --output-on-failure
```

On macOS the configure step produces universal VST3, AU, and Standalone binaries.

## Identity

- Product: Anthemator
- Vendor: Relyea
- Bundle ID: `com.relyea.anthemator`
- Manufacturer code: `Rely`
- Plugin code: `Anth`
