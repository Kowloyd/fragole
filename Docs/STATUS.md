# Status against the specification

> **Branch `nastavak`: written, not compiled, not tested.** Everything marked "New" below was added after the last build, at the owner's request not to build yet. `main` holds the last version that compiled and passed all 65 tests. Expect compile errors and wrong levels until the first build here.
> First steps once building is approved: build the core and tests, fix what they find, run `Tools/match_loudness.py`, then build the plug-in on all three systems (Actions > build > Run workflow).

Version 0.4. "Done" means implemented, reachable in the GUI and covered by an automated test.

| Spec section | State | Detail |
|---|---|---|
| 3 Impact | Done | All listed generators and parameters, layered hits, time-reversed impacts |
| Added | Done | **Air** on every engine (driven top end plus hiss that follows attacks) and **Tonality** on the resonator (100 % = pitched and bell-like, 0 % = dense metal or wood noise) |
| ADSR per channel | Done | On every channel strip and engine page. In One-Shot mode the note runs A, D, then R by itself; otherwise note-off starts R |
| Lo Cut / Hi Cut | Done | On every channel, 24 dB per octave, before the individual outputs |
| Timing | Done | Attack time of every factory sound (12 ms at most), all inserts, echoes in all delay types, glitch bursts and all factory rhythms are tested against the beat grid. Odd-length patterns only in the Polymeter group or with the Polymeter control, and they return to step 1 every 4 bars |
| Time signatures | Done | Follows the host's signature, also when it changes mid-song; own setting for 13 signatures. Accents, generator, arrangement and Morph use real bars. Patterns written for another bar length restart on the bar line (Fit To Bar) |
| Half / double time | Done | Switch under PLAY, automatable, changes on the bar line; effects keep the song tempo |
| Programming patterns | Done | Draw steps and eight lanes, NEW, live REC from MIDI or the on-screen keys into the selected track, UNDO and REDO (60 steps), copy, paste, Euclid, save as a rhythm |
| Sound policy | Done | The preset bank, the generator and EVOLVE contain no melodic pitch steps (enforced by a test). Pitch per step is still available by hand |
| 4 Resonator | Done | 28 models, up to 3 at once, 6 exciters. Models are approximations from mode tables, not measured instruments |
| 5 Granular | Done | 6 procedural sources. "Position" moves through timbre, because there is no buffer |
| 6 Noise / Glitch | Done | 10 sources, all listed processors, Glitch Burst |
| 7 Synth Percussion | Partial | 4 oscillators with every listed modulation, 16-harmonic editor. **Missing: drawable wavetable editor** (8 built-in frames instead) |
| 8 Texture | Done | 7 generators, 2 layers |
| 9 Sound Character Generator | New | 12 characters, combinable, with amount, blend, spread, complexity, brightness, resonance, density and decay. Rule-based and seeded |
| 10 Voices, MIDI | Done | Poly / mono / unison, glide, stealing modes, sustain, bend, wheel, both aftertouch types, MIDI Learn, key zones. Per-voice modulation through the matrix |
| 11 Track sequencers | Done | 32 steps, 128 patterns, 21 divisions, conditions, ratchets, Euclid, generator with lock, EVOLVE |
| 12 Global sequencer | Partial | 32-section arrangement with repeats and evolve. **Missing: scene changes per section, transitions** |
| 13 Modulation matrix | Done | 30 sources, 32 connections with amount, direction and a second scaling source (via). Any continuous control can be a target: right-click it. Discrete controls cannot be modulated |
| 14 Morph | Done | Four scenes, XY pad, edge sliders, random morph, optional rhythm settings. Continuous controls glide; switches change on the bar line. Scenes share the pattern bank. **Missing: scene lock against overwriting** |
| 15 Routing matrix | New | Every channel can feed Main or any other channel: serial, parallel and hybrid. Backward routes and self feedback are delayed and soft-clipped. **Missing: graphical cable editor** |
| 16 Effects | Partial | Reverb and delay (7 modes each), two inserts per channel with 13 types (saturation, tape, clipper, bitcrush, wavefold, ring mod, frequency shift, pitch shift, short delay, transient, compressor, stutter, reverse), safety limiter.  New: three-band master EQ, width, mono bass, glue compressor. **Missing: spectral freeze** |
| 17 Randomisation | New | Design, Vary, Random Rhythm, Random Everything; seed, engine choice, channel lock, control lock, track lock, undo and redo (40 steps) |
| 18 Presets | New | 500 sounds: 42 made by hand and measured, 458 recipes built by the designer from characters and a seed. The recipes have not been rendered, heard or level-matched. 82 rhythms. Browser with search, category, engine, favourites, note preview, A/B |
| 19 GUI | Partial | Main, Engines, Sequencer, Effects, Modulation, Morph; new: Design (characters, random, spectrum, last hit, master) and sound browser. 75 to 150 % |
| 20 Platforms | Partial | See below |

## What was tested, and where

Linux x64, GCC 13: 65 core tests, plug-in checks through the real AudioProcessor and editor, VST3 and Standalone compile. Address, undefined-behaviour and thread sanitizers are clean on the core tests (thread sanitizer: stability group).

**Not tested:** macOS, Windows, AU, any real DAW, pluginval, a physical MIDI controller. The CI workflow is written but has not run.
First listening feedback (less bell and gamelan, more high end) is applied; the revised presets have not been heard yet. Levels, tuning, spectra and tails were measured.

## CPU (one core of a shared cloud CPU, 48 kHz, 16 voices)

    Impact             16 voices  average  15.8%  worst block  94.4% of one core
    Resonator          16 voices  average  15.2%  worst block  22.2% of one core
    Granular           16 voices  average   3.8%  worst block   6.7% of one core
    Noise / Glitch     16 voices  average  13.1%  worst block  24.2% of one core
    Synth Percussion   16 voices  average   8.9%  worst block  16.2% of one core
    Texture            16 voices  average  16.3%  worst block  34.1% of one core
    ALL SIX            16 voices  average  55.2%  worst block  92.4% of one core

## Left after the first build

1. Compile, run all tests, repair.
2. Match loudness, listen to the 458 recipes, replace the weak ones.
3. Phase 9: CPU. Texture and Impact are the most expensive; worst case is all six engines with 16 voices.
4. Phase 10: macOS, Windows, Linux builds, pluginval, a real DAW, signing.
5. Not started: drawable wavetable editor, graphical routing editor, arrangement automation of Morph scenes, scene lock.
