# FM-MultiTrack

Firmware for the M-VAVE FM-1 that turns it into an emulation of the Sequential Circuits Multi-Trak (model 615): six voices
with the original's programme matrix, 100 factory programmes (Set A), a stereo chorus, a tempo-synced delay and a six-track
sequencer. It runs on Dinghy's platform (USB-MIDI, TRS MIDI, updater and rescue, storage).

**Status:** work in progress, tested on one FM-1. Confirmed on hardware: engine, chorus, sequencer, programmes, USB and TRS
MIDI. Built and tested on the desktop only: song save and load, the delay, track select and overdub changes, clock lock
quality. Value maps (filter cutoff, envelope times) are not calibrated against an original unit.

The user manual is a Claude Doc: https://claude.ai/artifact/RSm6wpqAwiRre48F9uYA61

## Background

Back in the late 1980s I managed to pick up a cheap Multi-Trak. It was a cantankerous creature: Sequential's response to the DX7 was to create an analogue synth with a very unfriendly "digital" interface - one knob to control all parameters, accessed via a button array. This recreation might not be totally accurate, but it recounts the spirit, and also the very limited yet creatively provoking 6-track sequencer.

## Build and install

    fw/build_dinghy.sh            ->  dinghy/build/fm-multitrack.fwsc      (identity FM-1_960)
    fw/build_dinghy.sh --perf     ->  dinghy/build/fm-multitrack-perf.fwsc (shows render time per block)
    ./tests/run.sh                    all host tests and the demo
    sh web/build.sh                   browser simulation (run from the repository root)

SMK-37 Elite (untested on hardware): `fw/build_dinghy.sh --board smk37 --model elite` -> `dinghy/build/fm-multitrack-smk37-elite.fwsc`
(identity SMK-37 Elite_990, the model name M-Vave's updater expects; `--model pro` and `--model mke` build the other two names).
Same app, with the keybed's velocity, the outer keys (C3..E3, G#5..C6) as notes and the pitch wheel as a bend (+-2 semitones).
The 16 pads are a drum machine after the Sequential TOM: LEFT opens its page; the top row plays eight sounds (bass, snare,
two toms, open and closed hi-hat, crash, claps), the bottom row plays them reversed. Pad velocity sets the volume; per sound
tuning (32 steps), volume (0..7) and pan (L C R). REC records into one of 98 patterns of 1..8 bars with a metronome and error
correct (1/4 .. 1/96); NOTE REPEAT is erase-instrument, FX improv, ARP the metronome, PLAY stops/starts, REC held + PLAY erases
the pattern, OCT-/OCT+ pick the pattern. Patterns are saved with the song (SAVE page).
On the SMK-37 the four app knobs (KNOB 1..4 in this document) are the panel's K5..K8; K1 is MASTER and K2 is SELECT (tempo).
RIGHT opens a step sequencer on the same pads: 16, 32, 48 or 64 steps (KNOB 1), eight patterns (OCT-/OCT+), six synth tracks
with note, velocity and gate per step and eight drum lanes. Pads toggle steps (top row first, SCL for the next 16), ALGORITHM
picks the track, PRESETS its programme, KNOBS 2..4 edit the selected step's note, velocity and gate, the keybed enters notes
step by step, NOTE REPEAT mutes a track, PLAY starts/stops, REC held + PLAY clears the track. It shares the six voices with the
linear sequencer, so run one at a time. Its patterns and the TOM's are saved and loaded with the song. The sounds are not in this repository: `tools/drum_data.py DIR`
builds `core/mt_drum_data.h` from eight WAVs (Bass, Snare, Tom A, Tom B, Hat Opened, Hat Closed, Crash, Clap), with
`MT_DRUM_WAVS=DIR fw/build_dinghy.sh`; with none, a synthesised stand-in is used. Faders and the mod wheel are not used yet. Songs use the SMK store's own owner tag (`MTRAK`). Back to stock: M-Vave's updater.

The build needs the JieLi toolchain and SDK; see `fw/README-dinghy.md`. Install the `.fwsc` with the Firmware Hub or
`dinghy/tools/fm1_install.py`. Rescue: hold OCT- at power-on. Keep a copy of a package you know works.

## What it does

- **Engine:** six voices, the Multi-Trak patch matrix (A0..D9 plus chorus), UNISON, pitch bend, 100 programmes (00..99).
- **Effects:** stereo chorus (depth, rate), and a mono-in stereo delay whose time follows the tempo or the external MIDI
  clock (1/16, 1/8, dotted 1/8, 1/4, dotted 1/4; feedback; level). The delay line holds about a second, so longer times are halved.
- **Sequencer:** four sequences (A to D), six tracks each, 1,600 notes shared, record, overdub, autocorrect, append,
  truncate, erase, per-track programme and mute, metronome, per-sequence tempo.
- **MIDI:** USB and TRS notes in, pitch bend, programme change, MIDI clock in (START and STOP follow it), notes out over USB.
- **Songs:** eight slots in flash, restored at power-on (the last song used).

## Panel map

| control | job |
|---|---|
| PLAY | start / stop. With REC held: erase the sequence and record a new first loop on the selected track. In overdub with REC held: truncate |
| REC | tap on an empty sequence: record a first loop on the selected track (starts on the first note, REC again ends it). From play: overdub on the selected track. In overdub: back to play |
| SCL | select track: steps through tracks 1 to 6; while recording it arms only that track |
| HOME, EDIT, SEQ | pages. EDIT again: matrix row A to D. SEQ again: sequence A to D |
| ENV, LFO | EDIT page on row C (filter) or row B (LFO, oscillator envelope) |
| FX | chorus on or off in the programme |
| ARP | metronome |
| GLO | chorus page; tap again for the delay page. Held with keys 1 to 6: arm a track (recording) or mute it (playing); keys 7 to 10: sequence A to D |
| REC held + keys 1 to 6 | erase that track (stopped) |
| SEQ held + REC | append the current sequence to the one set on KNOB 2 |
| SAVE | SAVE page: keys 1 to 8 pick a slot, SAVE again writes, OCT+ loads (stopped only) |
| OCT-, OCT+ | octave (both: reset) |
| SELECT | tempo; ALGORITHM: track 1 to 6; PRESET: programme 00 to 99 (keyboard, or the selected track on the SEQ page) |
| KNOBS 1 to 4 | HOME: cutoff, resonance, filter envelope, release. EDIT: row, column, value, value x4. SEQ: autocorrect, append-to. GLO chorus: depth, rate. GLO delay: time, feedback, level. SAVE: KNOB 3 MIDI channel, KNOB 4 sync |

The full map is in the header of `core/mt_ctl.c`.

## Layout

- `core/` the application, no hardware in it: `mt_core.c` and `mt_tables.h` (one voice), `mt_synth.c` (voice allocator, unison, chorus, delay), `mt_seq.c` (sequencer), `mt_ctl.c` (panel to functions), `mt_ui.c` (240x240 display), `mt_bank.c` (programmes), `mt_save.c` (song format)
- `fw/mt_dinghy.c`, `fw/mt_glue.c` the FM-1 firmware: the Dinghy app entry and the hardware-independent glue. `fw/README-dinghy.md` has the details
- `dinghy/` a vendored copy of [zvenson/dinghy](https://github.com/zvenson/dinghy) (GPL-3.0, v0.6.1) with small build changes
- `ext/` DSP helpers and tables from Felucca-Engines (MIT, see `ext/LICENSE-MIT-Felucca-Engines`)
- `tests/` host tests (sequencer, synth, control layer, save format); `host/demo.c` scripted session to `out/demo.wav`
- `web/` browser simulation; `plugin/` CLAP and VST3 builds of the voice engine
- `data_set_a.txt`, `notes.txt` the programme data transcribed from the owner's manual, and the doubtful readings

## Not done / not known

- Programmes 00..99 are the original Set A, transcribed by hand from the handwritten sheets in the owner's manual. A blank cell is 0. Set B and sysex dumps are not used.
- Every value-to-Hz / seconds / octave map is a guess until compared with a real unit (list in `core/mt_core.c`, `mt_tables.h`).
- Not implemented: step sequencer, MIDI clock out, mod wheel and CC7, key velocity (fixed at 100), tape and sysex dump, footswitch, transpose, tuning. Delay settings are not saved with songs. Stack and split are dropped.
- Unison is six oscillators into one filter, not six voices. The chorus is original (about 9 ms delay).
- The engine runs at 44100 Hz against the codec's 44117.6 Hz (about 0.7 cent sharp).
- Render time is about 2.9 ms of 5.8 ms per 256-frame block at maximum polyphony, measured before the delay was added.

## CLAP and VST3 plug-ins

`plugin/mt_clap.c` wraps the voice engine (six voices, 100 programmes, chorus) as a CLAP instrument; the sequencer is left to
the host. `plugin/vst3/` is the same engine as a VST3 instrument with the 100 programmes as a program list. Neither has
the delay or the newer controls, and neither has been tested on an MPC. Build: `cd plugin && sh build.sh` (needs the CLAP
headers, `CLAP=<clap>/include`, and `pip install ziglang`); VST3: `cd plugin/vst3 && sh build.sh` (needs the VST 3 SDK).

## Licence

GPL-3.0 (`LICENSE`), because it builds on Dinghy. The files in `ext/` are MIT.
