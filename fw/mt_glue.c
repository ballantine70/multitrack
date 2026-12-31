/* SPDX-License-Identifier: GPL-3.0-only */
/* Multi-Trak on the M-VAVE FM-1: the part that is the same on the hardware and in the host simulation.
 * Include after the portable core (shim.h, mt_bank.c, mt_synth.c, mt_seq.c, mt_ctl.c, mt_ui.c) and after a HAL that
 * provides: fm1_in (.notes .buttons), fm1_input_edges(), fm1_enc_take(), fm1_led_key(), lcd_blit(), lcd_sync(),
 * fm1_adc_read(), fm1_ms. Nothing here touches a register.
 *
 * Threading: the main loop (input, LEDs, screen) only queues events; the audio interrupt drains the queue at the
 * start of each half buffer and is the only code that changes the application state. */
#ifndef MT_GLUE_C
#define MT_GLUE_C

#ifndef MT_POOL
#define MT_POOL
#endif

/* ---- the panel: matrix id per printed label, as Felucca's PANEL_DEFAULT (measured on an FM-1) ---- */
#ifdef MTG_PLATFORM_NAMES                      /* Dinghy's platform names the buttons and knobs (the FM-1 and the SMK-37 number them differently) */
/*                                        FX      SCL      ENV      LFO      EDIT      GLO      HOME      SAVE      ARP      SEQ      PLAY      REC      OCT-          OCT+ */
static const uint8_t MTG_BTN[MT_NB] = {BTN_FX, BTN_SEL, BTN_ENV, BTN_LFO, BTN_EDIT, BTN_GLO, BTN_HOME, BTN_SAVE, BTN_ARP, BTN_SEQ, BTN_PLAY, BTN_REC, BTN_OCT_DOWN, BTN_OCT_UP};
static const uint8_t MTG_ENC[MT_NE] = {ENC_SELECT, ENC_ALGORITHM, ENC_PRESETS, ENC_KNOB1, ENC_KNOB2, ENC_KNOB3, ENC_KNOB4};
#else
static const uint8_t MTG_BTN[MT_NB] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1};   /* FX SCL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+ */
static const uint8_t MTG_ENC[MT_NE] = {0, 1, 6, 2, 3, 4, 5};                              /* SELECT ALGO PRESET K1..K4 */
#endif
#define MTG_NKEY 27u                  /* F3 .. G5 */
#ifdef KEY_LED
#define MTG_KEY_LED(k) KEY_LED(k)     /* the platform names the key LED ids (Dinghy's platform.c) */
#else
#define MTG_KEY_LED(k) (14u + (k))    /* matrix ids 14..40 */
#endif
#ifndef MTG_KEY_VEL
#define MTG_KEY_VEL(k) 100u            /* a panel key's velocity (the SMK-37 reads it from the keybed) */
#endif

static mt_app_t mtg_app MT_POOL;
static uint16_t mtg_fb[UI_W * UI_H] MT_POOL;
static uint32_t mtg_band[UI_H / 16];  /* hash of each 16-line band as last sent */
static mt_ev_t mtg_q[64];
static volatile uint32_t mtg_qw, mtg_qr;
static uint32_t mtg_keys_prev;       /* debounced note keys at the last poll */
#ifndef MTG_PLATFORM_MASTER
static uint32_t mtg_master_q12 = 2048;
#endif
static uint32_t mtg_dropped;

static void mtg_put(uint32_t type, uint32_t id, int32_t val)
{
    uint32_t w = mtg_qw;
    if (w - mtg_qr >= 64u) { mtg_dropped++; return; }
    mtg_q[w & 63u].type = (uint8_t)type;
    mtg_q[w & 63u].id = (uint8_t)id;
    mtg_q[w & 63u].val = (int16_t)val;
    mtg_qw = w + 1u;
}

static void mtg_init(void)
{
    app_init(&mtg_app);
    mtg_qw = mtg_qr = 0;
    mtg_keys_prev = 0;
}

/* main loop, as often as possible */
static void mtg_poll(void)
{
    uint32_t rel = 0, pr = fm1_input_edges(&rel), b, k, keys, ch;
    int32_t s;
    for (b = 0; b < MT_NB; b++) {                       /* a release first, so a tap faster than the loop still pairs up */
        uint32_t m = 1u << MTG_BTN[b];
        if (pr & m) mtg_put(MT_EV_BTN, b, 1);
        if (rel & m) mtg_put(MT_EV_BTN, b, 0);
    }
    keys = fm1_in.notes & ((1u << MTG_NKEY) - 1u);
    ch = keys ^ mtg_keys_prev;
    for (k = 0; ch && k < MTG_NKEY; k++)
        if ((ch >> k) & 1u)
            mtg_put(MT_EV_KEY, k, (keys >> k) & 1u ? MTG_KEY_VEL(k) : 0);
    mtg_keys_prev = keys;
    for (b = 0; b < MT_NE; b++)
        if ((s = fm1_enc_take(MTG_ENC[b])) != 0)
            mtg_put(MT_EV_ENC, b, s);
}

#ifndef MTG_PLATFORM_MASTER           /* (on Dinghy's platform.c the MASTER pot and the 24-bit scaling are the platform's) */
/* the MASTER pot: 0..1023 -> a squared curve, Q12 */
static void mtg_master(void)
{
    int32_t a = fm1_adc_read(FM1_ADC_MASTER);
    if (a >= 0) {
        uint32_t p = (uint32_t)a > 1023u ? 1023u : (uint32_t)a;
        uint32_t m = (p * p) >> 8;                        /* 0..4092 */
        int32_t d = (int32_t)m - (int32_t)mtg_master_q12;
        mtg_master_q12 = (d > -4 && d < 4) ? m : (uint32_t)((int32_t)mtg_master_q12 + d / 4);   /* glide, then land */
    }
}

#endif

/* audio interrupt: n stereo frames (multiple of CTL), interleaved. Own HAL: 24-bit-aligned samples, master applied here.
 * MTG_PLATFORM_MASTER: Q15 samples are ADDED to the buffer (it arrives zeroed); the platform applies MASTER and clips. */
static void mtg_audio(int32_t *out, uint32_t n)
{
    uint32_t i, off;
    while (mtg_qr != mtg_qw) {
        mt_ev_t e = mtg_q[mtg_qr & 63u];
        mtg_qr++;
        app_event(&mtg_app, &e);
    }
    for (off = 0; off + CTL <= n; off += CTL) {
        int32_t l[CTL], r[CTL];
        for (i = 0; i < CTL; i++) l[i] = r[i] = 0;
        app_audio(&mtg_app, l, r, CTL);
        for (i = 0; i < CTL; i++) {
#ifdef MTG_PLATFORM_MASTER
            out[2u * (off + i)] += softclip(l[i]);
            out[2u * (off + i) + 1u] += softclip(r[i]);
#else
            int32_t a = (softclip(l[i]) * (int32_t)mtg_master_q12) >> 12;
            int32_t c = (softclip(r[i]) * (int32_t)mtg_master_q12) >> 12;
            out[2u * (off + i)] = a * 128;                /* Q15 -> 24 bit, -6 dBFS ceiling (Felucca's OUT_SHIFT) */
            out[2u * (off + i) + 1u] = c * 128;
#endif
        }
    }
}

/* LEDs for the current state (the main loop, with the screen) */
static void mtg_leds(void)
{
    const mt_app_t *a = &mtg_app;
    uint32_t b, k, on;
    for (b = 0; b < MT_NB; b++) {
        on = (a->held_btn >> b) & 1u;
        switch (b) {
        case MT_B_HOME: on |= a->page == MT_PG_HOME; break;
        case MT_B_EDIT: on |= a->page == MT_PG_EDIT; break;
        case MT_B_SEQ: on |= a->page == MT_PG_SEQ; break;
        case MT_B_GLO: on |= a->page == MT_PG_GLO; break;
        case MT_B_FX: on |= a->syn.bank.p[a->syn.live_prog].chorus; break;
        case MT_B_ARP: on |= a->seq.metro; break;
        case MT_B_PLAY: on |= a->seq.mode == MTS_PLAY || a->seq.mode == MTS_OVERDUB; break;
        case MT_B_REC: on |= a->seq.mode == MTS_REC_WAIT || a->seq.mode == MTS_REC_BASIC || a->seq.mode == MTS_OVERDUB; break;
        }
#ifdef MT_DRUMS
        if (a->page == MT_PG_DRUM)
            switch (b) {
            case MT_B_PLAY: on |= a->drum.mode != MD_STOP; break;
            case MT_B_REC: on |= a->drum.mode == MD_REC; break;
            case MT_B_ARP: on = a->drum.metro; break;
            case MT_B_FX: on = a->drum.improv; break;
            case MT_B_LFO: on = a->drum.erase; break;
            default: break;
            }
        if (a->page == MT_PG_STEP)
            switch (b) {
            case MT_B_PLAY: on |= a->step.run; break;
            case MT_B_LFO: on = a->step.pat[a->step.cur].mute >> a->step.trk & 1u; break;
            case MT_B_REC: case MT_B_ARP: case MT_B_FX: on = 0; break;
            default: break;
            }
#endif
        fm1_led_key(MTG_BTN[b], (int)on);
    }
    for (k = 0; k < MTG_NKEY; k++)
        fm1_led_key(MTG_KEY_LED(k), (int)((mtg_keys_prev >> k) & 1u));
}

/* repaint, sending only the 16-line bands that changed. Returns the number sent. */
static uint32_t mtg_frame(void)
{
    uint32_t y, x, sent = 0;
    lcd_sync();                                          /* the last transfer may still read the buffer */
    ui_draw(&mtg_app, mtg_fb);
    for (y = 0; y < UI_H; y += 16u) {
        uint32_t h = 2166136261u;
#ifdef MTG_IDLE
        MTG_IDLE();                                      /* (the platform's own work between bands: MIDI in) */
#endif
        const uint16_t *p = &mtg_fb[y * UI_W];
        for (x = 0; x < 16u * UI_W; x++)
            h = (h ^ p[x]) * 16777619u;
        if (h != mtg_band[y / 16u]) {
            mtg_band[y / 16u] = h;
#ifdef MTG_SWAP_PX                                       /* the panel takes RGB565 big-endian (Dinghy's gfx.c swaps too); the */
            for (x = 0; x < 16u * UI_W; x++)             /* frame is repainted whole every time, so swap the band in place */
                mtg_fb[y * UI_W + x] = (uint16_t)((p[x] >> 8) | (p[x] << 8));
#endif
            lcd_blit(0, y, UI_W, 16, p);
            sent++;
        }
    }
    return sent;
}
static void mtg_invalidate(void) { uint32_t i; for (i = 0; i < UI_H / 16u; i++) mtg_band[i] = 0; }
#endif
