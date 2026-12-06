#!/bin/sh
# Browser build: needs only Python (pip install ziglang). Run from the project root.
set -e
python3 -m ziglang cc -target wasm32-freestanding -nostdlib -O2 -std=c99 -Wall -Wno-unused-function -Wno-unused-variable \
  -I ext -I core -I fw -Wl,--no-entry -Wl,--export-dynamic -Wl,-z,stack-size=65536 -o web/mtrak.wasm fw/emu_wasm.c
ls -l web/mtrak.wasm
