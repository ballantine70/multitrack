/* SPDX-License-Identifier: GPL-3.0-only */
/* Interactive desktop front end (SDL2): the FM-1 screen, computer keyboard as the panel, audio out.
 *   cc -O2 -std=c99 -I ext -I core -o out/mtrak host/sdl_app.c $(sdl2-config --cflags --libs) -lm
 * NOT BUILT OR RUN YET (no SDL2 where it was written): expect to fix typos.
 *  Notes: z s x d c v g b h n j m , l . ; /  (idx 0..16, F3 up) and q 2 w 3 e r 5 t 6 y 7 u i 9 o 0 p (idx 12..28)
 *  F1 FX  F2 SCL  F3 ENV  F4 LFO  F5 EDIT  F6 GLO  F7 HOME  F8 SAVE  F9 ARP  F10 SEQ  Space PLAY  Enter REC  - OCT-  = OCT+
 *  Tab: choose a knob (SELECT ALGO PRESET K1 K2 K3 K4), Up / Down arrows (shift: x5) or the mouse wheel turn it. Esc quits. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
#include "mt_seq.c"
#include "mt_ctl.c"
#include "mt_ui.c"

static mt_app_t *A;
static SDL_AudioDeviceID dev;
static int knob = MT_E_PRESET;
static const char *const KNOB_NAME[MT_NE] = {"SELECT", "ALGORITHM", "PRESETS", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
static const char LOW[] = "zsxdcvgbhnjm,l.;/", HIGH[] = "q2w3er5t6y7ui9o0p";

static void audio_cb(void *ud, Uint8 *stream, int len)
{
    int16_t *o = (int16_t *)stream;
    int n = len / 4, off, i;
    (void)ud;
    for (off = 0; off + CTL <= n; off += CTL) {
        int32_t l[CTL] = {0}, r[CTL] = {0};
        app_audio(A, l, r, CTL);
        for (i = 0; i < CTL; i++) {
            o[2 * (off + i)] = (int16_t)softclip(l[i] / 2);
            o[2 * (off + i) + 1] = (int16_t)softclip(r[i] / 2);
        }
    }
}
static void ev(int type, int id, int val)
{
    mt_ev_t e = {(uint8_t)type, (uint8_t)id, (int16_t)val};
    SDL_LockAudioDevice(dev);
    app_event(A, &e);
    SDL_UnlockAudioDevice(dev);
}
static int btn_of(SDL_Keycode k)
{
    switch (k) {
    case SDLK_F1: return MT_B_FX; case SDLK_F2: return MT_B_SCL; case SDLK_F3: return MT_B_ENV; case SDLK_F4: return MT_B_LFO;
    case SDLK_F5: return MT_B_EDIT; case SDLK_F6: return MT_B_GLO; case SDLK_F7: return MT_B_HOME; case SDLK_F8: return MT_B_SAVE;
    case SDLK_F9: return MT_B_ARP; case SDLK_F10: return MT_B_SEQ; case SDLK_SPACE: return MT_B_PLAY; case SDLK_RETURN: return MT_B_REC;
    case SDLK_MINUS: return MT_B_OCTDN; case SDLK_EQUALS: return MT_B_OCTUP;
    default: return -1;
    }
}
static int key_of(SDL_Keycode k)
{
    int i;
    for (i = 0; LOW[i]; i++) if (k == LOW[i]) return i;
    for (i = 0; HIGH[i]; i++) if (k == HIGH[i]) return 12 + i;
    return -1;
}
int main(void)
{
    SDL_Window *w; SDL_Renderer *r; SDL_Texture *t; SDL_AudioSpec want = {0}, got;
    static uint16_t fb[UI_W * UI_H];
    int run = 1;
    A = calloc(1, sizeof *A);
    app_init(A);
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    w = SDL_CreateWindow("FM-1 Multi-Trak", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 720, 720, 0);
    r = SDL_CreateRenderer(w, -1, SDL_RENDERER_PRESENTVSYNC);
    t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, UI_W, UI_H);
    want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512; want.callback = audio_cb;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
    SDL_PauseAudioDevice(dev, 0);
    while (run) {
        SDL_Event e;
        char title[64];
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = 0;
            else if (e.type == SDL_MOUSEWHEEL) ev(MT_EV_ENC, knob, e.wheel.y);
            else if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && !e.key.repeat) {
                int down = e.type == SDL_KEYDOWN, b = btn_of(e.key.keysym.sym), k = key_of(e.key.keysym.sym);
                if (down && e.key.keysym.sym == SDLK_ESCAPE) run = 0;
                else if (b >= 0) ev(MT_EV_BTN, b, down);
                else if (k >= 0) ev(MT_EV_KEY, k, down ? 100 : 0);
                else if (down && e.key.keysym.sym == SDLK_TAB) knob = (knob + 1) % MT_NE;
                else if (down && (e.key.keysym.sym == SDLK_UP || e.key.keysym.sym == SDLK_DOWN)) {
                    int s = (e.key.keysym.sym == SDLK_UP ? 1 : -1) * (e.key.keysym.mod & KMOD_SHIFT ? 5 : 1);
                    ev(MT_EV_ENC, knob, s);
                }
            } else if (e.type == SDL_KEYDOWN && e.key.repeat && (e.key.keysym.sym == SDLK_UP || e.key.keysym.sym == SDLK_DOWN))
                ev(MT_EV_ENC, knob, e.key.keysym.sym == SDLK_UP ? 1 : -1);
        }
        SDL_LockAudioDevice(dev);
        ui_draw(A, fb);
        SDL_UnlockAudioDevice(dev);
        snprintf(title, sizeof title, "FM-1 Multi-Trak  [knob: %s]", KNOB_NAME[knob]);
        SDL_SetWindowTitle(w, title);
        SDL_UpdateTexture(t, NULL, fb, UI_W * 2);
        SDL_RenderClear(r);
        SDL_RenderCopy(r, t, NULL, NULL);
        SDL_RenderPresent(r);
    }
    SDL_CloseAudioDevice(dev);
    SDL_Quit();
    return 0;
}
