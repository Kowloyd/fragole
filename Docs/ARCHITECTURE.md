# Architecture

## Layers

    Plugin/      JUCE adapter and GUI. Host parameters, MIDI, buses, session state, screens. No DSP.
    Core/        Instrument, Voice, Parameters, State, FactoryPresets. No JUCE.
    Modulation/  Sources, connection table, voice and global modulators. No JUCE.
    Sequencer/   Pattern storage, generator, track + arrangement playback. No JUCE.
    Engines/     Six engines behind one interface. Know nothing about voices, MIDI, host or GUI.
    DSP/         Oscillators, filters, envelopes, modal bank, waveguide, shapers, limiter.

Dependencies only point downwards. Everything below `Plugin/` builds and is tested without a GUI.

## Signal flow

    host MIDI ──┐
    GUI keys ───┼─► Instrument ─► voice allocator (16 + 8 fade-out slots)
    Sequencer ──┘                      │
                                       ▼  per voice, per active engine
      EngineVoice.render ─► filter ─► amp ADSR ─► volume / pan / velocity ─► engine bus
                                                                              │
              individual stereo output  ◄── Output switch ──► main mix ─► master ─► limiter

## Module interfaces

| Interface | Contract |
|---|---|
| `EngineVoice` | `prepare` may allocate. `start`, `control`, `render`, `release` never do. `control` every 32 samples, `render` overwrites. |
| `Instrument` | `process(events, out[14], n, transport)` on the audio thread; `setParam` and `patterns()` from any thread. |
| `Sequencer` | `process(from, to)` in beats returns triggers. A pure function of position, patterns, parameters and seed. |
| `State` | Plain values: `capture`, `toText`, `fromText`, `apply`. `withSound`, `withRhythm` and `withChannel` merge one kind of preset into the current state. |

**Adding an engine or parameter:** add a row to the X-macro in `Core/Parameters.h`. The row creates the DSP index, host parameter, preset ID, knob type and test coverage.

## Data structures

- **Parameters:** one flat atomic float array (audio-thread copy smoothed at control rate, 12 ms). Booleans, choices and integers are not smoothed.
- **Step:** 8 bytes in one lock-free atomic: flags, velocity, probability, ratchet + condition, pitch, pan, micro-timing, decay. 6 tracks x 128 patterns x 32 steps.
- **Section:** 16 bytes: type, bars, repeats, evolve, one pattern per track. 32 sections.
- **State text:** `p id value`, `t track pattern header`, `s step`, `a section`, plus `m cc id` and `n name` from the plug-in. The first line carries the version; a `k` line marks a sound, rhythm or channel file.

## Decisions worth knowing

- **Own 32-sample grid.** Control updates and sequencing run on the instrument's grid, not the host's block. Output is bit-identical for every block size, which a test enforces.
- **Seeds.** Every random choice is a hash of seed, note number, track and step. The same build renders the same audio every time. Different compilers can differ in the last bits of floating point.
- **Stateless sequencer.** Loops and jumps cannot drift, double or drop notes. EVOLVE never alters the stored pattern: it is a function of position, so stopping returns to what you wrote.
- **Modal bank as rotating vectors.** Stable whatever the modulation does. A settled voice does no trigonometry.
- **Anti-aliasing.** Wavetables have one band-limited copy per octave; drive and fold use antiderivative anti-aliasing. Deep FM and hard sync still alias at extreme settings.
- **Voice stealing.** A stolen voice fades for 4 ms in a spare slot while the new note starts at once.
- **MIDI Learn** is applied on the message thread so the host can record it: up to about 17 ms of delay.

## Modulation and Morph, per control tick

    host / GUI value > morph blend > smoothing > global modulation > per-voice modulation > engine

Voice sources aimed at channel controls (cuts, sends, inserts) follow the newest note. Modulation happens in knob space, so 10 % feels the same at 50 Hz and 5 kHz.

## Where the next phases attach

| Phase | Attachment point |
|---|---|
| 6 Routing | `Instrument::channelBus` runs per channel in order 1 to 6: incoming routes, inserts, feedback, cuts, onward route. More on the six engine buses in `Instrument::process`. Engine-to-engine needs an audio input on `EngineVoice`. |
| 7 Randomise, character | `Core/Designer`: pure functions `State -> State` with a seed. A factory recipe is characters + engines + seed. |
| Later: user samples | A seventh `EngineVoice` or a new grain source. No structural change. |
