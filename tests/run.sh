#!/bin/sh
# Builds and runs every test, then the scripted demo.  cd to the project root first.
set -e
mkdir -p out
[ -f core/mt_drum_data.h ] || python3 tools/drum_data.py
CF="-O2 -std=c99 -Wall -Wno-unused-function -Wno-unused-variable -I ext -I core"
for t in seq synth ctl save drum step; do cc $CF -o out/${t}_test tests/${t}_test.c -lm; out/${t}_test; done
cc $CF -o out/demo host/demo.c -lm; out/demo
cc $CF -I fw -o out/fm1_sim fw/hostsim.c -lm; out/fm1_sim
