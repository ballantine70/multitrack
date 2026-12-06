/* SPDX-License-Identifier: GPL-3.0-only */
/* Six Multi-Trak voices behind one allocator: the sequencer's tracks and the keyboard share them. Each voice sounds
 * one programme of the bank. A track keeps its voice while it plays (so its notes retrigger it); live keys take
 * free voices, then releasing ones, then the oldest. UNISON programmes are played monophonic from the keyboard,
 * on the lowest held key, retriggering on each new key, as the manual (section 2) describes. The chorus is one
 * stereo effect over the voices whose programme switches it on, the others go to the middle. Include after
 * ext/shim.h and mt_bank.c. Output is signed, 16-bit scale in int32 (the host clamps). */
#ifndef MT_SYNTH_C
#define MT_SYNTH_C
#define SYN_NV 6
#define SYN_LIVE 6                       /* owner id of the keyboard (the sequencer's tracks are 0..5) */
#define SYN_DL 1024u
#define SYN_DLY_N 44160u                 /* the delay line: just over a second at 44.1 kHz, mono */

typedef struct {
    mt_bank_t bank;
    mt_voice_t v[SYN_NV];
    uint8_t prog[SYN_NV];                /* programme each voice sounds */
    uint8_t owner[SYN_NV];               /* 0xFF free, 0..5 track, SYN_LIVE keyboard */
    uint8_t note[SYN_NV];
    uint32_t age[SYN_NV], clock;
    uint8_t live_prog;                   /* the keyboard's programme */
    uint8_t held[16], nheld;             /* UNISON: the keys held, in the order played */
    int16_t dl[SYN_DL];                  /* chorus line */
    uint32_t wp, lfo;
    uint8_t ch_rate, ch_depth;           /* the panel's Rate and Depth (not programmed): 0..15 */
    uint8_t unison_voice;                /* the voice a unison note plays on (0xFF none) */
    int16_t bend;                        /* pitch bend, 1/16 semitone, every voice (MIDI) */
    int16_t dly[SYN_DLY_N];              /* the tempo delay's line */
    uint32_t dly_w, dly_t, dly_c;        /* write position; wanted and current length in samples (the right tap is half) */
    uint8_t dly_div, dly_fb, dly_lvl, dly_ph;   /* 0 off, 1/16, 1/8, dotted 1/8, 1/4, dotted 1/4; feedback 0..15; level 0..15 */
} mt_synth_t;

static void syn_init(mt_synth_t *s)
{
    uint32_t i;
    memset(s, 0, sizeof *s);
    mt_bank_init(&s->bank);
    for (i = 0; i < SYN_NV; i++)
        s->owner[i] = 0xFF;
    s->ch_rate = 5;
    s->ch_depth = 8;
    s->unison_voice = 0xFF;
    s->dly_fb = 6;
    s->dly_lvl = 7;
    s->dly_c = s->dly_t = 22050;
}

/* the delay time for a tempo (bpm x10): the note value chosen, halved until it fits the line */
static void syn_set_delay_tempo(mt_synth_t *s, uint32_t bpm10)
{
    static const uint8_t NUM[6] = {0, 1, 2, 3, 4, 6}, DEN = 4;      /* x quarter notes / 4 */
    uint32_t beat, t;
    if (bpm10 < 100u)
        bpm10 = 100u;
    beat = 26460000u / bpm10;                                       /* a quarter note, at 44.1 kHz */
    t = beat * NUM[s->dly_div > 5 ? 5 : s->dly_div] / DEN;
    while (t >= SYN_DLY_N)
        t >>= 1;
    s->dly_t = t < 8u ? 8u : t;
}

static int syn_sounding(const mt_synth_t *s, uint32_t i) { return s->v[i].active; }

/* a voice for a new note owned by `owner`: its own track voice, then free, then releasing, then the oldest */
static uint32_t syn_alloc(mt_synth_t *s, uint32_t owner)
{
    uint32_t i, best = 0, bad = 0xFFFFFFFFu;
    if (owner < SYN_LIVE && s->owner[owner] == owner)
        return owner;
    for (i = 0; i < SYN_NV; i++)
        if (s->owner[i] == owner && owner < SYN_LIVE)
            return i;
    for (i = 0; i < SYN_NV; i++)
        if (!syn_sounding(s, i))
            return i;
    for (i = 0; i < SYN_NV; i++) {                   /* rank: releasing 0.., then by age; a track's voice is last */
        uint32_t rank = (s->v[i].gate ? 0x40000000u : 0u) + (s->owner[i] < SYN_LIVE ? 0x20000000u : 0u) + (s->age[i] >> 1);
        if (rank < bad) {
            bad = rank;
            best = i;
        }
    }
    return best;
}

static void syn_set_bend(mt_synth_t *s, int32_t b16)
{
    uint32_t i;
    s->bend = (int16_t)b16;
    for (i = 0; i < SYN_NV; i++)
        s->v[i].bend = s->bend;
}

static void syn_start(mt_synth_t *s, uint32_t i, uint32_t owner, uint32_t prog, uint32_t note, uint32_t vel)
{
    s->prog[i] = (uint8_t)prog;
    s->owner[i] = (uint8_t)owner;
    s->note[i] = (uint8_t)note;
    s->age[i] = s->clock++;
    s->v[i].bend = s->bend;
    mt_note_on(&s->bank.p[prog], &s->v[i], note, vel);
}

static void syn_seq_on(mt_synth_t *s, uint32_t track, uint32_t note, uint32_t vel, uint32_t prog)
{
    uint32_t i = syn_alloc(s, track);
    if (prog >= MT_NPROG)
        prog = 0;
    syn_start(s, i, track, prog, note, vel);
}

static void syn_seq_off(mt_synth_t *s, uint32_t track, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < SYN_NV; i++)
        if (s->owner[i] == track && s->note[i] == note && s->v[i].gate)
            mt_note_off(&s->v[i]);
}

static uint32_t syn_lowest(const mt_synth_t *s)
{
    uint32_t i, m = 127;
    for (i = 0; i < s->nheld; i++)
        if (s->held[i] < m)
            m = s->held[i];
    return m;
}

static void syn_live_on(mt_synth_t *s, uint32_t note, uint32_t vel)
{
    uint32_t i;
    if (s->bank.p[s->live_prog].unison) {            /* mono: the lowest key, retriggered by every new key */
        if (s->nheld < sizeof s->held)
            s->held[s->nheld++] = (uint8_t)note;
        i = s->unison_voice != 0xFF && s->owner[s->unison_voice] == SYN_LIVE ? s->unison_voice : syn_alloc(s, SYN_LIVE);
        s->unison_voice = (uint8_t)i;
        syn_start(s, i, SYN_LIVE, s->live_prog, syn_lowest(s), vel);
        return;
    }
    syn_start(s, syn_alloc(s, SYN_LIVE), SYN_LIVE, s->live_prog, note, vel);
}

static void syn_live_off(mt_synth_t *s, uint32_t note)
{
    uint32_t i;
    if (s->nheld) {                                  /* a unison key */
        for (i = 0; i < s->nheld; i++)
            if (s->held[i] == note) {
                { uint32_t j; for (j = i; j + 1u < s->nheld; j++) s->held[j] = s->held[j + 1u]; }
                s->nheld--;
                break;
            }
        i = s->unison_voice;
        if (i != 0xFF && s->owner[i] == SYN_LIVE) {
            if (s->nheld)
                s->note[i] = s->v[i].note = (uint8_t)syn_lowest(s);   /* the new lowest, no retrigger */
            else
                mt_note_off(&s->v[i]);
        }
        return;
    }
    for (i = 0; i < SYN_NV; i++)
        if (s->owner[i] == SYN_LIVE && s->note[i] == note && s->v[i].gate)
            mt_note_off(&s->v[i]);
}

static void syn_all_off(mt_synth_t *s)
{
    uint32_t i;
    for (i = 0; i < SYN_NV; i++)
        if (s->v[i].gate)
            mt_note_off(&s->v[i]);
    s->nheld = 0;
}

/* n samples (a multiple of CTL) of stereo into l, r (added to) */
static void syn_render(mt_synth_t *s, int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t off, i, k;
    static const uint16_t RATE[16] = {1, 2, 3, 4, 6, 8, 11, 15, 20, 27, 36, 48, 64, 85, 113, 150};   /* x 0.01 Hz-ish steps */
    for (off = 0; off + CTL <= n; off += CTL) {
        int32_t dry[CTL], wet[CTL];
        memset(dry, 0, sizeof dry);
        memset(wet, 0, sizeof wet);
        for (i = 0; i < SYN_NV; i++) {
            if (!s->v[i].active)
                continue;
            mt_render(&s->bank.p[s->prog[i]], &s->v[i], s->bank.p[s->prog[i]].chorus ? wet : dry, CTL);
        }
        for (k = 0; k < CTL; k++) {
            int32_t c = wet[k] > 32767 ? 32767 : wet[k] < -32768 ? -32768 : wet[k], tri, dl, dr, fl, fr, yl, yr;
            uint32_t wp = s->wp, depth = 40u + (uint32_t)s->ch_depth * 10u, rp;
            s->lfo += (uint32_t)RATE[s->ch_rate & 15u] * 9739u;          /* RATE is in 0.1 Hz: 2^32 / 44100 = 97391 per Hz */
            tri = (int32_t)(s->lfo >> 16);
            tri = tri < 32768 ? tri - 16384 : 49152 - tri;               /* +-16384 */
            s->dl[wp & (SYN_DL - 1u)] = (int16_t)c;
            dl = (420 << 8) + (int32_t)((tri * (int32_t)depth) >> 7);
            dr = (420 << 8) - (int32_t)((tri * (int32_t)depth) >> 7);    /* the other side swings the other way */
            rp = wp - (uint32_t)(dl >> 8); fl = dl & 255;
            yl = (s->dl[rp & (SYN_DL - 1u)] * (256 - fl) + s->dl[(rp - 1u) & (SYN_DL - 1u)] * fl) >> 8;
            rp = wp - (uint32_t)(dr >> 8); fr = dr & 255;
            yr = (s->dl[rp & (SYN_DL - 1u)] * (256 - fr) + s->dl[(rp - 1u) & (SYN_DL - 1u)] * fr) >> 8;
            s->wp = wp + 1u;
            yl = dry[k] + mulq15(c, 11585) + mulq15(yl, 19661);
            yr = dry[k] + mulq15(c, 11585) + mulq15(yr, 19661);
            {                                                           /* the tempo delay: left tap T, right tap T/2 */
                uint32_t dw = s->dly_w, t = s->dly_c;
                int32_t m = (yl + yr) >> 1, tl, tr;
                if (!s->dly_div) {
                    s->dly[dw] = 0;
                    s->dly_c = s->dly_t;
                } else {
                    if (t != s->dly_t && (s->dly_ph ^= 1u))
                        s->dly_c = t = t < s->dly_t ? t + 1u : t - 1u;      /* a tempo change glides */
                    tl = s->dly[dw >= t ? dw - t : dw + SYN_DLY_N - t];
                    tr = s->dly[dw >= t / 2u ? dw - t / 2u : dw + SYN_DLY_N - t / 2u];
                    m += mulq15(tl, (int32_t)s->dly_fb * 1800);
                    s->dly[dw] = (int16_t)(m > 32767 ? 32767 : m < -32768 ? -32768 : m);
                    yl += mulq15(tl, (int32_t)s->dly_lvl * 1500);
                    yr += mulq15(tr, (int32_t)s->dly_lvl * 1500);
                }
                s->dly_w = dw + 1u >= SYN_DLY_N ? 0u : dw + 1u;
            }
            l[off + k] += yl;
            r[off + k] += yr;
        }
    }
}
#endif
