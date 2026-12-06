#!/bin/sh
# VST3 build (Steinberg VST 3.8 SDK, MIT): desktop build + test, then the 64-bit ARM Linux bundle for Melodee. Run from plugin/vst3.
#   git clone --depth 1 --recurse-submodules --shallow-submodules https://github.com/steinbergmedia/vst3sdk /tmp/vst3sdk   (or set VST3SDK)
#   pip install ziglang   (cross compiler for the ARM build)
set -e
S=${VST3SDK:-/tmp/vst3sdk}
SDK="$S/public.sdk/source/main/pluginfactory.cpp $S/public.sdk/source/main/linuxmain.cpp $S/public.sdk/source/common/commoniids.cpp $S/public.sdk/source/common/pluginview.cpp
 $S/public.sdk/source/vst/vstaudioeffect.cpp $S/public.sdk/source/vst/vstcomponent.cpp $S/public.sdk/source/vst/vstcomponentbase.cpp $S/public.sdk/source/vst/vsteditcontroller.cpp
 $S/public.sdk/source/vst/vstparameters.cpp $S/public.sdk/source/vst/vstbus.cpp $S/public.sdk/source/vst/vstinitiids.cpp
 $S/base/source/fobject.cpp $S/base/source/fstring.cpp $S/base/source/fdebug.cpp $S/base/source/baseiids.cpp $S/base/source/updatehandler.cpp $S/base/source/fstreamer.cpp
 $S/base/source/fbuffer.cpp $S/base/source/timer.cpp $S/base/thread/source/flock.cpp
 $S/pluginterfaces/base/funknown.cpp $S/pluginterfaces/base/coreiids.cpp $S/pluginterfaces/base/ustring.cpp $S/pluginterfaces/base/conststringtable.cpp"
CXXF="-std=c++17 -O2 -DRELEASE=1 -w -I $S -I . -fPIC"
CF="-O2 -std=c99 -Wall -Wno-unused-function -Wno-unused-variable -I ../../ext -I ../../core -fPIC"
mkdir -p ../../out/Plugins/Multi-Trak.vst3/Contents/aarch64-linux ../../out/vst3_host
# desktop: library + test
cc $CF -c mt_engine.c -o ../../out/vst3_host/mt_engine.o
c++ $CXXF -shared -Wl,--no-undefined -o ../../out/vst3_host/mtrak.so mt_vst3.cpp $SDK ../../out/vst3_host/mt_engine.o
c++ $CXXF -g -o ../../out/vst3_host/vst3_test vst3_test.cpp $S/public.sdk/source/common/memorystream.cpp $(echo $SDK | tr ' ' '\n' | grep -v 'pluginfactory\|linuxmain') -ldl
../../out/vst3_host/vst3_test ../../out/vst3_host/mtrak.so
# ARM
python3 -m ziglang cc -target aarch64-linux-gnu.2.28 $CF -c mt_engine.c -o ../../out/vst3_host/mt_engine_arm.o
python3 -m ziglang c++ -target aarch64-linux-gnu.2.28 $CXXF -s -shared -o ../../out/Plugins/Multi-Trak.vst3/Contents/aarch64-linux/Multi-Trak.so mt_vst3.cpp $SDK ../../out/vst3_host/mt_engine_arm.o
