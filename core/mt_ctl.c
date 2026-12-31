/* SPDX-License-Identifier: GPL-3.0-only */
/* The Multi-Trak application: the FM-1's panel mapped onto the Multi-Trak's functions. No hardware in here: the platform
 * (host/ or the FM-1 port) turns its buttons, keys and knobs into mt_ev_t, calls app_audio() for samples and
 * reads the state to draw the screen (mt_ui.c). Include after mt_synth.c and mt_seq.c.
 *
 *  PANEL MAP (printed FM-1 labels)                       Multi-Trak function
 *   PLAY            start / stop (REC held: erase the sequence and record a new first loop on the selected track; in overdub with REC held: truncate here)
 *   REC             record switch (tap): on an empty sequence, record a first loop on the selected track (it starts on the first note, REC again ends it);
 *                   into overdub from play (the selected track is armed), out of overdub; held with PLAY / a track key / SEQ: see those
 *   HOME EDIT       pages; EDIT again steps the matrix row A..D;  SEQ page again steps the sequence A..D
 *   ENV LFO         EDIT page on row C (filter) / row B (LFO, oscillator envelope)
 *   SCL             track select: steps to the next track 1..6; while recording it arms only that track
 *   FX              chorus on / off in the programme
 *   ARP             metronome on / off
 *   SAVE            opens the SAVE page; keys 1..8 pick one of eight song slots, SAVE again writes it, OCT+ loads it (stopped only).
 *                   KNOB 3 there: MIDI channel (OMNI, 1..16), KNOB 4: SYNC (AUTO, INTERNAL). The platform does the storage (io_req)
 *   GLO             tap: CHORUS page, tap again: DELAY page. Held with the first six keys: track switches (arm in record, mute in play), keys 7..10: sequence A..D
 *   REC held        first six keys erase track 1..6; with SEQ held, REC appends the sequence to the one set on KNOB 2
 *   OCT- OCT+       keyboard octave (both: reset)
 *   SELECT          speed (BPM)      ALGORITHM  track 1..6      PRESETS  programme 00..99 (keyboard, or the track on SEQ)
 *   KNOB 1..4       HOME: cutoff, resonance, filter env, release   EDIT: row, column, value, value x4
 *                   SEQ: autocorrect, append-to, -, -               GLO: chorus depth, rate / delay time, feedback, level, -
 *   MASTER          volume (the platform's)
 *  Keys: the first key is F3 (note 53): idx 0.. semitones up. */
#ifndef MT_CTL_C
#define MT_CTL_C
#ifdef MT_DRUMS
#include "mt_drum.c"
#include "mt_step.c"
#endif

enum { MT_B_FX, MT_B_SCL, MT_B_ENV, MT_B_LFO, MT_B_EDIT, MT_B_GLO, MT_B_HOME, MT_B_SAVE, MT_B_ARP, MT_B_SEQ, MT_B_PLAY,
       MT_B_REC, MT_B_OCTDN, MT_B_OCTUP, MT_NB };
enum { MT_E_SELECT, MT_E_ALGO, MT_E_PRESET, MT_E_K1, MT_E_K2, MT_E_K3, MT_E_K4, MT_NE };
enum { MT_EV_BTN, MT_EV_KEY, MT_EV_ENC, MT_EV_NOTE, MT_EV_PROG, MT_EV_BEND, MT_EV_IO, MT_EV_PAD };   /* PAD: id 0..15 a drum pad (val velocity), 16 the drum page on / off, 17 the step page */
enum { MT_PG_HOME, MT_PG_EDIT, MT_PG_SEQ, MT_PG_GLO, MT_PG_SAVE, MT_PG_DRUM, MT_PG_STEP };
enum { MT_IO_SAVE = 1, MT_IO_LOAD = 2 };           /* a_io_req: what the platform is asked to do */
enum { MT_IOR_SAVED, MT_IOR_SAVE_FAIL, MT_IOR_LOADED, MT_IOR_LOAD_FAIL, MT_IOR_EMPTY, MT_IOR_FULL };   /* MT_EV_IO ids */
#define MT_NSLOT 8
typedef struct { uint8_t type, id; int16_t val; } mt_ev_t;   /* BTN: val 1 down 0 up; KEY: val velocity, 0 up; ENC: val steps;
 * NOTE: MIDI note id, val velocity (0 off); PROG: live programme id; BEND: val 1/16 semitone;
 * IO: a result from the platform's storage (MT_IOR_*, val = slot) */

#define APP_KEY0 53
#define APP_FS 44100u
typedef struct {
    mt_synth_t syn;
    mts_t seq;
    uint8_t page, sel_track, row, col, glo_pg, glo_used, glo_flip;   /* GLO page 0 chorus, 1 delay */
    uint8_t rec_used;                     /* REC was used as a modifier since it went down */
    int8_t octave;
    uint8_t append_to;
    uint8_t route[128];                   /* note -> 0 none, 1..6 a track + 1, 7 live */
    uint8_t save_req;
    uint16_t held_btn;                    /* bit mask of the buttons held (MT_B_*) */
    char msg[24];
    uint16_t msg_t;                       /* frames the message stays */
    uint32_t click_t, click_acc;          /* metronome blip */
    uint32_t t_samples;
    uint16_t ext_bpm;                     /* x10, a MIDI clock leads (0: our own tempo); set by the platform glue */
    uint8_t save_slot;                    /* the SAVE page: the slot the keys picked */
    uint8_t io_req, io_slot;              /* a save / load for the platform to do (MT_IO_*); it clears io_req */
    uint8_t cfg_midi_ch, cfg_sync;        /* the SAVE page's knobs: MIDI channel (0 OMNI, 1..16), SYNC (0 AUTO, 1 INTERNAL) */
    uint8_t slot_used;                    /* bit mask of the slots that hold a song: the platform's, for the screen */
    uint16_t slot_notes[MT_NSLOT];        /* and the notes in each */
#ifdef MT_DRUMS
    md_t drum;                            /* the TOM: pads and patterns (the SMK-37) */
    st_t step;                            /* the step sequencer on the pads */
#endif
} mt_app_t;

static void app_msg(mt_app_t *a, const char *m)
{
    strncpy(a->msg, m, sizeof a->msg - 1);
    a->msg[sizeof a->msg - 1] = 0;
    a->msg_t = 90;
}

#ifndef MT_NOTE_OUT
#define MT_NOTE_OUT(on, note, vel) ((void)0)    /* the platform may send notes out (MIDI): the sequencer's and the keys' */
#endif

static void app_seq_cb(void *ctx, int kind, int track, int note, int vel)
{
    mt_app_t *a = (mt_app_t *)ctx;
    switch (kind) {
    case MTS_EV_ON: MT_NOTE_OUT(1, note, vel); syn_seq_on(&a->syn, (uint32_t)track, (uint32_t)note, (uint32_t)vel, a->seq.seq[a->seq.cur].prog[track]); break;
    case MTS_EV_OFF: MT_NOTE_OUT(0, note, 0); syn_seq_off(&a->syn, (uint32_t)track, (uint32_t)note); break;
    case MTS_EV_CLICK: a->click_t = 800; a->click_acc = note ? (1u << 16) : 0x0u; break;   /* note = accent */
    case MTS_EV_FULL: app_msg(a, "MEMORY FULL"); break;
    default: break;
    }
}

static void app_init(mt_app_t *a)
{
    memset(a, 0, sizeof *a);
    syn_init(&a->syn);
    mts_init(&a->seq, app_seq_cb, a);
#ifdef MT_DRUMS
    md_init(&a->drum);
    st_init(&a->step);
#endif
}

static inline mt_patch_t *app_patch(mt_app_t *a) { return &a->syn.bank.p[a->syn.live_prog]; }
static inline int app_held(const mt_app_t *a, uint32_t b) { return (a->held_btn >> b) & 1u; }

/* the field the editor is on, and the largest value it takes */
static const uint8_t APP_MAX[41] = {
    48, 31, 1, 1, 1, 1, 63, 1, 15, 31,        15, 31, 1, 1, 15, 1, 31, 31, 15, 31,
    127, 63, 1, 63, 15, 1, 31, 31, 15, 31,    2, 15, 15, 15, 1, 15, 31, 31, 15, 31,    1};
static void app_edit_value(mt_app_t *a, uint32_t idx, int32_t d)
{
    uint8_t *f = (uint8_t *)app_patch(a) + idx;
    int32_t v = (int32_t)*f + d;
    *f = (uint8_t)(v < 0 ? 0 : v > APP_MAX[idx] ? APP_MAX[idx] : v);
}

static uint32_t app_track_playing(const mt_app_t *a) { return a->seq.mode == MTS_PLAY || a->seq.mode == MTS_OVERDUB; }

static void app_note(mt_app_t *a, uint32_t note, uint32_t vel, int on)
{
    if (note > 127)
        return;
    if (!on) {
        uint8_t r = a->route[note];
        if (r >= 1 && r <= 6) {
            mts_key(&a->seq, (int)note, 0, 0);
            syn_seq_off(&a->syn, r - 1u, note);
        } else if (r == 7)
            syn_live_off(&a->syn, note);
        a->route[note] = 0;
        return;
    }
    {
        int t = mts_key(&a->seq, (int)note, (int)vel, 1);
        if (t >= 0) {                                 /* recorded: it sounds on the track's voice and programme */
            a->route[note] = (uint8_t)(t + 1);
            syn_seq_on(&a->syn, (uint32_t)t, note, vel, a->seq.seq[a->seq.cur].prog[t]);
        } else {
            a->route[note] = 7;
            syn_live_on(&a->syn, note, vel);
        }
    }
}

static void app_track_switch(mt_app_t *a, uint32_t t)
{
    mts_t *q = &a->seq;
    if (q->mode >= MTS_REC_WAIT) {                    /* in record: arm / disarm */
        int on = !((q->armed >> t) & 1u);
        a->sel_track = (uint8_t)t;
        if (on)
            q->seq[q->cur].prog[t] = a->syn.live_prog;   /* the track takes the keyboard's programme */
        mts_arm(q, t, on);
    } else {                                          /* playback: the track's mix */
        uint8_t mix = q->seq[q->cur].mix;
        mts_set_mix(q, mix ^ (1u << t));
    }
}

/* entering overdub with nothing armed: the selected track records */
static void app_arm_sel(mt_app_t *a)
{
    mts_t *q = &a->seq;
    if (q->mode == MTS_OVERDUB && !q->armed) {
        q->seq[q->cur].prog[a->sel_track] = a->syn.live_prog;
        mts_arm(q, a->sel_track, 1);
    }
}

static int32_t app_clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

#ifdef MT_DRUMS
/* the drum page. PLAY starts / stops the pattern, REC (tap) records / plays on (REC held + PLAY erases the pattern),
 * NOTE REPEAT (LFO) erase-instrument, FX improv, ARP metronome, OCT- OCT+ pattern, HOME leaves. Knobs: 1 pattern, 2 error correct,
 * 3 tuning, 4 volume of the last pad's sound, ALGORITHM its pan, PRESETS the length in bars. Pad hits are MT_EV_PAD. */
static int app_drum_button(mt_app_t *a, uint32_t b, int down)
{
    md_t *d = &a->drum;
    if (b == MT_B_REC) {
        if (down) a->rec_used = 0;
        else if (!a->rec_used) {
            if (d->mode == MD_REC) d->mode = MD_PLAY;
            else md_start(d, MD_REC);
        }
        return 1;
    }
    if (!down) return 1;
    switch (b) {
    case MT_B_PLAY:
        if (app_held(a, MT_B_REC)) { md_erase_pattern(d); a->rec_used = 1; app_msg(a, "PATTERN ERASED"); }
        else if (d->mode == MD_STOP) md_start(d, MD_PLAY);
        else md_stop(d);
        return 1;
    case MT_B_LFO: d->erase ^= 1u; app_msg(a, d->erase ? "ERASE ON" : "ERASE OFF"); return 1;
    case MT_B_FX: d->improv ^= 1u; app_msg(a, d->improv ? "IMPROV ON" : "IMPROV OFF"); return 1;
    case MT_B_ARP: d->metro ^= 1u; app_msg(a, d->metro ? "METRONOME ON" : "METRONOME OFF"); return 1;
    case MT_B_OCTDN: case MT_B_OCTUP: {
        int32_t n = (int32_t)d->cur + (b == MT_B_OCTUP ? 1 : -1);
        d->cur = (uint8_t)(n < 0 ? 0 : n > (int32_t)MD_NPAT - 2 ? (int32_t)MD_NPAT - 2 : n);
        d->pos = 0;
        return 1;
    }
    case MT_B_HOME: case MT_B_EDIT: case MT_B_GLO: case MT_B_SAVE: case MT_B_SEQ: return 0;   /* the usual pages */
    default: return 1;
    }
}

static int app_drum_enc(mt_app_t *a, uint32_t e, int32_t s)
{
    md_t *d = &a->drum;
    uint32_t i = d->sel & 7u;
    switch (e) {
    case MT_E_K1: d->cur = (uint8_t)app_clampi((int32_t)d->cur + s, 0, (int32_t)MD_NPAT - 2); d->pos = 0; return 1;
    case MT_E_K2: d->ac = (uint8_t)app_clampi((int32_t)d->ac + s, 0, (int32_t)MD_NAC - 1); return 1;
    case MT_E_K3: d->tune[i] = (uint8_t)app_clampi((int32_t)d->tune[i] + s, 0, 31); return 1;
    case MT_E_K4: d->vol[i] = (uint8_t)app_clampi((int32_t)d->vol[i] + s, 0, 7); return 1;
    case MT_E_ALGO: d->pan[i] = (uint8_t)app_clampi((int32_t)d->pan[i] + s, 0, 2); return 1;
    case MT_E_PRESET: md_set_bars(d, (uint32_t)app_clampi((int32_t)d->bars[d->cur] + s, 1, (int32_t)MD_MAXBARS)); return 1;
    default: return 0;
    }
}
#endif


#ifdef MT_DRUMS
/* the step sequencer's notes and drum hits */
static void app_step_cb(void *ctx, int kind, int track, int note, int vel)
{
    mt_app_t *a = (mt_app_t *)ctx;
    md_t *d = &a->drum;
    if (kind == ST_EV_ON) { MT_NOTE_OUT(1, note, vel); syn_seq_on(&a->syn, (uint32_t)track, (uint32_t)note, (uint32_t)vel, a->step.pat[a->step.cur].prog[track]); }
    else if (kind == ST_EV_OFF) { MT_NOTE_OUT(0, note, 0); syn_seq_off(&a->syn, (uint32_t)track, (uint32_t)note); }
    else md_trigger(d, (uint32_t)track, 0, md_vel_vol(d, (uint32_t)track, (uint32_t)vel), d->tune[track], d->pan[track]);
}

/* the step page. Pads are the steps (the top row first), ALGORITHM picks the track (S1..S6, D1..D8), PRESETS its programme,
 * KNOB 1 the length (16..64 steps), 2 the step's note, 3 velocity, 4 gate; SCL the next page of 16 steps; OCT- OCT+ the pattern;
 * PLAY starts / stops (REC held: clears the track); NOTE REPEAT mutes the track; the keybed enters notes, step by step. */
static int app_step_button(mt_app_t *a, uint32_t b, int down)
{
    st_t *t = &a->step;
    if (b == MT_B_REC) return 1;
    if (!down) return 1;
    switch (b) {
    case MT_B_PLAY:
        if (app_held(a, MT_B_REC)) { st_clear_track(t); a->rec_used = 1; app_msg(a, "TRACK CLEARED"); }
        else if (t->run) st_stop(t, app_step_cb, a);
        else st_start(t);
        return 1;
    case MT_B_LFO: st_p(t)->mute ^= (uint16_t)(1u << t->trk); app_msg(a, (st_p(t)->mute >> t->trk & 1u) ? "TRACK MUTED" : "TRACK ON"); return 1;
    case MT_B_SCL: t->page = (uint8_t)((t->page + 1u) % st_p(t)->pages); return 1;
    case MT_B_OCTDN: case MT_B_OCTUP:
        t->cur = (uint8_t)st_clamp((int32_t)t->cur + (b == MT_B_OCTUP ? 1 : -1), 0, (int32_t)ST_NPAT - 1);
        st_set_pages(t, st_p(t)->pages);
        return 1;
    case MT_B_HOME: case MT_B_EDIT: case MT_B_GLO: case MT_B_SAVE: case MT_B_SEQ: return 0;
    default: return 1;
    }
}

static int app_step_enc(mt_app_t *a, uint32_t e, int32_t s)
{
    st_t *t = &a->step;
    switch (e) {
    case MT_E_ALGO: t->trk = (uint8_t)st_clamp((int32_t)t->trk + s, 0, (int32_t)ST_NT - 1); return 1;
    case MT_E_PRESET:
        if (t->trk < ST_NS) { uint8_t *p = &st_p(t)->prog[t->trk]; *p = (uint8_t)st_clamp((int32_t)*p + s, 0, MT_NPROG - 1); }
        return 1;
    case MT_E_K1: st_set_pages(t, (int32_t)st_p(t)->pages + s); return 1;
    case MT_E_K2: st_edit(t, 0, s); return 1;
    case MT_E_K3: st_edit(t, 1, s * 4); return 1;
    case MT_E_K4: st_edit(t, 2, s); return 1;
    default: return 0;
    }
}

static void app_step_pad(mt_app_t *a, uint32_t pad)
{
    st_t *t = &a->step;
    if (st_toggle(t, t->page * 16u + pad) && t->trk >= ST_NS) {      /* a drum step coming on is heard */
        md_t *d = &a->drum;
        uint32_t i = t->trk - ST_NS;
        md_trigger(d, i, 0, md_vel_vol(d, i, t->tv[t->trk]), d->tune[i], d->pan[i]);
    }
}
#endif

static void app_button(mt_app_t *a, uint32_t b, int down)
{
    mts_t *q = &a->seq;
    if (down)
        a->held_btn |= (uint16_t)(1u << b);
    else
        a->held_btn &= (uint16_t)~(1u << b);
#ifdef MT_DRUMS
    if (a->page == MT_PG_DRUM && app_drum_button(a, b, down)) return;
    if (a->page == MT_PG_STEP && app_step_button(a, b, down)) return;
#endif
    if (b == MT_B_REC) {
        if (down)
            a->rec_used = 0;
        else if (!a->rec_used) {
            if (q->mode == MTS_STOP && !q->seq[q->cur].len) {   /* empty sequence: record on the selected track */
                mts_record_basic(q, a->sel_track);
                q->seq[q->cur].prog[a->sel_track] = a->syn.live_prog;
            } else {
                mts_record_btn(q);
                app_arm_sel(a);
            }
        }
        return;
    }
    if (b == MT_B_GLO) {                              /* GLO again on its page flips chorus / delay, unless it was a modifier */
        if (down) {
            a->glo_used = 0;
            a->glo_flip = a->page == MT_PG_GLO;
            a->page = MT_PG_GLO;
        } else if (a->glo_flip && !a->glo_used)
            a->glo_pg ^= 1u;
        return;
    }
    if (!down)
        return;
    switch (b) {
    case MT_B_HOME: a->page = MT_PG_HOME; break;
    case MT_B_EDIT:
        if (a->page == MT_PG_EDIT)
            a->row = (uint8_t)((a->row + 1u) & 3u);
        a->page = MT_PG_EDIT;
        break;
    case MT_B_LFO: a->page = MT_PG_EDIT; a->row = 1; break;
    case MT_B_ENV: a->page = MT_PG_EDIT; a->row = 2; break;
    case MT_B_SCL: {                                  /* track select: the record track while recording */
        static char m[] = "TRACK 1";
        a->sel_track = (uint8_t)((a->sel_track + 1u) % 6u);
        if (q->mode == MTS_REC_WAIT || q->mode == MTS_OVERDUB) {
            q->seq[q->cur].prog[a->sel_track] = a->syn.live_prog;
            for (uint32_t t = 0; t < 6; t++)
                if (t != a->sel_track)
                    mts_arm(q, t, 0);
            mts_arm(q, a->sel_track, 1);
        }
        m[6] = (char)('1' + a->sel_track);
        app_msg(a, m);
        break;
    }
    case MT_B_FX: app_patch(a)->chorus ^= 1u; break;
    case MT_B_ARP: q->metro ^= 1u; app_msg(a, q->metro ? "METRONOME ON" : "METRONOME OFF"); break;
    case MT_B_SAVE:
        if (a->page != MT_PG_SAVE) {
            a->page = MT_PG_SAVE;
        } else if (q->mode != MTS_STOP) {
            app_msg(a, "STOP FIRST");
        } else if (a->io_req) {
            app_msg(a, "BUSY");
        } else {
            a->io_slot = a->save_slot;
            a->io_req = MT_IO_SAVE;
            app_msg(a, "SAVING");
        }
        break;
    case MT_B_SEQ:
        if (a->page == MT_PG_SEQ)
            mts_select(q, (q->cur + 1u) & 3u);
        a->page = MT_PG_SEQ;
        break;
    case MT_B_PLAY:
        if (app_held(a, MT_B_REC)) {
            a->rec_used = 1;
            if (q->mode == MTS_STOP) {
                mts_record_basic(q, a->sel_track);
                q->seq[q->cur].prog[a->sel_track] = a->syn.live_prog;   /* the track takes the keyboard's programme */
            } else if (q->mode == MTS_OVERDUB)
                mts_truncate(q);
        } else if (q->mode == MTS_STOP) {
            mts_start(q);
            app_arm_sel(a);
        } else {
            mts_stop(q);
            syn_all_off(&a->syn);
        }
        break;
    case MT_B_OCTDN:
        if (app_held(a, MT_B_OCTUP)) a->octave = 0; else if (a->octave > -3) a->octave--;
        break;
    case MT_B_OCTUP:
        if (a->page == MT_PG_SAVE) {                  /* LOAD, on this page */
            if (q->mode != MTS_STOP) app_msg(a, "STOP FIRST");
            else if (a->io_req) app_msg(a, "BUSY");
            else if (!((a->slot_used >> a->save_slot) & 1u)) app_msg(a, "SLOT EMPTY");
            else { a->io_slot = a->save_slot; a->io_req = MT_IO_LOAD; app_msg(a, "LOADING"); }
            break;
        }
        if (app_held(a, MT_B_OCTDN)) a->octave = 0; else if (a->octave < 3) a->octave++;
        break;
    default: break;
    }
}

static void app_key(mt_app_t *a, uint32_t idx, uint32_t vel, int on)
{
    mts_t *q = &a->seq;
    if (a->page == MT_PG_SAVE) {                      /* the first eight keys pick a slot; the rest are quiet */
        if (on && idx < MT_NSLOT)
            a->save_slot = (uint8_t)idx;
        return;
    }
#ifdef MT_DRUMS
    if (a->page == MT_PG_STEP) {                      /* step entry: the notes go into the steps */
        if (on && a->step.trk < ST_NS) {
            int n = APP_KEY0 + (int)idx + 12 * a->octave;
            if (n >= 0 && n <= 127) st_enter_note(&a->step, (uint32_t)n, vel);
        }
        return;
    }
#endif
    if (app_held(a, MT_B_GLO)) {                      /* modifier keys: tracks 1..6, sequences A..D */
        a->glo_used = 1;
        if (!on)
            return;
        if (idx < 6)
            app_track_switch(a, idx);
        else if (idx < 10)
            mts_select(q, idx - 6u);
        return;
    }
    if (app_held(a, MT_B_REC) && idx < 6) {           /* erase */
        a->rec_used = 1;
        if (q->mode == MTS_STOP) {
            if (on)
                mts_erase_track(q, q->cur, idx);
        } else if (q->mode == MTS_OVERDUB) {
            mts_erase_hold(q, on ? (int)idx : -1, -1);
        }
        return;
    }
    {
        int n = APP_KEY0 + (int)idx + 12 * a->octave;
        if (n >= 0 && n <= 127) {
            app_note(a, (uint32_t)n, vel ? vel : 100u, on);
            MT_NOTE_OUT(on != 0, n, on ? (vel ? vel : 100u) : 0);
        }
    }
}


static void app_enc(mt_app_t *a, uint32_t e, int32_t s)
{
    mts_t *q = &a->seq;
    if (!s)
        return;
#ifdef MT_DRUMS
    if (a->page == MT_PG_DRUM && app_drum_enc(a, e, s)) return;
    if (a->page == MT_PG_STEP && app_step_enc(a, e, s)) return;
#endif
    switch (e) {
    case MT_E_SELECT: mts_set_speed(q, (uint32_t)app_clampi((int32_t)q->seq[q->cur].bpm + s, 30, 300)); return;
    case MT_E_ALGO: a->sel_track = (uint8_t)app_clampi((int32_t)a->sel_track + s, 0, 5); return;
    case MT_E_PRESET:
        if (a->page == MT_PG_SEQ) {
            uint8_t *p = &q->seq[q->cur].prog[a->sel_track];
            *p = (uint8_t)app_clampi((int32_t)*p + s, 0, MT_NPROG - 1);
        } else {
            a->syn.live_prog = (uint8_t)app_clampi((int32_t)a->syn.live_prog + s, 0, MT_NPROG - 1);
            a->syn.nheld = 0;
        }
        return;
    default: break;
    }
    switch (a->page) {
    case MT_PG_HOME:
        if (e == MT_E_K1) app_edit_value(a, 20, s * 2);        /* C0 cutoff */
        if (e == MT_E_K2) app_edit_value(a, 21, s);            /* C1 resonance */
        if (e == MT_E_K3) app_edit_value(a, 24, s);            /* C4 filter envelope amount */
        if (e == MT_E_K4) app_edit_value(a, 39, s);            /* D9 amplifier release */
        break;
    case MT_PG_EDIT:
        if (e == MT_E_K1) a->row = (uint8_t)app_clampi((int32_t)a->row + s, 0, 3);
        if (e == MT_E_K2) a->col = (uint8_t)app_clampi((int32_t)a->col + s, 0, 9);
        if (e == MT_E_K3) app_edit_value(a, a->row * 10u + a->col, s);
        if (e == MT_E_K4) app_edit_value(a, a->row * 10u + a->col, s * 4);
        break;
    case MT_PG_SEQ:
        if (e == MT_E_K1) mts_set_ac(q, (uint32_t)app_clampi((int32_t)q->ac + s, 0, MTS_AC_HI));
        if (e == MT_E_K2) a->append_to = (uint8_t)app_clampi((int32_t)a->append_to + s, 0, 3);
        break;
    case MT_PG_SAVE:
        if (e == MT_E_K3) a->cfg_midi_ch = (uint8_t)app_clampi((int32_t)a->cfg_midi_ch + s, 0, 16);
        if (e == MT_E_K4) a->cfg_sync = (uint8_t)app_clampi((int32_t)a->cfg_sync + s, 0, 1);
        break;
    case MT_PG_GLO:
        if (a->glo_pg) {                              /* delay: time, feedback, level */
            if (e == MT_E_K1) a->syn.dly_div = (uint8_t)app_clampi((int32_t)a->syn.dly_div + s, 0, 5);
            if (e == MT_E_K2) a->syn.dly_fb = (uint8_t)app_clampi((int32_t)a->syn.dly_fb + s, 0, 15);
            if (e == MT_E_K3) a->syn.dly_lvl = (uint8_t)app_clampi((int32_t)a->syn.dly_lvl + s, 0, 15);
            return;
        }
        if (e == MT_E_K1) a->syn.ch_depth = (uint8_t)app_clampi((int32_t)a->syn.ch_depth + s, 0, 15);
        if (e == MT_E_K2) a->syn.ch_rate = (uint8_t)app_clampi((int32_t)a->syn.ch_rate + s, 0, 15);
        break;
    default: break;
    }
}

/* MIDI notes in (channel ignored) */
static void app_midi_note(mt_app_t *a, uint32_t note, uint32_t vel, int on) { app_note(a, note, vel, on && vel); }

static void app_event(mt_app_t *a, const mt_ev_t *e)
{
    if (e->type == MT_EV_BTN) {
        /* SEQ held + REC: append the selected sequence to the one on KNOB 2 */
        if (e->id == MT_B_REC && e->val && app_held(a, MT_B_SEQ)) {
            a->held_btn |= (uint16_t)(1u << MT_B_REC);
            a->rec_used = 1;
            app_msg(a, mts_append(&a->seq, a->seq.cur, a->append_to) ? "APPENDED" : "CANNOT APPEND");
            return;
        }
        if (e->id < MT_NB)
            app_button(a, e->id, e->val != 0);
    }
#ifdef MT_DRUMS
    else if (e->type == MT_EV_PAD) {
        if (e->id < 16u) {
            if (!e->val) return;
            if (a->page == MT_PG_STEP) app_step_pad(a, e->id);
            else md_hit(&a->drum, e->id & 7u, e->id >> 3, (uint32_t)e->val);
        }
        else if (e->id == 16u && e->val) a->page = a->page == MT_PG_DRUM ? MT_PG_HOME : MT_PG_DRUM;
        else if (e->id == 17u && e->val) a->page = a->page == MT_PG_STEP ? MT_PG_HOME : MT_PG_STEP;
    }
#endif
    else if (e->type == MT_EV_KEY)
        app_key(a, e->id, (uint32_t)e->val, e->val != 0);
    else if (e->type == MT_EV_ENC && e->id < MT_NE)
        app_enc(a, e->id, e->val);
    else if (e->type == MT_EV_NOTE && e->id == 255) {      /* panic: every live note off */
        uint32_t n;
        for (n = 0; n < 128; n++)
            if (a->route[n] == 7) {
                syn_live_off(&a->syn, n);
                a->route[n] = 0;
            }
    } else if (e->type == MT_EV_NOTE)
        app_midi_note(a, e->id, (uint32_t)e->val, e->val != 0);
    else if (e->type == MT_EV_PROG && e->id < MT_NPROG) {
        a->syn.live_prog = e->id;
        a->syn.nheld = 0;
    } else if (e->type == MT_EV_BEND)
        syn_set_bend(&a->syn, e->val);
    else if (e->type == MT_EV_IO) {
        static const char *const M[] = {"SAVED", "SAVE FAILED", "LOADED", "LOAD FAILED", "SLOT EMPTY", "SONG TOO BIG"};
        if (e->id < 6)
            app_msg(a, M[e->id]);
    }
}


/* the metronome blip, mixed into both sides */
static int32_t app_click(mt_app_t *a)
{
    int32_t y;
    if (!a->click_t)
        return 0;
    a->click_acc += a->click_acc & (1u << 16) ? 0x2AAAu : 0x1C71u;     /* higher pitch on the accent */
    y = (int32_t)((a->click_acc & 0xFFFFu) < 0x8000u ? 1 : -1) * (int32_t)(a->click_t * 4u);
    a->click_t--;
    return y;
}

/* n samples (a multiple of CTL) of stereo into l, r (cleared first by the caller) */
static void app_audio(mt_app_t *a, int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t off, k;
    syn_set_delay_tempo(&a->syn, a->ext_bpm ? a->ext_bpm : (uint32_t)a->seq.seq[a->seq.cur].bpm * 10u);
    for (off = 0; off + CTL <= n; off += CTL) {
        mts_run(&a->seq, CTL, APP_FS);
        syn_render(&a->syn, l + off, r + off, CTL);
#ifdef MT_DRUMS
        if (!a->seq.ext) md_run(&a->drum, CTL, APP_FS, a->seq.seq[a->seq.cur].bpm);
        if (a->drum.click) { a->click_t = 800; a->click_acc = a->drum.click == 2u ? (1u << 16) : 0u; a->drum.click = 0; }
        md_render(&a->drum, l + off, r + off, CTL);
        if (!a->seq.ext) st_run(&a->step, CTL, APP_FS, a->seq.seq[a->seq.cur].bpm, app_step_cb, a);
#endif
        for (k = 0; k < CTL; k++) {
            int32_t c = app_click(a);
            l[off + k] += c;
            r[off + k] += c;
        }
        a->t_samples += CTL;
    }
    if (a->msg_t && (a->t_samples & 0x2FFFu) < CTL)
        a->msg_t--;
}
#endif
