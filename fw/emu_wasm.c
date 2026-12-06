/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser build of the FM-1 firmware glue: the same mt_glue.c as the hardware build, behind a simulated panel.
 * Compiled to WebAssembly with zig (no Emscripten); web/index.html and web/worklet.js drive it.
 *   python3 -m ziglang cc -target wasm32-freestanding -nostdlib -O2 ... (see web/build.sh) */
#define MT_FREESTANDING 1
typedef unsigned int mt_size;
void *memset(void *d, int c, mt_size n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, mt_size n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
int memcmp(const void *a, const void *b, mt_size n)
{ const unsigned char *p = a, *q = b; for (; n; n--, p++, q++) if (*p != *q) return *p - *q; return 0; }
mt_size strlen(const char *s) { mt_size n = 0; while (s[n]) n++; return n; }
char *strncpy(char *d, const char *s, mt_size n)
{ mt_size i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }

#include <stdint.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_ui.c"

/* ---- simulated FM-1 hardware, as in hostsim.c ---- */
#define FM1_ADC_MASTER 4
static volatile struct { uint32_t notes, buttons, pressed, released; int16_t enc_steps[7]; } fm1_in;
static uint32_t fm1_ms, led_btn, led_key, pot = 800;
static uint16_t screen[UI_W * UI_H];
static uint32_t fm1_input_edges(uint32_t *rel) { uint32_t p = fm1_in.pressed; if (rel) *rel = fm1_in.released; fm1_in.pressed = fm1_in.released = 0; return p; }
static int32_t fm1_enc_take(uint32_t e) { int32_t s = fm1_in.enc_steps[e]; fm1_in.enc_steps[e] = 0; return s; }
static void fm1_led_key(uint32_t id, int on)
{
    if (id < 14u) { if (on) led_btn |= 1u << id; else led_btn &= ~(1u << id); }
    else { if (on) led_key |= 1u << (id - 14u); else led_key &= ~(1u << (id - 14u)); }
}
static void lcd_sync(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{ uint32_t j; for (j = 0; j < h; j++) memcpy(&screen[(y + j) * UI_W + x], px + j * w, w * 2u); }
static int32_t fm1_adc_read(uint32_t ch) { (void)ch; return (int32_t)pot; }

#include "mt_glue.c"

/* ---- exports: what the page calls (button ids are matrix ids 0..13 as on the FM-1; keys 0..26 = F3..G5) ---- */
static float outbuf[256];
static uint32_t samples;
#define EXPORT __attribute__((visibility("default")))
EXPORT void w_init(void) { mtg_init(); mtg_invalidate(); samples = 0; fm1_ms = 0; mtg_frame(); mtg_leds(); }
EXPORT void w_button(uint32_t matrix_id, uint32_t down)
{
    uint32_t m = 1u << matrix_id;
    if (down) { fm1_in.buttons |= m; fm1_in.pressed |= m; } else { fm1_in.buttons &= ~m; fm1_in.released |= m; }
}
EXPORT void w_key(uint32_t k, uint32_t down) { if (down) fm1_in.notes |= 1u << k; else fm1_in.notes &= ~(1u << k); }
EXPORT void w_enc(uint32_t matrix_enc, int32_t steps) { fm1_in.enc_steps[matrix_enc] += (int16_t)steps; }
EXPORT void w_pot(uint32_t v) { pot = v > 1023u ? 1023u : v; }
/* one half buffer (128 frames at 44.1 kHz) as floats, interleaved L R */
EXPORT float *w_render(void)
{
    static int32_t blk[256];
    uint32_t i;
    mtg_poll();
    mtg_audio(blk, 128);
    for (i = 0; i < 256; i++) outbuf[i] = (float)blk[i] / 8388608.0f;
    samples += 128;
    fm1_ms = (uint32_t)((uint64_t)samples * 1000u / 44100u);
    if ((samples & 0x1FFF) == 0) mtg_master();
    return outbuf;
}
EXPORT uint16_t *w_screen(void) { mtg_master(); mtg_leds(); mtg_frame(); return screen; }
EXPORT uint32_t w_led_buttons(void) { return led_btn; }
EXPORT uint32_t w_led_keys(void) { return led_key; }
EXPORT uint32_t w_dropped(void) { return mtg_dropped; }
