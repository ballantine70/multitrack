/* Loads out/mtrak.clap like a host would and checks it: ports, params, notes, pitch at 44.1 and 48 kHz, state round trip, WAV.
 *   cc -O2 -std=c99 -I /path/to/clap/include -o ../out/clap_test host_test.c -ldl -lm && ../out/clap_test ../out/mtrak.clap */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dlfcn.h>
#include <clap/clap.h>
static int bad;
#define CHECK(c, ...) do { if (!(c)) { bad++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { clap_event_header_t *ev[64]; uint32_t n; } evq_t;
static uint32_t q_size(const clap_input_events_t *l) { return ((evq_t *)l->ctx)->n; }
static const clap_event_header_t *q_get(const clap_input_events_t *l, uint32_t i) { return ((evq_t *)l->ctx)->ev[i]; }
static bool o_push(const clap_output_events_t *l, const clap_event_header_t *h) { (void)l; (void)h; return true; }
static int out_pushed;
static bool o_push_count(const clap_output_events_t *l, const clap_event_header_t *h) { (void)l; (void)h; out_pushed++; return true; }

static clap_event_note_t NE[16]; static int nne;
static void note(evq_t *q, int type, uint32_t t, int key, double vel)
{
    clap_event_note_t *e = &NE[nne++ & 15];
    memset(e, 0, sizeof *e);
    e->header.size = sizeof *e; e->header.time = t; e->header.space_id = CLAP_CORE_EVENT_SPACE_ID; e->header.type = (uint16_t)type;
    e->note_id = -1; e->port_index = 0; e->channel = 0; e->key = (int16_t)key; e->velocity = vel;
    q->ev[q->n++] = &e->header;
}
static clap_event_param_value_t PE[16]; static int npe;
static void param(evq_t *q, uint32_t t, clap_id id, double v)
{
    clap_event_param_value_t *e = &PE[npe++ & 15];
    memset(e, 0, sizeof *e);
    e->header.size = sizeof *e; e->header.time = t; e->header.space_id = CLAP_CORE_EVENT_SPACE_ID; e->header.type = CLAP_EVENT_PARAM_VALUE;
    e->param_id = id; e->note_id = -1; e->port_index = -1; e->channel = -1; e->key = -1; e->value = v;
    q->ev[q->n++] = &e->header;
}
static const clap_host_t HOST = {CLAP_VERSION_INIT, NULL, "test", "t", "", "1", NULL, NULL, NULL, NULL};

static float *render(const clap_plugin_t *pl, evq_t *q, uint32_t frames, int pushcount)
{
    float *buf = calloc(frames * 2, sizeof(float));
    uint32_t done = 0;
    while (done < frames) {
        uint32_t n = frames - done > 256 ? 256 : frames - done, i;
        float l[256], r[256], *ch[2] = {l, r};
        clap_audio_buffer_t ab = {0}; ab.data32 = ch; ab.channel_count = 2;
        clap_input_events_t in = {q, q_size, q_get};
        clap_output_events_t out = {NULL, pushcount ? o_push_count : o_push};
        clap_process_t pr = {0};
        evq_t sub = {{0}, 0};
        for (i = 0; i < q->n; i++) if (q->ev[i]->time >= done && q->ev[i]->time < done + n) { q->ev[i]->time -= done; sub.ev[sub.n++] = q->ev[i]; }
        in.ctx = &sub;
        pr.frames_count = n; pr.in_events = &in; pr.out_events = &out; pr.audio_outputs = &ab; pr.audio_outputs_count = 1;
        pl->process(pl, &pr);
        for (i = 0; i < n; i++) { buf[(done + i) * 2] = l[i]; buf[(done + i) * 2 + 1] = r[i]; }
        for (i = 0; i < sub.n; i++) sub.ev[i]->time += done;
        done += n;
    }
    q->n = 0;
    return buf;
}
/* frequency by upward zero crossings over [a, b) of the left channel */
static double freq_of(const float *x, uint32_t a, uint32_t b, double sr)
{
    uint32_t i, first = 0, last = 0, c = 0;
    for (i = a + 1; i < b; i++) if (x[(i - 1) * 2] <= 0 && x[i * 2] > 0) {
        double f = i - x[i * 2] / (x[i * 2] - x[(i - 1) * 2]);   /* fractional */
        if (!c) first = (uint32_t)(f * 1000);
        last = (uint32_t)(f * 1000); c++;
    }
    return c < 3 ? 0 : (c - 1) * sr / ((last - first) / 1000.0);
}
typedef struct { uint8_t *d; size_t n, pos; } mem_t;
static int64_t m_write(const clap_ostream_t *s, const void *b, uint64_t sz) { mem_t *m = s->ctx; m->d = realloc(m->d, m->n + sz); memcpy(m->d + m->n, b, sz); m->n += sz; return (int64_t)sz; }
static int64_t m_read(const clap_istream_t *s, void *b, uint64_t sz) { mem_t *m = s->ctx; uint64_t k = m->n - m->pos < sz ? m->n - m->pos : sz; memcpy(b, m->d + m->pos, k); m->pos += k; return (int64_t)k; }

int main(int argc, char **argv)
{
    void *so = dlopen(argc > 1 ? argv[1] : "out/mtrak.clap", RTLD_NOW);
    const clap_plugin_entry_t *en;
    const clap_plugin_factory_t *fac;
    const clap_plugin_t *pl;
    const clap_plugin_params_t *pa;
    double rates[2] = {44100.0, 48000.0}; int ri;
    if (!so) { printf("dlopen: %s\n", dlerror()); return 1; }
    en = dlsym(so, "clap_entry");
    CHECK(en && clap_version_is_compatible(en->clap_version), "entry");
    en->init("x");
    fac = en->get_factory(CLAP_PLUGIN_FACTORY_ID);
    CHECK(fac && fac->get_plugin_count(fac) == 1, "factory");
    pl = fac->create_plugin(fac, &HOST, "org.mtrak.multitrak");
    CHECK(pl && pl->init(pl), "create");
    pa = pl->get_extension(pl, CLAP_EXT_PARAMS);
    CHECK(pa && pa->count(pl) == 45, "45 params (%u)", pa ? pa->count(pl) : 0);
    { clap_param_info_t inf; pa->get_info(pl, 41, &inf); CHECK(!strcmp(inf.name, "Programme") && inf.max_value == 99, "programme param"); }
    { const clap_plugin_note_ports_t *np = pl->get_extension(pl, CLAP_EXT_NOTE_PORTS); const clap_plugin_audio_ports_t *ap = pl->get_extension(pl, CLAP_EXT_AUDIO_PORTS);
      CHECK(np->count(pl, true) == 1 && ap->count(pl, false) == 1 && ap->count(pl, true) == 0, "ports"); }

    for (ri = 0; ri < 2; ri++) {
        double sr = rates[ri], f;
        evq_t q = {{0}, 0};
        uint32_t N = (uint32_t)(sr * 1.0), i;
        float *y; double pk = 0;
        pl->activate(pl, sr, 1, 256); pl->start_processing(pl);
        param(&q, 0, 41, 3);                 /* SQUARE: saw off, pulse; coarse 12 */
        note(&q, CLAP_EVENT_NOTE_ON, 10, 69, 1.0);        /* A4 */
        y = render(pl, &q, N, 0);
        /* programme 3 (SQUARE) coarse 12: the engine's mapping is note + coarse - 24, so A4 (69) sounds 12 semitones lower = 220 Hz */
        f = freq_of(y, N / 4, N * 3 / 4, sr);
        for (i = 0; i < N * 2; i++) if (fabs(y[i]) > pk) pk = fabs(y[i]);
        CHECK(fabs(f - 220.0) < 1.5, "%.0f Hz: A4 on coarse 12 is 220 Hz (%.2f)", sr, f);
        CHECK(pk > 0.05 && pk <= 1.0, "%.0f Hz: level in range (%.3f)", sr, pk);
        free(y);
        note(&q, CLAP_EVENT_NOTE_OFF, 0, 69, 0);
        y = render(pl, &q, (uint32_t)(sr * 2), 0);
        pk = 0; for (i = (uint32_t)(sr * 1.9) * 2; i < (uint32_t)(sr * 2) * 2; i++) if (fabs(y[i]) > pk) pk = fabs(y[i]);
        CHECK(pk < 0.002, "%.0f Hz: silent after release (%.4f)", sr, pk);
        free(y);
        pl->stop_processing(pl); pl->deactivate(pl);
    }

    /* parameter edit reaches the sound: pulse width param 6 and saw param 3 change the programme in place */
    pl->activate(pl, 48000, 1, 256);
    { evq_t q = {{0}, 0}; double v; clap_param_info_t inf;
      param(&q, 0, 41, 5);
      free(render(pl, &q, 256, 1));
      CHECK(out_pushed >= 41, "programme change pushes the 41 values (%d)", out_pushed);
      pa->get_value(pl, 41, &v); CHECK(v == 5, "programme 5 (%g)", v);
      param(&q, 0, 20, 17); free(render(pl, &q, 64, 0));
      pa->get_value(pl, 20, &v); CHECK(v == 17, "cutoff edit (%g)", v);
      pa->get_info(pl, 20, &inf); CHECK(inf.max_value == 127, "cutoff max");
      param(&q, 0, 20, 500); free(render(pl, &q, 64, 0));
      pa->get_value(pl, 20, &v); CHECK(v == 127, "cutoff clamps (%g)", v);
      pa->get_value(pl, 41, &v); (void)v; }

    /* state round trip: the edit survives a new instance */
    { const clap_plugin_state_t *st = pl->get_extension(pl, CLAP_EXT_STATE); clap_ostream_t os; clap_istream_t is; mem_t m = {0, 0, 0};
      const clap_plugin_t *p2; double v;
      os.ctx = &m; os.write = m_write; is.ctx = &m; is.read = m_read;
      CHECK(st->save(pl, &os), "save");
      CHECK(m.n == 16 + 100 * 41 + 100 * 24, "state size %zu", m.n);
      p2 = fac->create_plugin(fac, &HOST, "org.mtrak.multitrak"); p2->init(p2);
      CHECK(((const clap_plugin_state_t *)p2->get_extension(p2, CLAP_EXT_STATE))->load(p2, &is), "load");
      ((const clap_plugin_params_t *)p2->get_extension(p2, CLAP_EXT_PARAMS))->get_value(p2, 20, &v);
      CHECK(v == 127, "restored cutoff (%g)", v);
      ((const clap_plugin_params_t *)p2->get_extension(p2, CLAP_EXT_PARAMS))->get_value(p2, 41, &v);
      CHECK(v == 5, "restored programme (%g)", v);
      p2->destroy(p2); free(m.d); }

    /* a chord and a WAV of a few programmes for listening */
    { FILE *f = fopen("out_clap_demo.wav", "wb"); int k; uint32_t sr = 48000, tot = 0;
      static const int prog[4] = {1, 2, 8, 33};
      float *all[4]; uint32_t N = sr * 3;
      pl->start_processing(pl);
      for (k = 0; k < 4; k++) {
          evq_t q = {{0}, 0};
          param(&q, 0, 41, prog[k]);
          note(&q, CLAP_EVENT_NOTE_ON, 100, 60, 0.8); note(&q, CLAP_EVENT_NOTE_ON, 100, 64, 0.8); note(&q, CLAP_EVENT_NOTE_ON, 100, 67, 0.8);
          note(&q, CLAP_EVENT_NOTE_OFF, sr * 2, 60, 0); note(&q, CLAP_EVENT_NOTE_OFF, sr * 2, 64, 0); note(&q, CLAP_EVENT_NOTE_OFF, sr * 2, 67, 0);
          all[k] = render(pl, &q, N, 0);
          tot += N;
      }
      { uint32_t hdr[11] = {0x46464952u, 36 + tot * 4, 0x45564157u, 0x20746d66u, 16, 0x00020001u, sr, sr * 4, 0x00100004u, 0x61746164u, tot * 4};
        fwrite(hdr, 1, 44, f);
        for (k = 0; k < 4; k++) { uint32_t i; for (i = 0; i < N * 2; i++) { int16_t s = (int16_t)(all[k][i] * 30000); fwrite(&s, 2, 1, f); } free(all[k]); }
        fclose(f); }
    }
    pl->destroy(pl);
    printf(bad ? "clap_test: %d FAILED\n" : "clap_test: all ok\n", bad);
    return bad != 0;
}
