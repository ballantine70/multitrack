/* SPDX-License-Identifier: GPL-3.0-only */
/* A drum machine after the Sequential TOM (model 420): eight sampled sounds, four channels, each event with its own tuning
 * (32 steps), volume (8 levels), pan (L C R) and direction (forwards or reversed), recorded into patterns of one to eight
 * bars of 4/4. Patterns are 00..98. Include after shim.h, before mt_ctl.c. No hardware in here: the pads call md_hit(), the
 * clock calls md_run() (internal tempo) or md_clock() (24 ppq, an external MIDI clock), the audio callback md_render().
 * The sounds are tools/drum_data.py's mt_drum_data.h. */
#ifndef MT_DRUM_C
#define MT_DRUM_C

#include "mt_drum_data.h"

#define MD_NI 8
#define MD_NCH 4
#define MD_PPQ 96u
#define MD_BAR (MD_PPQ * 4u)
#define MD_MAXEV 2048u
#define MD_NPAT 99u
#define MD_MAXBARS 8u
enum { MD_STOP, MD_PLAY, MD_REC };

typedef struct {                  /* 6 bytes */
    uint16_t tick;                /* into the pattern */
    uint8_t pat;
    uint8_t tv;                   /* tuning 0..31 (bits 0..4), volume 0..7 (bits 5..7) */
    uint8_t flags;                /* pan 0 L 1 C 2 R (bits 0..1), reversed (bit 2), improv (bit 3), instrument (bits 4..6) */
    uint8_t pad;
} md_ev_t;

typedef struct { const int16_t *p; int32_t pos, step; uint32_t len; int8_t dir; int32_t gl, gr; } md_ch_t;

typedef struct {
    md_ev_t ev[MD_MAXEV];
    uint16_t used;
    uint8_t bars[MD_NPAT];
    uint8_t cur, mode, ac, erase, improv, sel, click, full, metro;
    uint8_t tune[MD_NI], vol[MD_NI], pan[MD_NI];     /* the pads' current settings */
    uint32_t pos, loops, rnd, next;
    uint64_t acc;
    uint32_t step[32];                                /* playback step per tuning, Q12 */
    md_ch_t ch[MD_NCH];
} md_t;

static const uint8_t MD_AC[] = {4, 6, 8, 12, 16, 24, 32, 48, 96};   /* error correct: notes to a whole note, as the TOM's */
#define MD_NAC (sizeof MD_AC / sizeof MD_AC[0])
static const int32_t MD_VOL[8] = {0, 2600, 5200, 8500, 12500, 18000, 24500, 32768};   /* Q15 per volume level */

static void md_init(md_t *d)
{
    uint32_t i, r = 65536;
    memset(d, 0, sizeof *d);
    for (i = 0; i < MD_NPAT; i++) d->bars[i] = 1;
    for (i = 0; i < MD_NI; i++) { d->tune[i] = 16; d->vol[i] = 7; d->pan[i] = 1; }
    d->ac = 4;                                         /* sixteenth notes, as at the TOM's power-up */
    d->metro = 1;
    d->rnd = 0x1234567u;
    d->step[16] = 4096u;                               /* half a semitone a step: 2^(1/24) = 67457 / 65536 */
    for (i = 17; i < 32; i++) { r = (uint32_t)(((uint64_t)r * 67457u) >> 16); d->step[i] = r >> 4; }
    for (r = 65536, i = 15; i < 16; i--) { r = (uint32_t)(((uint64_t)r << 16) / 67457u); d->step[i] = r >> 4; }
}

static uint32_t md_len(const md_t *d) { return MD_BAR * d->bars[d->cur]; }
static uint32_t md_grid(const md_t *d) { return (MD_BAR / MD_AC[d->ac]) ? (MD_BAR * 1u) / MD_AC[d->ac] : 1u; }

/* start a sound: the oldest channel goes when all four are busy */
static void md_trigger(md_t *d, uint32_t inst, uint32_t rev, uint32_t vol, uint32_t tune, uint32_t pan)
{
    md_ch_t *c = 0;
    uint32_t i, len = md_slen[inst & 7u];
    int32_t g, gl, gr;
    if (!vol)
        return;
    for (i = 0; i < MD_NCH; i++)
        if (!d->ch[i].p) { c = &d->ch[i]; break; }
    if (!c) { c = &d->ch[d->next++ % MD_NCH]; }
    g = MD_VOL[vol & 7u];
    gl = pan == 2u ? 0 : (pan == 1u ? (g * 23170) >> 15 : g);    /* centre: both sides at -3 dB */
    gr = pan == 0u ? 0 : (pan == 1u ? (g * 23170) >> 15 : g);
    c->p = md_smp[inst & 7u];
    c->len = len;
    c->step = (int32_t)d->step[tune & 31u];
    c->dir = rev ? -1 : 1;
    c->pos = rev ? (int32_t)((len - 1u) << 12) : 0;
    c->gl = (gl * 22000) >> 15;
    c->gr = (gr * 22000) >> 15;
}

static void md_render(md_t *d, int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, k;
    for (i = 0; i < MD_NCH; i++) {
        md_ch_t *c = &d->ch[i];
        if (!c->p) continue;
        for (k = 0; k < n; k++) {
            int32_t ix = c->pos >> 12, f = c->pos & 4095, a, s;
            if (ix < 0 || (uint32_t)ix >= c->len) { c->p = 0; break; }
            a = c->p[ix];
            s = (uint32_t)ix + 1u < c->len ? a + (((c->p[ix + 1] - a) * f) >> 12) : a;
            l[k] += (s * c->gl) >> 15;
            r[k] += (s * c->gr) >> 15;
            c->pos += c->dir * c->step;
        }
    }
}

static void md_add(md_t *d, uint32_t tick, uint32_t inst, uint32_t rev, uint32_t vol, uint32_t tune, uint32_t pan)
{
    uint32_t i;
    for (i = 0; i < d->used; i++)                      /* the same instrument on the same tick is replaced */
        if (d->ev[i].pat == d->cur && d->ev[i].tick == tick && ((d->ev[i].flags >> 4) & 7u) == inst) break;
    if (i == d->used) {
        if (d->used >= MD_MAXEV) { d->full = 1; return; }
        d->used++;
    }
    d->ev[i].tick = (uint16_t)tick;
    d->ev[i].pat = d->cur;
    d->ev[i].tv = (uint8_t)(tune | (vol << 5));
    d->ev[i].flags = (uint8_t)(pan | (rev << 2) | ((uint32_t)d->improv << 3) | (inst << 4));
}

static void md_del(md_t *d, uint32_t i) { d->ev[i] = d->ev[--d->used]; }

static void md_erase_pattern(md_t *d)
{
    uint32_t i = 0;
    while (i < d->used) {
        if (d->ev[i].pat == d->cur) md_del(d, i);
        else i++;
    }
}

static void md_erase_inst(md_t *d, uint32_t tick, uint32_t inst)
{
    uint32_t i = 0;
    while (i < d->used) {
        if (d->ev[i].pat == d->cur && d->ev[i].tick == tick && ((d->ev[i].flags >> 4) & 7u) == inst) md_del(d, i);
        else i++;
    }
}

static void md_set_bars(md_t *d, uint32_t b)
{
    uint32_t i = 0, len;
    if (b < 1u) b = 1u;
    if (b > MD_MAXBARS) b = MD_MAXBARS;
    d->bars[d->cur] = (uint8_t)b;
    len = md_len(d);
    while (i < d->used) {                              /* a shorter pattern drops what lies beyond its end */
        if (d->ev[i].pat == d->cur && d->ev[i].tick >= len) md_del(d, i);
        else i++;
    }
    if (d->pos >= len) d->pos = 0;
}

/* velocity 1..127 and the instrument's volume setting -> a volume level 0..7 */
static uint32_t md_vel_vol(const md_t *d, uint32_t inst, uint32_t vel)
{
    uint32_t v = (vel + 17u) >> 4, vol;
    if (v > 7u) v = 7u;
    vol = (v * d->vol[inst] + 3u) / 7u;
    if (!vol && v && d->vol[inst]) vol = 1u;
    return vol;
}

/* a pad: the volume comes from the velocity (1..127) and the instrument's volume setting */
static void md_hit(md_t *d, uint32_t inst, uint32_t rev, uint32_t vel)
{
    uint32_t tune, pan, vol, grid, q;
    vol = md_vel_vol(d, inst, vel);
    d->sel = (uint8_t)inst;
    tune = d->tune[inst];
    pan = d->pan[inst];
    if (d->mode == MD_REC) {
        grid = md_grid(d);
        q = ((d->pos + grid / 2u) / grid) * grid;
        if (q >= md_len(d)) q = 0;
        if (d->erase) { md_erase_inst(d, q, inst); return; }
        md_add(d, q, inst, rev, vol, tune, pan);
    }
    md_trigger(d, inst, rev, vol, tune, pan);
}

static void md_tick(md_t *d)
{
    uint32_t i, len;
    if (d->mode == MD_STOP) return;
    len = md_len(d);
    if (d->mode == MD_REC && d->metro && d->pos % MD_PPQ == 0u) d->click = d->pos ? 1u : 2u;
    for (i = 0; i < d->used; i++) {
        const md_ev_t *e = &d->ev[i];
        if (e->pat != d->cur || e->tick != d->pos) continue;
        if ((e->flags >> 3) & 1u) {                    /* improv: not on every loop */
            d->rnd = d->rnd * 1664525u + 1013904223u;
            if ((d->rnd >> 20) & 1u) continue;
        }
        md_trigger(d, (e->flags >> 4) & 7u, (e->flags >> 2) & 1u, e->tv >> 5, e->tv & 31u, e->flags & 3u);
    }
    if (++d->pos >= len) { d->pos = 0; d->loops++; }
}

static void md_start(md_t *d, uint32_t mode) { if (d->mode == MD_STOP) { d->pos = 0; d->acc = 0; } d->mode = (uint8_t)mode; }
static void md_stop(md_t *d) { d->mode = MD_STOP; d->pos = 0; d->click = 0; }

/* internal clock: n samples at fs Hz, tempo in beats a minute */
static void md_run(md_t *d, uint32_t n, uint32_t fs, uint32_t bpm)
{
    uint64_t per = (uint64_t)fs * 60u;
    if (d->mode == MD_STOP) return;
    d->acc += (uint64_t)n * bpm * MD_PPQ;
    while (d->acc >= per) { d->acc -= per; md_tick(d); }
}

static void md_clock(md_t *d)                          /* an external MIDI clock: 24 a quarter note */
{
    uint32_t i;
    for (i = 0; i < 4u; i++) md_tick(d);
}

#endif
