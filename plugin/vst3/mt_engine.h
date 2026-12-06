/* SPDX-License-Identifier: GPL-3.0-only */
/* C interface to the Multi-Trak voice engine for plug-in wrappers (VST3). Renders at the host's rate (linear resampling from 44.1 kHz). */
#ifndef MT_ENGINE_H
#define MT_ENGINE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct mt_engine mt_engine;
#define MTE_NPROG 100
#define MTE_NFIELD 41                    /* A0..D9 and chorus */
mt_engine *mte_create(void);
void mte_destroy(mt_engine *e);
void mte_set_rate(mt_engine *e, double sample_rate);
int mte_field_max(int field);            /* 0..MTE_NFIELD-1 */
const char *mte_field_name(int field);
const char *mte_prog_name(int prog);
int mte_prog_field(int prog, int field); /* factory value */
void mte_load_prog(mt_engine *e, int prog);               /* the factory programme becomes the working patch */
void mte_set_field(mt_engine *e, int field, int value);   /* edit the working patch */
int mte_get_field(const mt_engine *e, int field);
void mte_set_chorus(mt_engine *e, int depth, int rate);   /* 0..15 each */
void mte_note_on(mt_engine *e, int key, int vel);
void mte_note_off(mt_engine *e, int key);
void mte_all_off(mt_engine *e);
void mte_bend(mt_engine *e, int sixteenths_of_a_semitone);
void mte_render(mt_engine *e, float *l, float *r, uint32_t n);   /* overwrites */
#ifdef __cplusplus
}
#endif
#endif
