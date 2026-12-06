/* SPDX-License-Identifier: GPL-3.0-only */
/* Multi-Trak firmware for the M-VAVE FM-1: one compilation unit, like Felucca's felucca.c, on Felucca's hardware layer
 * (felucca-bsp, MPL-2.0: firmware/bsp) and its boot sequence (firmware/src/main.c, GPL-3.0). Built by
 * tools/build.py with FELUCCA_ENTRY pointing here (see fw/README.md). NOT COMPILED OR RUN ON HARDWARE: the JieLi
 * toolchain was not available where this was written; the glue it shares with the host simulation (mt_glue.c) is tested.
 *
 *   timer5 (10 kHz)  scan buttons / keys / encoders, millisecond count
 *   ALNK0 (I2S)      per half buffer: drain the event queue, render 128 frames (4 x CTL), master volume
 *   main loop        poll input -> events, pot, LEDs, screen (changed bands only), watchdog */
#define MT_FREESTANDING 1
#define FM1_CPU1 0
#define FM1_CRASH_CTX_N 1u
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"

#include "libc.c"            /* memset memcpy memcmp */
unsigned strlen(const char *s) { unsigned n = 0; while (s[n]) n++; return n; }
char *strncpy(char *d, const char *s, unsigned n)
{
    unsigned i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
#include "lcd.c"

#define MT_POOL __attribute__((section(".pool")))
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_ui.c"
static volatile uint32_t fm1_ms;
#include "mt_glue.c"

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];

#define HALF_FRAMES 128u
#define HALF_WORDS (HALF_FRAMES * 2u)
static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(4)));
static volatile uint32_t mt_halves, mt_max_us, mt_late;
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
#define BOOTGUARD_MAGIC 0x4D544731u

/* ---- timer5: scan and clock ---- */
extern void isr_timer5(void);
void fm1_timer5_irq(void)
{
    static uint32_t last, acc;
    uint32_t t0 = fm1_ticks();
    fm1_timer5_ack();
    fm1_input_tick();
    acc += t0 - last;
    last = t0;
    while (acc >= 1000u * FM1_TICKS_PER_US) {
        acc -= 1000u * FM1_TICKS_PER_US;
        fm1_ms++;
    }
}

/* ---- audio ---- */
extern void isr_alnk0(void);
void fm1_alnk0_irq(void)
{
    uint8_t p = fm1_audio_pending();
    uint32_t t0 = fm1_ticks();
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), us;
        mtg_audio(&abuf[half * HALF_WORDS], HALF_FRAMES);
        fm1_audio_ack_half();
        mt_halves++;
        us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
        if (us > mt_max_us) mt_max_us = us;
        if (fm1_audio_free_half() != half) mt_late++;     /* the DMA moved on while rendering */
    }
}

/* ---- crash report, as Felucca's: stop the audio, show the registers, reset ---- */
static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}
static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
    fm1_audio_stop();
    ui_rect(mtg_fb, 0, 0, UI_W, UI_H, RGB(120, 0, 0));
    ui_text(mtg_fb, 8, 8, 2, C_WHITE, "FM-MULTITRACK CRASH");
    hexs(b, c->vec); ui_text(mtg_fb, 10, 50, 2, C_WHITE, b);
    hexs(b, c->pc);  ui_text(mtg_fb, 10, 80, 2, C_WHITE, b);
    hexs(b, c->emu); ui_text(mtg_fb, 10, 110, 2, C_WHITE, b);
    lcd_sync();
    lcd_blit(0, 0, UI_W, UI_H, mtg_fb);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

static void fm1_main(void)
{
    uint32_t last = 0, i;
    lcd_init();
    fm1_input_init();
    fm1_adc_init();
    mtg_init();
    (void)fm1_adc_read(FM1_ADC_MASTER);                  /* the first conversion after the pin setup is dropped */
    for (i = 0; i < 24u; i++) mtg_master();              /* the pot as it stands, before the first sample */
    for (i = 0; i < 2u * HALF_WORDS; i++) abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
    fm1_timer5_start(isr_timer5, 4);                     /* above ALNK0 (3): the scan nests into the render */
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    mtg_invalidate();
    lcd_fill(0, 0, 240, 240, 0);
    for (;;) {
        uint32_t m = fm1_ms;
        fm1_wdt_feed();
        mtg_poll();
        if (m > 30000u && bootguard.pending) {           /* ran for 30 s: this boot counts as good */
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {   /* OCT- + OCT+ held for 5 s: the USB updater (the way back to Felucca or M-VAVE's firmware), as Felucca's */
            static uint32_t t0;
            uint32_t both = (1u << MTG_BTN[MT_B_OCTDN]) | (1u << MTG_BTN[MT_B_OCTUP]);
            if ((fm1_in.buttons & both) != both)
                t0 = m;
            else if (m - t0 > 5000u) {
                fm1_audio_stop();
                ui_rect(mtg_fb, 0, 0, UI_W, UI_H, C_BG);
                ui_text_c(mtg_fb, 120, 108, 3, C_RED, "UPDATE MODE");
                lcd_sync();
                lcd_blit(0, 0, UI_W, UI_H, mtg_fb);
                fm1_delay_ms(60);
                bootguard.pending = 0;                    /* deliberate: not a failed boot */
                fm1_enter_uboot();
            }
        }
        if (m - last >= 33u) {                            /* ~30 frames a second */
            last = m;
            mtg_master();
            mtg_leds();
            mtg_frame();
        }
    }
}

/* boot: as Felucca's fm1_cstart, minus the second core and the settings */
void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 2u) {                         /* two boots in a row died inside 30 s: the USB updater */
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++) *d = 0;
    for (d = _pool_start; d < _pool_end; d++) *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++) *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++) *d = *s;
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}
