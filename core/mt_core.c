/* Sequential Circuits Multi-Trak voice, fixed point (no floats, no allocation).
 *
 * Included after dsp.c of Felucca-Engines (it uses softclip, osc_saw/osc_tri/osc_pulse, noise32, pitch_inc, SVF_G,
 * mulq15 and VOICE_FS) and after mt_tables.h. One voice = one CEM3394 as the Multi-Trak uses it: a single oscillator
 * (saw, triangle and pulse, mixed at full level) and noise, a 4-pole resonant low-pass, a VCA, three ADSRs and an LFO
 * that the Z-80 advances every 7 ms.
 *
 * Parameter ranges are the owner's manual's (section 7). EVERYTHING that turns a value into Hz, seconds or octaves is an
 * assumption until calibrated against a real unit: see mt_tables.h's generator and the MT_* constants below.
 */
#ifndef MT_CORE_C
#define MT_CORE_C

typedef struct {
    /* row A */ uint8_t coarse, fine, freq_lfo, saw, tri, pulse, pw, pw_mod, glide, noise;
    /* row B */ uint8_t lfo_freq, lfo_amt, lfo_tri, lfo_sq, o_env, o_inv, o_a, o_d, o_s, o_r;
    /* row C */ uint8_t cutoff, res, f_lfo, osc_mod, f_env, f_inv, f_a, f_d, f_s, f_r;
    /* row D */ uint8_t kyb, v_amp, v_filt, v_lfo, unison, vol, a_a, a_d, a_s, a_r;
    uint8_t chorus;
} mt_patch_t;

enum { MT_OFF = 0, MT_ATK, MT_DEC, MT_REL };

typedef struct {
    uint8_t active, gate, note, vel;
    uint32_t ph;                 /* oscillator phase */
    uint32_t lfo_ph;
    int32_t pitch_cur;           /* 1/16 semitone, Q8, glides to the target */
    int32_t env[3];              /* Q24: osc, filter, amp */
    uint8_t stage[3];
    int32_t s[4];                /* ladder stages */
    int32_t nst;                 /* noise state */
    int32_t left;                /* samples to the next control tick */
    /* control values at the last tick (p) and the next (n); interpolated across the tick */
    int32_t p_pitch, n_pitch;    /* 1/16 semitone */
    int32_t p_cut, n_cut;        /* cutoff index << 8 */
    int32_t p_amp, n_amp;        /* Q15 */
    int32_t p_pw, n_pw;          /* 16 bit fraction of the cycle */
    int32_t pos;                 /* samples into the tick */
    uint8_t fresh;               /* the next tick starts a note: take its values as they are */
    uint32_t uph[5];             /* UNISON: the five other oscillators' phases (the sixth is ph) */
    int32_t bend;                /* host pitch offset (bend, tune, glide) in 1/16 semitone, set by the wrapper */
} mt_voice_t;

#define MT_XB 12                 /* extra fractional bits in the ladder states (Q27) */
#define MT_OCT_Q8 3589           /* cutoff index units (<< 8) per octave: SVF_G spans 30 Hz .. 16 kHz in 127 steps */

/* the oscillator's waves mixed at full level (saw, triangle, pulse) */
static inline int32_t mt_wave(const mt_patch_t *p, uint32_t ph, uint32_t inc, uint32_t pw32)
{
    int32_t w = 0;
    if (p->saw) w += osc_saw(ph, inc);
    if (p->tri) w += osc_tri(ph);
    if (p->pulse) w += osc_pulse(ph, inc, pw32);
    return w;
}
/* UNISON: the six voices share one note; they are six free-running oscillators a few cents apart, here summed in front of one
 * filter (the filters are alike, so the sum through one is the sum of six, but for the saturation and the noise) */
static const int8_t MT_UDET[5] = {-26, -14, 8, 18, 30};     /* 1/4096 of the phase increment, about +-12 cents */

static inline int32_t mt_lfo_wave(const mt_patch_t *p, uint32_t ph)
{
    if (p->lfo_sq)
        return ph < 0x80000000u ? 32767 : -32767;
    return osc_tri(ph + 0x40000000u) ;         /* triangle, +-32768 */
}

static void mt_env_step(const mt_patch_t *p, mt_voice_t *v)
{
    const uint8_t *a[3] = {&p->o_a, &p->f_a, &p->a_a};   /* a, d, s, r are consecutive members */
    int k;
    for (k = 0; k < 3; k++) {
        uint32_t ra = MT_ENV_RATE[a[k][0]], rd = MT_ENV_RATE[a[k][1]], rr = MT_ENV_RATE[a[k][3]];
        int32_t sus = (int32_t)a[k][2] * ((1 << 24) / 15);
        int32_t e = v->env[k];
        switch (v->stage[k]) {
        case MT_ATK:
            e = a[k][0] ? e + (int32_t)ra : (1 << 24);
            if (e >= (1 << 24)) { e = 1 << 24; v->stage[k] = MT_DEC; }
            break;
        case MT_DEC:
            if (!a[k][1]) e = sus;
            else {                                       /* slope scales with the distance to the sustain level */
                int32_t drop = (int32_t)(((int64_t)rd * ((1 << 24) - sus)) >> 24);
                e = e - drop > sus ? e - drop : sus;
            }
            break;
        case MT_REL:
            e = a[k][3] ? (e - (int32_t)rr > 0 ? e - (int32_t)rr : 0) : 0;
            break;
        default: break;
        }
        v->env[k] = e;
    }
    if (v->stage[2] == MT_REL && v->env[2] == 0)
        v->active = 0;
}

static void mt_note_on(const mt_patch_t *p, mt_voice_t *v, uint32_t note, uint32_t vel)
{
    int k, was = v->active;
    v->note = (uint8_t)note; v->vel = (uint8_t)vel; v->gate = 1; v->active = 1;
    for (k = 0; k < 3; k++) v->stage[k] = MT_ATK;
    if (!was) {
        int32_t t = ((int32_t)note + (int32_t)p->coarse - 24) * 16 * 256;
        v->pitch_cur = t;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
        v->env[0] = v->env[1] = v->env[2] = 0;
        v->left = 0;                       /* compute controls at once */
        v->pos = 0;
        v->fresh = 1;
        { int j; for (j = 0; j < 5; j++) v->uph[j] = v->ph + (uint32_t)(j + 1) * 0x2AAAAAABu; }
        if (!v->nst) v->nst = 0x2545F491;
    }
}

static void mt_note_off(mt_voice_t *v)
{
    int k;
    v->gate = 0;
    for (k = 0; k < 3; k++) v->stage[k] = MT_REL;
}

/* the controls for the next tick: the Z-80's 7 ms job */
static void mt_tick(const mt_patch_t *p, mt_voice_t *v)
{
    int32_t vsc = (int32_t)v->vel * 258;                    /* Q15, 127 -> 32766 */
    int32_t eo, ef, ea, lfo, depth, amp_amt, fenv_amt, target, cut, pw, x;
    mt_env_step(p, v);
    eo = v->env[0] >> 9; ef = v->env[1] >> 9; ea = v->env[2] >> 9;   /* Q15 */
    v->lfo_ph += MT_LFO_INC[p->lfo_freq];
    lfo = mt_lfo_wave(p, v->lfo_ph);
    /* LFO depth, Q15: lfo_amt/31 + v_lfo/15 * velocity, saturated at 1.0 */
    depth = (int32_t)p->lfo_amt * 1057 + mulq15((int32_t)p->v_lfo * 2184, vsc);
    if (depth > 32767) depth = 32767;
    /* velocity is subtractive: soft strokes remove up to (peak/15) of the amount */
    amp_amt = (int32_t)p->vol * 2184;                                       /* vol/15, Q15 */
    amp_amt = mulq15(amp_amt, 32767 - mulq15((int32_t)p->v_amp * 2184, 32767 - vsc));
    fenv_amt = (int32_t)p->f_env * 2184;
    fenv_amt = mulq15(fenv_amt, 32767 - mulq15((int32_t)p->v_filt * 2184, 32767 - vsc));
    /* pitch, 1/16 semitone: key + coarse + fine + osc envelope (+-48 semitones at full) + LFO vibrato (+-1 semitone) */
    target = ((int32_t)v->note + (int32_t)p->coarse - 24) * 16 + ((int32_t)p->fine >> 1) + v->bend;
    x = (mulq15(eo, (int32_t)p->o_env * 51));
    target += p->o_inv ? -x : x;
    if (p->freq_lfo) target += mulq15(lfo, depth) >> 11;                    /* 16 units = 1 semitone */
    /* glide the key part only is overkill here: glide the whole target */
    if (p->glide) {
        int32_t step = (int32_t)MT_GLIDE_RATE[p->glide], d = target * 256 - v->pitch_cur;
        v->pitch_cur += d > step ? step : d < -step ? -step : d;
        target = v->pitch_cur >> 8;
    } else v->pitch_cur = target * 256;
    /* cutoff index << 8 */
    cut = ((int32_t)p->cutoff << 8) + ((((int32_t)v->note - 60) * 299 * (int32_t)p->kyb) >> 1);
    x = (int32_t)(((int64_t)mulq15(ef, fenv_amt) * (8 * MT_OCT_Q8)) >> 15);
    cut += p->f_inv ? -x : x;
    if (p->f_lfo) cut += mulq15(lfo, depth) * MT_OCT_Q8 >> 15;
    pw = ((int32_t)p->pw << 10);                                            /* 16 bit fraction: pw/64 */
    if (p->pw_mod) pw += mulq15(mulq15(lfo, depth), 29491) >> 0;           /* +-0.45 of the cycle at full */
    pw = clamp(pw, 1311, 64224);                                            /* 2% .. 98% */
    v->p_pitch = v->n_pitch; v->p_cut = v->n_cut; v->p_amp = v->n_amp; v->p_pw = v->n_pw;
    v->n_pitch = target; v->n_cut = cut; v->n_amp = mulq15(ea, amp_amt); v->n_pw = pw;
    if (v->fresh) {                                                         /* first tick of a note: no ramp from stale values */
        v->p_pitch = v->n_pitch; v->p_cut = v->n_cut; v->p_amp = 0; v->p_pw = v->n_pw;
        v->fresh = 0;
    }
    v->left = MT_TICK;
    v->pos = 0;
}

static inline int32_t mt_gt(int32_t cut_q8)                 /* ladder stage coefficient, Q15: g / (1 + g) */
{
    int32_t i, g;
    cut_q8 = clamp(cut_q8, 0, 127 << 8);
    i = cut_q8 >> 8;
    g = SVF_G[i];
    if (i < 127) g += ((SVF_G[i + 1] - g) * (cut_q8 & 255)) >> 8;
    return (int32_t)(((uint32_t)g << 15) / (uint32_t)(4096 + g));
}

/* tanh on a Q(15+MT_XB) value that keeps the sub-LSB part (a plain softclip on y >> 8 would zero small signals, and the filter's
 * self-oscillation grows from those): y minus the nonlinear part, which is computed in Q15 */
static inline int32_t mt_sat(int32_t y)
{
    int32_t a = y < 0 ? -y : y, r;
    if (a < (1 << (MT_XB + 13))) {                       /* |x| < 0.25: tanh x ~ x - x^3 / 3, exact for tiny signals */
        int32_t q = a >> MT_XB;                          /* Q15 */
        int32_t q3 = (((q * q) >> 15) * q) >> 15;
        r = a - (q3 / 3) * (1 << MT_XB);
    } else {                                             /* the table's own error is 1 LSB of Q15: harmless up here */
        int32_t x = clamp(a >> MT_XB, 0, 65536);
        r = a - (x - softclip(x)) * (1 << MT_XB);
    }
    return y < 0 ? -r : r;
}

/* adds n samples of the voice to out[] */
static void mt_render(const mt_patch_t *p, mt_voice_t *v, int32_t *out, uint32_t n)
{
    int32_t kq = (int32_t)(p->res > 45 ? 45 : p->res) * 381;        /* feedback, Q12: 4.0 at RES 43 (self-oscillation) */
    int32_t nm = (int32_t)p->noise * 1057;
    uint32_t i = 0;
    while (i < n && v->active) {
        uint32_t blk;
        int32_t ratio, pitch, cut, amp, pw, gt;
        if (v->left <= 0) mt_tick(p, v);
        blk = (uint32_t)v->left < 32u ? (uint32_t)v->left : 32u;
        if (blk > n - i) blk = n - i;
        ratio = (v->pos << 16) / MT_TICK;                          /* Q16 position in the tick */
        pitch = v->p_pitch + (int32_t)(((int64_t)(v->n_pitch - v->p_pitch) * ratio) >> 16);
        cut = v->p_cut + (int32_t)(((int64_t)(v->n_cut - v->p_cut) * ratio) >> 16);
        amp = v->p_amp + (int32_t)(((int64_t)(v->n_amp - v->p_amp) * ratio) >> 16);
        pw = v->p_pw + (int32_t)(((int64_t)(v->n_pw - v->p_pw) * ratio) >> 16);
        {
            uint32_t inc = pitch_inc((uint32_t)clamp(pitch, 0, 2047));
            uint32_t pw32 = (uint32_t)pw << 16;
            int32_t amp_end = v->p_amp + (int32_t)(((int64_t)(v->n_amp - v->p_amp) * (((v->pos + (int32_t)blk) << 16) / MT_TICK)) >> 16);
            int32_t damp = (amp_end - amp) / (int32_t)blk;
            uint32_t k;
            gt = mt_gt(cut);
            for (k = 0; k < blk; k++) {
                int32_t w, x, u, y, j;
                w = mt_wave(p, v->ph, inc, pw32);
                if (p->unison) {
                    for (j = 0; j < 5; j++) {
                        uint32_t ui = inc + (inc >> 12) * (uint32_t)(int32_t)MT_UDET[j];
                        w += mt_wave(p, v->uph[j], ui, pw32);
                        v->uph[j] += ui;
                    }
                    w /= 3;
                }
                if (p->osc_mod) {                                   /* oscillator triangle -> cutoff, per sample */
                    int32_t t3 = osc_tri(v->ph);
                    gt = mt_gt(cut + ((t3 * (int32_t)p->osc_mod * 228) >> 15));
                }
                {
                    uint32_t rn = noise32(&v->nst);
                    if (nm) w = mulq15(w, 32767 - nm) + mulq15((int32_t)(rn >> 17) - 16384, nm * 2);
                    w += (int32_t)(rn >> 28) - 8;                   /* thermal noise: seeds the filter's self-oscillation */
                }
                v->ph += inc;
                x = (w * 4) / 5;                                    /* 0.8: the drive into the first stage */
                /* ladder states carry MT_XB more bits than the audio: small signals must survive the stage gain and the rounding */
                {
                    /* feedback in Q23 too (sub-LSB signals must feed back): s3 * kq / 4096 in 32 bits */
                    int32_t s3 = clamp(v->s[3], -(1 << 28), 1 << 28), fb = (s3 >> 12) * kq + (((s3 & 0xFFF) * kq) >> 12);
                    u = mt_sat(x * (1 << MT_XB) - fb);
                    for (j = 0; j < 4; j++) {
                        int32_t d = mulq16(u - v->s[j], (uint32_t)(gt << 1));
                        y = v->s[j] + d;
                        v->s[j] = clamp(y + d, -(1 << 29), 1 << 29);
                        u = mt_sat(y);
                    }
                    y >>= MT_XB;
                }
                out[i + k] += mulq15(mulq15(y, amp + damp * (int32_t)k), VOICE_FS);
            }
        }
        i += blk; v->pos += (int32_t)blk; v->left -= (int32_t)blk;
    }
}

#endif
