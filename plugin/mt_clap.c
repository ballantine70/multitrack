/* SPDX-License-Identifier: GPL-3.0-only */
/* Multi-Trak voice engine as a CLAP instrument (for Melodee on the MPC Sample, or any CLAP host).
 *
 *   cc -O2 -std=c99 -shared -fPIC -I ../ext -I ../core -I <clap>/include -o mtrak.clap mt_clap.c -lm
 *
 * What it is: the six-voice engine, the 100-programme bank and the chorus.  The sequencer is not part of it (the host has its own).
 * Parameters 0..40 are the current programme's A0..D9 matrix plus chorus; 41 selects the programme, 42/43 are the chorus depth and
 * rate, 44 is the volume.  The engine runs at 44.1 kHz and is resampled (linear) to the host's rate.
 * One instance's state is its own, but dsp.c keeps a few file-scope tables: treat it as ONE instance per process until that is tested. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <clap/clap.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"

enum { PID_PROG = 41, PID_DEPTH, PID_RATE, PID_VOL, PID_COUNT };
static const uint8_t PMAX[41] = {
    48, 31, 1, 1, 1, 1, 63, 1, 15, 31,        15, 31, 1, 1, 15, 1, 31, 31, 15, 31,
    127, 63, 1, 63, 15, 1, 31, 31, 15, 31,    2, 15, 15, 15, 1, 15, 31, 31, 15, 31,    1};
static const char *const PNAME[41] = {
    "A0 Coarse", "A1 Fine", "A2 Osc LFO mod", "A3 Saw", "A4 Triangle", "A5 Pulse", "A6 Pulse width", "A7 PW mod", "A8 Glide", "A9 Noise",
    "B0 LFO freq", "B1 LFO amount", "B2 LFO tri", "B3 LFO square", "B4 Osc env amt", "B5 Osc env inv", "B6 Osc env A", "B7 Osc env D", "B8 Osc env S", "B9 Osc env R",
    "C0 Cutoff", "C1 Resonance", "C2 Filter LFO mod", "C3 Filter osc mod", "C4 Filter env amt", "C5 Filter env inv", "C6 Filter env A", "C7 Filter env D", "C8 Filter env S", "C9 Filter env R",
    "D0 Key track", "D1 Amp vel", "D2 Filter vel", "D3 LFO vel", "D4 Unison", "D5 Voice volume", "D6 Amp A", "D7 Amp D", "D8 Amp S", "D9 Amp R",
    "Chorus"};

typedef struct {
    clap_plugin_t plugin;
    const clap_host_t *host;
    mt_synth_t syn;
    double rate, step, ph;          /* host rate; engine samples per host sample; position between ea and eb */
    float vol;
    int32_t bend;                   /* 1/16 semitone */
    float la, lb, ra, rb;           /* the two engine samples being interpolated */
    int32_t el[CTL], er[CTL];
    uint32_t epos;                  /* next unread engine sample in el/er (CTL = empty) */
    uint8_t sent_prog;              /* programme whose values the host last heard (0xFF: none) */
} mt_plug_t;

static const char *FEATURES[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, NULL};
static const clap_plugin_descriptor_t DESC = {
    CLAP_VERSION_INIT, "org.mtrak.multitrak", "FM-MultiTrack", "mtrak", "", "", "", "0.1.0",
    "Six-voice analogue polysynth after the Sequential Circuits Multi-Trak, with its 100 original programmes", FEATURES};

static void engine_next(mt_plug_t *p, float *l, float *r)
{
    if (p->epos >= CTL) {
        uint32_t i;
        memset(p->el, 0, sizeof p->el);
        memset(p->er, 0, sizeof p->er);
        for (i = 0; i < SYN_NV; i++) p->syn.v[i].bend = p->bend;
        syn_render(&p->syn, p->el, p->er, CTL);
        p->epos = 0;
    }
    *l = (float)p->el[p->epos] * (1.0f / 32768.0f);
    *r = (float)p->er[p->epos] * (1.0f / 32768.0f);
    p->epos++;
}
static float clipf(float x) { return x > 1.5f ? 1.0f : x < -1.5f ? -1.0f : x - x * x * x * (1.0f / 6.75f); }   /* cubic knee, 1.0 at +-1.5 */

static void set_param(mt_plug_t *p, clap_id id, double v)
{
    if (id < 41) {
        double m = PMAX[id];
        uint8_t *f = (uint8_t *)&p->syn.bank.p[p->syn.live_prog] + id;
        *f = (uint8_t)(v < 0 ? 0 : v > m ? m : floor(v + 0.5));
    } else if (id == PID_PROG) {
        p->syn.live_prog = (uint8_t)(v < 0 ? 0 : v > MT_NPROG - 1 ? MT_NPROG - 1 : floor(v + 0.5));
    } else if (id == PID_DEPTH) {
        p->syn.ch_depth = (uint8_t)(v < 0 ? 0 : v > 15 ? 15 : floor(v + 0.5));
    } else if (id == PID_RATE) {
        p->syn.ch_rate = (uint8_t)(v < 0 ? 0 : v > 15 ? 15 : floor(v + 0.5));
    } else if (id == PID_VOL) {
        p->vol = (float)(v < 0 ? 0 : v > 1 ? 1 : v);
    }
}
static double get_param(const mt_plug_t *p, clap_id id)
{
    if (id < 41) return ((const uint8_t *)&p->syn.bank.p[p->syn.live_prog])[id];
    if (id == PID_PROG) return p->syn.live_prog;
    if (id == PID_DEPTH) return p->syn.ch_depth;
    if (id == PID_RATE) return p->syn.ch_rate;
    return p->vol;
}

static void midi_event(mt_plug_t *p, const uint8_t *d)
{
    uint8_t st = d[0] & 0xF0u;
    if (st == 0x90u && d[2]) syn_live_on(&p->syn, d[1], d[2]);
    else if (st == 0x80u || st == 0x90u) syn_live_off(&p->syn, d[1]);
    else if (st == 0xE0u) p->bend = (((int32_t)d[2] << 7 | d[1]) - 8192) * 32 / 8192;        /* +-2 semitones */
    else if (st == 0xB0u && (d[1] == 123 || d[1] == 120)) syn_all_off(&p->syn);
}
static void event(mt_plug_t *p, const clap_event_header_t *h)
{
    if (h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
    switch (h->type) {
    case CLAP_EVENT_NOTE_ON: {
        const clap_event_note_t *e = (const clap_event_note_t *)h;
        int v = (int)(e->velocity * 127.0 + 0.5);
        if (e->key >= 0 && e->key < 128) syn_live_on(&p->syn, (uint32_t)e->key, (uint32_t)(v < 1 ? 1 : v > 127 ? 127 : v));
        break; }
    case CLAP_EVENT_NOTE_OFF: case CLAP_EVENT_NOTE_CHOKE: {
        const clap_event_note_t *e = (const clap_event_note_t *)h;
        if (e->key >= 0 && e->key < 128) syn_live_off(&p->syn, (uint32_t)e->key);
        break; }
    case CLAP_EVENT_MIDI: midi_event(p, ((const clap_event_midi_t *)h)->data); break;
    case CLAP_EVENT_PARAM_VALUE: {
        const clap_event_param_value_t *e = (const clap_event_param_value_t *)h;
        set_param(p, e->param_id, e->value);
        break; }
    }
}
static void tell_values(mt_plug_t *p, const clap_output_events_t *out, uint32_t time)
{
    uint32_t i;
    for (i = 0; i < 41 && out; i++) {
        clap_event_param_value_t e;
        memset(&e, 0, sizeof e);
        e.header.size = sizeof e; e.header.time = time; e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        e.header.type = CLAP_EVENT_PARAM_VALUE; e.param_id = i; e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1;
        e.value = get_param(p, i);
        if (!out->try_push(out, &e.header)) break;
    }
    p->sent_prog = p->syn.live_prog;
}

static clap_process_status process(const clap_plugin_t *pl, const clap_process_t *pr)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    uint32_t n = pr->frames_count, ne = pr->in_events->size(pr->in_events), ie = 0, i;
    float *ol = pr->audio_outputs[0].data32[0], *or_ = pr->audio_outputs[0].data32[1];
    for (i = 0; i < n; i++) {
        float l, r, a, b;
        while (ie < ne) {
            const clap_event_header_t *h = pr->in_events->get(pr->in_events, ie);
            if (h->time > i) break;
            event(p, h);
            ie++;
        }
        while (p->ph >= 1.0) {                       /* advance the engine to the next sample pair */
            p->la = p->lb; p->ra = p->rb;
            engine_next(p, &p->lb, &p->rb);
            p->ph -= 1.0;
        }
        a = (float)p->ph; b = 1.0f - a;
        l = p->la * b + p->lb * a;
        r = p->ra * b + p->rb * a;
        ol[i] = clipf(l * p->vol * 2.0f);
        or_[i] = clipf(r * p->vol * 2.0f);
        p->ph += p->step;
    }
    while (ie < ne) event(p, pr->in_events->get(pr->in_events, ie++));
    if (p->sent_prog != p->syn.live_prog) tell_values(p, pr->out_events, n ? n - 1 : 0);
    return CLAP_PROCESS_CONTINUE;
}

/* ---- extensions ---- */
static uint32_t np_count(const clap_plugin_t *pl, bool in) { (void)pl; return in ? 1 : 0; }
static bool np_get(const clap_plugin_t *pl, uint32_t i, bool in, clap_note_port_info_t *inf)
{
    (void)pl;
    if (!in || i) return false;
    inf->id = 0; inf->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI; inf->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
    snprintf(inf->name, sizeof inf->name, "Notes");
    return true;
}
static const clap_plugin_note_ports_t NOTE_PORTS = {np_count, np_get};

static uint32_t ap_count(const clap_plugin_t *pl, bool in) { (void)pl; return in ? 0 : 1; }
static bool ap_get(const clap_plugin_t *pl, uint32_t i, bool in, clap_audio_port_info_t *inf)
{
    (void)pl;
    if (in || i) return false;
    inf->id = 0; inf->channel_count = 2; inf->flags = CLAP_AUDIO_PORT_IS_MAIN; inf->port_type = CLAP_PORT_STEREO; inf->in_place_pair = CLAP_INVALID_ID;
    snprintf(inf->name, sizeof inf->name, "Out");
    return true;
}
static const clap_plugin_audio_ports_t AUDIO_PORTS = {ap_count, ap_get};

static uint32_t pa_count(const clap_plugin_t *pl) { (void)pl; return PID_COUNT; }
static bool pa_info(const clap_plugin_t *pl, uint32_t i, clap_param_info_t *inf)
{
    (void)pl;
    if (i >= PID_COUNT) return false;
    memset(inf, 0, sizeof *inf);
    inf->id = i; inf->cookie = NULL;
    inf->flags = CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_STEPPED;
    snprintf(inf->module, sizeof inf->module, "%s", i < 41 ? "Programme" : "Global");
    if (i < 41) { snprintf(inf->name, sizeof inf->name, "%s", PNAME[i]); inf->min_value = 0; inf->max_value = PMAX[i]; inf->default_value = i == 5 ? 1 : 0; }
    else if (i == PID_PROG) { snprintf(inf->name, sizeof inf->name, "Programme"); inf->min_value = 0; inf->max_value = MT_NPROG - 1; inf->default_value = 0; }
    else if (i == PID_DEPTH) { snprintf(inf->name, sizeof inf->name, "Chorus depth"); inf->min_value = 0; inf->max_value = 15; inf->default_value = 8; }
    else if (i == PID_RATE) { snprintf(inf->name, sizeof inf->name, "Chorus rate"); inf->min_value = 0; inf->max_value = 15; inf->default_value = 5; }
    else { snprintf(inf->name, sizeof inf->name, "Volume"); inf->flags = CLAP_PARAM_IS_AUTOMATABLE; inf->min_value = 0; inf->max_value = 1; inf->default_value = 0.8; }
    return true;
}
static bool pa_get(const clap_plugin_t *pl, clap_id id, double *v)
{
    if (id >= PID_COUNT) return false;
    *v = get_param((mt_plug_t *)pl->plugin_data, id);
    return true;
}
static bool pa_text(const clap_plugin_t *pl, clap_id id, double v, char *out, uint32_t sz)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    if (id == PID_PROG) { int k = (int)(v + 0.5); snprintf(out, sz, "%02d %s", k, p->syn.bank.name[k < 0 ? 0 : k > 99 ? 99 : k]); }
    else if (id == PID_VOL) snprintf(out, sz, "%.2f", v);
    else snprintf(out, sz, "%d", (int)(v + 0.5));
    return id < PID_COUNT;
}
static bool pa_value(const clap_plugin_t *pl, clap_id id, const char *s, double *v)
{
    (void)pl; if (id >= PID_COUNT) return false;
    *v = atof(s); return true;
}
static void pa_flush(const clap_plugin_t *pl, const clap_input_events_t *in, const clap_output_events_t *out)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    uint32_t i, n = in->size(in);
    for (i = 0; i < n; i++) event(p, in->get(in, i));
    if (p->sent_prog != p->syn.live_prog) tell_values(p, out, 0);
}
static const clap_plugin_params_t PARAMS = {pa_count, pa_info, pa_get, pa_text, pa_value, pa_flush};

#define ST_MAGIC 0x4B525454u            /* "TTRK" */
static bool st_save(const clap_plugin_t *pl, const clap_ostream_t *os)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    uint8_t hdr[16];
    int64_t w;
    memcpy(hdr, &(uint32_t){ST_MAGIC}, 4);
    hdr[4] = 1; hdr[5] = p->syn.live_prog; hdr[6] = p->syn.ch_depth; hdr[7] = p->syn.ch_rate;
    hdr[8] = (uint8_t)(p->vol * 255.0f + 0.5f); memset(hdr + 9, 0, 7);
    w = os->write(os, hdr, sizeof hdr); if (w != (int64_t)sizeof hdr) return false;
    w = os->write(os, p->syn.bank.p, sizeof p->syn.bank.p); if (w != (int64_t)sizeof p->syn.bank.p) return false;
    w = os->write(os, p->syn.bank.name, sizeof p->syn.bank.name);
    return w == (int64_t)sizeof p->syn.bank.name;
}
static bool st_read_all(const clap_istream_t *is, void *dst, size_t n)
{
    uint8_t *d = (uint8_t *)dst; size_t got = 0;
    while (got < n) { int64_t r = is->read(is, d + got, n - got); if (r <= 0) return false; got += (size_t)r; }
    return true;
}
static bool st_load(const clap_plugin_t *pl, const clap_istream_t *is)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    uint8_t hdr[16];
    uint32_t magic;
    mt_bank_t b;
    if (!st_read_all(is, hdr, sizeof hdr)) return false;
    memcpy(&magic, hdr, 4);
    if (magic != ST_MAGIC || hdr[4] != 1) return false;
    if (!st_read_all(is, b.p, sizeof b.p) || !st_read_all(is, b.name, sizeof b.name)) return false;
    { uint32_t i, k; for (i = 0; i < MT_NPROG; i++) { uint8_t *f = (uint8_t *)&b.p[i]; b.name[i][MT_NAMELEN - 1] = 0;
        for (k = 0; k < 41; k++) if (f[k] > PMAX[k]) f[k] = PMAX[k]; } }
    memcpy(p->syn.bank.p, b.p, sizeof b.p); memcpy(p->syn.bank.name, b.name, sizeof b.name);
    p->syn.live_prog = hdr[5] < MT_NPROG ? hdr[5] : 0;
    p->syn.ch_depth = hdr[6] & 15; p->syn.ch_rate = hdr[7] & 15; p->vol = hdr[8] / 255.0f;
    p->sent_prog = 0xFF;
    return true;
}
static const clap_plugin_state_t STATE = {st_save, st_load};

/* ---- plugin ---- */
static bool pl_init(const clap_plugin_t *pl) { (void)pl; return true; }
static void pl_destroy(const clap_plugin_t *pl) { free(pl->plugin_data); }   /* the clap_plugin_t is the first member of the same block */
static bool pl_activate(const clap_plugin_t *pl, double sr, uint32_t mn, uint32_t mx)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    (void)mn; (void)mx;
    p->rate = sr > 8000.0 ? sr : 44100.0;
    p->step = (double)FS / p->rate;
    p->ph = 2.0; p->epos = CTL; p->la = p->lb = p->ra = p->rb = 0.0f;
    return true;
}
static void pl_deactivate(const clap_plugin_t *pl) { (void)pl; }
static bool pl_start(const clap_plugin_t *pl) { (void)pl; return true; }
static void pl_stop(const clap_plugin_t *pl) { (void)pl; }
static void pl_reset(const clap_plugin_t *pl)
{
    mt_plug_t *p = (mt_plug_t *)pl->plugin_data;
    syn_all_off(&p->syn); p->bend = 0;
}
static const void *pl_ext(const clap_plugin_t *pl, const char *id)
{
    (void)pl;
    if (!strcmp(id, CLAP_EXT_NOTE_PORTS)) return &NOTE_PORTS;
    if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &AUDIO_PORTS;
    if (!strcmp(id, CLAP_EXT_PARAMS)) return &PARAMS;
    if (!strcmp(id, CLAP_EXT_STATE)) return &STATE;
    return NULL;
}
static void pl_tick(const clap_plugin_t *pl) { (void)pl; }

static uint32_t f_count(const clap_plugin_factory_t *f) { (void)f; return 1; }
static const clap_plugin_descriptor_t *f_desc(const clap_plugin_factory_t *f, uint32_t i) { (void)f; return i ? NULL : &DESC; }
static const clap_plugin_t *f_create(const clap_plugin_factory_t *f, const clap_host_t *host, const char *id)
{
    mt_plug_t *p;
    (void)f;
    if (strcmp(id, DESC.id)) return NULL;
    p = (mt_plug_t *)calloc(1, sizeof *p);
    if (!p) return NULL;
    p->host = host;
    syn_init(&p->syn);
    p->vol = 0.8f; p->sent_prog = 0xFF; p->epos = CTL; p->ph = 2.0; p->rate = 44100.0; p->step = 1.0;
    p->plugin.desc = &DESC; p->plugin.plugin_data = p;
    p->plugin.init = pl_init; p->plugin.destroy = pl_destroy; p->plugin.activate = pl_activate; p->plugin.deactivate = pl_deactivate;
    p->plugin.start_processing = pl_start; p->plugin.stop_processing = pl_stop; p->plugin.reset = pl_reset;
    p->plugin.process = process; p->plugin.get_extension = pl_ext; p->plugin.on_main_thread = pl_tick;
    return &p->plugin;
}
static const clap_plugin_factory_t FACTORY = {f_count, f_desc, f_create};
static bool e_init(const char *path) { (void)path; return true; }
static void e_deinit(void) {}
static const void *e_factory(const char *id) { return !strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &FACTORY : NULL; }
CLAP_EXPORT const clap_plugin_entry_t clap_entry = {CLAP_VERSION_INIT, e_init, e_deinit, e_factory};
