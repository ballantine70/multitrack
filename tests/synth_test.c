/* Synth layer test: allocation, track voices, unison mono, chorus stereo, renders a chord to WAV.
 *   cc -O2 -std=c99 -Wall -I ext -I core -o out/synth_test tests/synth_test.c -lm */
#include <stdio.h>
#include <stdlib.h>
#include "shim.h"
#include "mt_bank.c"
#include "mt_synth.c"
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void run(mt_synth_t *s, int blocks, int32_t *l, int32_t *r)
{
    int b;
    for (b = 0; b < blocks; b++) syn_render(s, l + b * CTL, r + b * CTL, CTL);
}
static int active(mt_synth_t *s) { int i, c = 0; for (i = 0; i < SYN_NV; i++) c += s->v[i].active; return c; }
int main(void)
{
    static int32_t l[44100], r[44100];
    mt_synth_t *s = calloc(1, sizeof *s);
    int i;
    syn_init(s);
    /* six notes poly, the seventh steals one */
    s->live_prog = 1;
    for (i = 0; i < 6; i++) syn_live_on(s, 48 + i * 4, 100);
    run(s, 40, l, r);
    CHECK(active(s) == 6, "six voices (%d)", active(s));
    syn_live_on(s, 80, 100);
    CHECK(active(s) == 6, "still six after a seventh");
    {   int found = 0; for (i = 0; i < 6; i++) found += s->note[i] == 80; CHECK(found == 1, "the seventh note took a voice"); }
    syn_all_off(s);
    for (i = 0; i < 400; i++) run(s, 1, l, r);
    CHECK(active(s) == 0, "all released (%d)", active(s));

    /* a track keeps its voice and retriggers it */
    syn_seq_on(s, 2, 60, 100, 1);
    { int v = -1; for (i = 0; i < 6; i++) if (s->owner[i] == 2) v = i;
      CHECK(v >= 0, "track 3 owns a voice");
      syn_seq_off(s, 2, 60); syn_seq_on(s, 2, 64, 100, 1);
      CHECK(s->owner[v] == 2 && s->note[v] == 64, "retriggered on the same voice"); }
    syn_all_off(s); for (i = 0; i < 600; i++) run(s, 1, l, r);

    /* unison: mono on the lowest key, no retrigger when the lowest is released with others held */
    s->live_prog = 8;
    syn_live_on(s, 64, 100); syn_live_on(s, 60, 100); syn_live_on(s, 67, 100);
    { int n = 0; for (i = 0; i < 6; i++) n += s->owner[i] == SYN_LIVE && s->v[i].gate; CHECK(n == 1, "unison is one voice (%d)", n); }
    CHECK(s->note[s->unison_voice] == 60, "lowest key sounds (%d)", s->note[s->unison_voice]);
    syn_live_off(s, 60);
    CHECK(s->note[s->unison_voice] == 64 && s->v[s->unison_voice].gate, "next lowest (%d)", s->note[s->unison_voice]);
    syn_live_off(s, 64); syn_live_off(s, 67);
    CHECK(!s->v[s->unison_voice].gate, "released");
    for (i = 0; i < 600; i++) run(s, 1, l, r);

    /* chorus: a chorus programme gives different L and R, a dry one the same */
    memset(l, 0, sizeof l); memset(r, 0, sizeof r);
    s->live_prog = 2;                                          /* STRING III: chorus on */
    syn_live_on(s, 57, 100); syn_live_on(s, 64, 100);
    run(s, 100, l, r);
    { long d = 0; int pk = 0; for (i = 2000; i < 3200; i++) { d += abs(l[i] - r[i]); if (abs(l[i]) > pk) pk = abs(l[i]); }
      CHECK(d > 1000 && pk > 1000, "chorus makes the sides differ (sum diff %ld, peak %d)", d, pk); }
    syn_all_off(s); for (i = 0; i < 800; i++) run(s, 1, l, r);
    memset(l, 0, sizeof l); memset(r, 0, sizeof r);
    s->live_prog = 1;                                          /* BRASS I: dry */
    syn_live_on(s, 57, 100); run(s, 100, l, r);
    { long d = 0; for (i = 2000; i < 3200; i++) d += abs(l[i] - r[i]); CHECK(d == 0, "a dry programme is centred (%ld)", d); }
    printf(bad ? "synth_test: %d FAILED\n" : "synth_test: all ok\n", bad);
    free(s);
    return bad != 0;
}
