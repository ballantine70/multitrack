# Earlier Felucca-based port (superseded)

**The current firmware is built on Dinghy: see `README-dinghy.md`.** This file describes the first port, on Felucca's HAL. `mt_fm1.c` and `build-entry.patch` are kept for reference and are not maintained: they lack MIDI, saving, the delay and the track-select changes. `mt_glue.c` and `hostsim.c` are shared with the Dinghy build.

Files here:

| file | what |
|---|---|
| `mt_glue.c` | Hardware-independent glue: matrix buttons/keys/encoders to `mt_ev_t`, an event queue (main loop to audio interrupt), master pot, LED state, changed-band screen updates, audio block. |
| `hostsim.c` | Fake FM-1 HAL under that same glue, with a script and checks. Writes `out/fm1_sim.wav` and screenshots `out/fm1_*.ppm`. |
| `mt_fm1.c` | The firmware itself: one compilation unit on Felucca's HAL (boot, TIMER5 scan, ALNK0 audio ISR, main loop, crash screen). |
| `build-entry.patch` | Three-line change to Felucca's `tools/build.py` so it can build another entry file. |

## Test without hardware

    cc -O2 -std=c99 -Wall -Wno-unused-function -I ext -I core -I fw -o out/fm1_sim fw/hostsim.c -lm && out/fm1_sim

This covers the glue, not the register layer or the timing on the chip.

## Build for the FM-1

Needs Felucca's build set-up (JieLi toolchain, Docker on a Mac; see its `BUILDING.md`). The build runs in a container that
sees only the Felucca checkout, so put this project inside it:

    cd Felucca
    patch -p1 < /path/to/mtrak/fw/build-entry.patch
    cp -r /path/to/mtrak mtrak
    FELUCCA_ENTRY=mtrak/fw/mt_fm1.c FELUCCA_INC=mtrak/core:mtrak/ext:mtrak/fw \
    FELUCCA_CPU2=0 FELUCCA_SIZE=0 python3 tools/build.py

The result is `build/felucca.fwsc` (copy it to `FM-MultiTrack.fwsc`), flashed as Felucca is. `FELUCCA_INC` has to come first: Felucca's `firmware/src` holds
files with the same names as ours (`mt_core.c`, `mt_seq.c`, `mt_tables.h`).

**Not yet built.** This was written without the JieLi toolchain. The entry file passes a host-compiler syntax check against
the real BSP headers; a first target build may still need small fixes (build.py's own checks, the section sizes in `app.ld`).
Recovery: hold OCT- and OCT+ for 5 s while it runs to enter the USB updater (UPDATE MODE on the screen); a build that dies twice within 30 s drops into it too (same boot guard as Felucca). Felucca or M-VAVE firmware can then be flashed back the usual way.
firmware can be flashed back the usual way.

## What it does and does not do yet

Does: the 6-voice engine, chorus, unison, 6-track sequencer, all 100 programmes, panel as on the Multi-Trak sheet, 30 Hz screen with
band updates, button/key LEDs, MASTER pot.

Does not: SAVE to flash (the SAVE button shows a message only), MIDI in/out and USB audio (no USB or UART code is included),
key velocity or aftertouch (fixed velocity 100), CPU-load display. The engine runs at 44100 Hz against the
codec's 44117.6 Hz (0.7 cent sharp). Render cost on the AC79 is unmeasured: if the audio glitches, watch `mt_max_us` and
`mt_late` (in `mt_fm1.c`) with Felucca's `fm1t memr`; 128 frames is 2.9 ms.

## Browser simulation

`web/` runs this glue in a browser behind a simulated panel (see `web/README.md`): `python3 -m http.server -d web 8790`.
