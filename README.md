# Xenochord

A chord-progression generator fused with a 3-oscillator polyphonic synth, packaged as a VST3
instrument. It writes progressions in ordinary 12-tone tuning **or** in microtonal tunings, and
plays them on its own synth.

## Harmony engine

| Control | What it does |
|---|---|
| **Tuning** | 12, 17, 19, 22, 24, 31, 41, 53-EDO · 5-limit JI · 7-limit JI · Harmonic 8–16 · Bohlen-Pierce (13 steps per tritave, non-octave) |
| **Scale** | Major, Minor, Dorian, Phrygian, Lydian, Mixolydian, Harmonic/Melodic Minor, Neutral (Rast), Septimal Minor, Overtone, Pentatonic. Each scale is fitted to the nearest steps of the chosen tuning. |
| **Root** | Note the tuning is anchored to (C3–B4) |
| **Chords** | Progression length, 2–8 |
| **Complexity** | Chance of 7ths, 9ths and sus chords |
| **Micro Color** | Nudges chord tones one tuning step off the scale. In 12-EDO that gives chromatic alterations; in 31/41/53-EDO, small microtonal inflections. |
| **Voicing** | Close (voice-led: each chord picks the inversion nearest to the previous one), Open (drop-2), Wide spread |
| **Bass Note** | Adds the chord root an octave/period below |
| **Generate** | Rolls a new progression (built from functional root motion, ending on a cadence) |

The progression is stored as scale degrees plus fixed random choices. Changing Tuning, Scale,
Complexity, Color or Voicing **re-voices the same progression**, so you can hear one progression
in 12-EDO, then 31-EDO, then 7-limit JI. Generate is the only thing that picks new chords.

**Chord cards:** click and hold a card to hear it. Right-click a card to re-roll just that chord.
The **tuning wheel** shows every step of the tuning (bold ticks are scale tones), a faint
12-EDO reference ring outside it, and the current chord drawn as a polygon with its root in pink.

**Chord names:** in 12-EDO you get letter names (Cmaj7, F#m7b5…). In other tunings you get a Roman
numeral plus the chord's intervals in cents. The prefix shows the size of the third:
`-` subminor (~267¢), `~` neutral (~350¢), `+` supermajor (~435¢+).

## Playing it

- **Play** runs the built-in sequencer. It follows the host transport and tempo when the host is
  playing, and uses its own **Tempo** otherwise.
- **Pattern:** Block, Strum or Pulse. **Rate** sets the Pulse step size. **Beats/Chord** sets how long
  each chord lasts. (With the arp on, the arp decides the rhythm.)
- **MIDI Mode → Chord Trigger:** white keys from C4 upward trigger chords 1, 2, 3… (black keys are
  ignored). Velocity is respected.
- **MIDI Mode → Microtonal Keys:** every MIDI key is one step of the current tuning, counted
  from the root note. In 31-EDO, the 31 keys above the root span one octave.

## Arpeggiator

Turn on **ARP ON** and every chord, whether from the sequencer, a chord-trigger key, a clicked
card or keys held in Microtonal Keys mode, is played as an arpeggio.

**Tempo sync:** while your DAW is playing, the arp locks to the project's tempo *and* beat grid,
even with Xenochord's own Play button off. Steps land on the grid and Euclidean patterns start on
the bar. When the DAW is stopped it keeps running at the project tempo (the Tempo knob is used
only if the host reports no tempo, e.g. in the standalone app). The header shows
**SYNCED TO HOST** or **FREE (HOST STOPPED)**.

| Mode | What it does |
|---|---|
| Up / Down / Up-Down | The classics |
| **Converge** | Outside in: lowest, highest, 2nd lowest, 2nd highest… |
| **Diverge** | Inside out, starting from the middle of the chord |
| **Thumb** | Bass note on every other step, alternating with the other tones climbing |
| **Pinky** | Same idea with the top note as the pedal |
| **Random Walk** | Moves up or down one (sometimes two) notes at random, never jumping across the chord |
| **Fragments** | Plays random 2–3 note shards of the chord instead of single notes |
| **Spiral** | Plays up the chord, then again an octave higher each pass (Octaves sets how far) |
| **Step Drift** | Each pass climbs one step of the current tuning. In 53-EDO that's a tiny microtonal drift |
| **Golden** | Picks notes by the golden ratio: an order that never quite repeats |

- **Rate** 1/4 to 1/32 including triplets. **Octaves** 1–4. **Gate** is note length. **Swing** delays the off-beats.
- **Steps / Hits**: a Euclidean rhythm. *Hits* notes are spread as evenly as possible over *Steps*.
  Try 3/8, 5/8, 5/16 or 7/12. The dots in the header show the pattern and the current step.
- **Ratchet**: chance that a note plays twice in its step. **Chance**: chance that a hit plays at all.

## MIDI out

Xenochord can send its notes (chords, arp, everything) out as MIDI to drive other instruments.
Turn **SYNTH ON** off to use it purely as a MIDI generator.

| Output | Use it for |
|---|---|
| **Notes (12-TET)** | Normal MIDI notes, rounded to the nearest piano key. Exact in 12-EDO. |
| **MPE (pitch bend)** | Each note on its own channel (2–16) with a pitch bend, so any MPE synth plays exact microtonal pitches. Match the synth's bend range to **MPE Bend** (default 48). **Doesn't work through Ableton Live**, which merges plugin MIDI onto one channel. Use it in Bitwig, Reaper and similar hosts. |
| **MTS-ESP (tuned)** | **The one to use for microtonal tunings in Ableton.** Xenochord sends plain notes and broadcasts its tuning with MTS-ESP, and MTS-ESP-compatible synths on any track retune to match. Requires the free MTS-ESP library from oddsound.com. Only one tuning source can be active at a time. |

**Routing in Ableton Live:** put Xenochord on a MIDI track. On a second MIDI track with your other
instrument, set *MIDI From* to the Xenochord track and choose **Xenochord** in the chooser below
it, then set *Monitor* to **In**. Press Play on Xenochord (or play its keys) and the second
instrument plays along.

## Synth

3 oscillators (Sine/Triangle/Saw/Square/Noise, band-limited saw and square), each with octave,
semitone, fine and level · state-variable filter (LP24/LP12/HP12/BP12) with drive, envelope
amount and key tracking · filter ADSR and amp ADSR · LFO (sine/triangle/random) to pitch and
cutoff · chorus · reverb · master. 32 voices. Double-click any knob to reset it.

## Installing on Mac (Apple Silicon and Intel)

1. On the repo's **Actions** tab, open the latest run and download **Xenochord-Mac** under *Artifacts*.
   Inside are `Xenochord.vst3.zip`, `Xenochord.component.zip` (Audio Unit) and `Xenochord.app.zip` (standalone).
2. Unzip, then copy `Xenochord.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and/or `Xenochord.component`
   to `~/Library/Audio/Plug-Ins/Components/` (in Finder: Cmd+Shift+G and paste the path).
3. The build isn't signed with an Apple Developer ID, so run this once in Terminal or macOS will call it "damaged":
   ```
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Xenochord.vst3 ~/Library/Audio/Plug-Ins/Components/Xenochord.component
   ```
4. In Live: *Settings → Plug-Ins* → turn on Audio Units and/or VST3 → **Rescan**.

The MTS-ESP library on Mac lives at `/Library/Application Support/MTS-ESP/libMTS.dylib` (installed by ODDSound's free installer).

## Installing on Windows (prebuilt)

1. Unzip `Xenochord-Windows.zip`.
2. Copy the whole `Xenochord.vst3` folder into `C:\Program Files\Common Files\VST3\`.
3. Rescan plugins in your DAW (in Ableton Live: *Settings → Plug-Ins* → turn on
   **Use VST3 Plug-In System Folders** → **Rescan**). It's an **instrument**, so put it on a MIDI track.

`Xenochord.exe` is a standalone version that runs without a DAW.

> The prebuilt Windows files were cross-compiled from Linux (MinGW + JUCE 7.0.12) and haven't
> been tested on a real Windows machine yet. If anything misbehaves, build from source with
> Visual Studio (below).

To rebuild that way: `cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
-DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DXENOCHORD_JUCE_DIR=/path/to/JUCE-7.0.12`

## Building

Requires CMake 3.22+ and a C++17 compiler (Visual Studio 2022, Xcode, or GCC/Clang).
CMake downloads JUCE 8 automatically.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Xenochord_VST3
```

The plugin is written to `build/Xenochord_artefacts/Release/VST3/Xenochord.vst3`. Copy it to:

- Windows: `C:\Program Files\Common Files\VST3\`
- macOS: `~/Library/Audio/Plug-Ins/VST3/` (if macOS blocks it, run `xattr -cr ~/Library/Audio/Plug-Ins/VST3/Xenochord.vst3`)
- Linux: `~/.vst3/`

There is also a Standalone app target (`Xenochord_Standalone`).

**No compiler?** Push this folder to a GitHub repo. The included workflow
(`.github/workflows/build.yml`) builds Windows, macOS (universal) and Linux VST3s, runs
pluginval on each, and attaches the plugins as downloadable artifacts on the Actions tab.

### Headless test tool

`cmake -S . -B build -DXENOCHORD_BUILD_TOOLS=ON` adds `XenoRender`. It renders demo WAVs in
several tunings, checks the audio for NaNs, silence and clipping, tests the microtonal-keys mode
and state save/restore, and saves a UI screenshot.

## License

MTS-ESP master library © ODDSound Ltd, under a permissive license (see `ThirdParty/MTS-ESP/LICENSE`).


JUCE is dual-licensed under AGPLv3 and a commercial license. Releasing builds of this plugin
requires following the AGPLv3 or holding a JUCE license.
