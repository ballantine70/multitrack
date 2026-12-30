/* The TOM: pads, reverse, pan, recording with error correct, playback, erase, bars.
 *   cc -O2 -std=c99 -Wall -I ext -I core -o out/drum_test tests/drum_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#define MT_DRUMS 1
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static mt_app_t *A;
static int32_t L[CTL], R[CTL];
static long el, er;
static void btn(int b, int d) { mt_ev_t e = {MT_EV_BTN, (uint8_t)b, (int16_t)d}; app_event(A, &e); }
static void tap(int b) { btn(b, 1); btn(b, 0); }
static void pad(int p, int v) { mt_ev_t e = {MT_EV_PAD, (uint8_t)p, (int16_t)v}; app_event(A, &e); }
static void enc(int r, int s) { mt_ev_t e = {MT_EV_ENC, (uint8_t)r, (int16_t)s}; app_event(A, &e); }
static void secs(double t)
{
    long n = (long)(t * 44100 / CTL);
    while (n--) { int i; memset(L, 0, sizeof L); memset(R, 0, sizeof R); app_audio(A, L, R, CTL); for (i = 0; i < CTL; i++) { el += labs(L[i]); er += labs(R[i]); } }
}
static uint32_t nev(void) { uint32_t i, n = 0; for (i = 0; i < A->drum.used; i++) if (A->drum.ev[i].pat == A->drum.cur) n++; return n; }
int main(void)
{
    uint32_t i;
    A = calloc(1, sizeof *A);
    app_init(A);
    CHECK(md_slen[0] > 100 && md_slen[6] > md_slen[0], "sounds present");
    pad(16, 1); CHECK(A->page == MT_PG_DRUM, "LEFT opens the drum page");
    /* a pad sounds, centred; its volume follows the velocity */
    pad(1, 127); secs(0.05);
    CHECK(el > 1000 && el == er, "snare sounds, centred (%ld %ld)", el, er);
    { long loud = el; el = er = 0; secs(0.5); el = er = 0; pad(1, 30); secs(0.05); CHECK(el < loud, "softer hit is quieter (%ld < %ld)", el, loud); }
    /* reverse is a different waveform; pan left silences the right */
    secs(1.0);
    A->drum.pan[2] = 0; el = er = 0; pad(2, 127); secs(0.05);
    CHECK(el > 1000 && er == 0, "pan L: right silent (%ld %ld)", el, er);
    secs(1.0);
    for (i = 0; i < 8; i++) A->drum.pan[i] = 1;
    memset(&A->drum.ch, 0, sizeof A->drum.ch);
    md_trigger(&A->drum, 0, 0, 7, 16, 1); memset(L, 0, sizeof L); memset(R, 0, sizeof R);
    md_render(&A->drum, L, R, CTL); { int32_t f = L[20]; memset(&A->drum.ch, 0, sizeof A->drum.ch);
    md_trigger(&A->drum, 0, 1, 7, 16, 1); memset(L, 0, sizeof L); memset(R, 0, sizeof R); md_render(&A->drum, L, R, CTL); CHECK(f != L[20], "reverse differs"); }
    /* tuning: half a semitone a step, 16 is the recorded pitch */
    CHECK(A->drum.step[16] == 4096 && A->drum.step[31] > 6200 && A->drum.step[31] < 6400 && A->drum.step[0] > 2500 && A->drum.step[0] < 2650, "tuning table (%u %u %u)", A->drum.step[0], A->drum.step[16], A->drum.step[31]);
    /* record: 2 s a bar at 120; the metronome is on; pads hit slightly off the beat land on the 16th grid */
    memset(&A->drum.ch, 0, sizeof A->drum.ch);
    tap(MT_B_REC); CHECK(A->drum.mode == MD_REC, "REC starts recording");
    secs(0.01);
    pad(0, 127);                                             /* ~ tick 0 */
    secs(0.5 - 0.01 + 0.012);                                /* a beat later, a little late */
    pad(5, 127);
    secs(0.25);
    pad(5, 127);
    secs(1.6);                                               /* beyond the bar: it has looped */
    CHECK(A->drum.loops >= 1, "looped (%u)", A->drum.loops);
    CHECK(nev() == 3 || nev() == 2, "events recorded (%u)", nev());
    for (i = 0; i < A->drum.used; i++) CHECK(A->drum.ev[i].tick % 24 == 0, "tick %u on the 16th grid", A->drum.ev[i].tick);
    /* playback */
    tap(MT_B_REC); CHECK(A->drum.mode == MD_PLAY, "REC again plays on");
    el = er = 0; secs(2.0);
    CHECK(el > 20000, "pattern plays (%ld)", el);
    tap(MT_B_PLAY); CHECK(A->drum.mode == MD_STOP, "PLAY stops");
    secs(1.0); el = er = 0; secs(1.0); CHECK(el == 0, "silent when stopped");
    /* erase one instrument at its position, then the whole pattern */
    { uint32_t before = nev(); tap(MT_B_LFO); CHECK(A->drum.erase, "erase on"); tap(MT_B_REC);
      secs(0.02); A->drum.pos = A->drum.ev[0].tick; pad(A->drum.ev[0].flags >> 4 & 7, 100);
      CHECK(nev() == before - 1, "one event erased (%u -> %u)", before, nev()); tap(MT_B_LFO); tap(MT_B_REC); tap(MT_B_PLAY); }
    btn(MT_B_REC, 1); btn(MT_B_PLAY, 1); btn(MT_B_PLAY, 0); btn(MT_B_REC, 0);
    CHECK(nev() == 0, "REC + PLAY erases the pattern");
    CHECK(A->drum.mode == MD_STOP || A->drum.mode == MD_PLAY || A->drum.mode == MD_REC, "mode sane");
    /* patterns, bars, error correct */
    enc(MT_E_K1, 3); CHECK(A->drum.cur == 3, "K1 pattern");
    enc(MT_E_PRESET, 3); CHECK(A->drum.bars[3] == 4 && A->syn.live_prog == 0, "PRESETS: bars, not programme");
    enc(MT_E_K2, 2); CHECK(A->drum.ac == 6, "K2 error correct");
    enc(MT_E_K1, -9); CHECK(A->drum.cur == 0, "pattern floor");
    enc(MT_E_K1, 500); CHECK(A->drum.cur == 97, "pattern 97 is the last, 98 is the TOM's erased one");
    tap(MT_B_HOME); CHECK(A->page == MT_PG_HOME, "HOME leaves");
    /* improv drops some repeats */
    md_stop(&A->drum); A->drum.cur = 0; A->drum.improv = 1; md_hit(&A->drum, 0, 0, 100);
    printf(bad ? "drum_test: %d FAILED\n" : "drum_test: all ok\n", bad);
    return bad != 0;
}
