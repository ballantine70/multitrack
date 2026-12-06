/* SPDX-License-Identifier: GPL-3.0-only */
/* Host simulation of the FM-1 firmware glue: a fake HAL (buttons, keys, encoders, LEDs, LCD, pot) under the same
 * mt_glue.c the hardware build uses, driven by a script. Checks the event path, the audio block, the LEDs and the band
 * updates, and writes out/fm1_sim.wav and out/fm1_*.ppm.
 *   cc -O2 -std=c99 -Wall -Wno-unused-function -I ext -I core -I fw -o out/fm1_sim fw/hostsim.c -lm && out/fm1_sim */
#include <stdio.h>
#include <stdlib.h>
static unsigned out_n, out_on, out_off;
#define MT_NOTE_OUT(on, note, vel) do { out_n++; if (on) out_on++; else out_off++; } while (0)
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_ui.c"

/* ---- fake HAL, same names and meanings as bsp/boards/fm1/fm1_input.h, fm1_adc.h and lcd.c ---- */
#define FM1_ADC_MASTER 4
static volatile struct { uint32_t notes, buttons, pressed, released; int16_t enc_steps[7]; } fm1_in;
static uint32_t fm1_ms, led_btn, led_key, lcd_bytes, lcd_calls, pot = 700;
static uint16_t screen[UI_W * UI_H];
static const uint8_t *BTN;                                 /* set below: matrix id -> bit */
static uint32_t fm1_input_edges(uint32_t *rel) { uint32_t p = fm1_in.pressed; if (rel) *rel = fm1_in.released; fm1_in.pressed = fm1_in.released = 0; return p; }
static int32_t fm1_enc_take(uint32_t e) { int32_t s = fm1_in.enc_steps[e]; fm1_in.enc_steps[e] = 0; return s; }
static void fm1_led_key(uint32_t id, int on)
{
    if (id < 14u) { if (on) led_btn |= 1u << id; else led_btn &= ~(1u << id); }
    else { if (on) led_key |= 1u << (id - 14u); else led_key &= ~(1u << (id - 14u)); }
}
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t j; for (j = 0; j < h; j++) memcpy(&screen[(y + j) * UI_W + x], px + j * w, w * 2u);
    lcd_bytes += w * h * 2u; lcd_calls++;
}
static int32_t fm1_adc_read(uint32_t ch) { (void)ch; return (int32_t)pot; }

#include "mt_glue.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int32_t blk[2 * 128];
static FILE *wav; static uint32_t wav_n; static int32_t peak;
static void half(void)                                      /* one I2S half buffer, as the ISR renders it */
{
    uint32_t i;
    mtg_audio(blk, 128);
    for (i = 0; i < 256; i++) {
        int32_t v = blk[i] / 256, a = v < 0 ? -v : v;
        if (a > peak) peak = a;
        if (wav) { int16_t s = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); fwrite(&s, 2, 1, wav); }
    }
    wav_n += 128;
    fm1_ms += 128u * 1000u / 44100u;
}
static void run_ms(uint32_t ms) { uint32_t n = ms * 44100u / 1000u / 128u + 1u, i; for (i = 0; i < n; i++) { mtg_poll(); half(); } }
static void press(uint32_t b) { uint32_t m = 1u << MTG_BTN[b]; fm1_in.buttons |= m; fm1_in.pressed |= m; mtg_poll(); }
static void release(uint32_t b) { uint32_t m = 1u << MTG_BTN[b]; fm1_in.buttons &= ~m; fm1_in.released |= m; mtg_poll(); }
static void tap(uint32_t b) { press(b); run_ms(30); release(b); run_ms(30); }
static void keyon(uint32_t k) { fm1_in.notes |= 1u << k; mtg_poll(); }
static void keyoff(uint32_t k) { fm1_in.notes &= ~(1u << k); mtg_poll(); }
static void turn(uint32_t role, int s) { fm1_in.enc_steps[MTG_ENC[role]] += (int16_t)s; mtg_poll(); }
static void shot(const char *name)
{
    char p[64]; FILE *f; uint32_t i; snprintf(p, sizeof p, "out/fm1_%s.ppm", name);
    f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
    for (i = 0; i < UI_W * UI_H; i++) { uint16_t c = screen[i]; fputc((c >> 8) & 0xF8, f); fputc((c >> 3) & 0xFC, f); fputc((c << 3) & 0xF8, f); }
    fclose(f);
}

int main(void)
{
    uint32_t sent, i, prog0;
    int32_t pk_idle, pk_note;
    wav = fopen("out/fm1_sim.wav", "wb");
    if (wav) { uint8_t h[44] = {0}; fwrite(h, 1, 44, wav); }
    printf("mt_app_t %u bytes, frame buffer %u bytes\n", (unsigned)sizeof(mt_app_t), (unsigned)sizeof mtg_fb);
    mtg_init();
    sent = mtg_frame();
    CHECK(sent == UI_H / 16u, "first frame sends every band (%u)", sent);
    mtg_leds();
    shot("home");
    sent = mtg_frame();
    CHECK(sent == 0, "an unchanged screen sends nothing (%u)", sent);
    mtg_master();

    /* silence, then a note (programme 03 SQUARE: a short release) */
    turn(MT_E_PRESET, 3); run_ms(20);
    CHECK(mtg_app.syn.live_prog == 3u, "PRESETS knob reaches programme 03");
    peak = 0; run_ms(100); pk_idle = peak;
    CHECK(pk_idle < 8, "idle output is quiet (%d)", pk_idle);
    peak = 0; keyon(12); run_ms(250); pk_note = peak;
    CHECK(pk_note > 100, "a key sounds (%d)", pk_note);
    mtg_leds(); CHECK((led_key >> 12) & 1u, "key LED lit while held");
    keyoff(12); run_ms(1000);
    peak = 0; run_ms(100); i = (uint32_t)peak;
    run_ms(4000);
    peak = 0; run_ms(100);
    CHECK(peak < 64 && (uint32_t)peak <= i, "the note releases (%u -> %d)", i, peak);

    /* programme change by the PRESETS knob */
    prog0 = mtg_app.syn.live_prog;
    turn(MT_E_PRESET, 1); run_ms(20);
    CHECK(mtg_app.syn.live_prog == prog0 + 1u, "PRESETS knob steps the programme (%u -> %u)", prog0, (unsigned)mtg_app.syn.live_prog);
    turn(MT_E_PRESET, -1); run_ms(20);
    CHECK(mtg_app.syn.live_prog == prog0, "and back");

    /* FX button toggles the chorus, LED follows */
    {
        uint32_t c0 = mtg_app.syn.bank.p[mtg_app.syn.live_prog].chorus;
        tap(MT_B_FX); mtg_leds();
        CHECK(mtg_app.syn.bank.p[mtg_app.syn.live_prog].chorus == !c0, "FX toggles the chorus");
        CHECK(((led_btn >> MTG_BTN[MT_B_FX]) & 1u) == (uint32_t)!c0, "FX LED follows");
    }

    /* pages */
    tap(MT_B_EDIT); mtg_leds(); CHECK(mtg_app.page == MT_PG_EDIT, "EDIT page");
    CHECK((led_btn >> MTG_BTN[MT_B_EDIT]) & 1u, "EDIT LED");
    sent = mtg_frame(); CHECK(sent > 0, "page change repaints (%u)", sent); shot("edit");
    tap(MT_B_SEQ); mtg_leds(); CHECK(mtg_app.page == MT_PG_SEQ, "SEQ page"); mtg_frame(); shot("seq");
    tap(MT_B_GLO); CHECK(mtg_app.page == MT_PG_GLO, "GLO page"); mtg_frame(); shot("glo");
    tap(MT_B_HOME); CHECK(mtg_app.page == MT_PG_HOME, "HOME page");

    /* record a phrase on the sequencer and play it back: REC, then keys, then PLAY */
    press(MT_B_REC); tap(MT_B_PLAY); release(MT_B_REC); run_ms(30);
    CHECK(mtg_app.seq.mode == MTS_REC_WAIT, "REC+PLAY arms (mode %d)", mtg_app.seq.mode);
    keyon(12); run_ms(300); keyoff(12); run_ms(200);
    keyon(16); run_ms(300); keyoff(16); run_ms(200);
    keyon(19); run_ms(300); keyoff(19); run_ms(200);
    CHECK(mtg_app.seq.mode == MTS_REC_BASIC, "recording (mode %d)", mtg_app.seq.mode);
    tap(MT_B_REC); run_ms(50);                         /* the end of the basic track */
    mtg_leds();
    CHECK(mtg_app.seq.mode == MTS_OVERDUB, "overdubbing the loop (mode %d)", mtg_app.seq.mode);
    CHECK((led_btn >> MTG_BTN[MT_B_PLAY]) & 1u, "PLAY LED lit");
    peak = 0;
    run_ms(3000);
    CHECK(peak > 100, "the recorded loop sounds on its own (%d)", peak);
    tap(MT_B_HOME); mtg_frame(); shot("play");
    for (i = 0; i < 20 && mtg_app.seq.mode != MTS_STOP; i++) { tap(MT_B_PLAY); run_ms(50); }

    /* queue overflow never corrupts: flood 200 events without draining */
    for (i = 0; i < 200; i++) mtg_put(MT_EV_ENC, MT_E_K1, 1);
    CHECK(mtg_dropped > 0 && (mtg_qw - mtg_qr) <= 64u, "queue bounded (%u dropped)", mtg_dropped);
    run_ms(20); CHECK(mtg_qw == mtg_qr, "queue drains");

    /* MASTER pot at the bottom is silent, at the top full */
    pot = 0; for (i = 0; i < 60; i++) mtg_master();
    keyon(14); peak = 0; run_ms(200); CHECK(peak < 4, "pot at 0 is silent (%d)", peak);
    pot = 1023; for (i = 0; i < 60; i++) mtg_master();
    peak = 0; run_ms(200); CHECK(peak > 200, "pot at max is louder (%d)", peak);
    keyoff(14);

    /* MIDI events: notes, programme change, bend, panic, notes out, external clock */
    {
        int32_t pk;
        unsigned o0 = out_n;
        mtg_put(MT_EV_PROG, 41, 0); run_ms(20);
        CHECK(mtg_app.syn.live_prog == 41, "MIDI programme change (%u)", (unsigned)mtg_app.syn.live_prog);
        mtg_put(MT_EV_PROG, 120, 0); run_ms(20);
        CHECK(mtg_app.syn.live_prog == 41, "a programme above 99 is ignored");
        mtg_put(MT_EV_NOTE, 60, 90); peak = 0; run_ms(200);
        CHECK(peak > 100, "a MIDI note sounds (%d)", peak);
        mtg_put(MT_EV_BEND, 0, 32); run_ms(20);
        CHECK(mtg_app.syn.bend == 32, "bend reaches the synth (%d)", (int)mtg_app.syn.bend);
        mtg_put(MT_EV_BEND, 0, 0); run_ms(20);
        mtg_put(MT_EV_NOTE, 255, 0); run_ms(20);                 /* panic */
        CHECK(mtg_app.route[60] == 0, "panic frees the note");
        run_ms(1500); pk = 0; peak = 0; run_ms(100); pk = peak;
        CHECK(pk < 64, "and the sound dies away (%d)", pk);
        keyon(14); run_ms(20); keyoff(14); run_ms(20);
        CHECK(out_n - o0 >= 2 && out_on >= 1 && out_off >= 1, "panel keys go out as notes (%u events)", out_n - o0);
        mtg_put(MT_EV_NOTE, 62, 0); run_ms(20);                  /* a stray off: harmless */
        /* external clock: the sequencer's own clock steps aside and mts_clock moves it 4 ticks per MIDI clock */
        mtg_app.seq.ext = 1;
        keyon(14); keyoff(14);
        {
            uint32_t pos0, k;
            mts_t *q = &mtg_app.seq;
            q->seq[q->cur].len = 96; q->mode = MTS_PLAY; q->pos = 0; q->acc = 0;
            run_ms(200);
            CHECK(q->pos == 0, "ext: no internal ticks (%u)", (unsigned)q->pos);
            pos0 = q->pos;
            for (k = 0; k < 6; k++) mts_clock(q);
            CHECK(q->pos == pos0 + 24, "ext: 6 MIDI clocks = 24 ticks (%u)", (unsigned)(q->pos - pos0));
            q->ext = 0; mts_stop(q);
        }
    }

    if (wav) { uint32_t v, bytes = wav_n * 4u; uint8_t h[44] = {'R','I','F','F'}; uint16_t a = 1, ch = 2, ba = 4, bits = 16; uint32_t sr = 44100, br = 44100 * 4;
        v = 36 + bytes; memcpy(h + 4, &v, 4); memcpy(h + 8, "WAVEfmt ", 8); v = 16; memcpy(h + 16, &v, 4);
        memcpy(h + 20, &a, 2); memcpy(h + 22, &ch, 2); memcpy(h + 24, &sr, 4); memcpy(h + 28, &br, 4); memcpy(h + 32, &ba, 2); memcpy(h + 34, &bits, 2);
        memcpy(h + 36, "data", 4); memcpy(h + 40, &bytes, 4); rewind(wav); fwrite(h, 1, 44, wav); fclose(wav); }
    printf("LCD: %u blits, %u bytes\n", lcd_calls, lcd_bytes);
    printf(fails ? "%d FAILED\n" : "all fm1 sim checks passed\n", fails);
    return fails != 0;
}
