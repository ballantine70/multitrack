/* SPDX-License-Identifier: GPL-3.0-only */
/* FM-MultiTrack on Dinghy's platform: the Multi-Trak voice engine, chorus and six-track sequencer as one app file.
 * platform.c (Dinghy, GPL-3.0) brings the updater and USB rescue, USB-MIDI and TRS MIDI, USB audio, keys, knobs, LEDs,
 * the screen and flash storage; kit_clock.h and kit_midi.h bring the transport / MIDI clock lock and the usual
 * controllers. This file adds the instrument. Built by fw/build_dinghy.sh (see fw/README-dinghy.md).
 *
 *   audio ISR   (platform: app_audio, 256 frames) clock_audio, drains the event queue, renders 8 x 32 frames, adds Q15
 *   main loop   platform_poll, MIDI in (notes, bend, programme change) and out (keys and the sequencer), panel -> events,
 *               LEDs, screen (changed 16-line bands only) at about 30 fps
 *   MIDI        in on every channel (OMNI), out on channel 1; a MIDI clock (USB or TRS) leads the sequencer when one
 *               comes in, START / STOP follow it, the tempo shows in amber. Pitch bend +-2 semitones, programme 0..99 */
#include <stdint.h>

static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle                       /* while the screen's DMA runs: MIDI in (platform.c) */
#define MIDI_RT_HOOK(st) clock_rt(st)           /* clock and transport as they arrive (usb.c, midi_uart.c) */
#define STORE_MAGIC 0x4B54544Du                 /* "MTTK": our settings and slots (store.h; Dinghy's data is cleared by it) */
#define SLOT_SECT 5u                            /* 8 slots of 5 sectors: a song of up to ~20 KB */
#include "platform.c"

static void mt_clock_tick(void);
#define CLOCK_TICK(tick, ofs) mt_clock_tick()   /* 24 a quarter, in the audio ISR (the sequencer takes 4 x 96 ppq each) */
#include "kit_clock.h"

static void mt_midi_note(uint32_t on, uint32_t note, uint32_t vel);
static void mt_midi_prog(uint32_t n);
static void mt_midi_panic(void);
#define MIDI_NOTE(on, note, vel) mt_midi_note(on, note, vel)
#define MIDI_PROGRAM(n) mt_midi_prog(n)
#define MIDI_PANIC() mt_midi_panic()
#include "kit_midi.h"

/* ---- notes out: the audio ISR (the sequencer, the keys) writes, the main loop sends */
static volatile uint16_t mt_out_q[64];          /* bit 15 on, bits 8..14 note, bits 0..6 velocity */
static volatile uint32_t mt_out_w, mt_out_r;
static void mt_note_out(uint32_t on, uint32_t note, uint32_t vel)
{
    uint32_t w = mt_out_w;
    if (((w + 1u) & 63u) == mt_out_r)
        return;                                 /* full: this one is lost */
    mt_out_q[w] = (uint16_t)((on ? 0x8000u : 0u) | (note & 127u) << 8 | (vel & 127u));
    RING_PUBLISH();
    mt_out_w = (w + 1u) & 63u;
}

#ifdef MT_PERF                                  /* a test build (fw/build_dinghy.sh --perf): the render time on the screen */
static volatile uint32_t perf_max_us, perf_sum_us, perf_n;
#endif

/* Dinghy's platform.c owns the name app_audio(out, n); the core's own app_audio/app_init/app_event keep theirs under
 * an mt_ prefix, and its colour names (C_WHITE ...) are its own. */
#define app_audio mt_app_audio
#undef FS                                       /* (the same value; fe_tables.h spells it its own way) */
#undef RGB                                      /* (likewise; mt_ui.c) */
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
#define MTG_PLATFORM_NAMES 1                    /* (BTN_* are enums: #ifdef cannot see them) */
#define MTG_SWAP_PX 1
#define MTG_IDLE() midi_poll(0)                 /* between the screen's bands */
#if BOARD_SMK37
#define MT_DRUMS 1                              /* the TOM, on the pads */
#define MTG_KEY_VEL(k) (fm1_in.key_vel[SMK_KEY_F3 + (k)] ? fm1_in.key_vel[SMK_KEY_F3 + (k)] : 100u)   /* the keybed's velocity */
#endif
#define MT_NOTE_OUT(on, note, vel) mt_note_out((uint32_t)(on), (uint32_t)(note), (uint32_t)(vel))
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_save.c"
#include "mt_ui.c"
#include "mt_glue.c"
#undef app_audio

/* ---- MIDI in (the main loop): into the same event queue as the panel */
static uint32_t mt_midi_on[4];                  /* notes started and not yet ended: a stray note off is dropped */
static void mt_midi_note(uint32_t on, uint32_t note, uint32_t vel)
{
    uint32_t bit = 1u << (note & 31u), *w = &mt_midi_on[note >> 5 & 3u];
    if (note > 127u) return;
    if (on) *w |= bit;
    else {
        if (!(*w & bit)) return;
        *w &= ~bit;
    }
    mtg_put(MT_EV_NOTE, note, (int32_t)(on ? vel : 0u));
}
static void mt_midi_prog(uint32_t n)
{
    mtg_put(MT_EV_PROG, n, 0);
}
static void mt_midi_panic(void)
{
    mt_midi_on[0] = mt_midi_on[1] = mt_midi_on[2] = mt_midi_on[3] = 0;
    mtg_put(MT_EV_NOTE, 255, 0);                    /* every live note off */
}
static void app_idle(void) { midi_poll(1); }

/* ---- the audio ISR: the clock, the bend, then the instrument */
static void mt_clock_tick(void)
{
    if (clk_ext() && mtg_app.seq.mode != MTS_STOP)
        mts_clock(&mtg_app.seq);
#ifdef MT_DRUMS
    if (clk_ext()) { md_clock(&mtg_app.drum); st_clock(&mtg_app.step, app_step_cb, &mtg_app); }
#endif
}

/* ---- songs in flash. The main loop owns the flash and the stage buffer; the audio ISR, the only writer of the
 * instrument's state, packs it into the buffer (mt_snap 1 -> 2) or applies a loaded one (3 -> 4) at the start of a block */
static uint8_t mt_stage[SLOT_MAX] MT_POOL;
static volatile uint32_t mt_snap, mt_stage_len, mt_mute;
static volatile int32_t mt_apply_rc;

static void app_audio(int32_t *out, uint32_t n)
{
    static uint32_t run_was;
    uint32_t ext = (uint32_t)clk_ext();
    int32_t b;
    clock_audio(n);
    if (mtg_app.seq.ext != ext) {               /* a MIDI clock came or went: the sequencer's own clock steps aside */
        mtg_app.seq.ext = (uint8_t)ext;
        run_was = clk_run;
    }
    if (ext && clk_run != run_was) {            /* the master's START and STOP */
        if (clk_run) mts_start(&mtg_app.seq);
        else mts_stop(&mtg_app.seq);
        run_was = clk_run;
    }
    if (mt_snap == 1u) {
        mt_stage_len = mtsv_pack(&mtg_app, mt_stage, SLOT_MAX);
        RING_PUBLISH();
        mt_snap = 2u;
    } else if (mt_snap == 3u) {
        mt_apply_rc = mtsv_unpack(&mtg_app, mt_stage, mt_stage_len);
        RING_PUBLISH();
        mt_snap = 4u;
    }
    if (mt_mute)                                /* a flash erase stalls the chip: say nothing meanwhile */
        return;
    mtg_app.ext_bpm = (uint16_t)(ext ? clock_bpm10() : 0u);
    b = bend_q12() >> 8;                        /* 1/4096 -> 1/16 semitone */
    if (b != mtg_app.syn.bend) syn_set_bend(&mtg_app.syn, b);
#ifdef MT_PERF
    {
        uint32_t t0 = fm1_ticks(), us;
        mtg_audio(out, n);
        us = (fm1_ticks() - t0) / FM1_TICKS_PER_US;
        if (us > perf_max_us) perf_max_us = us;
        perf_sum_us += us;
        perf_n++;
    }
#else
    mtg_audio(out, n);
#endif
}

static void mt_midi_out(void)                   /* the main loop: what the ISR queued goes out over USB */
{
    while (mt_out_r != mt_out_w) {
        uint32_t v = mt_out_q[mt_out_r];
        RING_PUBLISH();
        mt_out_r = (mt_out_r + 1u) & 63u;
        midi_send(((v & 0x8000u) ? 0x90u : 0x80u) | midi_out_ch(), v >> 8 & 127u, v & 127u);
    }
}

/* ---- the main loop's side: settings and the eight song slots */
typedef struct { uint8_t ver, midi_ch, sync, last; struct { uint16_t len, notes; } slot[NSLOT]; } mt_cfg_t;
static mt_cfg_t mt_cfg;

static void mt_cfg_show(void)                   /* what the SAVE page lists */
{
    uint32_t i, used = 0;
    for (i = 0; i < NSLOT; i++) {
        if (mt_cfg.slot[i].len) used |= 1u << i;
        mtg_app.slot_notes[i] = mt_cfg.slot[i].notes;
    }
    mtg_app.slot_used = (uint8_t)used;
}
static void mt_cfg_write(void)                  /* settings: the MIDI channel, the sync, the last song, the slot list */
{
    mt_cfg.ver = 1; mt_cfg.midi_ch = mtg_app.cfg_midi_ch; mt_cfg.sync = mtg_app.cfg_sync;
    mt_mute = 1;
    settings_save(&mt_cfg, sizeof mt_cfg);
    mt_mute = 0;
}
static int mt_wait(uint32_t state)              /* the ISR takes a block's start to answer: 6 ms; give it 100 */
{
    uint32_t t = fm1_ms;
    while (mt_snap != state && fm1_ms - t < 100u) ;
    return mt_snap == state;
}
static void mt_io(uint32_t req, uint32_t slot, uint32_t quiet)
{
    uint32_t code = MT_IOR_LOAD_FAIL;
    if (req == MT_IO_SAVE) {
        code = MT_IOR_SAVE_FAIL;
        mt_snap = 1u;
        if (mt_wait(2u)) {
            if (!mt_stage_len) code = MT_IOR_FULL;
            else {
                mt_mute = 1;
                if (!slot_save(slot, mt_stage, mt_stage_len)) {
                    mt_cfg.slot[slot].len = (uint16_t)mt_stage_len;
                    mt_cfg.slot[slot].notes = mtg_app.seq.used;
                    mt_cfg.last = (uint8_t)slot;
                    code = MT_IOR_SAVED;
                }
                mt_mute = 0;
                if (code == MT_IOR_SAVED) { mt_cfg_write(); mt_cfg_show(); }
            }
        }
    } else if (!mt_cfg.slot[slot].len) {
        code = MT_IOR_EMPTY;
    } else if (!slot_load(slot, mt_stage, mt_cfg.slot[slot].len)) {
        mt_stage_len = mt_cfg.slot[slot].len;
        mt_snap = 3u;
        if (mt_wait(4u) && !mt_apply_rc) {
            code = MT_IOR_LOADED;
            if (mt_cfg.last != slot) { mt_cfg.last = (uint8_t)slot; mt_cfg_write(); }
        }
    }
    mt_snap = 0u;
    if (!quiet || code != MT_IOR_LOADED) mtg_put(MT_EV_IO, code, (int32_t)slot);
}
static void mt_store_poll(void)
{
    static uint32_t page_was, midi_was = ~0u, sync_was = ~0u;
    uint32_t r = mtg_app.io_req;
    if (r) {
        mt_io(r, mtg_app.io_slot < NSLOT ? mtg_app.io_slot : 0u, 0u);
        mtg_app.io_req = 0;
    }
    if (mtg_app.cfg_midi_ch != midi_was) { midi_was = mtg_app.cfg_midi_ch; midi_ch = (uint8_t)midi_was; }
    if (mtg_app.cfg_sync != sync_was) { sync_was = mtg_app.cfg_sync; clock_set_sync(sync_was); }
    if (page_was == MT_PG_SAVE && mtg_app.page != MT_PG_SAVE &&
        (mt_cfg.midi_ch != mtg_app.cfg_midi_ch || mt_cfg.sync != mtg_app.cfg_sync))
        mt_cfg_write();                         /* leaving the page keeps the MIDI channel and the sync */
    page_was = mtg_app.page;
}
static void mt_store_boot(void)
{
    mt_cfg_t c;
    if (!settings_load(&c, sizeof c) && c.ver == 1u) {
        uint32_t i, ok = 1;
        for (i = 0; i < NSLOT; i++) ok &= c.slot[i].len <= SLOT_MAX;
        if (ok) {
            mt_cfg = c;
            mtg_app.cfg_midi_ch = c.midi_ch <= 16u ? c.midi_ch : 0u;
            mtg_app.cfg_sync = c.sync & 1u;
            mt_cfg_show();
            if (c.last < NSLOT && c.slot[c.last].len) mt_io(MT_IO_LOAD, c.last, 1u);   /* the last song comes back */
        }
    }
}

#ifdef MT_DRUMS
/* the pad lights: the top row forwards (amber), the bottom row reversed (blue); the last one played is brighter, red when recording */
static void mt_pad_leds(void)
{
    static uint32_t shown[16];
    const md_t *d = &mtg_app.drum;
    const st_t *t = &mtg_app.step;
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint32_t c;                                    /* r << 16 | g << 8 | b */
        if (mtg_app.page == MT_PG_STEP) {
            const st_pat_t *p = &t->pat[t->cur];
            uint32_t st = t->page * 16u + i, on = 0;
            if (st < p->pages * 16u) on = (t->trk < ST_NS ? p->s[t->trk][st].vel : p->dv[t->trk - ST_NS][st]) != 0;
            c = st >= p->pages * 16u ? 0u : on ? (t->trk < ST_NS ? 0xFF9600u : 0xFF1E00u) : 0x080814u;
            if (t->run && t->tick / ST_STEP_TICKS == st) c = 0xFFFFFFu;
            else if (st == t->sel) c = on ? 0x80FF80u : 0x1060FFu;
        } else {
            uint32_t on = (i & 7u) == d->sel;
            c = i < 8u ? (on ? (d->mode == MD_REC ? 0xFF0000u : 0xFF9600u) : 0x5A2800u) : (on ? 0x003CFFu : 0x00145Au);
        }
        if (c == shown[i] + 1u) continue;
        shown[i] = c - 1u;
        padled_set(i, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c);
    }
}
#endif

#if BOARD_SMK37
/* the SMK-37's extras: the outer keys (C3..E3, G#5..C6) play notes, the pitch wheel bends (+-2 semitones) */
#include "smk_wheel.h"
static void mt_smk_poll(void)
{
    static smk_pw_t wheel;
    static int32_t last_bend;
    static uint8_t left_was, right_was;
    int32_t e, b;
    uint8_t left = (uint8_t)((fm1_in.buttons >> BTN_LEFT) & 1u);
    smk_pad_events = 1;                                                                  /* the pads are the TOM's: events, no notes */
    while ((e = smk_pad_take()) >= 0)
        mtg_put(MT_EV_PAD, (uint32_t)e >> 8, (int32_t)((uint32_t)e & 0xFFu));
    if (left && !left_was) mtg_put(MT_EV_PAD, 16, 1);                                    /* LEFT: the drum page */
    left_was = left;
    {
        uint8_t right = (uint8_t)((fm1_in.buttons >> BTN_RIGHT) & 1u);
        if (right && !right_was) mtg_put(MT_EV_PAD, 17, 1);                              /* RIGHT: the step page */
        right_was = right;
    }
    while ((e = smk_extkey_take()) >= 0)
        mtg_put(MT_EV_NOTE, 48u + ((uint32_t)e >> 8), (int32_t)((uint32_t)e & 0xFFu));   /* key 0 = C3 = note 48; velocity 0 lets go */
    b = smk_pw_bend(&wheel, fm1_in.wheel[0], fm1_ms) / 256;                              /* 1/4096 -> 1/16 semitone */
    if (b != last_bend) {
        last_bend = b;
        mtg_put(MT_EV_BEND, 0, b);
    }
}
#endif

static void app_main(void)
{
    uint32_t t_frame = 0;
    mtg_init();
    mt_store_boot();
    lcd_fill(0, 0, 240, 240, 0);
    mtg_invalidate();
    for (;;) {
        platform_poll();
        midi_poll(0);
        clock_poll();
        mt_midi_out();
        mt_store_poll();
        mtg_poll();
#if BOARD_SMK37
        mt_smk_poll();
#endif
        if (fm1_ms - t_frame >= 33u) {          /* about 30 fps: LEDs, then the changed bands of the screen */
            t_frame = fm1_ms;
            mtg_leds();
#ifdef MT_DRUMS
            mt_pad_leds();
#endif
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
