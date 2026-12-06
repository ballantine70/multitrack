/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdlib.h>
#include <string.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_engine.h"

static const uint8_t FMAX[MTE_NFIELD] = {
    48, 31, 1, 1, 1, 1, 63, 1, 15, 31,        15, 31, 1, 1, 15, 1, 31, 31, 15, 31,
    127, 63, 1, 63, 15, 1, 31, 31, 15, 31,    2, 15, 15, 15, 1, 15, 31, 31, 15, 31,    1};
static const char *const FNAME[MTE_NFIELD] = {
    "A0 Coarse", "A1 Fine", "A2 Osc LFO", "A3 Saw", "A4 Triangle", "A5 Pulse", "A6 Pulse width", "A7 PW mod", "A8 Glide", "A9 Noise",
    "B0 LFO freq", "B1 LFO amount", "B2 LFO tri", "B3 LFO square", "B4 OscEnv amt", "B5 OscEnv inv", "B6 OscEnv A", "B7 OscEnv D", "B8 OscEnv S", "B9 OscEnv R",
    "C0 Cutoff", "C1 Resonance", "C2 Filt LFO", "C3 Filt osc", "C4 FiltEnv amt", "C5 FiltEnv inv", "C6 FiltEnv A", "C7 FiltEnv D", "C8 FiltEnv S", "C9 FiltEnv R",
    "D0 Key track", "D1 Amp vel", "D2 Filt vel", "D3 LFO vel", "D4 Unison", "D5 Voice vol", "D6 Amp A", "D7 Amp D", "D8 Amp S", "D9 Amp R",
    "Chorus"};

struct mt_engine {
    mt_synth_t syn;
    double step, ph;
    int32_t bend;
    float la, lb, ra, rb;
    int32_t el[CTL], er[CTL];
    uint32_t epos;
};

mt_engine *mte_create(void)
{
    mt_engine *e = (mt_engine *)calloc(1, sizeof *e);
    if (!e) return NULL;
    syn_init(&e->syn);
    e->step = 1.0; e->ph = 2.0; e->epos = CTL;
    return e;
}
void mte_destroy(mt_engine *e) { free(e); }
void mte_set_rate(mt_engine *e, double sr)
{
    e->step = (double)FS / (sr > 8000.0 ? sr : 44100.0);
    e->ph = 2.0; e->epos = CTL; e->la = e->lb = e->ra = e->rb = 0.0f;
}
int mte_field_max(int f) { return f >= 0 && f < MTE_NFIELD ? FMAX[f] : 0; }
const char *mte_field_name(int f) { return f >= 0 && f < MTE_NFIELD ? FNAME[f] : ""; }
const char *mte_prog_name(int p) { return p >= 0 && p < MT_NFACT ? MT_FACT_NAME[p] : ""; }
int mte_prog_field(int p, int f) { return p >= 0 && p < MT_NFACT && f >= 0 && f < MTE_NFIELD ? ((const uint8_t *)&MT_FACT[p])[f] : 0; }
void mte_load_prog(mt_engine *e, int p)
{
    if (p < 0 || p >= MT_NFACT) return;
    e->syn.bank.p[0] = MT_FACT[p];             /* the working patch lives in slot 0 and is what the keyboard plays */
    e->syn.live_prog = 0;
}
void mte_set_field(mt_engine *e, int f, int v)
{
    if (f < 0 || f >= MTE_NFIELD) return;
    ((uint8_t *)&e->syn.bank.p[0])[f] = (uint8_t)(v < 0 ? 0 : v > FMAX[f] ? FMAX[f] : v);
}
int mte_get_field(const mt_engine *e, int f) { return f >= 0 && f < MTE_NFIELD ? ((const uint8_t *)&e->syn.bank.p[0])[f] : 0; }
void mte_set_chorus(mt_engine *e, int d, int r) { e->syn.ch_depth = (uint8_t)(d & 15); e->syn.ch_rate = (uint8_t)(r & 15); }
void mte_note_on(mt_engine *e, int k, int v) { if (k >= 0 && k < 128) syn_live_on(&e->syn, (uint32_t)k, (uint32_t)(v < 1 ? 1 : v > 127 ? 127 : v)); }
void mte_note_off(mt_engine *e, int k) { if (k >= 0 && k < 128) syn_live_off(&e->syn, (uint32_t)k); }
void mte_all_off(mt_engine *e) { syn_all_off(&e->syn); }
void mte_bend(mt_engine *e, int b) { e->bend = b; }

static void next(mt_engine *e, float *l, float *r)
{
    if (e->epos >= CTL) {
        uint32_t i;
        memset(e->el, 0, sizeof e->el); memset(e->er, 0, sizeof e->er);
        for (i = 0; i < SYN_NV; i++) e->syn.v[i].bend = e->bend;
        syn_render(&e->syn, e->el, e->er, CTL);
        e->epos = 0;
    }
    *l = (float)e->el[e->epos] * (1.0f / 32768.0f);
    *r = (float)e->er[e->epos] * (1.0f / 32768.0f);
    e->epos++;
}
static float clipf(float x) { return x > 1.5f ? 1.0f : x < -1.5f ? -1.0f : x - x * x * x * (1.0f / 6.75f); }
void mte_render(mt_engine *e, float *l, float *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        float a, b;
        while (e->ph >= 1.0) { e->la = e->lb; e->ra = e->rb; next(e, &e->lb, &e->rb); e->ph -= 1.0; }
        a = (float)e->ph; b = 1.0f - a;
        l[i] = clipf((e->la * b + e->lb * a) * 1.6f);
        r[i] = clipf((e->ra * b + e->rb * a) * 1.6f);
        e->ph += e->step;
    }
}
