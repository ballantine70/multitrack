#!/bin/sh
# Builds the CLAP plug-in.  Needs the CLAP headers: git clone https://github.com/free-audio/clap and set CLAP=<that>/include.
# Desktop (test) build + test, then the 64-bit ARM Linux build for Melodee on the MPC Sample (uses zig as the cross compiler:
# pip install ziglang).  Run from plugin/.
set -e
CLAP=${CLAP:-/tmp/clapsdk/include}
CF="-O2 -std=c99 -Wall -Wno-unused-function -Wno-unused-variable -I ../ext -I ../core -I $CLAP"
mkdir -p ../out
cc $CF -shared -fPIC -o ../out/mtrak.clap mt_clap.c -lm
cc -O2 -std=c99 -Wall -I $CLAP -o ../out/clap_test host_test.c -ldl -lm
(cd .. && ./out/clap_test out/mtrak.clap && mv -f out_clap_demo.wav out/clap_demo.wav)
mkdir -p ../out/Plugins
python3 -m ziglang cc -target aarch64-linux-gnu.2.28 $CF -s -shared -fPIC -o ../out/Plugins/mtrak.clap mt_clap.c -lm
