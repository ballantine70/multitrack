// SPDX-License-Identifier: GPL-3.0-only
// Loads the VST3 module like a host: program list, parameters, notes (pitch), programme change, state round trip.
#include <dlfcn.h>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <vector>
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstunits.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "public.sdk/source/common/memorystream.h"
using namespace Steinberg; using namespace Steinberg::Vst;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct PQ : IParamValueQueue { ParamID id; ParamValue v; tresult PLUGIN_API queryInterface(const TUID, void**) override { return kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
  ParamID PLUGIN_API getParameterId() override { return id; } int32 PLUGIN_API getPointCount() override { return 1; }
  tresult PLUGIN_API getPoint(int32, int32& o, ParamValue& x) override { o = 0; x = v; return kResultOk; }
  tresult PLUGIN_API addPoint(int32, ParamValue, int32&) override { return kResultFalse; } };
struct PC : IParameterChanges { std::vector<PQ> q; tresult PLUGIN_API queryInterface(const TUID, void**) override { return kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
  int32 PLUGIN_API getParameterCount() override { return (int32)q.size(); } IParamValueQueue* PLUGIN_API getParameterData(int32 i) override { return &q[i]; }
  IParamValueQueue* PLUGIN_API addParameterData(const ParamID&, int32&) override { return nullptr; } };
struct EL : IEventList { std::vector<Event> e; tresult PLUGIN_API queryInterface(const TUID, void**) override { return kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
  int32 PLUGIN_API getEventCount() override { return (int32)e.size(); } tresult PLUGIN_API getEvent(int32 i, Event& x) override { x = e[i]; return kResultOk; }
  tresult PLUGIN_API addEvent(Event&) override { return kResultFalse; } };

static std::vector<float> run(IAudioProcessor* ap, int n, PC* pc, EL* el, double)
{
    std::vector<float> l(n), r(n), out;
    float* ch[2] = {l.data(), r.data()};
    AudioBusBuffers ob{}; ob.numChannels = 2; ob.channelBuffers32 = ch;
    ProcessData d{}; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = n; d.numOutputs = 1; d.outputs = &ob;
    d.inputParameterChanges = pc; d.inputEvents = el;
    ap->process(d);
    return l;
}
static double freq(const std::vector<float>& x, size_t a, size_t b, double sr)
{
    size_t i, c = 0; double first = 0, last = 0;
    for (i = a + 1; i < b; i++) if (x[i - 1] <= 0 && x[i] > 0) { double f = i - x[i] / (x[i] - x[i - 1]); if (!c) first = f; last = f; c++; }
    return c < 3 ? 0 : (c - 1) * sr / (last - first);
}
static Event noteEv(int type, int pitch, int off) { Event e{}; e.type = (uint16)type; e.sampleOffset = off; if (type == Event::kNoteOnEvent) { e.noteOn.pitch = (int16)pitch; e.noteOn.velocity = 1.0f; } else { e.noteOff.pitch = (int16)pitch; } return e; }

int main(int argc, char** argv)
{
    void* so = dlopen(argc > 1 ? argv[1] : "mtrak.so", RTLD_NOW);
    if (!so) { printf("dlopen: %s\n", dlerror()); return 1; }
    auto entry = (bool (*)(void*))dlsym(so, "ModuleEntry");
    auto getf = (IPluginFactory * (*)()) dlsym(so, "GetPluginFactory");
    CHECK(entry && getf, "exports");
    entry(so);
    IPluginFactory* fac = getf();
    CHECK(fac->countClasses() == 2, "two classes");
    TUID pid{}, cid{};
    for (int i = 0; i < 2; i++) { PClassInfo ci; fac->getClassInfo(i, &ci); if (!strcmp(ci.category, kVstAudioEffectClass)) memcpy(pid, ci.cid, 16); else memcpy(cid, ci.cid, 16); }
    IComponent* comp = nullptr; IEditController* ctl = nullptr;
    CHECK(fac->createInstance(pid, IComponent::iid, (void**)&comp) == kResultOk && comp, "component");
    CHECK(fac->createInstance(cid, IEditController::iid, (void**)&ctl) == kResultOk && ctl, "controller");
    CHECK(comp->initialize(nullptr) == kResultOk && ctl->initialize(nullptr) == kResultOk, "init");
    IAudioProcessor* ap = nullptr; comp->queryInterface(IAudioProcessor::iid, (void**)&ap); CHECK(ap, "audio processor");
    IUnitInfo* ui = nullptr; ctl->queryInterface(IUnitInfo::iid, (void**)&ui); CHECK(ui, "unit info");
    CHECK(ui->getProgramListCount() == 1, "one program list");
    ProgramListInfo pli{}; ui->getProgramListInfo(0, pli); CHECK(pli.programCount == 100, "100 programmes (%d)", pli.programCount);
    { String128 nm; ui->getProgramName(pli.id, 8, nm); char c[40]; for (int k = 0; k < 39; k++) { c[k] = (char)nm[k]; if (!nm[k]) break; } c[39] = 0; CHECK(!strcmp(c, "08 LEAD I"), "name '%s'", c); }
    CHECK(ctl->getParameterCount() == 45, "45 params (%d)", ctl->getParameterCount());
    { bool found = false; for (int i = 0; i < ctl->getParameterCount(); i++) { ParameterInfo pi; ctl->getParameterInfo(i, pi); if (pi.flags & ParameterInfo::kIsProgramChange) { found = true; CHECK(pi.stepCount == 99 && pi.id == pli.id, "program param"); } } CHECK(found, "program-change parameter"); }
    for (double sr : {44100.0, 48000.0}) {
        ProcessSetup ps{}; ps.processMode = kRealtime; ps.symbolicSampleSize = kSample32; ps.maxSamplesPerBlock = 512; ps.sampleRate = sr;
        SpeakerArrangement out = SpeakerArr::kStereo; ap->setBusArrangements(nullptr, 0, &out, 1);
        CHECK(ap->setupProcessing(ps) == kResultOk, "setup");
        comp->setActive(true); ap->setProcessing(true);
        PC pc; pc.q.resize(1); pc.q[0].id = 41; pc.q[0].v = 3.0 / 99;      // SQUARE
        EL el; el.e.push_back(noteEv(Event::kNoteOnEvent, 69, 10));
        std::vector<float> all;
        for (int b = 0; b < (int)(sr / 512); b++) { auto y = run(ap, 512, b ? nullptr : &pc, b ? nullptr : &el, sr); all.insert(all.end(), y.begin(), y.end()); }
        double f = freq(all, all.size() / 4, all.size() * 3 / 4, sr), pk = 0; for (float v : all) pk = std::fmax(pk, std::fabs(v));
        CHECK(std::fabs(f - 220.0) < 1.5, "%.0f Hz: A4 on coarse 12 -> 220 Hz (%.2f)", sr, f);
        CHECK(pk > 0.05 && pk <= 1.0, "level %.3f", pk);
        el.e.clear(); el.e.push_back(noteEv(Event::kNoteOffEvent, 69, 0));
        std::vector<float> rel; for (int b = 0; b < (int)(sr * 2 / 512); b++) { auto y = run(ap, 512, nullptr, b ? nullptr : &el, sr); rel.insert(rel.end(), y.begin(), y.end()); }
        pk = 0; for (size_t i = rel.size() - 2000; i < rel.size(); i++) pk = std::fmax(pk, std::fabs(rel[i]));
        CHECK(pk < 0.002, "silent after release (%.4f)", pk);
        ap->setProcessing(false); comp->setActive(false);
    }
    /* controller mirrors a programme change: set the programme, the cutoff takes programme 8's value (81/127) */
    ctl->setParamNormalized(41, 8.0 / 99);
    CHECK(std::fabs(ctl->getParamNormalized(20) - 81.0 / 127) < 1e-6, "controller loads programme values (%.4f)", ctl->getParamNormalized(20));
    /* state: edit cutoff, save from the processor, load into a fresh pair */
    { PC pc; pc.q.resize(2); pc.q[0].id = 41; pc.q[0].v = 8.0 / 99; pc.q[1].id = 20; pc.q[1].v = 10.0 / 127; run(ap, 64, &pc, nullptr, 48000);
      auto* ms = new MemoryStream(); CHECK(comp->getState(ms) == kResultOk, "getState");
      IComponent* c2 = nullptr; IEditController* k2 = nullptr; fac->createInstance(pid, IComponent::iid, (void**)&c2); fac->createInstance(cid, IEditController::iid, (void**)&k2);
      c2->initialize(nullptr); k2->initialize(nullptr);
      int64 pos; ms->seek(0, IBStream::kIBSeekSet, &pos); CHECK(c2->setState(ms) == kResultOk, "setState");
      ms->seek(0, IBStream::kIBSeekSet, &pos); CHECK(k2->setComponentState(ms) == kResultOk, "setComponentState");
      CHECK(std::fabs(k2->getParamNormalized(20) - 10.0 / 127) < 1e-6 && std::fabs(k2->getParamNormalized(41) - 8.0 / 99) < 1e-6, "restored controller values (%.4f, %.4f)", k2->getParamNormalized(20), k2->getParamNormalized(41));
      ms->release(); }
    printf(bad ? "vst3_test: %d FAILED\n" : "vst3_test: all ok\n", bad);
    return bad != 0;
}
