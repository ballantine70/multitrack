/* Control layer test: the panel map drives record, overdub, playback, editing and the synth.
 *   cc -O2 -std=c99 -Wall -I ext -I core -o out/ctl_test tests/ctl_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static mt_app_t *A;
static int32_t L[CTL], R[CTL];
static long energy;
static void btn(int b, int d) { mt_ev_t e = {MT_EV_BTN, (uint8_t)b, (int16_t)d}; app_event(A, &e); }
static void tap(int b) { btn(b, 1); btn(b, 0); }
static void key(int i, int v) { mt_ev_t e = {MT_EV_KEY, (uint8_t)i, (int16_t)v}; app_event(A, &e); }
static void enc(int r, int s) { mt_ev_t e = {MT_EV_ENC, (uint8_t)r, (int16_t)s}; app_event(A, &e); }
static void secs(double t)       /* run t seconds, summing the energy */
{
    long n = (long)(t * 44100 / CTL);
    while (n--) { memset(L, 0, sizeof L); memset(R, 0, sizeof R); app_audio(A, L, R, CTL); int i; for (i = 0; i < CTL; i++) energy += labs(L[i]); }
}
int main(void)
{
    A = calloc(1, sizeof *A);
    app_init(A);
    /* programme and edit */
    enc(MT_E_PRESET, 3);
    CHECK(A->syn.live_prog == 3, "PRESETS: programme 4 (%d)", A->syn.live_prog);
    tap(MT_B_EDIT); CHECK(A->page == MT_PG_EDIT && A->row == 0, "EDIT page");
    enc(MT_E_K2, 6); enc(MT_E_K3, 5);                   /* A6 pulse width */
    CHECK(app_patch(A)->pw == 32 + 5, "A6 edited (%d)", app_patch(A)->pw);
    tap(MT_B_EDIT); CHECK(A->row == 1, "EDIT again: row B");
    tap(MT_B_ENV); CHECK(A->row == 2, "ENV: row C");
    enc(MT_E_K1, -9); CHECK(A->row == 0, "K1 steps the row");
    { int c0 = app_patch(A)->chorus; tap(MT_B_FX); CHECK(app_patch(A)->chorus == !c0, "FX toggles chorus"); tap(MT_B_FX); }
    tap(MT_B_HOME);

    /* live play makes sound, release ends it */
    enc(MT_E_PRESET, -2);
    key(12, 100); secs(0.3); CHECK(energy > 100000, "a key sounds (%ld)", energy);
    key(12, 0);
    secs(1.0);
    CHECK(A->syn.v[0].active + A->syn.v[1].active + A->syn.v[2].active == 0, "released");

    /* REC held + PLAY: record a basic track on track 1: four notes a quarter apart at 120 BPM */
    A->seq.metro = 0;
    enc(MT_E_PRESET, 3);
    btn(MT_B_REC, 1); tap(MT_B_PLAY); btn(MT_B_REC, 0);
    CHECK(A->seq.seq[0].prog[0] == 4 && A->syn.live_prog == 4, "basic track takes the keyboard programme (%d)", A->seq.seq[0].prog[0]);
    CHECK(A->seq.mode == MTS_REC_WAIT, "Record + Start arms (mode %d)", A->seq.mode);
    CHECK(A->seq.armed & 1, "track 1 armed");
    { int i; for (i = 0; i < 4; i++) { key(i * 2, 100); secs(0.1); key(i * 2, 0); secs(0.4); } }
    CHECK(A->seq.mode == MTS_REC_BASIC, "recording");
    tap(MT_B_REC);                                      /* the end */
    CHECK(A->seq.mode == MTS_OVERDUB && A->seq.used == 4, "overdub with 4 notes (mode %d, %u)", A->seq.mode, A->seq.used);
    CHECK(A->seq.seq[0].len % 96 == 0 && A->seq.seq[0].len >= 384, "length %u", A->seq.seq[0].len);

    /* leave overdub, loop plays: sound without touching a key */
    tap(MT_B_REC);
    CHECK(A->seq.mode == MTS_PLAY, "play");
    energy = 0; secs(2.2); CHECK(energy > 300000, "the sequence sounds (%ld)", energy);

    /* mute track 1 with GLO + first key */
    btn(MT_B_GLO, 1); key(0, 100); key(0, 0); btn(MT_B_GLO, 0);
    CHECK(!(A->seq.seq[0].mix & 1), "track 1 muted");
    secs(0.6); energy = 0; secs(2.0); CHECK(energy < 20000, "muted track is silent (%ld)", energy);
    btn(MT_B_GLO, 1); key(0, 100); key(0, 0); btn(MT_B_GLO, 0);
    energy = 0; secs(2.0); CHECK(energy > 300000, "unmuted");

    /* overdub a second track: arm track 2 in overdub, play a key */
    tap(MT_B_REC);
    CHECK(A->seq.mode == MTS_OVERDUB, "overdub");
    enc(MT_E_PRESET, 2);
    btn(MT_B_GLO, 1); key(1, 100); key(1, 0); btn(MT_B_GLO, 0);
    CHECK((A->seq.armed >> 1) & 1, "track 2 armed");
    CHECK(A->seq.seq[0].prog[1] == A->syn.live_prog, "track 2 took the keyboard programme");
    { unsigned before = A->seq.used; key(6, 100); secs(0.2); key(6, 0); CHECK(A->seq.used == before + 1, "overdub note stored"); }
    tap(MT_B_REC);

    /* SCL picks the overdub track, also when chosen before entering overdub */
    tap(MT_B_SCL);
    tap(MT_B_REC); CHECK(A->seq.mode == MTS_OVERDUB, "overdub again");
    CHECK(A->seq.armed == (1u << A->sel_track), "entering overdub arms the selected track (armed %u, sel %u)", A->seq.armed, A->sel_track);
    tap(MT_B_SCL);
    CHECK(A->seq.armed == (1u << A->sel_track), "SCL arms only the selected track (armed %u, sel %u)", A->seq.armed, A->sel_track);
    { unsigned before = A->seq.used; key(8, 100); secs(0.2); key(8, 0); CHECK(A->seq.used == before + 1, "SCL overdub note stored (%u -> %u)", before, A->seq.used); }
    tap(MT_B_REC);

    /* stop and erase track 1 (REC + key 1) */
    tap(MT_B_PLAY); CHECK(A->seq.mode == MTS_STOP, "stopped");
    btn(MT_B_REC, 1); key(0, 100); key(0, 0); btn(MT_B_REC, 0);
    { int t1 = 0; unsigned i; for (i = 0; i < MTS_MAXNOTES; i++) if (mts_used(&A->seq.n[i]) && mts_trk_of(&A->seq.n[i]) == 0) t1++;
      CHECK(t1 == 0, "track 1 erased (%d)", t1); }
    CHECK(A->seq.mode == MTS_STOP, "REC as a modifier did not start recording");

    /* speed and sequence select */
    enc(MT_E_SELECT, -20); CHECK(A->seq.seq[0].bpm == 100, "speed 100 (%d)", A->seq.seq[0].bpm);
    tap(MT_B_SEQ); tap(MT_B_SEQ); CHECK(A->seq.cur == 1, "SEQ again: sequence B (%d)", A->seq.cur);
    btn(MT_B_GLO, 1); key(6, 100); key(6, 0); btn(MT_B_GLO, 0); CHECK(A->seq.cur == 0, "GLO + key 7: sequence A");
    /* delay: tempo-tied time, tail after the note, off is silent */
    tap(MT_B_HOME);
    A->seq.seq[0].bpm = 120;
    tap(MT_B_GLO); CHECK(A->page == MT_PG_GLO && A->glo_pg == 0, "GLO page");
    tap(MT_B_GLO); CHECK(A->glo_pg == 1, "GLO again: delay page");
    btn(MT_B_GLO, 1); key(0, 100); key(0, 0); btn(MT_B_GLO, 0); CHECK(A->glo_pg == 1, "GLO as a modifier does not flip the page");
    enc(MT_E_K1, 3); CHECK(A->syn.dly_div == 3, "delay time 1/8. (%d)", A->syn.dly_div);
    secs(0.05);
    { int bpm; unsigned prev = 0; for (bpm = 60; bpm <= 240; bpm *= 2) { A->seq.seq[0].bpm = (uint16_t)bpm; secs(0.01); CHECK(prev == 0 || (A->syn.dly_t * 2 + 1 >= prev && A->syn.dly_t * 2 <= prev + 1), "tempo halves the time (%d: %u after %u)", bpm, A->syn.dly_t, prev); prev = A->syn.dly_t; } }
    A->seq.seq[0].bpm = 120; secs(0.01);
    CHECK(A->syn.dly_t == 16537, "dotted eighth at 120 BPM = 0.375 s (%u)", A->syn.dly_t);
    enc(MT_E_K1, -9); secs(1.0);
    energy = 0; key(12, 100); secs(0.1); key(12, 0); { int g; for (g = 0; g < 20; g++) secs(1.0); } energy = 0; secs(1.0);
    CHECK(energy < 20000, "delay off: no tail (%ld)", energy);
    enc(MT_E_K1, 4);                                    /* 1/4 */
    secs(0.2); key(12, 100); secs(0.1); key(12, 0); { int g; for (g = 0; g < 20 && (A->syn.v[0].active + A->syn.v[1].active + A->syn.v[2].active + A->syn.v[3].active + A->syn.v[4].active + A->syn.v[5].active); g++) secs(0.25); } energy = 0; secs(0.4);
    CHECK(energy > 20000, "delay on: echoes after the note (%ld)", energy);
    printf(bad ? "ctl_test: %d FAILED\n" : "ctl_test: all ok\n", bad);
    free(A);
    return bad != 0;
}
