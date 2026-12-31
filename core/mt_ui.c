/* SPDX-License-Identifier: GPL-3.0-only */
/* The 240x240 display (RGB565) drawn from the application state. Red-on-black like the Multi-Trak's own LED display.
 * Include after mt_ctl.c. ui_draw(app, fb) paints a whole frame. Programmes are numbered 00..99 as on the original's display. */
#ifndef MT_UI_C
#define MT_UI_C
#define UI_W 240
#define UI_H 240
#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
/* Palette after the Multi-Trak's front panel: black face, grey section bars, cream keys, red LEDs and red 7-segment display */
/* the four app knobs: on the FM-1 they are KNOB 1..4; on the SMK-37 (MT_DRUMS) the panel's K5..K8 (K1 is MASTER, K2 SELECT) */
#ifdef MT_DRUMS
#define UI_K1 "K5"
#define UI_K2 "K6"
#define UI_K3 "K7"
#define UI_K4 "K8"
#define UI_KN3 "K7"
#define UI_KN4 "K8"
#else
#define UI_K1 "K1"
#define UI_K2 "K2"
#define UI_K3 "K3"
#define UI_K4 "K4"
#define UI_KN3 "KNOB 3"
#define UI_KN4 "KNOB 4"
#endif
#define C_BG RGB(12, 12, 14)
#define C_PANEL RGB(40, 40, 46)
#define C_DIM RGB(118, 114, 108)
#define C_MID RGB(190, 184, 172)
#define C_WHITE RGB(240, 232, 214)
#define C_RED RGB(255, 44, 28)
#define C_AMB RGB(255, 176, 48)
#define C_GHOST RGB(58, 14, 12)
#define C_CREAM RGB(228, 218, 192)
#define C_CREAM_D RGB(150, 142, 122)
#define C_INK RGB(30, 28, 26)
#define C_PURP RGB(116, 54, 124)

static const uint8_t FONT5[64][5] = {   /* ASCII 32..95, columns, bit 0 = top */
    {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0,5,3,0,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0x14,8,0x3E,8,0x14},{8,8,0x3E,8,8},
    {0,0x50,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},{0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},
    {0,0x56,0x36,0,0},{8,0x14,0x22,0x41,0},{0x14,0x14,0x14,0x14,0x14},{0,0x41,0x22,0x14,8},{2,1,0x51,9,6},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},
    {0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0x0C,2,0x7F},
    {0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,8,0x14,0x63},{7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43},{0,0x7F,0x41,0x41,0},{2,4,8,0x10,0x20},
    {0,0x41,0x41,0x7F,0},{4,2,1,2,4},{0x40,0x40,0x40,0x40,0x40}};

typedef struct { uint16_t *fb; } ui_t;
static void ui_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    int i, j;
    for (j = y < 0 ? 0 : y; j < y + h && j < UI_H; j++)
        for (i = x < 0 ? 0 : x; i < x + w && i < UI_W; i++)
            fb[j * UI_W + i] = c;
}
static void ui_frame_rect(uint16_t *fb, int x, int y, int w, int h, uint16_t c)
{
    ui_rect(fb, x, y, w, 1, c); ui_rect(fb, x, y + h - 1, w, 1, c);
    ui_rect(fb, x, y, 1, h, c); ui_rect(fb, x + w - 1, y, 1, h, c);
}
static int ui_text(uint16_t *fb, int x, int y, int sc, uint16_t c, const char *s)
{
    for (; *s; s++, x += 6 * sc) {
        int ch = (unsigned char)*s, col, row;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 95) ch = '?';
        for (col = 0; col < 5; col++)
            for (row = 0; row < 7; row++)
                if ((FONT5[ch - 32][col] >> row) & 1)
                    ui_rect(fb, x + col * sc, y + row * sc, sc, sc, c);
    }
    return x;
}
static int ui_tw(int sc, const char *s) { return (int)strlen(s) * 6 * sc - sc; }
static void ui_text_r(uint16_t *fb, int xr, int y, int sc, uint16_t c, const char *s) { ui_text(fb, xr - ui_tw(sc, s), y, sc, c, s); }
static void ui_text_c(uint16_t *fb, int xc, int y, int sc, uint16_t c, const char *s) { ui_text(fb, xc - ui_tw(sc, s) / 2, y, sc, c, s); }
static void ui_int(char *b, int v, int digits)
{
    int i;
    for (i = digits - 1; i >= 0; i--, v /= 10)
        b[i] = (char)('0' + v % 10);
    b[digits] = 0;
}

static const char *const UI_PNAME[41] = {
    "COAR","FINE","FLFO","SAW","TRI","PULS","PW","PWMD","GLID","NOIS",
    "LFOF","LFOA","LTRI","LSQR","OENV","OINV","OATK","ODEC","OSUS","OREL",
    "CUT","RES","FLFO","OMOD","FENV","FINV","FATK","FDEC","FSUS","FREL",
    "KYB","VAMP","VFIL","VLFO","UNI","VOL","AATK","ADEC","ASUS","AREL","CHOR"};
static const char *const UI_AC[5] = {"8", "16", "8T", "16T", "HI-RES"};
static const char *const UI_MODE[5] = {"STOP", "PLAY", "WAIT", "REC", "OVERDUB"};

/* ---- panel furniture: LEDs, cream keys, 7-segment digits ---- */
static void ui_disc(uint16_t *fb, int cx, int cy, int r, uint16_t c)
{
    int i, j;
    for (j = -r; j <= r; j++)
        for (i = -r; i <= r; i++)
            if (i * i + j * j <= r * r + r / 2 && cx + i >= 0 && cx + i < UI_W && cy + j >= 0 && cy + j < UI_H)
                fb[(cy + j) * UI_W + cx + i] = c;
}
static void ui_led(uint16_t *fb, int cx, int cy, int on)
{
    if (on) ui_disc(fb, cx, cy, 5, RGB(120, 20, 14));
    ui_disc(fb, cx, cy, on ? 3 : 3, on ? C_RED : C_GHOST);
}
static void ui_key(uint16_t *fb, int x, int y, int w, int h, int lit)    /* a cream panel key */
{
    uint16_t face = lit ? C_WHITE : C_CREAM;
    ui_rect(fb, x, y, w, h, face);
    ui_rect(fb, x, y, w, 1, C_WHITE);
    ui_rect(fb, x, y + h - 2, w, 2, C_CREAM_D);
    ui_rect(fb, x + w - 1, y, 1, h, C_CREAM_D);
    fb[y * UI_W + x] = fb[y * UI_W + x + w - 1] = fb[(y + h - 1) * UI_W + x] = fb[(y + h - 1) * UI_W + x + w - 1] = C_BG;
}
static const uint8_t UI_SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* bit 0..6 = a b c d e f g */
static void ui_digit(uint16_t *fb, int x, int y, int w, int h, int t, int d, uint16_t on, uint16_t off)
{
    int m = d >= 0 && d <= 9 ? UI_SEG[d] : 0, hh = (h - 3 * t) / 2, i;
    const int sx[7] = {x + t, x + w - t, x + w - t, x + t, x, x, x + t};
    const int sy[7] = {y, y + t, y + 2 * t + hh, y + h - t, y + 2 * t + hh, y + t, y + t + hh};
    const int sw[7] = {w - 2 * t, t, t, w - 2 * t, t, t, w - 2 * t};
    const int sh[7] = {t, hh, hh, t, hh, hh, t};
    for (i = 0; i < 7; i++)
        ui_rect(fb, sx[i], sy[i], sw[i], sh[i], (m >> i) & 1 ? on : off);
}
/* n digits, zero padded, in a black recess (the original's red LED display) */
static void ui_num7(uint16_t *fb, int x, int y, int w, int h, int t, int gap, int v, int n)
{
    int i;
    for (i = n - 1; i >= 0; i--, v /= 10)
        ui_digit(fb, x + i * (w + gap), y, w, h, t, v % 10, C_RED, C_GHOST);
}
static void ui_recess(uint16_t *fb, int x, int y, int w, int h)
{
    ui_rect(fb, x, y, w, h, RGB(2, 2, 3));
    ui_frame_rect(fb, x, y, w, h, C_PANEL);
}

static void ui_header(uint16_t *fb, const mt_app_t *a, const char *title)
{
    char b[16];
    const mts_t *q = &a->seq;
    uint16_t mc = q->mode == MTS_STOP ? C_DIM : q->mode == MTS_PLAY ? C_WHITE : C_AMB;
    ui_rect(fb, 0, 0, UI_W, 20, C_PANEL);
    ui_text(fb, 6, 3, 2, C_WHITE, title);
    ui_text(fb, 100, 3, 2, mc, UI_MODE[q->mode]);
    if (a->ext_bpm) {                                   /* a MIDI clock leads: its tempo, in amber */
        ui_int(b, (a->ext_bpm + 5u) / 10u, 3);
        ui_text_r(fb, 234, 3, 2, C_AMB, b);
    } else {
        ui_int(b, q->seq[q->cur].bpm, 3);
        ui_text_r(fb, 234, 3, 2, C_MID, b);
    }
}

static void ui_tracks(uint16_t *fb, const mt_app_t *a, int y)    /* y: top of the LEDs; the keys sit 8 px below */
{
    int t;
    char b[4];
    const mts_t *q = &a->seq;
    for (t = 0; t < 6; t++) {
        int x = 6 + t * 38, armed = (q->armed >> t) & 1, mix = (q->seq[q->cur].mix >> t) & 1, snd = 0, i;
        for (i = 0; i < SYN_NV; i++)
            snd |= a->syn.owner[i] == t && a->syn.v[i].gate;
        ui_led(fb, x + 17, y + 3, armed || snd);
        ui_key(fb, x, y + 10, 34, 30, snd);
        if (!mix)
            ui_rect(fb, x + 4, y + 36, 26, 2, C_CREAM_D);              /* muted in the mix */
        if (a->sel_track == t)
            ui_frame_rect(fb, x + 2, y + 12, 30, 26, C_INK);
        ui_int(b, t + 1, 1);
        ui_text_c(fb, x + 17, y + 14, 2, C_INK, b);
        ui_int(b, q->seq[q->cur].prog[t], 2);
        ui_text_c(fb, x + 17, y + 29, 1, C_INK, b);
    }
}

static void ui_seqs(uint16_t *fb, const mt_app_t *a, int y)
{
    int i;
    char b[2] = {0, 0};
    for (i = 0; i < 4; i++) {
        int x = 36 + i * 34, sel = a->seq.cur == i, has = a->seq.seq[i].len != 0;
        ui_led(fb, x + 4, y + 7, sel);
        b[0] = (char)('A' + i);
        ui_text(fb, x + 13, y, 2, sel ? C_WHITE : has ? C_MID : C_DIM, b);
    }
}

static void ui_msg(uint16_t *fb, const mt_app_t *a)
{
    if (a->msg_t) {
        ui_rect(fb, 0, 214, UI_W, 26, C_CREAM);
        ui_text_c(fb, 120, 220, 2, C_INK, a->msg);
    }
}

static void ui_knobs(uint16_t *fb, const char *n1, int v1, const char *n2, int v2, const char *n3, int v3, const char *n4, int v4)
{
    const char *n[4] = {n1, n2, n3, n4};
    const int v[4] = {v1, v2, v3, v4};
    int i;
    for (i = 0; i < 4; i++) {
        int x = 3 + i * 59;
        ui_rect(fb, x, 196, 57, 16, C_PANEL);
        ui_text_c(fb, x + 28, 200, 1, C_MID, n[i]);
        ui_recess(fb, x, 213, 57, 25);
        ui_num7(fb, x + 7, 216, 12, 19, 3, 3, v[i], 3);
    }
}

static void ui_home(uint16_t *fb, const mt_app_t *a)
{
    char b[8];
    const mt_patch_t *p = &a->syn.bank.p[a->syn.live_prog];
    ui_header(fb, a, "PROGRAM");
    ui_recess(fb, 6, 26, 118, 76);
    ui_num7(fb, 15, 32, 44, 64, 8, 6, a->syn.live_prog, 2);
    ui_led(fb, 138, 31, p->chorus);   ui_text(fb, 150, 24, 2, p->chorus ? C_WHITE : C_DIM, "CHORUS");
    ui_led(fb, 138, 49, p->unison);   ui_text(fb, 150, 42, 2, p->unison ? C_WHITE : C_DIM, "UNISON");
    ui_led(fb, 138, 67, a->seq.metro); ui_text(fb, 150, 60, 2, a->seq.metro ? C_WHITE : C_DIM, "METRO");
    b[0] = a->octave < 0 ? '-' : '+'; b[1] = (char)('0' + (a->octave < 0 ? -a->octave : a->octave)); b[2] = 0;
    ui_text(fb, 132, 84, 2, C_DIM, "OCT");
    ui_text(fb, 174, 84, 2, a->octave ? C_WHITE : C_MID, b);
    { const char *nm = a->syn.bank.name[a->syn.live_prog]; int n = (int)strlen(nm);
      ui_text(fb, 6, 108, n <= 19 ? 2 : 1, C_WHITE, nm); }
    ui_text(fb, 6, 130, 1, C_DIM, "SEQ");
    ui_seqs(fb, a, 126);
    ui_text(fb, 178, 126, 2, C_DIM, "AC");
    ui_text(fb, 202, 126, 2, C_MID, UI_AC[a->seq.ac]);
    ui_tracks(fb, a, 146);
    ui_knobs(fb, "CUTOFF", p->cutoff, "RESONANCE", p->res, "FILT ENV", p->f_env, "RELEASE", p->a_r);
    ui_msg(fb, a);
}

static const char *const UI_GROUP[4] = {"A OSCILLATOR", "B LFO / ENV", "C FILTER", "D VEL / AMP"};

static void ui_edit(uint16_t *fb, const mt_app_t *a)
{
    int i;
    char b[8];
    const uint8_t *f = (const uint8_t *)&a->syn.bank.p[a->syn.live_prog];
    ui_header(fb, a, "PARAM");
    ui_recess(fb, 6, 24, 136, 54);
    ui_num7(fb, 18, 29, 30, 44, 5, 6, f[a->row * 10u + a->col], 3);
    for (i = 0; i < 4; i++) {
        ui_led(fb, 152, 31 + i * 13, a->row == i);
        ui_text(fb, 162, 28 + i * 13, 1, a->row == i ? C_WHITE : C_DIM, UI_GROUP[i]);
    }
    ui_int(b, a->syn.live_prog, 2);
    ui_text(fb, 6, 82, 1, C_DIM, "PROGRAM");
    ui_text(fb, 56, 82, 1, C_WHITE, b);
    ui_text(fb, 74, 82, 1, C_MID, a->syn.bank.name[a->syn.live_prog]);
    for (i = 0; i < 10; i++) {
        int x = 3 + (i / 5) * 119, y = 94 + (i % 5) * 24, sel = a->col == i;
        uint32_t idx = a->row * 10u + (uint32_t)i;
        if (sel) ui_key(fb, x, y, 116, 22, 0); else { ui_rect(fb, x, y, 116, 22, C_PANEL); ui_rect(fb, x, y, 3, 22, C_PURP); }
        b[0] = (char)('A' + a->row); b[1] = (char)('0' + i); b[2] = 0;
        ui_text(fb, x + 7, y + 7, 1, sel ? C_INK : C_DIM, b);
        ui_text(fb, x + 26, y + 4, 2, sel ? C_INK : C_MID, UI_PNAME[idx]);
        ui_int(b, f[idx], f[idx] > 99 ? 3 : 2);
        ui_text_r(fb, x + 112, y + 4, 2, sel ? C_INK : C_RED, b);
    }
    ui_msg(fb, a);
}

static void ui_seq(uint16_t *fb, const mt_app_t *a)
{
    int i;
    char b[24], c[8];
    const mts_t *q = &a->seq;
    ui_header(fb, a, "SEQ");
    for (i = 0; i < 4; i++) {
        int x = 6 + i * 58, sel = q->cur == i;
        if (sel) ui_key(fb, x, 26, 54, 46, 0); else ui_rect(fb, x, 26, 54, 46, C_PANEL);
        b[0] = (char)('A' + i); b[1] = 0;
        ui_text(fb, x + 5, 31, 3, sel ? C_INK : C_WHITE, b);
        c[0] = 'N'; ui_int(c + 1, (int)mts_count(q, (uint32_t)i), 4);
        ui_text_r(fb, x + 50, 32, 1, sel ? C_INK : C_MID, c);
        c[0] = 'Q'; ui_int(c + 1, (int)(q->seq[i].len / MTS_PPQ), 3);
        ui_text_r(fb, x + 50, 44, 1, sel ? C_INK : C_MID, c);
        c[0] = 'B'; ui_int(c + 1, q->seq[i].bpm, 3);
        ui_text_r(fb, x + 50, 56, 1, sel ? C_INK : C_DIM, c);
    }
    ui_text(fb, 6, 77, 1, C_DIM, "N NOTES  Q QUARTERS  B BPM");
    ui_tracks(fb, a, 90);
    ui_rect(fb, 6, 138, 228, 8, C_PANEL);
    ui_rect(fb, 6, 138, (int)(q->used * 228u / MTS_MAXNOTES), 8, C_RED);
    ui_int(c, q->used, 4);
    ui_text(fb, 6, 150, 1, C_DIM, "MEMORY");
    ui_text_r(fb, 200, 150, 1, C_WHITE, c);
    ui_text_r(fb, 234, 150, 1, C_DIM, "/1600");
    ui_text(fb, 6, 166, 2, C_DIM, "AC");
    ui_text(fb, 36, 166, 2, C_WHITE, UI_AC[q->ac]);
    ui_text(fb, 110, 166, 2, C_DIM, "APPEND");
    b[0] = (char)('A' + a->append_to); b[1] = 0;
    ui_text(fb, 190, 166, 2, C_WHITE, b);
    ui_int(c, a->sel_track + 1, 1);
    ui_text(fb, 6, 188, 2, C_DIM, "TRACK");
    ui_text(fb, 76, 188, 2, C_WHITE, c);
    ui_int(c, q->seq[q->cur].prog[a->sel_track], 2);
    ui_text(fb, 110, 188, 2, C_DIM, "PROG");
    ui_text(fb, 168, 188, 2, C_WHITE, c);
    ui_text(fb, 6, 206, 1, C_MID, a->syn.bank.name[q->seq[q->cur].prog[a->sel_track]]);
    ui_msg(fb, a);
}

static void ui_glo(uint16_t *fb, const mt_app_t *a)
{
    int i;
    static const char *const DIV[6] = {"OFF", "1/16", "1/8", "1/8.", "1/4", "1/4."};
    ui_header(fb, a, a->glo_pg ? "DELAY" : "CHORUS");
    for (i = 0; i < (a->glo_pg ? 3 : 2); i++) {
        int v, y = 34 + i * 54, max = 15;
        const char *name;
        if (a->glo_pg) {
            v = i == 0 ? a->syn.dly_div : i == 1 ? a->syn.dly_fb : a->syn.dly_lvl;
            max = i == 0 ? 5 : 15;
            name = i == 0 ? "TIME" : i == 1 ? "FEEDBK" : "LEVEL";
        } else {
            v = i ? a->syn.ch_rate : a->syn.ch_depth;
            name = i ? "RATE" : "DEPTH";
        }
        ui_text(fb, 8, y, 2, C_MID, name);
        ui_recess(fb, 150, y - 4, 84, 25);
        if (a->glo_pg && i == 0)
            ui_text_c(fb, 192, y + 1, 2, C_AMB, DIV[v]);
        else
            ui_num7(fb, 160, y - 1, 12, 19, 3, 5, v, 2);
        ui_rect(fb, 8, y + 24, 224, 8, C_PANEL);
        ui_rect(fb, 8, y + 24, v * 224 / max, 8, C_RED);
    }
    ui_text(fb, 8, 198, 1, C_DIM, a->glo_pg ? "GLO AGAIN: CHORUS" : "GLO AGAIN: DELAY");
    ui_text(fb, 8, 210, 1, C_DIM, "FM-MULTITRACK FOR THE FM-1");
    ui_msg(fb, a);
}

static void ui_save(uint16_t *fb, const mt_app_t *a)
{
    int i;
    char b[16];
    ui_header(fb, a, "SAVE");
    for (i = 0; i < MT_NSLOT; i++) {
        int x = 6 + (i & 3) * 58, y = 30 + (i >> 2) * 56, used = (a->slot_used >> i) & 1, sel = i == a->save_slot;
        ui_rect(fb, x, y, 54, 50, sel ? C_RED : C_PANEL);
        ui_rect(fb, x + 2, y + 2, 50, 46, C_BG);
        ui_text_c(fb, x + 27, y + 6, 3, sel ? C_WHITE : C_MID, (b[0] = (char)('1' + i), b[1] = 0, b));
        if (used) {
            ui_int(b, a->slot_notes[i], 4);
            ui_text_c(fb, x + 27, y + 32, 1, C_AMB, b);
            ui_text_c(fb, x + 27, y + 40, 1, C_DIM, "NOTES");
        } else
            ui_text_c(fb, x + 27, y + 36, 1, C_DIM, "EMPTY");
    }
    ui_text(fb, 8, 148, 2, C_MID, "MIDI CH");
    if (a->cfg_midi_ch) { ui_int(b, a->cfg_midi_ch, 2); ui_text_r(fb, 232, 148, 2, C_WHITE, b); }
    else ui_text_r(fb, 232, 148, 2, C_WHITE, "OMNI");
    ui_text(fb, 8, 172, 2, C_MID, "SYNC");
    ui_text_r(fb, 232, 172, 2, C_WHITE, a->cfg_sync ? "INTERNAL" : "AUTO");
    ui_text(fb, 8, 190, 1, C_DIM, "KEYS 1-8 SLOT   SAVE WRITE   OCT+ LOAD");
    ui_text(fb, 8, 200, 1, C_DIM, UI_KN3 " MIDI CH   " UI_KN4 " SYNC   HOME EXIT");
    ui_msg(fb, a);
}

#ifdef MT_DRUMS
static void ui_notename(char *b, int n)
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const char *p = N[n % 12];
    int i = 0;
    while (*p) b[i++] = *p++;
    b[i++] = n < 12 ? '-' : (char)('0' + n / 12 - 1);
    b[i] = 0;
}

static void ui_step(uint16_t *fb, const mt_app_t *a)
{
    static const char *const DN[ST_ND] = {"BASS", "SNARE", "TOM 1", "TOM 2", "OPEN HH", "CLOSED", "CRASH", "CLAPS"};
    const st_t *t = &a->step;
    const st_pat_t *p = &t->pat[t->cur];
    char b[16];
    uint32_t r, c, head = t->run ? t->tick / ST_STEP_TICKS : 0xFFFFu;
    ui_rect(fb, 0, 0, UI_W, 20, C_PANEL);
    ui_text(fb, 6, 3, 2, C_WHITE, "STEP");
    ui_int(b, t->cur + 1, 1);
    ui_text(fb, 78, 3, 2, C_AMB, b);
    ui_text(fb, 100, 3, 2, t->run ? C_WHITE : C_DIM, t->run ? "RUN" : "STOP");
    ui_int(b, a->seq.seq[a->seq.cur].bpm, 3);
    ui_text_r(fb, 234, 3, 2, C_WHITE, b);
    for (r = 0; r < ST_NT; r++) {                        /* every track, this page's 16 steps */
        int y = 26 + (int)r * 9;
        for (c = 0; c < 16u; c++) {
            uint32_t st = t->page * 16u + c;
            int on = st < p->pages * 16u && (r < ST_NS ? p->s[r][st].vel : p->dv[r - ST_NS][st]) != 0;
            uint16_t col = st >= p->pages * 16u ? C_BG : on ? (r < ST_NS ? C_AMB : C_RED) : (c & 4u ? C_PANEL : RGB(30, 30, 36));
            if (p->mute >> r & 1u && on) col = C_DIM;
            if (st == head) col = on ? C_WHITE : C_DIM;
            ui_rect(fb, 22 + (int)c * 13, y, 12, 8, col);
        }
        ui_text(fb, 4, y, 1, r == t->trk ? C_WHITE : C_DIM, (b[0] = r < ST_NS ? 'S' : 'D', b[1] = (char)('1' + (r < ST_NS ? r : r - ST_NS)), b[2] = 0, b));
    }
    {   /* the cursor */
        int x = 22 + (int)(t->sel - t->page * 16u) * 13, y = 26 + (int)t->trk * 9;
        if (t->sel / 16u == t->page) {
            ui_rect(fb, x - 1, y - 1, 14, 1, C_WHITE); ui_rect(fb, x - 1, y + 8, 14, 1, C_WHITE);
            ui_rect(fb, x - 1, y - 1, 1, 10, C_WHITE); ui_rect(fb, x + 12, y - 1, 1, 10, C_WHITE);
        }
    }
    ui_text(fb, 4, 156, 1, C_MID, t->trk < ST_NS ? "SYNTH" : DN[t->trk - ST_NS]);
    if (t->trk < ST_NS) {
        ui_int(b, p->prog[t->trk], 2);
        ui_text(fb, 44, 156, 1, C_AMB, b);
    }
    ui_int(b, t->page + 1, 1); ui_text(fb, 100, 156, 1, C_MID, "PAGE"); ui_text(fb, 130, 156, 1, C_WHITE, b);
    ui_text(fb, 142, 156, 1, C_MID, "OF"); ui_int(b, p->pages, 1); ui_text(fb, 160, 156, 1, C_WHITE, b);
    ui_int(b, p->pages * 16, 2); ui_text(fb, 184, 156, 1, C_MID, "LEN"); ui_text(fb, 208, 156, 1, C_WHITE, b);
    if (p->mute >> t->trk & 1u) ui_text(fb, 150, 168, 1, C_RED, "MUTED");
    ui_int(b, t->sel + 1, 2);
    ui_text(fb, 4, 168, 1, C_MID, "STEP"); ui_text(fb, 34, 168, 1, C_WHITE, b);
    if (t->trk < ST_NS) {
        const st_step_t *s = &p->s[t->trk][t->sel];
        ui_notename(b, s->note);
        ui_text(fb, 60, 168, 1, s->vel ? C_AMB : C_DIM, b);
        ui_int(b, s->vel, 3); ui_text(fb, 90, 168, 1, C_MID, "V"); ui_text(fb, 98, 168, 1, C_WHITE, b);
        ui_int(b, s->gate, 2); ui_text(fb, 124, 168, 1, C_MID, "G"); ui_text(fb, 132, 168, 1, C_WHITE, b);
    } else {
        ui_int(b, p->dv[t->trk - ST_NS][t->sel], 3);
        ui_text(fb, 60, 168, 1, C_MID, "V"); ui_text(fb, 68, 168, 1, C_WHITE, b);
    }
    ui_text(fb, 4, 184, 1, C_DIM, "PADS STEPS  ALGO TRACK  PRESETS PROG");
    ui_text(fb, 4, 194, 1, C_DIM, UI_K1 " LEN " UI_K2 " NOTE " UI_K3 " VEL " UI_K4 " GATE  SCL PAGE");
    ui_text(fb, 4, 204, 1, C_DIM, "OCT PATTERN  LFO MUTE  REC+PLAY CLEAR");
    ui_text(fb, 4, 214, 1, C_DIM, "KEYS ENTER NOTES  RIGHT EXIT");
    ui_msg(fb, a);
}
#endif

#ifdef MT_DRUMS
static void ui_drum(uint16_t *fb, const mt_app_t *a)
{
    static const char *const N[MD_NI] = {"BASS", "SNARE", "TOM 1", "TOM 2", "OPEN HH", "CLOSED", "CRASH", "CLAPS"};
    static const char PN[3] = {'L', 'C', 'R'};
    const md_t *d = &a->drum;
    char b[16];
    int i;
    ui_rect(fb, 0, 0, UI_W, 20, C_PANEL);
    ui_text(fb, 6, 3, 2, C_WHITE, "TOM");
    ui_int(b, d->cur, 2);
    ui_text(fb, 62, 3, 2, C_AMB, b);
    ui_text(fb, 100, 3, 2, d->mode == MD_REC ? C_RED : d->mode == MD_PLAY ? C_WHITE : C_DIM, d->mode == MD_REC ? "REC" : d->mode == MD_PLAY ? "PLAY" : "STOP");
    ui_int(b, a->seq.seq[a->seq.cur].bpm, 3);
    ui_text_r(fb, 234, 3, 2, C_WHITE, b);
    ui_text(fb, 8, 28, 1, C_MID, "BARS");
    ui_int(b, d->bars[d->cur], 1);
    ui_text(fb, 40, 28, 1, C_WHITE, b);
    ui_text(fb, 66, 28, 1, C_MID, "CORRECT");
    ui_text(fb, 126, 28, 1, C_WHITE, "1/");
    ui_int(b, MD_AC[d->ac], 2);
    ui_text(fb, 138, 28, 1, C_WHITE, b);
    ui_text(fb, 170, 28, 1, d->erase ? C_RED : C_DIM, "ERASE");
    ui_text(fb, 206, 28, 1, d->improv ? C_AMB : C_DIM, "IMP");
    ui_text(fb, 8, 44, 1, C_DIM, "SOUND");
    ui_text(fb, 120, 44, 1, C_DIM, "TUNE");
    ui_text(fb, 168, 44, 1, C_DIM, "VOL");
    ui_text(fb, 208, 44, 1, C_DIM, "PAN");
    for (i = 0; i < MD_NI; i++) {
        int y = 58 + i * 15;
        uint16_t c = i == d->sel ? C_WHITE : C_MID;
        if (i == d->sel) ui_rect(fb, 4, y - 3, 232, 13, C_PANEL);
        ui_text(fb, 8, y, 1, c, N[i]);
        ui_int(b, d->tune[i], 2);
        ui_text(fb, 120, y, 1, c, b);
        ui_int(b, d->vol[i], 1);
        ui_text(fb, 172, y, 1, c, b);
        b[0] = PN[d->pan[i]]; b[1] = 0;
        ui_text(fb, 212, y, 1, c, b);
    }
    ui_text(fb, 8, 184, 1, C_DIM, "PADS TOP FWD  BOTTOM REV   LEFT EXIT");
    ui_text(fb, 8, 194, 1, C_DIM, UI_K1 " PAT " UI_K2 " CORR " UI_K3 " TUNE " UI_K4 " VOL");
    ui_text(fb, 8, 204, 1, C_DIM, "ALGO PAN PRESETS BARS  OCT PATTERN");
    ui_text(fb, 8, 214, 1, C_DIM, "LFO ERASE FX IMPROV ARP METRO");
    ui_msg(fb, a);
}
#endif

static void ui_draw(const mt_app_t *a, uint16_t *fb)
{
    ui_rect(fb, 0, 0, UI_W, UI_H, C_BG);
    switch (a->page) {
    case MT_PG_EDIT: ui_edit(fb, a); break;
    case MT_PG_SEQ: ui_seq(fb, a); break;
    case MT_PG_GLO: ui_glo(fb, a); break;
    case MT_PG_SAVE: ui_save(fb, a); break;
#ifdef MT_DRUMS
    case MT_PG_DRUM: ui_drum(fb, a); break;
    case MT_PG_STEP: ui_step(fb, a); break;
#endif
    default: ui_home(fb, a); break;
    }
}
#endif
