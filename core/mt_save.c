/* SPDX-License-Identifier: GPL-3.0-only */
/* A saved song: the programmes that differ from the factory bank, the four sequences with their notes, the sequencer
 * and chorus settings. Pure data in and out (no flash here): the platform stores the bytes. Include after mt_ctl.c.
 *
 *   header   u32 magic "MTK1", u8 current sequence, u8 autocorrect, u8 metronome, u8 changed programmes,
 *            u16 notes, u16 0
 *   seqs     4 x { u32 length, u16 bpm, u8 programme[6], u8 mix }                      (13 bytes each)
 *   globals  u8 chorus rate, u8 chorus depth, u8 keyboard programme
 *   changed  n x { u8 index, 41 programme values }
 *   notes    n x { u16 on, u16 off, u8 note, u8 velocity, u8 meta, u8 0 }              (8 bytes each)
 *   ext      (drum and step builds, after the notes) u32 magic "MTX1", then the TOM's patterns and the step patterns:
 *            see mtsv_ext_pack. A song without it loads with both empty.
 * All little-endian. mtsv_unpack checks everything before it touches the app, so a damaged song changes nothing. */
#ifndef MT_SAVE_C
#define MT_SAVE_C
#define MTSV_MAGIC 0x314B544Du
#define MTSV_HDR 12u
#define MTSV_SEQ 13u
#define MTSV_GLO 3u
#define MTSV_PROG (1u + 41u)
#define MTSV_XMAGIC 0x3158544Du                     /* "MTX1" */

static void mtsv_w16(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void mtsv_w32(uint8_t *b, uint32_t v) { mtsv_w16(b, v); mtsv_w16(b + 2, v >> 16); }
static uint32_t mtsv_r16(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8; }
static uint32_t mtsv_r32(const uint8_t *b) { return mtsv_r16(b) | mtsv_r16(b + 2) << 16; }

static const mt_patch_t *mtsv_factory(uint32_t i) { return i < MT_NFACT ? &MT_FACT[i] : &MT_INIT; }

/* the programmes and notes in use: sizes for the summary and the buffer */
static uint32_t mtsv_changed(const mt_app_t *a)
{
    uint32_t i, n = 0;
    for (i = 0; i < MT_NPROG; i++)
        n += memcmp(&a->syn.bank.p[i], mtsv_factory(i), sizeof(mt_patch_t)) != 0;
    return n;
}


#ifdef MT_DRUMS
/* The extension: the drum machine and the step sequencer.
 *   u32 "MTX1"; u8 drum pattern, error correct, metronome, 0; u8 bars[MD_NPAT]; u8 tune[8], vol[8], pan[8];
 *   u16 n, n x { u16 tick, u8 pattern, u8 tune|vol<<5, u8 flags }                               (the drum events, 5 bytes)
 *   u8 step pattern, then 8 x { u8 pages, u16 mute, u8 programme[6], u16 ns, ns x { u8 track, step, note, vel, gate },
 *                               u16 nd, nd x { u8 lane, step, vel } } */
#define MTSV_XHDR (4u + 4u + MD_NPAT + 24u + 2u + 1u)
static uint32_t mtsv_ext_size(const mt_app_t *a)
{
    uint32_t w = MTSV_XHDR + a->drum.used * 5u, p, i, k;
    for (p = 0; p < ST_NPAT; p++) {
        const st_pat_t *q = &a->step.pat[p];
        w += 1u + 2u + ST_NS + 2u + 2u;
        for (i = 0; i < ST_NS; i++)
            for (k = 0; k < ST_MAXSTEP; k++) w += q->s[i][k].vel ? 5u : 0u;
        for (i = 0; i < ST_ND; i++)
            for (k = 0; k < ST_MAXSTEP; k++) w += q->dv[i][k] ? 3u : 0u;
    }
    return w;
}

static uint32_t mtsv_ext_pack(const mt_app_t *a, uint8_t *b)
{
    const md_t *d = &a->drum;
    uint32_t w = 0, i, k, p, c;
    mtsv_w32(b, MTSV_XMAGIC); w = 4;
    b[w++] = d->cur; b[w++] = d->ac; b[w++] = d->metro; b[w++] = 0;
    for (i = 0; i < MD_NPAT; i++) b[w++] = d->bars[i];
    for (i = 0; i < MD_NI; i++) b[w++] = d->tune[i];
    for (i = 0; i < MD_NI; i++) b[w++] = d->vol[i];
    for (i = 0; i < MD_NI; i++) b[w++] = d->pan[i];
    mtsv_w16(b + w, d->used); w += 2;
    for (i = 0; i < d->used; i++) {
        mtsv_w16(b + w, d->ev[i].tick); b[w + 2] = d->ev[i].pat; b[w + 3] = d->ev[i].tv; b[w + 4] = d->ev[i].flags;
        w += 5;
    }
    b[w++] = a->step.cur;
    for (p = 0; p < ST_NPAT; p++) {
        const st_pat_t *q = &a->step.pat[p];
        b[w++] = q->pages; mtsv_w16(b + w, q->mute); w += 2;
        for (i = 0; i < ST_NS; i++) b[w++] = q->prog[i];
        for (c = 0, i = 0; i < ST_NS; i++) for (k = 0; k < ST_MAXSTEP; k++) c += q->s[i][k].vel != 0;
        mtsv_w16(b + w, c); w += 2;
        for (i = 0; i < ST_NS; i++)
            for (k = 0; k < ST_MAXSTEP; k++)
                if (q->s[i][k].vel) { b[w++] = (uint8_t)i; b[w++] = (uint8_t)k; b[w++] = q->s[i][k].note; b[w++] = q->s[i][k].vel; b[w++] = q->s[i][k].gate; }
        for (c = 0, i = 0; i < ST_ND; i++) for (k = 0; k < ST_MAXSTEP; k++) c += q->dv[i][k] != 0;
        mtsv_w16(b + w, c); w += 2;
        for (i = 0; i < ST_ND; i++)
            for (k = 0; k < ST_MAXSTEP; k++)
                if (q->dv[i][k]) { b[w++] = (uint8_t)i; b[w++] = (uint8_t)k; b[w++] = q->dv[i][k]; }
    }
    return w;
}

/* a bounded reader: every read checks, so a damaged song cannot run off the end */
typedef struct { const uint8_t *b; uint32_t n, w; int bad; } mtsv_rd_t;
static uint32_t mtsv_rb(mtsv_rd_t *r) { if (r->w >= r->n) { r->bad = 1; return 0; } return r->b[r->w++]; }
static uint32_t mtsv_rw(mtsv_rd_t *r) { uint32_t l = mtsv_rb(r); return l | mtsv_rb(r) << 8; }

/* walks the extension; with a != 0 applies it (after a first pass with a == 0 said it is sound). 0 when valid */
static int mtsv_ext_read(mt_app_t *a, const uint8_t *b, uint32_t n)
{
    mtsv_rd_t r = {b, n, 0, 0};
    uint32_t i, k, p, c, cur, ne, pages;
    md_t *d = a ? &a->drum : 0;
    st_t *t = a ? &a->step : 0;
    uint8_t bars[MD_NPAT];
    if (n < 4u || mtsv_r32(b) != MTSV_XMAGIC) return -1;
    r.w = 4;
    cur = mtsv_rb(&r); c = mtsv_rb(&r); k = mtsv_rb(&r); mtsv_rb(&r);
    if (cur > MD_NPAT - 2u || c >= MD_NAC || k > 1u) return -1;
    if (d) { d->cur = (uint8_t)cur; d->ac = (uint8_t)c; d->metro = (uint8_t)k; d->pos = 0; d->mode = MD_STOP; d->click = 0; d->erase = d->improv = 0; memset(d->ch, 0, sizeof d->ch); }
    for (i = 0; i < MD_NPAT; i++) { bars[i] = (uint8_t)mtsv_rb(&r); if (bars[i] < 1u || bars[i] > MD_MAXBARS) return -1; if (d) d->bars[i] = bars[i]; }
    for (i = 0; i < MD_NI; i++) { k = mtsv_rb(&r); if (k > 31u) return -1; if (d) d->tune[i] = (uint8_t)k; }
    for (i = 0; i < MD_NI; i++) { k = mtsv_rb(&r); if (k > 7u) return -1; if (d) d->vol[i] = (uint8_t)k; }
    for (i = 0; i < MD_NI; i++) { k = mtsv_rb(&r); if (k > 2u) return -1; if (d) d->pan[i] = (uint8_t)k; }
    ne = mtsv_rw(&r);
    if (ne > MD_MAXEV) return -1;
    if (d) d->used = (uint16_t)ne;
    for (i = 0; i < ne; i++) {
        uint32_t tick = mtsv_rw(&r), pat = mtsv_rb(&r), tv = mtsv_rb(&r), fl = mtsv_rb(&r);
        if (r.bad || pat >= MD_NPAT || tick >= (uint32_t)bars[pat] * MD_BAR || (fl & 0x80u)) return -1;
        if (d) { d->ev[i].tick = (uint16_t)tick; d->ev[i].pat = (uint8_t)pat; d->ev[i].tv = (uint8_t)tv; d->ev[i].flags = (uint8_t)fl; d->ev[i].pad = 0; }
    }
    cur = mtsv_rb(&r);
    if (cur >= ST_NPAT) return -1;
    if (t) { st_init(t); t->cur = (uint8_t)cur; }
    for (p = 0; p < ST_NPAT; p++) {
        st_pat_t *q = t ? &t->pat[p] : 0;
        pages = mtsv_rb(&r);
        k = mtsv_rw(&r);
        if (pages < 1u || pages > 4u || k >> ST_NT) return -1;
        if (q) { q->pages = (uint8_t)pages; q->mute = (uint16_t)k; }
        for (i = 0; i < ST_NS; i++) { k = mtsv_rb(&r); if (k >= MT_NPROG) return -1; if (q) q->prog[i] = (uint8_t)k; }
        c = mtsv_rw(&r);
        if (c > ST_NS * ST_MAXSTEP) return -1;
        for (i = 0; i < c; i++) {
            uint32_t tr = mtsv_rb(&r), st = mtsv_rb(&r), nt = mtsv_rb(&r), vl = mtsv_rb(&r), gt = mtsv_rb(&r);
            if (r.bad || tr >= ST_NS || st >= pages * 16u || nt > 127u || vl < 1u || vl > 127u || gt < 1u || gt > 64u) return -1;
            if (q) { q->s[tr][st].note = (uint8_t)nt; q->s[tr][st].vel = (uint8_t)vl; q->s[tr][st].gate = (uint8_t)gt; }
        }
        c = mtsv_rw(&r);
        if (c > ST_ND * ST_MAXSTEP) return -1;
        for (i = 0; i < c; i++) {
            uint32_t ln = mtsv_rb(&r), st = mtsv_rb(&r), vl = mtsv_rb(&r);
            if (r.bad || ln >= ST_ND || st >= pages * 16u || vl < 1u || vl > 127u) return -1;
            if (q) q->dv[ln][st] = (uint8_t)vl;
        }
    }
    if (r.bad || r.w != n) return -1;
    if (t) { t->sel = 0; t->page = 0; t->trk = 0; }
    return 0;
}
#endif

/* the song as bytes; the length, or 0 when it does not fit in max */
static uint32_t mtsv_pack(const mt_app_t *a, uint8_t *b, uint32_t max)
{
    const mts_t *q = &a->seq;
    uint32_t i, k, w, nch = mtsv_changed(a), nn = 0;
    for (i = 0; i < MTS_MAXNOTES; i++)
        nn += mts_used(&q->n[i]);
    w = MTSV_HDR + MTS_NSEQ * MTSV_SEQ + MTSV_GLO + nch * MTSV_PROG + nn * 8u;
#ifdef MT_DRUMS
    w += mtsv_ext_size(a);
#endif
    if (w > max)
        return 0;
    mtsv_w32(b, MTSV_MAGIC);
    b[4] = q->cur; b[5] = q->ac; b[6] = q->metro; b[7] = (uint8_t)nch;
    mtsv_w16(b + 8, nn); mtsv_w16(b + 10, 0);
    w = MTSV_HDR;
    for (i = 0; i < MTS_NSEQ; i++, w += MTSV_SEQ) {
        mtsv_w32(b + w, q->seq[i].len);
        mtsv_w16(b + w + 4, q->seq[i].bpm);
        for (k = 0; k < MTS_NTRK; k++)
            b[w + 6 + k] = q->seq[i].prog[k];
        b[w + 12] = q->seq[i].mix;
    }
    b[w++] = a->syn.ch_rate; b[w++] = a->syn.ch_depth; b[w++] = a->syn.live_prog;
    for (i = 0; i < MT_NPROG; i++)
        if (memcmp(&a->syn.bank.p[i], mtsv_factory(i), sizeof(mt_patch_t))) {
            b[w++] = (uint8_t)i;
            memcpy(b + w, &a->syn.bank.p[i], sizeof(mt_patch_t));
            w += sizeof(mt_patch_t);
        }
    for (i = 0; i < MTS_MAXNOTES; i++)
        if (mts_used(&q->n[i])) {
            mtsv_w16(b + w, q->n[i].on); mtsv_w16(b + w + 2, q->n[i].off);
            b[w + 4] = q->n[i].note; b[w + 5] = q->n[i].vel; b[w + 6] = q->n[i].meta; b[w + 7] = 0;
            w += 8;
        }
#ifdef MT_DRUMS
    w += mtsv_ext_pack(a, b + w);
#endif
    return w;
}

/* 0: applied (sequencer stopped, sound off). Otherwise the app is untouched */
static int mtsv_unpack(mt_app_t *a, const uint8_t *b, uint32_t n)
{
    uint32_t i, k, w, nch, nn, base;
    if (n < MTSV_HDR + MTS_NSEQ * MTSV_SEQ + MTSV_GLO || mtsv_r32(b) != MTSV_MAGIC)
        return -1;
    nch = b[7]; nn = mtsv_r16(b + 8);
    base = MTSV_HDR + MTS_NSEQ * MTSV_SEQ + MTSV_GLO + nch * MTSV_PROG + nn * 8u;
    if (nch > MT_NPROG || nn > MTS_MAXNOTES || b[4] >= MTS_NSEQ || b[5] > MTS_AC_HI || n < base)
        return -1;
#ifdef MT_DRUMS
    if (n > base && mtsv_ext_read(0, b + base, n - base)) return -1;      /* the extension, checked before anything changes */
#else
    if (n > base && (n - base < 4u || mtsv_r32(b + base) != MTSV_XMAGIC)) return -1;
#endif
    w = MTSV_HDR;
    for (i = 0; i < MTS_NSEQ; i++, w += MTSV_SEQ)
        for (k = 0; k < MTS_NTRK; k++)
            if (b[w + 6 + k] >= MT_NPROG)
                return -1;
    if (b[w] > 15 || b[w + 1] > 15 || b[w + 2] >= MT_NPROG)
        return -1;
    w += MTSV_GLO;
    for (i = 0; i < nch; i++, w += MTSV_PROG)
        if (b[w] >= MT_NPROG)
            return -1;
    for (i = 0; i < nn; i++, w += 8u) {
        uint32_t meta = b[w + 6], on = mtsv_r16(b + w), off = mtsv_r16(b + w + 2);
        if (!(meta & 0x80u) || (meta & 7u) >= MTS_NTRK || on >= off || b[w + 4] > 127 || b[w + 5] > 127)
            return -1;
    }
    /* valid: apply */
    syn_all_off(&a->syn);
    for (i = 0; i < 128; i++)
        a->route[i] = 0;
    {
        mts_cb_t cb = a->seq.cb;
        void *ctx = a->seq.ctx;
        mts_init(&a->seq, cb, ctx);
    }
    a->seq.cur = b[4]; a->seq.ac = b[5]; a->seq.metro = b[6];
    w = MTSV_HDR;
    for (i = 0; i < MTS_NSEQ; i++, w += MTSV_SEQ) {
        a->seq.seq[i].len = mtsv_r32(b + w);
        a->seq.seq[i].bpm = (uint16_t)mtsv_r16(b + w + 4);
        for (k = 0; k < MTS_NTRK; k++)
            a->seq.seq[i].prog[k] = b[w + 6 + k];
        a->seq.seq[i].mix = b[w + 12];
    }
    a->syn.ch_rate = b[w]; a->syn.ch_depth = b[w + 1]; a->syn.live_prog = b[w + 2];
    a->syn.nheld = 0;
    w += MTSV_GLO;
    mt_bank_init(&a->syn.bank);
    for (i = 0; i < nch; i++, w += MTSV_PROG)
        memcpy(&a->syn.bank.p[b[w]], b + w + 1, sizeof(mt_patch_t));
    for (i = 0; i < nn; i++, w += 8u) {
        a->seq.n[i].on = (uint16_t)mtsv_r16(b + w); a->seq.n[i].off = (uint16_t)mtsv_r16(b + w + 2);
        a->seq.n[i].note = b[w + 4]; a->seq.n[i].vel = b[w + 5]; a->seq.n[i].meta = b[w + 6];
    }
    a->seq.used = (uint16_t)nn;
#ifdef MT_DRUMS
    md_init(&a->drum);                                 /* a song without the extension has empty patterns */
    st_init(&a->step);
    if (n > base) mtsv_ext_read(a, b + base, n - base);
#endif
    return 0;
}
#endif
