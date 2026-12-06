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

What changed from the Felucca-based firmware: MASTER, the 24-bit scaling, the update path, the boot guard and the crash
screen are the platform's; the audio block is 256 frames (8 x 32); no MIDI, save or USB-specific features are used yet.
