#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build FM-MultiTrack on Dinghy's platform. Stages the sources next to Dinghy's own, then runs its build.
#   fw/build_dinghy.sh [--release X.Y] [--board smk37 --model elite]   (SMK-37: dinghy/build/fm-multitrack-smk37-elite.fwsc)
# Needs the JieLi toolchain and SDK as Dinghy's build.sh does (JIELI_TOOLCHAIN, AC79_SDK; see dinghy/README.md).
# Output: dinghy/build/fm-multitrack[-X.Y].fwsc, identity FM-1_96N.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APP="$ROOT/dinghy/firmware/app"
rm -rf "$APP"; mkdir -p "$APP"
# the TOM sounds: MT_DRUM_WAVS=<dir of the WAVs> for real ones, else a synthesised stand-in (core/mt_drum_data.h is not in the repo)
[ -n "$MT_DRUM_WAVS" ] && python3 "$ROOT/tools/drum_data.py" "$MT_DRUM_WAVS"
[ -f "$ROOT/core/mt_drum_data.h" ] || python3 "$ROOT/tools/drum_data.py"
cp "$ROOT"/core/*.c "$ROOT"/core/*.h "$ROOT"/ext/*.c "$ROOT"/ext/*.h "$ROOT"/fw/mt_glue.c "$ROOT"/fw/mt_dinghy.c "$APP"/
export DINGHY_APP=firmware/app/mt_dinghy.c
export DINGHY_INC=firmware/app
export DINGHY_PKG=fm-multitrack
export DINGHY_ID_PREFIX="FM-1_96"
export DINGHY_ID="FM-1_960"
export DINGHY_DATA_FAMILY=MTRAK                  # the SMK-37 store's owner tag (our data, not another port's)
export DINGHY_SCREEN_NAME="MULTITRACK"
export DINGHY_SCREEN_COLOUR=0xF963             # the display's red, #FF2C1C
[ "$1" = "--perf" ] && { shift; export DINGHY_DEFS="-DMT_PERF=1"; export DINGHY_PKG=fm-multitrack-perf; }
exec "$ROOT/dinghy/build.sh" "$@"
