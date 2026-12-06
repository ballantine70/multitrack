/* Song save / load: pack and unpack round trip, damage is refused, the page and its buttons.
 *   cc -O2 -std=c99 -Wall -I ext -I core -o out/save_test tests/save_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_save.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static mt_app_t *A, *B;
static uint8_t buf[20480];
static void btn(mt_app_t *a, int b, int d) { mt_ev_t e = {MT_EV_BTN, (uint8_t)b, (int16_t)d}; app_event(a, &e); }
static void tap(mt_app_t *a, int b) { btn(a, b, 1); btn(a, b, 0); }
static void key(mt_app_t *a, int i, int v) { mt_ev_t e = {MT_EV_KEY, (uint8_t)i, (int16_t)v}; app_event(a, &e); }
int main(void)
{
    uint32_t n, i, k;
    A = calloc(1, sizeof *A); B = calloc(1, sizeof *B);
    app_init(A); app_init(B);
    /* a song: an edited programme, a chorus setting, notes in two sequences */
    A->syn.bank.p[7].coarse ^= 3; A->syn.bank.p[7].fine = 9; A->syn.bank.p[42].chorus ^= 1;
    A->syn.ch_rate = 11; A->syn.ch_depth = 2; A->syn.live_prog = 42;
    A->seq.seq[0].len = 96; A->seq.seq[0].bpm = 133; A->seq.seq[0].prog[0] = 7; A->seq.seq[2].len = 192; A->seq.seq[2].bpm = 90;
    A->seq.cur = 2; A->seq.ac = MTS_AC_8T; A->seq.metro = 0;
    for (i = 0; i < 40; i++) {
        A->seq.n[i * 3].on = (uint16_t)(i * 4); A->seq.n[i * 3].off = (uint16_t)(i * 4 + 2); A->seq.n[i * 3].note = (uint8_t)(40 + i);
        A->seq.n[i * 3].vel = 100; A->seq.n[i * 3].meta = (uint8_t)(0x80 | (i & 1 ? 2 << 5 : 0) | (i % 6)); A->seq.used++;
    }
    n = mtsv_pack(A, buf, sizeof buf);
    CHECK(n == 12 + 4 * 13 + 3 + 2 * 42 + 40 * 8, "length %u", n);
    CHECK(mtsv_unpack(B, buf, n) == 0, "unpack");
    CHECK(!memcmp(&B->syn.bank.p[7], &A->syn.bank.p[7], 41) && !memcmp(&B->syn.bank.p[42], &A->syn.bank.p[42], 41), "edited programmes");
    CHECK(!memcmp(&B->syn.bank.p[8], &A->syn.bank.p[8], 41) && !memcmp(B->syn.bank.name[7], A->syn.bank.name[7], MT_NAMELEN), "the rest is factory");
    CHECK(B->syn.ch_rate == 11 && B->syn.ch_depth == 2 && B->syn.live_prog == 42, "globals");
    CHECK(B->seq.cur == 2 && B->seq.ac == MTS_AC_8T && B->seq.metro == 0, "sequencer settings");
    CHECK(B->seq.seq[0].len == 96 && B->seq.seq[0].bpm == 133 && B->seq.seq[0].prog[0] == 7 && B->seq.seq[2].len == 192, "sequences");
    CHECK(B->seq.used == 40, "note count %u", B->seq.used);
    {   /* the same notes, in the same order */
        uint32_t j = 0, ok = 1;
        for (k = 0; k < MTS_MAXNOTES; k++)
            if (mts_used(&A->seq.n[k])) {
                ok &= !memcmp(&A->seq.n[k], &B->seq.n[j], 8) || (A->seq.n[k].on == B->seq.n[j].on && A->seq.n[k].meta == B->seq.n[j].meta && A->seq.n[k].note == B->seq.n[j].note);
                j++;
            }
        CHECK(ok && j == 40, "notes match");
    }
    /* a damaged song changes nothing */
    {
        uint8_t keep = B->seq.seq[0].prog[0];
        buf[n - 1] ^= 0; buf[4] = 9;
        CHECK(mtsv_unpack(B, buf, n) < 0 && B->seq.seq[0].prog[0] == keep, "bad current sequence refused");
        buf[4] = 2; buf[12 + 6] = 100;
        CHECK(mtsv_unpack(B, buf, n) < 0, "bad programme number refused");
        buf[12 + 6] = 7;
        CHECK(mtsv_unpack(B, buf, n - 1) < 0, "short refused");
        CHECK(mtsv_unpack(B, buf, 5) < 0, "tiny refused");
        buf[0] ^= 1;
        CHECK(mtsv_unpack(B, buf, n) < 0, "wrong magic refused");
        buf[0] ^= 1;
        CHECK(mtsv_unpack(B, buf, n) == 0, "and the undamaged one still loads");
    }
    CHECK(mtsv_pack(A, buf, n - 1) == 0, "too small a buffer gives 0");
    /* the worst case fits a slot (5 sectors less the 12-byte header) */
    {
        mt_app_t *C = calloc(1, sizeof *C);
        app_init(C);
        for (i = 0; i < MT_NPROG; i++) C->syn.bank.p[i].fine ^= 1;
        for (i = 0; i < MTS_MAXNOTES; i++) { C->seq.n[i].on = 1; C->seq.n[i].off = 2; C->seq.n[i].meta = 0x80; }
        C->seq.used = MTS_MAXNOTES;
        n = mtsv_pack(C, buf, sizeof buf);
        CHECK(n > 0 && n <= 5 * 4096 - 12, "worst case %u bytes", n);
        free(C);
    }
    /* the SAVE page */
    app_init(A);
    tap(A, MT_B_SAVE);
    CHECK(A->page == MT_PG_SAVE && !A->io_req, "SAVE opens the page, writes nothing");
    key(A, 3, 100); key(A, 3, 0); key(A, 12, 100); key(A, 12, 0);
    CHECK(A->save_slot == 3, "key 4 picks slot 4 (%u), a key past 8 is ignored", A->save_slot);
    tap(A, MT_B_OCTUP);
    CHECK(A->io_req == 0 && A->msg[0] == 'S', "LOAD of an empty slot is refused (%s)", A->msg);
    A->slot_used = 1 << 3;
    tap(A, MT_B_OCTUP);
    CHECK(A->io_req == MT_IO_LOAD && A->io_slot == 3, "OCT+ asks for a load");
    A->io_req = 0;
    tap(A, MT_B_SAVE);
    CHECK(A->io_req == MT_IO_SAVE && A->io_slot == 3, "SAVE again asks for a save");
    tap(A, MT_B_SAVE);
    CHECK(A->io_req == MT_IO_SAVE && !strcmp(A->msg, "BUSY"), "a second request waits (%s)", A->msg);
    A->io_req = 0;
    A->seq.mode = MTS_PLAY;
    tap(A, MT_B_SAVE);
    CHECK(A->io_req == 0 && !strcmp(A->msg, "STOP FIRST"), "no save while playing");
    A->seq.mode = MTS_STOP;
    { mt_ev_t e = {MT_EV_ENC, MT_E_K3, 20}; app_event(A, &e); CHECK(A->cfg_midi_ch == 16, "MIDI channel stops at 16"); e.val = -20; app_event(A, &e); CHECK(A->cfg_midi_ch == 0, "and at OMNI"); }
    tap(A, MT_B_HOME);
    CHECK(A->page == MT_PG_HOME, "HOME leaves");
    printf(bad ? "%d FAILED\n" : "save_test: all ok\n", bad);
    return bad != 0;
}
