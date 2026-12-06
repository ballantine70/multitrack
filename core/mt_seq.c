/* SPDX-License-Identifier: GPL-3.0-only */
/* Multi-Trak sequencer (owner's manual section 3): six monophonic tracks, four sequences sharing a pool of 1600 notes,
 * RECORD BASIC TRACK / OVERDUB / PLAYBACK, autocorrect (8, 16, 8T, 16T, HI-RES), the ending corrected to the next quarter
 * note, truncate, erase a track / notes while holding, append, per-sequence speed and track mix, internal or external
 * (24 per quarter note) clock. Plain C99, no floats, no allocation, no dependencies: the host feeds it key events and
 * time and takes note events from a callback. It does not sound anything itself (MTRAK does, one track per voice).
 *
 * Time is 96 ticks per quarter note (4 per MIDI clock). Notes are stored as on / off ticks inside the sequence.
 * Timing resolution of events inside a run() block is the block: call it with 32 samples and a tick is ~5 ms at 120 BPM. */
#ifndef MT_SEQ_C
#define MT_SEQ_C
#include <stdint.h>
#ifndef MT_FREESTANDING
#include <string.h>
#endif

#define MTS_NTRK 6
#define MTS_NSEQ 4
#define MTS_PPQ 96
#define MTS_MAXNOTES 1600

enum { MTS_STOP, MTS_PLAY, MTS_REC_WAIT, MTS_REC_BASIC, MTS_OVERDUB };
enum { MTS_AC_8, MTS_AC_16, MTS_AC_8T, MTS_AC_16T, MTS_AC_HI };      /* autocorrect resolution */
enum { MTS_EV_ON, MTS_EV_OFF, MTS_EV_CLICK, MTS_EV_FULL };           /* callback kinds */

typedef struct {                 /* 8 bytes */
    uint16_t on, off;            /* ticks into the sequence, on < off <= length */
    uint8_t note, vel;
    uint8_t meta;                /* bit 7 used, bits 5..6 sequence, bits 0..2 track */
} mts_note_t;

typedef struct {
    uint32_t len;                /* ticks, 0 = empty */
    uint16_t bpm;                /* speed, the last it played at */
    uint8_t prog[MTS_NTRK];      /* each track's programme */
    uint8_t mix;                 /* bit k: track k plays */
} mts_seq_t;

typedef struct mts mts_t;
typedef void (*mts_cb_t)(void *ctx, int kind, int track, int note, int vel);
struct mts {
    mts_note_t n[MTS_MAXNOTES];
    uint16_t used;
    mts_seq_t seq[MTS_NSEQ];
    uint8_t cur, mode, armed, ac, metro, ext, rec_pending, full;
    uint32_t pos;                /* tick in the sequence (basic record: since the first note) */
    uint32_t mclk;               /* metronome clock while waiting for the first note */
    uint64_t acc;                /* sample accumulator of the internal clock */
    uint8_t snd[MTS_NTRK];       /* note + 1 sounding from playback, 0 none */
    struct { uint8_t on, note, vel; uint32_t raw; } rt[MTS_NTRK];   /* live notes being recorded */
    int8_t ers_track, ers_key;   /* erase while held (-1 none) */
    mts_cb_t cb;
    void *ctx;
};

static void mts_init(mts_t *s, mts_cb_t cb, void *ctx)
{
    uint32_t i;
    memset(s, 0, sizeof *s);
    for (i = 0; i < MTS_NSEQ; i++) {
        s->seq[i].bpm = 120;
        s->seq[i].mix = 0x3F;
    }
    s->metro = 1;
    s->ac = MTS_AC_16;
    s->ers_track = s->ers_key = -1;
    s->cb = cb;
    s->ctx = ctx;
}

static void mts_emit(mts_t *s, int kind, int track, int note, int vel)
{
    if (s->cb)
        s->cb(s->ctx, kind, track, note, vel);
}

static inline uint8_t mts_seq_of(const mts_note_t *n) { return (uint8_t)((n->meta >> 5) & 3u); }
static inline uint8_t mts_trk_of(const mts_note_t *n) { return (uint8_t)(n->meta & 7u); }
static inline int mts_used(const mts_note_t *n) { return (n->meta & 0x80u) != 0; }

static uint32_t mts_grid(const mts_t *s)
{
    static const uint8_t G[5] = {48, 24, 32, 16, 1};
    return G[s->ac];
}

static uint32_t mts_count(const mts_t *s, uint32_t q)
{
    uint32_t i, c = 0;
    for (i = 0; i < MTS_MAXNOTES; i++)
        c += mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == q;
    return c;
}

static int mts_alloc(mts_t *s)
{
    uint32_t i;
    if (s->used >= MTS_MAXNOTES)
        return -1;
    for (i = 0; i < MTS_MAXNOTES; i++)
        if (!mts_used(&s->n[i]))
            return (int)i;
    return -1;
}

static void mts_free(mts_t *s, uint32_t i)
{
    if (mts_used(&s->n[i])) {
        s->n[i].meta = 0;
        s->used--;
    }
}

/* the sounding playback notes stop */
static void mts_silence(mts_t *s)
{
    uint32_t t;
    for (t = 0; t < MTS_NTRK; t++)
        if (s->snd[t]) {
            mts_emit(s, MTS_EV_OFF, (int)t, s->snd[t] - 1, 0);
            s->snd[t] = 0;
        }
}

static uint32_t mts_ceil_q(uint32_t x) { return x < MTS_PPQ ? MTS_PPQ : (x + MTS_PPQ - 1u) / MTS_PPQ * MTS_PPQ; }

/* store one recorded note (raw ticks) with autocorrect; len = the sequence length so far (0 in the basic pass) */
static int mts_commit(mts_t *s, uint32_t trk, uint32_t note, uint32_t vel, uint32_t raw_on, uint32_t raw_off)
{
    uint32_t g = mts_grid(s), on = (raw_on + g / 2u) / g * g, dur = raw_off > raw_on ? raw_off - raw_on : 1u;
    uint32_t len = s->seq[s->cur].len, off;
    int k;
    if (len && on >= len)
        on -= len;                                   /* rounded up to the end: the start */
    off = on + dur;
    if (len && off > len)
        off = len;
    if (off <= on)
        off = on + 1u;
    k = mts_alloc(s);
    if (k < 0) {
        s->full = 1;
        mts_emit(s, MTS_EV_FULL, 0, 0, 0);
        return 0;
    }
    s->n[k].on = (uint16_t)on;
    s->n[k].off = (uint16_t)off;
    s->n[k].note = (uint8_t)note;
    s->n[k].vel = (uint8_t)vel;
    s->n[k].meta = (uint8_t)(0x80u | (s->cur << 5) | trk);
    s->used++;
    return 1;
}

/* close the live notes at the current position */
static void mts_close_live(mts_t *s)
{
    uint32_t t;
    for (t = 0; t < MTS_NTRK; t++)
        if (s->rt[t].on) {
            mts_commit(s, t, s->rt[t].note, s->rt[t].vel, s->rt[t].raw, s->pos);
            s->rt[t].on = 0;
        }
}

static inline int mts_recording(const mts_t *s) { return s->mode >= MTS_REC_WAIT; }

/* leave record (memory full, Stop): armed tracks off */
static void mts_leave_record(mts_t *s)
{
    s->armed = 0;
    s->mode = s->mode == MTS_OVERDUB ? MTS_PLAY : s->mode;
}

/* a key goes to the first free armed track: its track number, or -1 (the host plays it live) */
static int mts_key(mts_t *s, int note, int vel, int on)
{
    uint32_t t;
    if (!on) {
        for (t = 0; t < MTS_NTRK; t++)
            if (s->rt[t].on && s->rt[t].note == note) {
                if (s->mode == MTS_REC_BASIC || s->mode == MTS_OVERDUB)
                    mts_commit(s, t, (uint32_t)note, s->rt[t].vel, s->rt[t].raw, s->pos);
                s->rt[t].on = 0;
                return (int)t;
            }
        return -1;
    }
    if (!(s->mode == MTS_REC_WAIT || s->mode == MTS_REC_BASIC || s->mode == MTS_OVERDUB) || !s->armed)
        return -1;
    if (s->mode == MTS_REC_WAIT) {                   /* recording starts with the first note */
        s->mode = MTS_REC_BASIC;
        s->pos = 0;
        s->acc = 0;
    }
    for (t = 0; t < MTS_NTRK && !((s->armed >> t) & 1u && !s->rt[t].on); t++)
        ;
    if (t == MTS_NTRK) {                             /* all busy: the last armed track takes it, the note it held ends */
        for (t = MTS_NTRK - 1u; t > 0 && !((s->armed >> t) & 1u); t--)
            ;
        if (s->rt[t].on)
            mts_commit(s, t, s->rt[t].note, s->rt[t].vel, s->rt[t].raw, s->pos);
    }
    s->rt[t].on = 1;
    s->rt[t].note = (uint8_t)note;
    s->rt[t].vel = (uint8_t)vel;
    s->rt[t].raw = s->pos;
    return (int)t;
}

static void mts_arm(mts_t *s, uint32_t t, int on)
{
    if (t >= MTS_NTRK)
        return;
    if (on)
        s->armed |= (uint8_t)(1u << t);
    else {
        s->armed &= (uint8_t)~(1u << t);
        if (s->rt[t].on) {
            mts_commit(s, t, s->rt[t].note, s->rt[t].vel, s->rt[t].raw, s->pos);
            s->rt[t].on = 0;
        }
    }
}

/* ---- transport and editing ---- */
static void mts_erase_seq(mts_t *s, uint32_t q)
{
    uint32_t i;
    if (q >= MTS_NSEQ || s->mode != MTS_STOP)
        return;
    for (i = 0; i < MTS_MAXNOTES; i++)
        if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == q)
            mts_free(s, i);
    s->seq[q].len = 0;                               /* the speed stays */
}

static void mts_erase_track(mts_t *s, uint32_t q, uint32_t t)
{
    uint32_t i;
    if (q >= MTS_NSEQ || t >= MTS_NTRK || s->mode != MTS_STOP)
        return;
    for (i = 0; i < MTS_MAXNOTES; i++)
        if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == q && mts_trk_of(&s->n[i]) == t)
            mts_free(s, i);
    if (!mts_count(s, q))
        s->seq[q].len = 0;
}

static void mts_select(mts_t *s, uint32_t q)
{
    if (q >= MTS_NSEQ || q == s->cur)
        return;
    if (mts_recording(s))
        return;
    mts_silence(s);
    s->cur = (uint8_t)q;
    s->pos = 0;
    s->acc = 0;
    if (s->mode == MTS_PLAY && !s->seq[q].len)
        s->mode = MTS_STOP;
}

static void mts_set_speed(mts_t *s, uint32_t bpm) { s->seq[s->cur].bpm = (uint16_t)(bpm < 30u ? 30u : bpm > 300u ? 300u : bpm); }
static void mts_set_ac(mts_t *s, uint32_t ac) { s->ac = (uint8_t)(ac > MTS_AC_HI ? MTS_AC_HI : ac); }
static void mts_set_prog(mts_t *s, uint32_t t, uint32_t prog) { if (t < MTS_NTRK) s->seq[s->cur].prog[t] = (uint8_t)prog; }
static void mts_set_mix(mts_t *s, uint32_t mask) { s->seq[s->cur].mix = (uint8_t)(mask & 0x3Fu); }

/* Start: plays the sequence (an empty one does nothing); with Record pending it starts in overdub */
static void mts_start(mts_t *s)
{
    if (s->mode != MTS_STOP || !s->seq[s->cur].len)
        return;
    s->pos = 0;
    s->acc = 0;
    s->full = 0;
    s->mode = s->rec_pending ? MTS_OVERDUB : MTS_PLAY;
    s->rec_pending = 0;
}

static void mts_stop(mts_t *s)
{
    if (s->mode == MTS_REC_BASIC) {                  /* the sequence ends here, no playback */
        mts_close_live(s);
        if (s->pos) {
            s->seq[s->cur].len = s->ac == MTS_AC_HI ? s->pos : mts_ceil_q(s->pos);
        }
    } else if (s->mode == MTS_OVERDUB) {
        mts_close_live(s);
    }
    mts_silence(s);
    s->mode = MTS_STOP;
    s->armed = 0;
    s->rec_pending = 0;
    s->pos = 0;
    s->acc = 0;
    {                                                /* a note rounded to the end of the new length wraps to 0 */
        uint32_t i, len = s->seq[s->cur].len;
        for (i = 0; len && i < MTS_MAXNOTES; i++)
            if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == s->cur && s->n[i].on >= len)
                s->n[i].on = (uint16_t)(s->n[i].on - len);
    }
}

/* Record + Start: erase the selected sequence, wait for the first note (the metronome runs) */
static void mts_record_basic(mts_t *s, uint32_t trk)
{
    uint32_t q = s->cur;
    if (s->mode != MTS_STOP)
        return;
    mts_erase_seq(s, q);
    s->armed = (uint8_t)(1u << (trk % MTS_NTRK));    /* the chosen track */
    s->mode = MTS_REC_WAIT;
    s->mclk = 0;
    s->pos = 0;
    s->acc = 0;
    s->full = 0;
}

/* the Record switch */
static void mts_record_btn(mts_t *s)
{
    switch (s->mode) {
    case MTS_REC_BASIC: {                            /* the end: corrected to the next quarter note, then it loops in overdub */
        uint32_t i, len;
        mts_close_live(s);
        len = s->ac == MTS_AC_HI ? (s->pos ? s->pos : 1u) : mts_ceil_q(s->pos);
        s->seq[s->cur].len = len;
        for (i = 0; i < MTS_MAXNOTES; i++)
            if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == s->cur) {
                if (s->n[i].on >= len)
                    s->n[i].on = (uint16_t)(s->n[i].on - len);
                if (s->n[i].off > len)
                    s->n[i].off = (uint16_t)len;
            }
        s->pos = 0;
        s->acc = 0;
        s->mode = MTS_OVERDUB;
        break;
    }
    case MTS_PLAY:
        s->mode = MTS_OVERDUB;
        break;
    case MTS_OVERDUB:
        mts_close_live(s);
        s->armed = 0;
        s->mode = MTS_PLAY;
        break;
    case MTS_STOP:
        s->rec_pending = (uint8_t)(!s->rec_pending && s->seq[s->cur].len);
        break;
    default:
        break;
    }
}

/* Record + Stop in overdub: the sequence ends at the next quarter note (here), notes past it go */
static void mts_truncate(mts_t *s)
{
    uint32_t i, len;
    if (s->mode != MTS_OVERDUB)
        return;
    mts_close_live(s);
    len = s->ac == MTS_AC_HI ? (s->pos ? s->pos : 1u) : mts_ceil_q(s->pos);
    if (len > s->seq[s->cur].len)
        len = s->seq[s->cur].len;
    for (i = 0; i < MTS_MAXNOTES; i++)
        if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == s->cur) {
            if (s->n[i].on >= len)
                mts_free(s, i);
            else if (s->n[i].off > len)
                s->n[i].off = (uint16_t)len;
        }
    s->seq[s->cur].len = len;
    mts_stop(s);
}

/* Append: sequence `from` is added to the end of `to` (stopped; both may be one: it doubles). 0 when it does not fit */
static int mts_append(mts_t *s, uint32_t from, uint32_t to)
{
    uint32_t i, add, shift, cnt;
    if (s->mode != MTS_STOP || from >= MTS_NSEQ || to >= MTS_NSEQ || !s->seq[from].len)
        return 0;
    cnt = mts_count(s, from);
    if (s->used + cnt > MTS_MAXNOTES || s->seq[to].len + s->seq[from].len > 65535u)
        return 0;
    shift = s->seq[to].len;
    add = 0;
    for (i = 0; i < MTS_MAXNOTES && add < cnt; i++)
        if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == from) {
            int k = mts_alloc(s);
            s->n[k] = s->n[i];
            s->n[k].on = (uint16_t)(s->n[i].on + shift);
            s->n[k].off = (uint16_t)(s->n[i].off + shift);
            s->n[k].meta = (uint8_t)(0x80u | (to << 5) | mts_trk_of(&s->n[i]));
            s->used++;
            add++;
        }
    s->seq[to].len += s->seq[from].len;
    return 1;
}

/* Record held in overdub with a track switch and / or a key held: notes passing are erased (-1 = none) */
static void mts_erase_hold(mts_t *s, int track, int key)
{
    s->ers_track = (int8_t)track;
    s->ers_key = (int8_t)key;
}

/* ---- the clock ---- */
static void mts_tick(mts_t *s)
{
    uint32_t i, len, q = s->cur;
    if (s->mode == MTS_STOP)
        return;
    if (s->mode == MTS_REC_WAIT) {
        if (s->metro && s->mclk % MTS_PPQ == 0)
            mts_emit(s, MTS_EV_CLICK, 0, (int)(s->mclk / MTS_PPQ % 4u == 0), 0);
        s->mclk++;
        return;
    }
    if (s->mode == MTS_REC_BASIC) {
        if (s->metro && s->pos % MTS_PPQ == 0)
            mts_emit(s, MTS_EV_CLICK, 0, (int)(s->pos / MTS_PPQ % 4u == 0), 0);
        if (s->pos >= 65000u) {                      /* the longest a sequence can be */
            mts_record_btn(s);
            return;
        }
        s->pos++;
        return;
    }
    len = s->seq[q].len;
    if (!len) {
        s->mode = MTS_STOP;
        return;
    }
    if (s->pos >= len) {                             /* the loop */
        s->pos = 0;
        for (i = 0; i < MTS_NTRK; i++)
            if (s->rt[i].on) {                       /* a held note is cut at the end and goes on from the start */
                mts_commit(s, i, s->rt[i].note, s->rt[i].vel, s->rt[i].raw, len);
                s->rt[i].raw = 0;
            }
    }
    if (s->metro && s->mode == MTS_OVERDUB && s->pos % MTS_PPQ == 0)
        mts_emit(s, MTS_EV_CLICK, 0, (int)(s->pos == 0), 0);
    for (i = 0; i < MTS_MAXNOTES; i++) {             /* offs first, then ons */
        const mts_note_t *n = &s->n[i];
        uint32_t t;
        if (!mts_used(n) || mts_seq_of(n) != q)
            continue;
        t = mts_trk_of(n);
        if ((n->off == s->pos || (n->off >= len && s->pos == 0)) && s->snd[t] == n->note + 1u) {
            mts_emit(s, MTS_EV_OFF, (int)t, n->note, 0);
            s->snd[t] = 0;
        }
    }
    for (i = 0; i < MTS_MAXNOTES; i++) {
        const mts_note_t *n = &s->n[i];
        uint32_t t;
        if (!mts_used(n) || mts_seq_of(n) != q || n->on != s->pos)
            continue;
        t = mts_trk_of(n);
        if (s->mode == MTS_OVERDUB && ((s->armed >> t) & 1u) &&
            ((s->ers_track == (int)t) || (s->ers_key >= 0 && s->ers_key == n->note))) {
            mts_free(s, i);                          /* erased as it passes */
            continue;
        }
        if (!((s->seq[q].mix >> t) & 1u))
            continue;
        if (s->snd[t])
            mts_emit(s, MTS_EV_OFF, (int)t, s->snd[t] - 1, 0);
        mts_emit(s, MTS_EV_ON, (int)t, n->note, n->vel);
        s->snd[t] = (uint8_t)(n->note + 1u);
    }
    s->pos++;
}

/* external clock: one of 24 a quarter note */
static void mts_clock(mts_t *s)
{
    uint32_t k;
    for (k = 0; k < MTS_PPQ / 24u; k++)
        mts_tick(s);
}

/* internal clock: n samples at fs Hz */
static void mts_run(mts_t *s, uint32_t n, uint32_t fs)
{
    uint64_t per = (uint64_t)fs * 60u;
    if (s->ext || s->mode == MTS_STOP)
        return;
    s->acc += (uint64_t)n * s->seq[s->cur].bpm * MTS_PPQ;
    while (s->acc >= per) {
        s->acc -= per;
        mts_tick(s);
    }
}
#endif
