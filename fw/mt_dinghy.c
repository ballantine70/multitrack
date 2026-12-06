/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-MultiTrack on Dinghy's platform: the Multi-Trak voice engine, chorus and six-track sequencer as one app file.
 * platform.c (Dinghy, GPL-3.0) brings the updater and USB rescue, USB-MIDI and TRS MIDI, USB audio, keys, knobs, LEDs,
 * the screen and flash storage. This file adds the instrument. Built by fw/build_dinghy.sh (see fw/README.md).
 *
 *   audio ISR   (platform: app_audio, 256 frames) drains the event queue, renders 8 x 32 frames, adds Q15 to the buffer
 *   main loop   platform_poll, panel -> events, LEDs, screen (changed 16-line bands only) at about 30 fps */
#include <stdint.h>
#include "platform.c"

/* Dinghy's platform.c owns the name app_audio(out, n); the core's own app_audio/app_init/app_event keep theirs under
 * an mt_ prefix, and its colour names (C_WHITE ...) are its own. */
#define app_audio mt_app_audio
#undef FS
#undef RGB                                      /* (the same formula; mt_ui.c spells it its own way) */
#undef C_BG
#undef C_PANEL
#undef C_DIM
#undef C_MID
#undef C_WHITE
#undef C_BLACK
#undef C_RED
#undef C_AMB
#undef C_GHOST
#undef C_CREAM
#undef C_CREAM_D
#undef C_INK
#undef C_PURP
unsigned strlen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
char *strncpy(char *d, const char *s, unsigned n)
{
    unsigned i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
#define MT_FREESTANDING 1
#define MT_POOL __attribute__((section(".pool")))
#define MTG_PLATFORM_MASTER 1
#define MTG_SWAP_PX 1
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_ui.c"
#include "mt_glue.c"
#undef app_audio

#ifdef MT_PERF                                  /* a test build (fw/build_dinghy.sh --perf): the render time on the screen */
static volatile uint32_t perf_max_us, perf_sum_us, perf_n;
#endif

static void app_audio(int32_t *out, uint32_t n)
{
#ifdef MT_PERF
    uint32_t t0 = fm1_ticks(), us;
    mtg_audio(out, n);
    us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
    if (us > perf_max_us) perf_max_us = us;
    perf_sum_us += us;
    perf_n++;
#else
    mtg_audio(out, n);
#endif
}

static void app_main(void)
{
    uint32_t t_frame = 0;
    mtg_init();
    lcd_fill(0, 0, 240, 240, 0);
    mtg_invalidate();
    for (;;) {
        platform_poll();
        mtg_poll();
        if (fm1_ms - t_frame >= 33u) {          /* about 30 fps: LEDs, then the changed bands of the screen */
            t_frame = fm1_ms;
            mtg_leds();
            mtg_frame();
        }
#ifdef MT_PERF
        {
            static uint32_t t_perf;
            if (fm1_ms - t_perf >= 1000u && perf_n) {   /* mean and worst render time of a 256-frame block (5805 us budget) */
                char b[40];
                uint32_t mean = perf_sum_us / perf_n, mx = perf_max_us, i = 0, v;
                static const char L[] = "RENDER US  ";
                for (; L[i]; i++) b[i] = L[i];
                for (v = 1000u; v; v /= 10u) b[i++] = (char)('0' + mean / v % 10u);
                b[i++] = '/';
                for (v = 1000u; v; v /= 10u) b[i++] = (char)('0' + mx / v % 10u);
                b[i] = 0;
                t_perf = fm1_ms; perf_sum_us = perf_n = perf_max_us = 0;
                draw_text_box(0, 224, 240, &FONT_S, b, RGB(255, 255, 255), 0);
            }
        }
#endif
    }
}
