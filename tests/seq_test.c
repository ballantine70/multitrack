/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of firmware/src/mt_seq.c:  cc -O1 -Wall -Ifirmware/src -o build/host/mt_seq_test tests/mt_seq_test.c */
#include <stdio.h>
#include <stdlib.h>
#include "mt_seq.c"

static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { uint32_t tick; int kind, track, note; } ev_t;
static ev_t ev[4096];
static int nev, clicks, fulls;
static uint32_t now;                    /* ticks the test has run (for stamping) */
static void cb(void *c, int kind, int track, int note, int vel)
{
    (void)c; (void)vel;
    if (kind == MTS_EV_CLICK) { clicks++; return; }
    if (kind == MTS_EV_FULL) { fulls++; return; }
    if (nev < 4096) ev[nev++] = (ev_t){now, kind, track, note};
}
static void ticks(mts_t *s, uint32_t n) { while (n--) { mts_tick(s); now++; } }

int main(void)
{
    mts_t *s = (mts_t *)calloc(1, sizeof *s);
    uint32_t i;
    int k;
    mts_init(s, cb, 0);

    /* samples -> ticks: 120 BPM = 192 ticks a second */
    {
        mts_t *u = (mts_t *)calloc(1, sizeof *u);
        mts_init(u, 0, 0);
        u->seq[0].len = 384; u->mode = MTS_PLAY;
        for (i = 0; i < 44100; i += 32) mts_run(u, 32, 44100);
        CHECK(u->pos >= 191 && u->pos <= 193, "1 s at 120 BPM = %u ticks", u->pos);
        free(u);
    }

    /* basic track, autocorrect 16 (24 ticks): notes played a little early / late land on the grid */
    mts_set_ac(s, MTS_AC_16);
    mts_record_basic(s, 0);
    CHECK(s->mode == MTS_REC_WAIT, "waiting for the first note");
    ticks(s, 200);                                              /* the metronome runs, nothing recorded yet */
    CHECK(s->seq[0].len == 0 && clicks >= 2, "metronome while waiting (%d clicks)", clicks);
    k = mts_key(s, 60, 100, 1);  CHECK(k == 0 && s->mode == MTS_REC_BASIC && s->pos == 0, "first note on track 1");
    ticks(s, 20); mts_key(s, 60, 0, 0);                         /* 0..20 */
    ticks(s, 90); mts_key(s, 62, 100, 1);                       /* on at 110: nearest 24 grid point 120 */
    ticks(s, 30); mts_key(s, 62, 0, 0);
    ticks(s, 170); mts_key(s, 64, 100, 1);                      /* on at 310: 312 */
    ticks(s, 20); mts_key(s, 64, 0, 0);
    ticks(s, 40);                                               /* pos 370 */
    mts_record_btn(s);                                          /* end: next quarter = 384 */
    CHECK(s->mode == MTS_OVERDUB && s->seq[0].len == 384, "ending corrected to 384, got %u", s->seq[0].len);
    {
        uint16_t want[3] = {0, 120, 312}; int found = 0;
        for (i = 0; i < MTS_MAXNOTES; i++)
            if (mts_used(&s->n[i])) { CHECK(s->n[i].on == want[found], "note %d at %u", found, s->n[i].on); found++; }
        CHECK(found == 3 && s->used == 3, "3 notes (%d)", found);
    }

    /* it loops: play two loops and check the on ticks and the loop period */
    nev = 0; now = 0; s->armed = 0; mts_record_btn(s);          /* leave overdub -> PLAY */
    CHECK(s->mode == MTS_PLAY, "play");
    s->pos = 0;
    ticks(s, 768);
    {
        int ons = 0; uint32_t first[3] = {0, 120, 312};
        for (i = 0; i < (uint32_t)nev; i++)
            if (ev[i].kind == MTS_EV_ON) {
                CHECK(ev[i].tick % 384 == first[ons % 3], "on %d at %u", ons, ev[i].tick);
                ons++;
            }
        CHECK(ons == 6, "6 notes in 2 loops (%d)", ons);
    }

    /* overdub track 2 while it loops: key at 50 lands on 48 */
    mts_record_btn(s);                                          /* PLAY -> OVERDUB */
    mts_arm(s, 1, 1); mts_arm(s, 0, 0);
    while (s->pos != 50) ticks(s, 1);
    k = mts_key(s, 72, 90, 1);  CHECK(k == 1, "overdub goes to track 2 (%d)", k);
    ticks(s, 10); mts_key(s, 72, 0, 0);
    CHECK(s->used == 4, "4 notes");
    {
        int found = 0;
        for (i = 0; i < MTS_MAXNOTES; i++)
            if (mts_used(&s->n[i]) && mts_trk_of(&s->n[i]) == 1) { CHECK(s->n[i].on == 48, "overdub on %u", s->n[i].on); found = 1; }
        CHECK(found, "track 2 note stored");
    }
    /* two armed tracks: two simultaneous notes go to two tracks */
    mts_arm(s, 2, 1);
    k = mts_key(s, 50, 80, 1); CHECK(k == 1, "first free armed track is 2 (%d)", k);
    k = mts_key(s, 55, 80, 1); CHECK(k == 2, "second to track 3 (%d)", k);
    mts_key(s, 50, 0, 0); mts_key(s, 55, 0, 0);

    /* erase a played-over note: hold track 2's erase while its note passes */
    mts_erase_hold(s, 1, -1);
    ticks(s, 384);
    mts_erase_hold(s, -1, -1);
    {
        int t2 = 0;
        for (i = 0; i < MTS_MAXNOTES; i++) if (mts_used(&s->n[i]) && mts_trk_of(&s->n[i]) == 1) t2++;
        CHECK(t2 == 0, "track 2 notes erased while held (%d left)", t2);
    }

    /* truncate in overdub: ends at the next quarter, notes beyond go */
    while (s->pos != 200) ticks(s, 1);
    mts_arm(s, 0, 1);
    mts_truncate(s);
    CHECK(s->mode == MTS_STOP && s->seq[0].len == 288, "truncated to 288 (got %u)", s->seq[0].len);
    for (i = 0; i < MTS_MAXNOTES; i++) if (mts_used(&s->n[i])) CHECK(s->n[i].on < 288 && s->n[i].off <= 288, "note inside the new length");

    /* append doubles it */
    {
        uint32_t c = mts_count(s, 0);
        CHECK(mts_append(s, 0, 0) && s->seq[0].len == 576 && mts_count(s, 0) == 2 * c, "append to itself");
    }

    /* erase a track, then the last one: length goes, speed stays */
    mts_set_speed(s, 100);
    mts_erase_track(s, 0, 0); mts_erase_track(s, 0, 2);
    CHECK(mts_count(s, 0) == 0 && s->seq[0].len == 0 && s->seq[0].bpm == 100, "empty, speed kept");

    /* hi-res: no correction, ending as played */
    mts_set_ac(s, MTS_AC_HI);
    mts_record_basic(s, 0);
    mts_key(s, 60, 100, 1); ticks(s, 7); mts_key(s, 60, 0, 0);
    ticks(s, 13); mts_key(s, 61, 100, 1); ticks(s, 5); mts_key(s, 61, 0, 0);
    ticks(s, 12);
    mts_record_btn(s);
    CHECK(s->seq[0].len == 37, "hi-res length 37, got %u", s->seq[0].len);
    {
        int ok2 = 0;
        for (i = 0; i < MTS_MAXNOTES; i++) if (mts_used(&s->n[i]) && s->n[i].on == 20) ok2 = 1;
        CHECK(ok2, "second note at 20 uncorrected");
    }
    mts_stop(s);

    /* triplet grids */
    mts_set_ac(s, MTS_AC_8T);
    mts_select(s, 1);
    mts_record_basic(s, 0);
    ticks(s, 1); mts_key(s, 60, 100, 1); mts_key(s, 60, 0, 0);
    ticks(s, 45); mts_key(s, 62, 100, 1); ticks(s, 3); mts_key(s, 62, 0, 0);
    ticks(s, 10); mts_stop(s);
    CHECK(s->seq[1].len == 96, "8T ending");
    {
        int ok3 = 0;
        for (i = 0; i < MTS_MAXNOTES; i++) if (mts_used(&s->n[i]) && mts_seq_of(&s->n[i]) == 1 && s->n[i].on == 32) ok3 = 1;
        CHECK(ok3, "note at 45 -> 32 on the triplet grid");
    }

    /* the 1600-note limit: record until full */
    mts_erase_seq(s, 1); mts_erase_seq(s, 0);
    mts_set_ac(s, MTS_AC_HI);
    mts_select(s, 2);
    mts_record_basic(s, 0);
    for (i = 0; i < 1700; i++) { mts_key(s, 60, 100, 1); ticks(s, 1); mts_key(s, 60, 0, 0); ticks(s, 1); }
    CHECK(s->used == MTS_MAXNOTES && fulls >= 1, "full at %u, %d full events", s->used, fulls);
    mts_stop(s);
    CHECK(mts_append(s, 2, 3) == 0, "append refused when it does not fit");
    CHECK(sizeof(mts_note_t) == 8, "note is 8 bytes");

    /* external clock: 24 clocks = one quarter = 96 ticks */
    {
        mts_t *u = (mts_t *)calloc(1, sizeof *u);
        mts_init(u, 0, 0);
        u->ext = 1; u->seq[0].len = 960; u->mode = MTS_PLAY;
        for (i = 0; i < 24; i++) mts_clock(u);
        CHECK(u->pos == 96, "24 clocks = 96 ticks (%u)", u->pos);
        mts_run(u, 44100, 44100);
        CHECK(u->pos == 96, "internal clock ignored on external sync");
        free(u);
    }
    free(s);
    printf(bad ? "mt_seq_test: %d FAILED\n" : "mt_seq_test: all ok\n", bad);
    return bad != 0;
}
