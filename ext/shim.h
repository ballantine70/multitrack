/* What dsp.c and felucca_engine.h expect from the host firmware, kept minimal for the Multi-Trak project. */
#ifndef MT_SHIM_H
#define MT_SHIM_H
#include <stdint.h>
#ifndef MT_FREESTANDING
#include <string.h>
#endif
#define NVOICE 8
#define NPART 4
#include "fe_tables.h"
#include "felucca_engine.h"
enum { P_ATK, P_REL, P_FTYPE, P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_COUNT };
typedef struct track { int16_t p[P_COUNT]; voice_t v[NVOICE]; } track_t;
static track_t trk[NPART];
#include "dsp.c"
#include "mt_tables.h"
#include "mt_core.c"
#endif
