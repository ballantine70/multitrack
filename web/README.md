# Browser simulation of the FM-1 firmware

The firmware's own glue (`fw/mt_glue.c`: panel input, LEDs, screen bands, audio block, master pot) compiled to WebAssembly and
driven by a simulated FM-1 panel in a page. Not an emulation of the AC79 chip: the register layer, the scan, interrupts and
timing are not simulated, so it cannot show crackle from CPU load.

Run (no installs; Python 3 only):

    cd mtrak
    python3 -m http.server -d web 8790        # open http://localhost:8790/ and press Start

Rebuild `web/mtrak.wasm` after changing the C (needs `pip install ziglang`): `sh web/build.sh`.
Tests: `node web/smoke.mjs` (the module) and `node web/worklet_test.mjs` (the audio worklet, resampling 44.1 kHz to the
browser's rate). Use Chrome, Edge, Firefox or Safari; a page opened from `file://` will not load the worklet, hence the server.
