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
 * All little-endian. mtsv_unpack checks everything before it touches the app, so a damaged song changes nothing. */
#ifndef MT_SAVE_C
#define MT_SAVE_C
#define MTSV_MAGIC 0x314B544Du
#define MTSV_HDR 12u
#define MTSV_SEQ 13u
#define MTSV_GLO 3u
#define MTSV_PROG (1u + 41u)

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

/* the song as bytes; the length, or 0 when it does not fit in max */
static uint32_t mtsv_pack(const mt_app_t *a, uint8_t *b, uint32_t max)
{
    const mts_t *q = &a->seq;
    uint32_t i, k, w, nch = mtsv_changed(a), nn = 0;
    for (i = 0; i < MTS_MAXNOTES; i++)
        nn += mts_used(&q->n[i]);
    w = MTSV_HDR + MTS_NSEQ * MTSV_SEQ + MTSV_GLO + nch * MTSV_PROG + nn * 8u;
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
    return w;
}

/* 0: applied (sequencer stopped, sound off). Otherwise the app is untouched */
static int mtsv_unpack(mt_app_t *a, const uint8_t *b, uint32_t n)
{
    uint32_t i, k, w, nch, nn;
    if (n < MTSV_HDR + MTS_NSEQ * MTSV_SEQ + MTSV_GLO || mtsv_r32(b) != MTSV_MAGIC)
        return -1;
    nch = b[7]; nn = mtsv_r16(b + 8);
    if (nch > MT_NPROG || nn > MTS_MAXNOTES || b[4] >= MTS_NSEQ || b[5] > MTS_AC_HI ||
        n != MTSV_HDR + MTS_NSEQ * MTSV_SEQ + MTSV_GLO + nch * MTSV_PROG + nn * 8u)
        return -1;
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
    return 0;
}
#endif
