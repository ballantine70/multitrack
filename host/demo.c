/* SPDX-License-Identifier: GPL-3.0-only */
/* Scripted desktop session: plays the panel as a person would (programme, record a bass line, overdub chords and a
 * lead, play it back), writing out/demo.wav and screenshots out/demo_*.ppm.
 *   cc -O2 -std=c99 -Wall -I ext -I core -o out/demo host/demo.c -lm && out/demo */
#include <stdio.h>
#include <stdlib.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_ui.c"

static mt_app_t *A;
static int16_t *wav; static size_t wn, wcap;
static uint16_t fb[UI_W * UI_H];
static void btn(int b, int d) { mt_ev_t e = {MT_EV_BTN, (uint8_t)b, (int16_t)d}; app_event(A, &e); }
static void tap(int b) { btn(b, 1); btn(b, 0); }
static void key(int i, int v) { mt_ev_t e = {MT_EV_KEY, (uint8_t)i, (int16_t)v}; app_event(A, &e); }
static void enc(int r, int s) { mt_ev_t e = {MT_EV_ENC, (uint8_t)r, (int16_t)s}; app_event(A, &e); }
static void secs(double t)
{
    long n = (long)(t * 44100 / CTL);
    while (n--) {
        int32_t l[CTL] = {0}, r[CTL] = {0}; int i;
        app_audio(A, l, r, CTL);
        if (wn + 2 * CTL > wcap) { wcap = wcap ? wcap * 2 : 1 << 20; wav = realloc(wav, wcap * 2); }
        for (i = 0; i < CTL; i++) {
            int32_t x = l[i] / 2, y = r[i] / 2;                 /* headroom for six voices */
            x = softclip(x); y = softclip(y);
            wav[wn++] = (int16_t)x; wav[wn++] = (int16_t)y;
        }
    }
}
static void shot(const char *name)
{
    char path[64]; FILE *f; size_t i;
    ui_draw(A, fb);
    snprintf(path, sizeof path, "out/demo_%s.ppm", name);
    f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
    for (i = 0; i < UI_W * UI_H; i++) { uint16_t p = fb[i]; fputc((p >> 8) & 0xF8, f); fputc((p >> 3) & 0xFC, f); fputc((p << 3) & 0xF8, f); }
    fclose(f);
}
static void note(int idx, double hold, double gap) { key(idx, 100); secs(hold); key(idx, 0); secs(gap); }
int main(void)
{
    FILE *f; uint32_t n, sr = 44100, br = 44100 * 4, ds, rs; uint16_t one = 1, two = 2, bits = 16, ba = 4, fmt = 1;
    uint32_t sixteen = 16;
    A = calloc(1, sizeof *A);
    app_init(A);
    shot("01_home");
    /* bass (programme 3) on track 1: C2-ish line, four beats at 120 BPM */
    enc(MT_E_PRESET, 2); A->seq.metro = 1;
    btn(MT_B_REC, 1); tap(MT_B_PLAY); btn(MT_B_REC, 0);
    shot("02_waiting");
    A->octave = -2;
    { int line[8] = {0, 0, 7, 0, 5, 5, 7, 3}; int i; for (i = 0; i < 8; i++) note(line[i], 0.2, 0.05); }
    shot("03_recording");
    secs(0.2); tap(MT_B_REC);                                  /* end: loops in overdub */
    tap(MT_B_REC);                                             /* out of overdub */
    /* chords: strings (programme 2) on track 2, three notes need three tracks: arm 2, 3, 4 */
    A->octave = 0; tap(MT_B_REC); enc(MT_E_PRESET, -1);
    btn(MT_B_GLO, 1); key(1, 100); key(1, 0); key(2, 100); key(2, 0); key(3, 100); key(3, 0); btn(MT_B_GLO, 0);
    tap(MT_B_SEQ);
    shot("04_seq_overdub");
    secs(0.0);
    { double t = 0; while (A->seq.pos > 5 || t == 0) { secs(0.01); t += 0.01; if (t > 5) break; } }   /* the loop start */
    key(5, 90); key(9, 90); key(12, 90); secs(1.9); key(5, 0); key(9, 0); key(12, 0);
    tap(MT_B_REC);
    tap(MT_B_HOME);
    /* lead on the keyboard over the loop, UNISON programme 9 */
    enc(MT_E_PRESET, 7);
    A->octave = 1;
    shot("05_home_playing");
    { int i; for (i = 0; i < 6; i++) { note(12 + (i % 3) * 2, 0.35, 0.1); } }
    tap(MT_B_EDIT); enc(MT_E_K2, 0); enc(MT_E_K1, 2); enc(MT_E_K2, 0);
    shot("06_edit");
    tap(MT_B_PLAY);
    f = fopen("out/demo.wav", "wb");
    ds = (uint32_t)(wn * 2); rs = 36 + ds; (void)n;
    fwrite("RIFF", 1, 4, f); fwrite(&rs, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&sixteen, 4, 1, f);
    fwrite(&fmt, 2, 1, f); fwrite(&two, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&ds, 4, 1, f); fwrite(wav, 2, wn, f); fclose(f); (void)one;
    printf("demo: %.1f s, %u notes in the sequence, length %u ticks\n", wn / 2 / 44100.0, A->seq.used, A->seq.seq[0].len);
    return 0;
}
