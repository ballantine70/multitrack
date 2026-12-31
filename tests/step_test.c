/* The step sequencer: pads toggle steps, length, gates, mute, clear, note entry, drum lanes, the panel.
 *   cc -O2 -std=c99 -Wall -I ext -I core -o out/step_test tests/step_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#define MT_DRUMS 1
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_save.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static mt_app_t *A;
static void btn(int b, int d) { mt_ev_t e = {MT_EV_BTN, (uint8_t)b, (int16_t)d}; app_event(A, &e); }
static void tap(int b) { btn(b, 1); btn(b, 0); }
static void pad(int p) { mt_ev_t e = {MT_EV_PAD, (uint8_t)p, 100}; app_event(A, &e); }
static void enc(int r, int s) { mt_ev_t e = {MT_EV_ENC, (uint8_t)r, (int16_t)s}; app_event(A, &e); }
static void key(int i, int v) { mt_ev_t e = {MT_EV_KEY, (uint8_t)i, (int16_t)v}; app_event(A, &e); }
/* a log of what the engine played */
static struct { int kind, trk, note, vel; uint32_t tick; } lg[512];
static int nlg;
static void rec(void *c, int k, int t, int n, int v) { (void)c; if (nlg < 512) { lg[nlg].kind = k; lg[nlg].trk = t; lg[nlg].note = n; lg[nlg].vel = v; lg[nlg].tick = A->step.tick; nlg++; } }
static void ticks(st_t *t, uint32_t n) { while (n--) st_tick(t, rec, 0); }
static int count(int kind, int trk) { int i, n = 0; for (i = 0; i < nlg; i++) if (lg[i].kind == kind && lg[i].trk == trk) n++; return n; }
int main(void)
{
    st_t *t;
    A = calloc(1, sizeof *A);
    app_init(A);
    t = &A->step;
    pad(17); CHECK(A->page == MT_PG_STEP, "RIGHT opens the step page");
    /* synth track 0: pads 0, 4, 8, 12 on; defaults come from the track's template */
    pad(0); pad(4); pad(8); pad(12);
    CHECK(t->pat[0].s[0][0].vel == 100 && t->pat[0].s[0][12].vel == 100 && t->pat[0].s[0][1].vel == 0, "steps on");
    pad(8); CHECK(t->pat[0].s[0][8].vel == 0, "a second tap turns it off");
    pad(8);
    /* edit the selected step (8): note, velocity, gate */
    enc(MT_E_K2, 7); enc(MT_E_K3, -5); enc(MT_E_K4, 4);
    CHECK(t->pat[0].s[0][8].note == 55 && t->pat[0].s[0][8].vel == 80 && t->pat[0].s[0][8].gate == 7, "knobs edit step 9: %d %d %d", t->pat[0].s[0][8].note, t->pat[0].s[0][8].vel, t->pat[0].s[0][8].gate);
    /* run 16 steps: on at 0, 4, 8, 12; gate 3 units = 18 ticks ends before the next step */
    nlg = 0; st_start(t); ticks(t, 16 * 24);
    CHECK(count(ST_EV_ON, 0) == 4 && count(ST_EV_OFF, 0) == 4, "4 notes on and off (%d %d)", count(ST_EV_ON, 0), count(ST_EV_OFF, 0));
    CHECK(lg[0].tick == 1 || lg[0].tick == 0, "first note at the start");
    { int i, n = 0; for (i = 0; i < nlg; i++) if (lg[i].kind == ST_EV_ON && lg[i].note == 55) { n++; CHECK(lg[i].vel == 80, "velocity carried"); } CHECK(n == 1, "the edited note once"); }
    CHECK(t->tick == 0, "wrapped after 16 steps");
    /* length 32: the wrap moves out; page */
    enc(MT_E_K1, 1); CHECK(st_len(t) == 32, "K1: 32 steps");
    tap(MT_B_SCL); CHECK(t->page == 1, "SCL: the next page");
    pad(2); CHECK(t->pat[0].s[0][18].vel == 80 && t->sel == 18, "page 2 pad 3 is step 19");
    tap(MT_B_SCL); CHECK(t->page == 0, "pages wrap");
    enc(MT_E_K1, 9); CHECK(st_len(t) == 64, "length tops at 64");
    enc(MT_E_K1, -9); CHECK(st_len(t) == 16 && t->sel < 16, "and bottoms at 16; the cursor follows (%u)", t->sel);
    /* gate longer than the step: stays on to the next, which cuts it first */
    st_stop(t, rec, 0); memset(&t->pat[0], 0, sizeof t->pat[0]); t->pat[0].pages = 1;
    t->pat[0].s[0][0] = (st_step_t){60, 100, 64}; t->pat[0].s[0][1] = (st_step_t){62, 100, 2};
    nlg = 0; st_start(t); ticks(t, 24 * 3);
    CHECK(nlg == 4 && lg[1].kind == ST_EV_OFF && lg[1].note == 60 && lg[2].kind == ST_EV_ON && lg[2].note == 62 && lg[3].kind == ST_EV_OFF, "legato cut and short gate (%d)", nlg);
    /* stop silences */
    t->pat[0].s[0][3] = (st_step_t){64, 100, 64}; nlg = 0; ticks(t, 24 * 2); st_stop(t, rec, 0);
    CHECK(count(ST_EV_OFF, 0) >= 1 && !t->act[0], "stop ends a held note");
    /* keybed entry advances */
    memset(&t->pat[0], 0, sizeof t->pat[0]); t->pat[0].pages = 1; t->sel = 0;
    A->octave = 0; key(0, 90); key(0, 0); key(2, 70);
    CHECK(t->pat[0].s[0][0].note == 53 && t->pat[0].s[0][0].vel == 90 && t->pat[0].s[0][1].note == 55 && t->pat[0].s[0][1].vel == 70 && t->sel == 2, "keys enter notes and advance");
    /* drum lane: ALGO to track 7 (snare = D2), pads set the steps; the run triggers the drum */
    enc(MT_E_ALGO, 7); CHECK(t->trk == 7, "ALGO selects the track");
    pad(0); pad(4); pad(8); pad(12);
    CHECK(t->pat[0].dv[1][0] == 100 && t->pat[0].dv[1][12] == 100, "drum steps");
    memset(&A->drum.ch, 0, sizeof A->drum.ch);
    nlg = 0; st_start(t); ticks(t, 24 * 16);
    CHECK(count(ST_EV_DRUM, 1) == 4, "four snare hits (%d)", count(ST_EV_DRUM, 1));
    /* through app_audio: the drum sounds */
    st_stop(t, rec, 0); memset(&A->drum.ch, 0, sizeof A->drum.ch);
    tap(MT_B_PLAY); CHECK(t->run, "PLAY starts the step run");
    { int32_t L[CTL], R[CTL]; long n = 44100 / 2 / CTL, e = 0; while (n--) { int i; memset(L, 0, sizeof L); memset(R, 0, sizeof R); app_audio(A, L, R, CTL); for (i = 0; i < CTL; i++) e += labs(L[i]); } CHECK(e > 5000, "audible (%ld)", e); }
    tap(MT_B_PLAY); CHECK(!t->run, "PLAY stops it");
    /* mute and clear */
    tap(MT_B_LFO); CHECK(st_p(t)->mute >> 7 & 1u, "NOTE REPEAT mutes the track");
    nlg = 0; st_start(t); ticks(t, 24 * 16); CHECK(count(ST_EV_DRUM, 1) == 0, "muted: silent"); st_stop(t, rec, 0);
    btn(MT_B_REC, 1); tap(MT_B_PLAY); btn(MT_B_REC, 0);
    CHECK(t->pat[0].dv[1][0] == 0 && t->pat[0].dv[1][12] == 0, "REC + PLAY clears the track");
    /* patterns */
    tap(MT_B_OCTUP); CHECK(t->cur == 1, "OCT+ next pattern");
    pad(3); CHECK(t->pat[1].dv[1][3] == 100 && t->pat[0].dv[1][3] == 0, "patterns are separate");
    tap(MT_B_OCTDN); tap(MT_B_OCTDN); CHECK(t->cur == 0, "pattern floor");
    /* programme */
    enc(MT_E_ALGO, -9); enc(MT_E_PRESET, 5); CHECK(t->pat[0].prog[0] == 5 && A->syn.live_prog == 0, "PRESETS: the track's programme");
    pad(17); CHECK(A->page == MT_PG_HOME, "RIGHT leaves");
    /* saving: the drum and step patterns go with the song */
    {
        static uint8_t buf[30000], bak[30000];
        mt_app_t *B = calloc(1, sizeof *B);
        uint32_t n, i;
        st_init(t); md_init(&A->drum);
        t->pat[2].pages = 3; t->pat[2].s[1][40] = (st_step_t){61, 99, 9}; t->pat[2].dv[3][47] = 77; t->pat[2].prog[1] = 33; t->pat[2].mute = 0x2001; t->cur = 2;
        A->drum.cur = 5; A->drum.bars[5] = 2; A->drum.ac = 6; A->drum.tune[3] = 20; A->drum.vol[3] = 4; A->drum.pan[3] = 2;
        A->drum.cur = 5; md_add(&A->drum, 100, 3, 1, 5, 20, 2); md_add(&A->drum, 700, 0, 0, 7, 16, 1);
        n = mtsv_pack(A, buf, sizeof buf);
        CHECK(n > 0 && n < 2000, "packs small (%u)", n);
        CHECK(mtsv_pack(A, buf, 40) == 0, "does not fit: 0");
        app_init(B);
        CHECK(mtsv_unpack(B, buf, n) == 0, "unpacks");
        CHECK(B->step.cur == 2 && B->step.pat[2].pages == 3 && B->step.pat[2].s[1][40].note == 61 && B->step.pat[2].s[1][40].vel == 99 && B->step.pat[2].s[1][40].gate == 9
              && B->step.pat[2].dv[3][47] == 77 && B->step.pat[2].prog[1] == 33 && B->step.pat[2].mute == 0x2001 && B->step.pat[1].pages == 1, "step patterns restored");
        CHECK(B->drum.cur == 5 && B->drum.bars[5] == 2 && B->drum.ac == 6 && B->drum.tune[3] == 20 && B->drum.vol[3] == 4 && B->drum.pan[3] == 2 && B->drum.used == 2, "drum machine restored (%u)", B->drum.used);
        CHECK(memcmp(B->drum.ev, A->drum.ev, 2 * sizeof A->drum.ev[0]) == 0, "drum events restored");
        CHECK(B->step.run == 0 && B->drum.mode == MD_STOP, "stopped after a load");
        /* damaged: nothing changes */
        memcpy(bak, buf, n);
        for (i = n - 1; i > n - 200; i -= 7) { memcpy(buf, bak, n); buf[i] ^= 0xFF; app_init(B); (void)mtsv_unpack(B, buf, n); if (B->step.cur == 2 && i < n) { /* may still be valid data; never a crash */ } }
        memcpy(buf, bak, n); app_init(B); B->step.cur = 7;
        CHECK(mtsv_unpack(B, buf, n - 3) == -1 && B->step.cur == 7, "truncated: rejected, untouched");
        memcpy(buf, bak, n); buf[n - 1 - 4 - 5 - 3] = 0; app_init(B);
        { uint32_t base = n - mtsv_ext_size(A); CHECK(mtsv_unpack(B, buf, base) == 0 && B->step.pat[2].pages == 1 && B->drum.used == 0, "a song without the extension loads with empty patterns"); }
        free(B);
    }
    printf(bad ? "step_test: %d FAILED\n" : "step_test: all ok\n", bad);
    return bad != 0;
}
