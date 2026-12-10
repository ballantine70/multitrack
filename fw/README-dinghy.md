# FM-MultiTrack on Dinghy's platform

`dinghy/` is a copy of [zvenson/dinghy](https://github.com/zvenson/dinghy) (GPL-3.0; v0.6.1 plus our changes to
`tools/build.py`: the app file, include path, package name, identity and loader screen come from environment variables).
Its `platform.c` brings the updater and USB rescue, USB-MIDI and TRS MIDI, USB audio, keys, knobs, LEDs, the screen and
flash storage. `fw/mt_dinghy.c` is the app: the same core and glue as the earlier firmware (`fw/mt_glue.c`).

    tools: JieLi toolchain (dinghy/tools/get_toolchain.sh) and SDK tag AC79NN_SDK_V1.2.1_2023-12-13 in ~/fw-AC79_AIoT_SDK
    fw/build_dinghy.sh            ->  dinghy/build/fm-multitrack.fwsc   (identity FM-1_960)
    fw/build_dinghy.sh --perf     ->  dinghy/build/fm-multitrack-perf.fwsc  (shows mean/worst render time per block, us)

Install with the Firmware Hub or `tools/fm1_install.py` (Dinghy's own copy) over USB; rescue by holding OCT- at power-on.
The identity FM-1_96N is unregistered: Dinghy's docs say there is no registry, so check with the hub before releasing.

MIDI (USB and the TRS IN jack): notes in on every channel, pitch bend +-2 semitones, programme change 0..99, all notes
off; keys and sequencer notes out over USB on channel 1; a MIDI clock leads the sequencer when one arrives (START and
STOP follow it; the tempo shows in amber). Not yet: clock out, mod wheel, CC7 volume.

Songs: SAVE opens the SAVE page. Keys 1-8 pick one of eight slots, SAVE again writes it, OCT+ loads it (sequencer
stopped; the sound pauses for a quarter of a second while flash is erased). A song is the programmes you changed, the four
sequences with their notes, the chorus and sequencer settings (not the delay) (`core/mt_save.c`, tested by `tests/save_test.c`). The last
song loaded or saved comes back at power-on. KNOB 3 on that page sets the MIDI channel (OMNI, 1-16), KNOB 4 the sync (AUTO
or INTERNAL); both are kept. Slots are 5 sectors each (`SLOT_SECT` in `dinghy/firmware/src/store.h`, one of our changes
to Dinghy), at 0x97000-0xBEFFF; the store has its own magic, so another firmware's data in it is ignored and overwritten.

Recording: SCL picks the track, REC on an empty sequence records a first loop on it, and overdub arms the selected track on entry (see the manual or the header of `core/mt_ctl.c`). The delay is on the second GLO page and follows the tempo or the external clock; it adds about 88 KB to the app's pool (277 KB of 344 KB used).

What changed from the Felucca-based firmware: MASTER, the 24-bit scaling, the update path, the boot guard and the crash
screen are the platform's; the audio block is 256 frames (8 x 32).
