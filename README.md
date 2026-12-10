# FM-MultiTrack

Firmware project (a Sequential Circuits Multi-Trak emulation) to make the M-VAVE FM-1 behave like a Sequential Circuits Multi-Trak (model 615): its sound engine, its
programme matrix and its six-track sequencer. It replaces Felucca's mode instead of extending it (Felucca is fixed at four
parts).

# Background

Back in the late 1980s I managed to pick up a cheap Multi-Trak. It was a cantankerous creature: Sequential's response to the DX7 was to create an analogue synth with a very unfriendly "digital" interface - one knob to control all parameters, accessed via a button array. This recreation might not be totally accurate, but it recounts the spirit, and also the very limited yet creatively provoking 6-track sequencer.

## Layout
- `core/mt_core.c, mt_tables.h`  one voice: oscillator, 4-pole low-pass, VCA, three ADSRs and an LFO stepped every 7 ms (fixed point)
- `core/mt_synth.c`  six voices behind an allocator, UNISON, stereo chorus
- `core/mt_seq.c`    sequencer: 6 tracks, 4 sequences, 1600 notes, record / overdub / autocorrect / append / truncate / erase / clock
- `core/mt_ctl.c`    the application: FM-1 panel events -> Multi-Trak functions (map in the file header)
- `core/mt_ui.c`     240x240 display
- `core/mt_bank.c`   programme bank (placeholders: see below)
- `ext/`             dsp helpers and tables from Felucca-Engines (MIT, see LICENSE-MIT-Felucca-Engines)
- `host/demo.c`      scripted session -> `out/demo.wav`, `out/demo_*.ppm`;  `host/sdl_app.c` interactive front end (never compiled)
- `tests/run.sh`     all tests + demo

## Panel map
PLAY start/stop (REC held: record a new basic track; in overdub with REC held: truncate) - REC record switch - HOME/EDIT/SEQ/GLO pages
(EDIT again: matrix row A..D; SEQ again: sequence A..D) - ENV/LFO: EDIT on row C/B - FX chorus on/off - ARP metronome - GLO held + first six
keys: track switches (arm when recording, mute when playing), keys 7..10 sequences A..D - REC held + first six keys: erase track - SEQ held + REC:
append to the sequence on KNOB 2 - OCT-/OCT+ octave - SELECT speed - ALGORITHM track - PRESETS programme (keyboard, or the selected track on the
SEQ page) - KNOB 1..4: HOME cutoff, resonance, filter env, release; EDIT row, column, value, value x4; SEQ autocorrect, append-to; GLO chorus depth, rate.
SCL selects the track (the record track while recording). SAVE sets `app.save_req` (the platform persists the bank).

## Not done / not known
- Programmes 00..99 (as on the original's display and the manual's sheets) are the original Set A, transcribed by hand from the handwritten sheets in the owner's manual (p.72 on). A blank cell is 0. Handwriting that was doubtful is listed in `notes.txt`; value maps (cutoff, envelope times) are still uncalibrated against hardware. Set B and the sysex dumps are not used.
- Every value-to-Hz / seconds / octave map is a guess until compared with a real unit (list in `core/mt_core.c`, `mt_tables.h`).
- Not implemented: MIDI in/out and clock (`app_midi_note` exists), tape/sysex dump, footswitch, transpose, tuning, programme save to flash.
- Unison is six oscillators into one filter, not six voices. Chorus is mine (about 9 ms delay), depth and rate are panel-style knobs.
- Sequencer tick resolution is the 32-sample audio block. Autocorrect moves note starts only.
- The FM-1 port (drivers, audio, screen, panel scan, flash) is not written. Felucca's `firmware/bsp` and `hal` are the likely base.
- `host/sdl_app.c` has never been compiled.

## CLAP plug-in (Melodee on the MPC Sample)
`plugin/mt_clap.c` wraps the voice engine (six voices, 100 programmes, chorus) as a CLAP instrument; the sequencer is left to the host.
- Build: `cd plugin && sh build.sh` (needs the CLAP headers, `CLAP=<clap>/include`, and `pip install ziglang` for the ARM build). Output: `out/mtrak.clap` (desktop, tested by `host_test.c`) and `out/Plugins/mtrak.clap` (aarch64 Linux).
- Parameters: 0..40 are the current programme's A0..D9 + chorus, 41 programme, 42/43 chorus depth/rate, 44 volume. State holds the whole bank (edits survive). Pitch bend +-2 semitones; velocity maps to the velocity-sensitivity fields.
- Pitch: the engine's mapping is note + coarse - 24, so a programme with coarse 12 sounds an octave below the key. Octave shift is the host's.
- Not tested on the MPC. Not done: its own screen page, presets as CLAP preset-load, mod wheel/aftertouch, more than one instance in a process (dsp.c has file-scope tables).

## VST3 plug-in (programmes as presets)
`plugin/vst3/` is the same engine as a VST3 instrument (Steinberg VST 3.8 SDK, MIT). The 100 programmes are a VST 3 program list, which is how hosts list presets; they are numbered 00..99 as on the original sheets. Choosing one loads its factory values into the working patch (parameters 0..40); edits stay in the working patch and are saved with the project. Chorus depth/rate and pitch bend (+-2 semitones) are parameters. Build and test: `cd plugin/vst3 && sh build.sh` (needs the SDK clone and `pip install ziglang`); output `out/Plugins/Multi-Trak.vst3/Contents/aarch64-linux/Multi-Trak.so`. Not tested on the MPC.

## FM-1 firmware

`fw/` holds the M-VAVE FM-1 port (glue, firmware entry, host simulation); see `fw/README.md`. Test: `cc ... fw/hostsim.c` there.
