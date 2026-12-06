// SPDX-License-Identifier: GPL-3.0-only
// Multi-Trak voice engine as a VST3 instrument. The 100 programmes are a VST 3 program list, which hosts (Melodee's JUCE host included)
// show as presets. Parameters 0..40 are the working patch (A0..D9, chorus), 41 the programme, 42/43 chorus depth/rate, 44 pitch bend.
// Choosing a programme loads its factory values into the working patch; edits stay in the working patch and are saved with the project.
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "base/source/fstreamer.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/vsttypes.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "mt_engine.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {
enum : ParamID { kProg = MTE_NFIELD, kDepth, kRate, kBend, kParamCount };
const FUID kProcessorUID(0x4D545243, 0x4C415053, 0x4D554C54, 0x49545241);
const FUID kControllerUID(0x4D545243, 0x4354524C, 0x4D554C54, 0x49545241);
constexpr int32 kStateVersion = 1;

int toStep(ParamValue n, int max) { int v = (int)std::lround(n * max); return v < 0 ? 0 : v > max ? max : v; }
ParamValue toNorm(int v, int max) { return max ? (ParamValue)v / max : 0.0; }
}

// ---------------------------------------------------------------- processor
class MtProcessor : public AudioEffect
{
public:
	MtProcessor () { setControllerClass (kControllerUID); }
	~MtProcessor () override { mte_destroy (eng); }
	static FUnknown* createInstance (void*) { return static_cast<IAudioProcessor*> (new MtProcessor); }

	tresult PLUGIN_API initialize (FUnknown* ctx) SMTG_OVERRIDE
	{
		tresult r = AudioEffect::initialize (ctx);
		if (r != kResultOk) return r;
		eng = mte_create ();
		if (!eng) return kOutOfMemory;
		addEventInput (STR16 ("Notes"), 1);
		addAudioOutput (STR16 ("Stereo Out"), SpeakerArr::kStereo);
		prog = 0; depth = 8; rate = 5;
		mte_load_prog (eng, 0);
		mte_set_chorus (eng, depth, rate);
		return kResultOk;
	}
	tresult PLUGIN_API setBusArrangements (SpeakerArrangement* in, int32 nIn, SpeakerArrangement* out, int32 nOut) SMTG_OVERRIDE
	{
		(void)in;
		if (nIn != 0 || nOut != 1 || out[0] != SpeakerArr::kStereo) return kResultFalse;
		return AudioEffect::setBusArrangements (in, nIn, out, nOut);
	}
	tresult PLUGIN_API canProcessSampleSize (int32 s) SMTG_OVERRIDE { return s == kSample32 ? kResultTrue : kResultFalse; }
	tresult PLUGIN_API setupProcessing (ProcessSetup& s) SMTG_OVERRIDE
	{
		mte_set_rate (eng, s.sampleRate);
		return AudioEffect::setupProcessing (s);
	}
	tresult PLUGIN_API setActive (TBool on) SMTG_OVERRIDE
	{
		if (!on) mte_all_off (eng);
		return AudioEffect::setActive (on);
	}

	tresult PLUGIN_API process (ProcessData& d) SMTG_OVERRIDE
	{
		if (d.inputParameterChanges) applyParams (*d.inputParameterChanges);
		if (d.numOutputs < 1 || d.outputs[0].numChannels < 2) return kResultOk;
		float* l = d.outputs[0].channelBuffers32[0];
		float* r = d.outputs[0].channelBuffers32[1];
		int32 n = d.numSamples, pos = 0, ne = d.inputEvents ? d.inputEvents->getEventCount () : 0, i;
		for (i = 0; i < ne; i++) {
			Event e;
			if (d.inputEvents->getEvent (i, e) != kResultOk) continue;
			if (e.type != Event::kNoteOnEvent && e.type != Event::kNoteOffEvent) continue;
			int32 at = std::min (std::max (e.sampleOffset, pos), n);
			if (at > pos) { mte_render (eng, l + pos, r + pos, (uint32_t)(at - pos)); pos = at; }
			if (e.type == Event::kNoteOnEvent) {
				int v = (int)std::lround (e.noteOn.velocity * 127.0f);
				if (v > 0) mte_note_on (eng, e.noteOn.pitch, v); else mte_note_off (eng, e.noteOn.pitch);
			} else mte_note_off (eng, e.noteOff.pitch);
		}
		if (pos < n) mte_render (eng, l + pos, r + pos, (uint32_t)(n - pos));
		d.outputs[0].silenceFlags = 0;
		return kResultOk;
	}

	tresult PLUGIN_API setState (IBStream* s) SMTG_OVERRIDE
	{
		IBStreamer st (s, kLittleEndian);
		int32 ver = 0, p = 0, f;
		uint8 b;
		if (!st.readInt32 (ver) || ver != kStateVersion || !st.readInt32 (p)) return kResultFalse;
		prog = std::min (std::max ((int)p, 0), MTE_NPROG - 1);
		mte_load_prog (eng, prog);
		for (f = 0; f < MTE_NFIELD; f++) { if (!st.readInt8u (b)) return kResultFalse; mte_set_field (eng, f, b); }
		if (!st.readInt8u (b)) return kResultFalse; depth = b & 15;
		if (!st.readInt8u (b)) return kResultFalse; rate = b & 15;
		mte_set_chorus (eng, depth, rate);
		return kResultOk;
	}
	tresult PLUGIN_API getState (IBStream* s) SMTG_OVERRIDE
	{
		IBStreamer st (s, kLittleEndian);
		st.writeInt32 (kStateVersion);
		st.writeInt32 (prog);
		for (int f = 0; f < MTE_NFIELD; f++) st.writeInt8u ((uint8)mte_get_field (eng, f));
		st.writeInt8u ((uint8)depth);
		st.writeInt8u ((uint8)rate);
		return kResultOk;
	}

private:
	void applyParams (IParameterChanges& ch)
	{
		int32 n = ch.getParameterCount (), i, pass;
		for (pass = 0; pass < 2; pass++)                      // the programme first, so that the block's field edits stand
			for (i = 0; i < n; i++) {
				IParamValueQueue* q = ch.getParameterData (i);
				ParamValue v;
				int32 off, np;
				if (!q || (np = q->getPointCount ()) < 1 || q->getPoint (np - 1, off, v) != kResultOk) continue;
				ParamID id = q->getParameterId ();
				if ((id == kProg) != (pass == 0)) continue;
				if (id < (ParamID)MTE_NFIELD) mte_set_field (eng, (int)id, toStep (v, mte_field_max ((int)id)));
				else if (id == kProg) { int p = toStep (v, MTE_NPROG - 1); if (p != prog) { prog = p; mte_load_prog (eng, p); } }
				else if (id == kDepth) { depth = toStep (v, 15); mte_set_chorus (eng, depth, rate); }
				else if (id == kRate) { rate = toStep (v, 15); mte_set_chorus (eng, depth, rate); }
				else if (id == kBend) mte_bend (eng, (int)std::lround ((v - 0.5) * 2.0 * 32.0));   // +-2 semitones in 1/16
			}
	}
	mt_engine* eng = nullptr;
	int prog = 0, depth = 8, rate = 5;
};

// --------------------------------------------------------------- controller
class MtController : public EditControllerEx1, public IMidiMapping
{
public:
	static FUnknown* createInstance (void*) { return static_cast<IEditController*> (new MtController); }

	tresult PLUGIN_API initialize (FUnknown* ctx) SMTG_OVERRIDE
	{
		tresult r = EditControllerEx1::initialize (ctx);
		if (r != kResultOk) return r;
		auto* unit = new Unit (STR16 ("FM-MultiTrack"), kRootUnitId, kNoParentUnitId, kProg);
		addUnit (unit);
		auto* list = new ProgramList (STR16 ("Programmes"), kProg, kRootUnitId);
		for (int p = 0; p < MTE_NPROG; p++) {
			char buf[40];
			String128 name;
			snprintf (buf, sizeof buf, "%02d %s", p, mte_prog_name (p));   // numbered 00..99 as on the original sheets
			for (int k = 0; k < 127 && (name[k] = (TChar)(unsigned char)buf[k]); k++) {}
			name[127] = 0;
			list->addProgram (name);
		}
		addProgramList (list);
		parameters.addParameter (list->getParameter ());
		for (int f = 0; f < MTE_NFIELD; f++) {
			String128 name;
			const char* s = mte_field_name (f);
			for (int k = 0; k < 127 && (name[k] = (TChar)(unsigned char)s[k]); k++) {}
			name[127] = 0;
			parameters.addParameter (name, nullptr, mte_field_max (f), toNorm (mte_prog_field (0, f), mte_field_max (f)),
			                         ParameterInfo::kCanAutomate, (ParamID)f, kRootUnitId);
		}
		parameters.addParameter (STR16 ("Chorus depth"), nullptr, 15, toNorm (8, 15), ParameterInfo::kCanAutomate, kDepth, kRootUnitId);
		parameters.addParameter (STR16 ("Chorus rate"), nullptr, 15, toNorm (5, 15), ParameterInfo::kCanAutomate, kRate, kRootUnitId);
		parameters.addParameter (STR16 ("Pitch bend"), nullptr, 0, 0.5, ParameterInfo::kCanAutomate, kBend, kRootUnitId);
		return kResultOk;
	}
	tresult PLUGIN_API setComponentState (IBStream* s) SMTG_OVERRIDE
	{
		IBStreamer st (s, kLittleEndian);
		int32 ver = 0, p = 0;
		uint8 b;
		if (!st.readInt32 (ver) || ver != kStateVersion || !st.readInt32 (p)) return kResultFalse;
		loading = true;
		EditControllerEx1::setParamNormalized (kProg, toNorm (std::min (std::max ((int)p, 0), MTE_NPROG - 1), MTE_NPROG - 1));
		for (int f = 0; f < MTE_NFIELD; f++) {
			if (!st.readInt8u (b)) { loading = false; return kResultFalse; }
			EditControllerEx1::setParamNormalized ((ParamID)f, toNorm (b, mte_field_max (f)));
		}
		if (st.readInt8u (b)) EditControllerEx1::setParamNormalized (kDepth, toNorm (b & 15, 15));
		if (st.readInt8u (b)) EditControllerEx1::setParamNormalized (kRate, toNorm (b & 15, 15));
		loading = false;
		return kResultOk;
	}
	tresult PLUGIN_API setParamNormalized (ParamID id, ParamValue v) SMTG_OVERRIDE
	{
		tresult r = EditControllerEx1::setParamNormalized (id, v);
		if (id == kProg && !loading) {                        // mirror what the processor does: the programme's values become the patch
			int p = toStep (v, MTE_NPROG - 1);
			for (int f = 0; f < MTE_NFIELD; f++)
				EditControllerEx1::setParamNormalized ((ParamID)f, toNorm (mte_prog_field (p, f), mte_field_max (f)));
		}
		return r;
	}
	tresult PLUGIN_API getMidiControllerAssignment (int32 bus, int16 channel, CtrlNumber ctrl, ParamID& id) SMTG_OVERRIDE
	{
		(void)channel;
		if (bus == 0 && ctrl == kPitchBend) { id = kBend; return kResultOk; }
		return kResultFalse;
	}
	OBJ_METHODS (MtController, EditControllerEx1)
	DEFINE_INTERFACES
		DEF_INTERFACE (IMidiMapping)
	END_DEFINE_INTERFACES (EditControllerEx1)
	REFCOUNT_METHODS (EditControllerEx1)
private:
	bool loading = false;
};

// ------------------------------------------------------------------ factory
BEGIN_FACTORY_DEF ("mtrak", "", "")
	DEF_CLASS2 (INLINE_UID_FROM_FUID (kProcessorUID), PClassInfo::kManyInstances, kVstAudioEffectClass, "FM-MultiTrack", Vst::kDistributable,
	            "Instrument|Synth", "0.1.0", kVstVersionString, MtProcessor::createInstance)
	DEF_CLASS2 (INLINE_UID_FROM_FUID (kControllerUID), PClassInfo::kManyInstances, kVstComponentControllerClass, "FM-MultiTrack Controller", 0, "",
	            "0.1.0", kVstVersionString, MtController::createInstance)
END_FACTORY

bool InitModule () { return true; }
bool DeinitModule () { return true; }
