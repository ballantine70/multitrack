/* SPDX-License-Identifier: GPL-3.0-only */
/* A step sequencer: 16, 32, 48 or 64 steps (sixteenth notes), six synth tracks with note, velocity and gate per step,
 * eight drum lanes with a velocity per step, eight patterns. No hardware in here: the pads toggle steps, the clock drives
 * st_run() (internal tempo) or st_clock() (24 ppq, an external MIDI clock), and a callback plays what comes up.
 * Tracks 0..5 are synth tracks, 6..13 drum lanes 0..7. Include before mt_ctl.c (MT_DRUMS builds). */
#ifndef MT_STEP_C
#define MT_STEP_C

#define ST_NS 6u                    /* synth tracks */
#define ST_ND 8u                    /* drum lanes */
#define ST_NT (ST_NS + ST_ND)
#define ST_MAXSTEP 64u
#define ST_NPAT 8u
#define ST_STEP_TICKS 24u           /* a sixteenth, at 96 ppq */
#define ST_GATE_UNIT 6u             /* gate is counted in 64ths: 6 ticks */
enum { ST_EV_ON, ST_EV_OFF, ST_EV_DRUM };
typedef void (*st_cb_t)(void *ctx, int kind, int track, int note, int vel);

typedef struct { uint8_t note, vel, gate; } st_step_t;      /* vel 0 = no step; gate 1..64 */
typedef struct {
    st_step_t s[ST_NS][ST_MAXSTEP];
    uint8_t dv[ST_ND][ST_MAXSTEP];                           /* drum velocity, 0 = none */
    uint8_t prog[ST_NS];                                     /* programme of each synth track */
    uint8_t pages;                                           /* length in 16-step pages, 1..4 */
    uint16_t mute;                                           /* bit per track */
} st_pat_t;

typedef struct {
    st_pat_t pat[ST_NPAT];
    uint8_t cur, trk, sel, page, run;
    uint8_t tn[ST_NS], tv[ST_NT], tg[ST_NS];                 /* what a new step starts as: per track */
    uint8_t act[ST_NS], an[ST_NS];                           /* a note sounding on the track, and which */
    uint16_t left[ST_NS];                                    /* ticks to its end */
    uint32_t tick;
    uint64_t acc;
} st_t;

static void st_init(st_t *t)
{
    uint32_t i, p;
    memset(t, 0, sizeof *t);
    for (p = 0; p < ST_NPAT; p++) {
        t->pat[p].pages = 1;
        for (i = 0; i < ST_NS; i++) t->pat[p].prog[i] = (uint8_t)i;
    }
    for (i = 0; i < ST_NS; i++) { t->tn[i] = 48; t->tg[i] = 3; }
    for (i = 0; i < ST_NT; i++) t->tv[i] = 100;
}

static st_pat_t *st_p(st_t *t) { return &t->pat[t->cur]; }
static uint32_t st_len(st_t *t) { return st_p(t)->pages * 16u; }

/* silence what sounds */
static void st_notes_off(st_t *t, st_cb_t cb, void *ctx)
{
    uint32_t i;
    for (i = 0; i < ST_NS; i++)
        if (t->act[i]) { t->act[i] = 0; cb(ctx, ST_EV_OFF, (int)i, t->an[i], 0); }
}

static void st_stop(st_t *t, st_cb_t cb, void *ctx) { t->run = 0; t->tick = 0; t->acc = 0; st_notes_off(t, cb, ctx); }
static void st_start(st_t *t) { t->run = 1; t->tick = 0; t->acc = 0; }

static void st_tick(st_t *t, st_cb_t cb, void *ctx)
{
    st_pat_t *p = st_p(t);
    uint32_t i, step;
    if (!t->run) return;
    for (i = 0; i < ST_NS; i++)
        if (t->act[i] && t->left[i] && --t->left[i] == 0) { t->act[i] = 0; cb(ctx, ST_EV_OFF, (int)i, t->an[i], 0); }
    if (t->tick % ST_STEP_TICKS == 0) {
        step = t->tick / ST_STEP_TICKS;
        for (i = 0; i < ST_NS; i++) {
            const st_step_t *s = &p->s[i][step];
            if (!s->vel || (p->mute >> i & 1u)) continue;
            if (t->act[i]) cb(ctx, ST_EV_OFF, (int)i, t->an[i], 0);
            cb(ctx, ST_EV_ON, (int)i, s->note, s->vel);
            t->act[i] = 1; t->an[i] = s->note; t->left[i] = (uint16_t)(s->gate * ST_GATE_UNIT);
            if (!t->left[i]) t->left[i] = 1;
        }
        for (i = 0; i < ST_ND; i++)
            if (p->dv[i][step] && !(p->mute >> (ST_NS + i) & 1u)) cb(ctx, ST_EV_DRUM, (int)i, 0, p->dv[i][step]);
    }
    if (++t->tick >= st_len(t) * ST_STEP_TICKS) t->tick = 0;
}

static void st_run(st_t *t, uint32_t n, uint32_t fs, uint32_t bpm, st_cb_t cb, void *ctx)
{
    uint64_t per = (uint64_t)fs * 60u;
    if (!t->run) return;
    t->acc += (uint64_t)n * bpm * 96u;
    while (t->acc >= per) { t->acc -= per; st_tick(t, cb, ctx); }
}

static void st_clock(st_t *t, st_cb_t cb, void *ctx)       /* an external MIDI clock: 24 a quarter note */
{
    uint32_t i;
    for (i = 0; i < 4u; i++) st_tick(t, cb, ctx);
}

/* a pad toggles a step; returns 1 when it came on */
static int st_toggle(st_t *t, uint32_t step)
{
    st_pat_t *p = st_p(t);
    if (step >= st_len(t)) return 0;
    t->sel = (uint8_t)step;
    if (t->trk < ST_NS) {
        st_step_t *s = &p->s[t->trk][step];
        if (s->vel) { s->vel = 0; return 0; }
        s->note = t->tn[t->trk]; s->vel = t->tv[t->trk]; s->gate = t->tg[t->trk];
        return 1;
    } else {
        uint8_t *v = &p->dv[t->trk - ST_NS][step];
        if (*v) { *v = 0; return 0; }
        *v = t->tv[t->trk];
        return 1;
    }
}

/* the keybed in step entry: the note into the selected step, which moves on */
static void st_enter_note(st_t *t, uint32_t note, uint32_t vel)
{
    st_pat_t *p = st_p(t);
    st_step_t *s;
    if (t->trk >= ST_NS) return;
    s = &p->s[t->trk][t->sel];
    s->note = (uint8_t)note; s->vel = (uint8_t)(vel ? vel : 100u); s->gate = t->tg[t->trk];
    t->tn[t->trk] = (uint8_t)note;
    if (t->sel + 1u < st_len(t)) t->sel++;
    t->page = (uint8_t)(t->sel / 16u);
}

static void st_clear_track(st_t *t)
{
    st_pat_t *p = st_p(t);
    if (t->trk < ST_NS) memset(p->s[t->trk], 0, sizeof p->s[t->trk]);
    else memset(p->dv[t->trk - ST_NS], 0, sizeof p->dv[0]);
}

static void st_set_pages(st_t *t, int32_t n)
{
    st_pat_t *p = st_p(t);
    p->pages = (uint8_t)(n < 1 ? 1 : n > 4 ? 4 : n);
    if (t->sel >= st_len(t)) t->sel = (uint8_t)(st_len(t) - 1u);
    if (t->page >= p->pages) t->page = (uint8_t)(p->pages - 1u);
    if (t->tick >= st_len(t) * ST_STEP_TICKS) t->tick = 0;
}

static int32_t st_clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

/* the selected step's values */
static void st_edit(st_t *t, int field, int32_t d)       /* 0 note, 1 velocity, 2 gate */
{
    st_pat_t *p = st_p(t);
    if (t->trk < ST_NS) {
        st_step_t *s = &p->s[t->trk][t->sel];
        if (field == 0) { s->note = (uint8_t)st_clamp((int32_t)s->note + d, 0, 127); t->tn[t->trk] = s->note; }
        else if (field == 1) { s->vel = s->vel ? (uint8_t)st_clamp((int32_t)s->vel + d, 1, 127) : s->vel; t->tv[t->trk] = (uint8_t)st_clamp((int32_t)t->tv[t->trk] + d, 1, 127); }
        else { s->gate = (uint8_t)st_clamp((int32_t)s->gate + d, 1, 64); t->tg[t->trk] = s->gate; }
    } else if (field == 1) {
        uint8_t *v = &p->dv[t->trk - ST_NS][t->sel];
        if (*v) *v = (uint8_t)st_clamp((int32_t)*v + d, 1, 127);
        t->tv[t->trk] = (uint8_t)st_clamp((int32_t)t->tv[t->trk] + d, 1, 127);
    }
}

#endif
