/* api_check.c - the public interface of StringMosaic from a program (built with the module and run by tests/t_api.py):
 * the sets as a text (sets_text), the messages with their level, code and line, the missing sets file, the saved plan given back, the context that gets the message and the
 * on_oom when the memory runs out; then every name of the public headers that the tool does not call (t_nostate.py checks that the two call them all), with what
 * the header and docs/INTEGRATION.md say it gives: the units, the samples, the explanation, the hooks of the composer and the device, the renders, the signatures, the stream, the hash library.
 * Usage: api_check FOLDER (a folder where it may write a file). Exit code 0 = everything as expected. Linux only (fork, and setrlimit to make the memory run out). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include "stringmosaic.h"
#include "stringmosaic_device.h"
#include "stringmosaic_hash.h"
typedef unsigned int uint; typedef unsigned char uchar;
#define __global
#include "../src/mosaic_device.cl"          /* the decoder is C too: here it runs on the CPU */

static int bad = 0;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s\n", what); bad = 1; } else printf("OK   %s\n", what); } while (0)
typedef struct { int n, level, code, line; char first[200]; } Msgs;
static void on_msg(void *u, const MosaicMessage *m) {
    Msgs *s = (Msgs *)u;
    if (m->first && !s->n) { s->level = m->level; s->code = m->code; s->line = m->line; snprintf(s->first, sizeof s->first, "%s", m->text); }
    s->n++;
}
typedef struct { char out[400]; size_t n; } Cands;
static void on_cand(void *u, const char *s, int len) { Cands *c = (Cands *)u; if (c->n + (size_t)len + 2 < sizeof c->out) { memcpy(c->out + c->n, s, (size_t)len); c->n += (size_t)len; c->out[c->n++] = ' '; c->out[c->n] = 0; } }
static MosaicCtx *ctx(const char *text, const char *path, Msgs *m, const char *plan) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = text; o.sets_path = path; o.message = on_msg; o.message_user = m; o.saved_plan = plan;
    return mosaic_new(&o);
}
/* E21: two contexts on one thread, A made before B (B is then the context in use): when the memory runs out in a call on A, the message and the on_oom are A's. The module ends
 * the process after on_oom, so the call runs in a child, whose exit code says it: 40 = both to A */
static char oom_to;
static void tag_msg(void *u, const MosaicMessage *m) { if (m->code == MOSAIC_MSG_OUT_OF_MEMORY) oom_to = *(const char *)u; }
static void tag_oom(void *u) { _exit(oom_to == 'A' && *(const char *)u == 'A' ? 40 : 41); }
static MosaicCtx *tagged(const char *tag) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = "[a] {x}\n[@renders]\nreverse\n[candidate] cross(a)\n  where like \"%x%\"\n"; o.message = tag_msg; o.message_user = (void *)tag;
    o.on_oom = tag_oom; o.on_oom_user = (void *)tag; MosaicCtx *m = mosaic_new(&o);
    if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) exit(2);
    return m;
}
static int oom_in_a(int render) {                                    /* a text of 1 GB (only its length: the copy is not made) under a limit of 512 MB */
    pid_t p = fork(); int st = 0;
    if (!p) {
        MosaicCtx *a = tagged("A"); tagged("B"); char x[2] = "x", out[8]; struct rlimit r = { (rlim_t)512 << 20, (rlim_t)512 << 20 }; setrlimit(RLIMIT_AS, &r);
        if (render) mosaic_render(a, mosaic_render_count(a) - 1, x, 1 << 30, out, INT_MAX); else mosaic_candidate_ok(a, x, 1 << 30);
        _exit(42);
    }
    return p > 0 && waitpid(p, &st, 0) == p && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
/* a context used from inside the callbacks of another one: B is made, walked and freed while A builds (a warning) and while A walks; the memory of A stays its own, and mosaic_free takes
 * back also a composer left open */
static int inner(void) {
    Msgs m = { 0 }; Cands c = { "", 0 }; MosaicCtx *b = ctx("[b] {p, q} uppercase\n[candidate] cross(b, b) reverse\n", NULL, &m, NULL);
    int ok = b && !mosaic_build(b) && !mosaic_prepare(b, 1); if (ok) mosaic_compose_all(mosaic_composer_new(b, on_cand, NULL, &c, 0));
    mosaic_free(b); return ok && c.n == 28 * 3;                                        /* 16 concatenations and 12 reversed ones */
}
static int nested_ok = 1, nested_n;
static void nest_msg(void *u, const MosaicMessage *m) { (void)u; (void)m; nested_ok &= inner(); nested_n++; }
static void nest_cand(void *u, const char *s, int len) { nested_ok &= inner(); nested_n++; on_cand(u, s, len); }
static int nested(void) {
    MosaicOptions o; mosaic_options_init(&o); o.message = nest_msg; o.sets_text = "[e] {ab} where len > 5\n[a] {x, yy, zzz} uppercase\n[candidate] cross(a, a) reverse only\n"; Cands c = { "", 0 };
    MosaicCtx *a = mosaic_new(&o); if (!a || mosaic_build(a) || mosaic_prepare(a, 1)) return 0;
    int n = nested_n; mosaic_compose_all(mosaic_composer_new(a, nest_cand, NULL, &c, 0)); mosaic_free(a);
    printf("     (%d messages, then: %s)\n", n, c.out); return nested_ok && n > 0 && nested_n > n + 9;
}
/* ---- Y6: the lists of candidates, of prefixes and of tasks are lines in a buffer, compared as multisets ---- */
typedef struct { char s[8192]; size_t n; MosaicComposer *k; MosaicStream *st; int pieces; } Buf;
static void add(Buf *b, const char *s, int len) { if (b->n + (size_t)len + 2 < sizeof b->s) { memcpy(b->s + b->n, s, (size_t)len); b->n += (size_t)len; b->s[b->n++] = '\n'; b->s[b->n] = 0; } }
static void put(void *u, const char *s, int len) { add((Buf *)u, s, len); }
static int cmpl(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int same(const Buf *x, const Buf *y) {                     /* the same lines in any order, and at least one */
    static char a[8192], b[8192]; char *la[512], *lb[512]; int na = 0, nb = 0;
    memcpy(a, x->s, x->n + 1); memcpy(b, y->s, y->n + 1);
    for (char *t = strtok(a, "\n"); t && na < 512; t = strtok(NULL, "\n")) la[na++] = t;
    for (char *t = strtok(b, "\n"); t && nb < 512; t = strtok(NULL, "\n")) lb[nb++] = t;
    qsort(la, (size_t)na, sizeof *la, cmpl); qsort(lb, (size_t)nb, sizeof *lb, cmpl);
    int eq = na == nb && na > 0;
    for (int i = 0; i < na && eq; i++) eq = !strcmp(la[i], lb[i]);
    return eq;
}
static char explained[200];
static void put_explain(void *u, const char *s, int len) { Buf *b = (Buf *)u; add(b, s, len); if (!strcmp(s, "x-1!")) mosaic_explain(b->k, NULL, explained, sizeof explained); }
static void line_of(Buf *b, int first, const char *sep, const char *const *p, const int *l, int n) {   /* a prefix of the backbone, or a task: first|sep|piece,piece */
    char t[200]; int w = snprintf(t, sizeof t, "%d|%s|", first, sep);
    for (int i = 0; i < n && w < (int)sizeof t; i++) w += snprintf(t + w, sizeof t - (size_t)w, "%s%.*s", i ? "," : "", l ? l[i] : (int)strlen(p[i]), p[i]);
    add(b, t, w);
}
typedef struct { const char *p[16]; int l[16], n, first; char sep[8]; } Prefix;           /* the prefixes of a unit, kept to compose them again with mosaic_compose_prefix */
static Buf prefixes; static Prefix pfx[64]; static int npfx;
static void prefix(void *u, const char *const *p, const int *l, int n, const char *sep, int seplen, int first) {
    char s[8]; (void)u; snprintf(s, sizeof s, "%.*s", seplen, sep); line_of(&prefixes, first, s, p, l, n);
    if (npfx < 64 && n <= 16) { Prefix *x = &pfx[npfx++]; for (int i = 0; i < n; i++) { x->p[i] = p[i]; x->l[i] = l[i]; } x->n = n; x->first = first; snprintf(x->sep, sizeof x->sep, "%s", s); }
}
typedef struct { Buf b; const MosaicDevicePlan *p; uint32_t base, n; int foreign; } Tasks;
static int task(void *u, const uint32_t *ids, int np, uint32_t sep, int first, int run, uint32_t m) {      /* one line for each piece the device goes over */
    Tasks *t = (Tasks *)u; const char *pc[16];
    for (uint32_t k = 0; k < m; k++) {
        int mine = !t->n;
        for (int i = 0; i < np && i < 16; i++) { uint32_t id = ids[i] + (i == run ? k : 0); pc[i] = id < t->p->nstrings ? t->p->idstr[id] : "S"; mine |= id - t->base < t->n; }
        t->foreign |= !mine; line_of(&t->b, first, t->p->idstr[sep], pc, NULL, np);
    }
    return 0;
}
/* THE DECODER on the CPU: the candidates that it builds from the tasks of a unit, against those of the composer (how many, and the sum of their hashes: they come in another order) */
typedef struct { uint64_t n, sum; } Sum;
static void sum_put(void *u, const char *s, int len) { uint64_t h = 1469598103934665603ULL; for (int i = 0; i < len; i++) h = (h ^ (uint8_t)s[i]) * 1099511628211ULL; ((Sum *)u)->n++; ((Sum *)u)->sum += h ^ h >> 29; }
typedef struct { const MosaicDevicePlan *p; uint32_t *t, nt, total; } Launch;
static int dev_runs;                                                                       /* the tasks that go over more than one piece */
static int launch_task(void *u, const uint32_t *ids, int np, uint32_t sep, int first, int run, uint32_t m) {      /* each task in two parts: the second one starts at r0 > 0 */
    Launch *l = (Launch *)u; uint32_t n = (uint32_t)l->p->completions[np] * m, half = n - n / 3; if (m > 1) dev_runs++;
    for (uint32_t r0 = 0, k = half; k; r0 += k, k = r0 < n ? n - r0 : 0) {
        l->t = (uint32_t *)realloc(l->t, (l->nt + 1) * MOSAIC_DEVICE_TASK_WORDS * 4);
        mosaic_device_task(l->t + l->nt++ * MOSAIC_DEVICE_TASK_WORDS, l->total, ids, np, sep, first, run, m, r0, k); l->total += k;
    }
    return 0;
}
static Sum launched(Launch *l, const uint8_t *blob, const uint32_t *eoff) {
    Sum d = { 0, 0 }; uint8_t s[MOSAIC_DEV_BUF];
    for (uint32_t g = 0; g < l->total; g++) { uint counted, len = mosaic_dev_build(g, l->t, l->nt, blob, eoff, l->p->meta, l->p->cnt, s, &counted); if (counted == 2) sum_put(&d, (char *)s, (int)len); }
    l->nt = l->total = 0; return d;
}
static int piece_n; static uint8_t *piece_blob; static uint32_t *piece_eoff, piece_at;
static void piece_load(void *u, const char *pc) {                                          /* a piece of the streamed set, after the strings of the plan: as a program loads it on the device */
    const MosaicDevicePlan *p = (const MosaicDevicePlan *)u; uint32_t id = p->nstrings + (uint32_t)piece_n++, l = (uint32_t)strlen(pc);
    piece_eoff = (uint32_t *)realloc(piece_eoff, (id + 1) * 8); piece_blob = (uint8_t *)realloc(piece_blob, piece_at + l); memcpy(piece_blob + piece_at, pc, l);
    piece_eoff[2 * id] = piece_at; piece_eoff[2 * id + 1] = l; piece_at += l;
}
static int decoder(const char *dir, const char *text) {                                    /* 1 = the candidates of every unit */
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = text; o.base_dir = dir; MosaicCtx *m = mosaic_new(&o); if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) return 0;
    MosaicDeviceLimits lim = { MOSAIC_DEVICE_MAX_TASK_IDS, MOSAIC_DEVICE_MAX_PIECES, MOSAIC_DEV_BUF }; MosaicDevicePlan *p = mosaic_device_prepare(m, &lim); const MosaicView *v = mosaic_view(m);
    Sum c = { 0, 0 }, d, all = { 0, 0 }; Launch l = { .p = p }; int ok = !p->why[0]; long nu = v->streaming ? v->stream_nch : v->nunits; MosaicComposer *k = mosaic_composer_new(m, sum_put, NULL, &c, 0);
    for (long u = 0; u < nu && ok; u++) {
        mosaic_compose_unit(k, u); if (v->streaming) continue;
        mosaic_device_unit(m, p, u, launch_task, &l); d = launched(&l, p->blob, p->eoff); ok &= d.n == c.n && d.sum == c.sum; all.n += c.n; c = (Sum){ 0, 0 };
    }
    if (v->streaming && ok) {
        piece_n = 0; piece_at = (uint32_t)p->blobn; piece_blob = (uint8_t *)malloc(p->blobn + 1); memcpy(piece_blob, p->blob, p->blobn); piece_eoff = (uint32_t *)malloc(p->nstrings * 8 + 8);
        memcpy(piece_eoff, p->eoff, p->nstrings * 8);
        MosaicStream *st = mosaic_stream_open(m, 1); for (long u = 0; u < nu; u++) mosaic_stream_run(st, u, piece_load, p);
        mosaic_device_stream(m, p, p->nstrings, (uint32_t)piece_n, launch_task, &l); d = launched(&l, piece_blob, piece_eoff); ok = d.n == c.n && d.sum == c.sum; all = c;
        mosaic_stream_close(st); free(piece_blob); free(piece_eoff); piece_blob = NULL; piece_eoff = NULL;
    }
    ok &= all.n > 0; if (!ok) printf("     the decoder: %llu candidates, %s\n%s", (unsigned long long)all.n, p->why, text);
    free(l.t); mosaic_composer_free(k); mosaic_device_free(p); mosaic_free(m); return ok;
}
typedef struct { const MosaicDevicePlan *p; uint32_t next; long pieces, parts; int ok; } Parts;
static int part(void *u, const uint32_t *ids, int np, uint32_t sep, int first, int run, uint32_t m) {
    Parts *a = (Parts *)u; (void)sep; (void)first; a->ok &= (!a->parts || ids[run] == a->next) && m * a->p->completions[np] <= 0xFFFFFFFFu;
    a->next = ids[run] + m; a->pieces += m; a->parts++; return 0;
}
static void piece(void *u, const char *pc) { Buf *b = (Buf *)u; mosaic_compose_piece(b->k, pc, b->pieces); }
static void piece_stop(void *u, const char *pc) { (void)pc; ((Buf *)u)->pieces++; mosaic_stream_stop(((Buf *)u)->st); }
static void interface(const char *dir) {
    const char *T = "[a] {x, y}\n[b] {1, 22}\n[j] {Z}\n[candidate] cross(a, b?, floating(j?))\n  sep {\"\", -}\n  tail {\"\", \"!\"}\n[@renders]\nraw\nsha256 uppercase\nreverse\n";
    Msgs ms = { 0 }; MosaicCtx *m = ctx(T, NULL, &ms, NULL);
    if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { CHECK(0, "the sets of the interface build"); return; }
    const MosaicView *v = mosaic_view(m); static Buf all, units, again, one;
    MosaicComposer *k = mosaic_composer_new(m, put, NULL, &all, 0); mosaic_compose_all(k); mosaic_composer_free(k);
    units.k = k = mosaic_composer_new(m, put_explain, NULL, &units, 0);
    for (long u = 0; u < v->nunits; u++) mosaic_compose_unit(k, u);
    CHECK(v->nunits > 1 && same(&all, &units), "mosaic_compose_unit: the units of work give the candidates of mosaic_compose_all");
    CHECK(!strcmp(explained, "pieces: a = \"x\", b = \"1\"; separator \"-\"; tail \"!\""), "mosaic_explain in the callback: the pieces, the separator, the tail");
    long su[7]; int ns = mosaic_sample_units(m, su), inside = ns == 7;
    for (int i = 0; i < ns; i++) inside &= su[i] >= 0 && su[i] < v->nunits;
    CHECK(inside && su[0] == 0 && su[6] == v->nunits - 1, "mosaic_sample_units: 7 units of work, from the first to the last");
    /* the hooks of the composer and the device: in every unit the tasks are the prefixes of the backbone, and the floating sets around the prefixes give its candidates */
    MosaicDeviceLimits lim = { MOSAIC_DEVICE_MAX_TASK_IDS, MOSAIC_DEVICE_MAX_PIECES, 64 }; MosaicDevicePlan *p = mosaic_device_prepare(m, &lim);
    Tasks dev = { .p = p }; MosaicComposer *k2 = mosaic_composer_new(m, put, NULL, &again, 0); int tasks_ok = !p->why[0], cands_ok = 1;
    for (long u = 0; u < v->nunits; u++) {
        prefixes.n = dev.b.n = one.n = again.n = 0; npfx = 0;
        mosaic_composer_hook(k, prefix); mosaic_compose_unit(k, u); mosaic_composer_hook(k, NULL); mosaic_compose_unit(k, (units.n = 0, u));
        if (tasks_ok) { mosaic_device_unit(m, p, u, task, &dev); tasks_ok = same(&prefixes, &dev.b); }
        for (int i = 0; i < npfx; i++) mosaic_compose_prefix(k2, pfx[i].p, pfx[i].l, pfx[i].n, pfx[i].sep, (int)strlen(pfx[i].sep), pfx[i].first);
        cands_ok &= same(&units, &again);
    }
    CHECK(tasks_ok, "mosaic_device_prepare, mosaic_device_unit: the tasks of every unit are the prefixes of mosaic_composer_hook");
    CHECK(cands_ok, "mosaic_compose_prefix: the floating sets around the prefixes of a unit give its candidates");
    uint32_t t[MOSAIC_DEVICE_TASK_WORDS], ids[2] = { 3, 5 }; mosaic_device_task(t, 100, ids, 2, 7, 1, 1, 6, 2, 9);
    CHECK(t[MOSAIC_DT_BASE] == 100 && t[MOSAIC_DT_NP] == 2 && t[MOSAIC_DT_SEP] == 7 && t[MOSAIC_DT_FIRST] == 1 && t[MOSAIC_DT_R0] == 2 && t[MOSAIC_DT_N] == 9
          && t[MOSAIC_DT_RUN] == 1 && t[MOSAIC_DT_M] == 6 && t[MOSAIC_DT_IDS] == 3 && t[MOSAIC_DT_IDS + 1] == 5, "mosaic_device_task: the words of a task");
    CHECK(strstr(mosaic_device_source(), "mosaic_dev_build") && strstr(mosaic_device_source(), "mosaic_dev_meta_words"), "mosaic_device_source: the decoder, with mosaic_dev_build and mosaic_dev_meta_words");
    mosaic_device_free(p); mosaic_composer_free(k2); mosaic_composer_free(k);
    /* the renders */
    const MosaicRenderStep *st; int n = mosaic_render_steps(m, 1, &st); char out[600], mid[600], end[600];
    CHECK(mosaic_render_count(m) == 3 && !strcmp(mosaic_render_name(m, 1), "sha256 uppercase") && !strcmp(mosaic_render_name(m, 2), "reverse"), "mosaic_render_name: the canonical text of each render");
    CHECK(n == 2 && st[0].op == MOSAIC_RS_HASH && st[0].a == MOSAIC_HASH_SHA256 && st[1].op == MOSAIC_RS_UPPER && mosaic_render_steps(m, 0, &st) == 0, "mosaic_render_steps: sha256, then uppercase; raw has no step");
    n = mosaic_render_steps(m, 1, &st); int cap = mosaic_render_maxlen(m, 1, 3);
    int l1 = mosaic_render(m, 1, "abc", 3, out, cap), l2 = mosaic_render_step(m, &st[0], "abc", 3, mid, sizeof mid), l3 = l2 < 0 ? -1 : mosaic_render_step(m, &st[1], mid, l2, end, sizeof end);
    CHECK(cap >= 65 && l1 == 64 && !strcmp(out, "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD") && l3 == 64 && !strcmp(end, out),
          "mosaic_render_maxlen, mosaic_render_step: the steps one after the other give the render");
    mosaic_free(m);
    /* a text printed outside the calls of the module (no context in use), longer than the buffer on the stack: a tab every 100 characters, 1000 times é */
    char longt[3001], back[4000] = "", pt[700]; snprintf(pt, sizeof pt, "%s/print.txt", dir); int lp = 0;
    for (int i = 0; i < 1000; i++) { if (i % 100 == 99) longt[lp++] = '\t'; else { longt[lp++] = (char)0xC3; longt[lp++] = (char)0xA9; } }
    FILE *pf = fopen(pt, "wb"); if (pf) { mosaic_print_text(pf, longt, lp); mosaic_print_text(pf, "\n", -1); fclose(pf); }
    pf = fopen(pt, "rb"); size_t got = pf ? fread(back, 1, sizeof back - 1, pf) : 0; if (pf) fclose(pf);
    CHECK(got == (size_t)lp + 10 + 2 && !memcmp(back, longt, 198) && !memcmp(back + 198, "\\t", 2) && !strcmp(back + got - 2, "\\n"), "mosaic_print_text outside the module: a text of 1990 bytes, its tabs and the newline as escapes");
    char f1[32], f2[32], f3[32]; mosaic_format_count(1234, 2, 0, f1, sizeof f1); mosaic_format_count(1.25e9L, 2, 0, f2, sizeof f2); mosaic_format_count(1.25e9L, 2, 1, f3, sizeof f3);
    CHECK(!strcmp(f1, "1234") && !strcmp(f2, "1.2e9") && !strcmp(f3, "1250000000"), "mosaic_format_count: whole below a million, else with the digits asked (1234, 1.2e9, 1250000000)");
    long double x1 = 0, x2 = 0, x3 = 0; char m1[200] = "", m2[200] = "";
    int r1 = mosaic_read_number("--a", "1e3", MOSAIC_NUM_REAL, 0, 1e30L, &x1, m1, sizeof m1), r2 = mosaic_read_number("--b", "512k", MOSAIC_NUM_MB, 0, 1e12L, &x2, m1, sizeof m1);
    int r3 = mosaic_read_number("--c", "+2", MOSAIC_NUM_WHOLE, 0, 8, &x3, m2, sizeof m2);
    CHECK(!r1 && x1 == 1000 && !r2 && x2 == 0.5L && r3 == -1 && !strcmp(m2, "--c expects a whole number from 0 to 8 (found \"+2\")"),
          "mosaic_read_number: 1e3, 512k as 0.5 MB, +2 an error with its message");
    int r4 = mosaic_read_number("--d", "0x10", MOSAIC_NUM_REAL, 0, 1e30L, &x1, m1, sizeof m1), r5 = mosaic_read_number("--e", "-0", MOSAIC_NUM_WHOLE, 0, 8, &x1, m1, sizeof m1);
    int r6 = mosaic_read_number("--f", "-2", MOSAIC_NUM_WHOLE, -5, 5, &x3, m1, sizeof m1);
    CHECK(r4 == -1 && r5 == -1 && !r6 && x3 == -2, "mosaic_read_number: digits, a point and an exponent only (0x10 an error), a minus only when the lowest value is below 0 (D10-c)");
    /* the streamed set: its units walked by hand (a cursor, the pieces, the candidates around them, the candidates without it) give the candidates of mosaic_compose_all */
    char wp[600]; snprintf(wp, sizeof wp, "%s/words.txt", dir); FILE *wf = fopen(wp, "w"); if (wf) { fputs("p1\nq2\nr3\n", wf); fclose(wf); }
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = "[a] {x}\n[w] file(\"words.txt\")\n[candidate] cross(a?, w?)\n"; o.base_dir = dir; o.message = on_msg; o.message_user = &ms;
    m = mosaic_new(&o);
    if (!m || mosaic_build(m) || mosaic_prepare(m, 1) || !mosaic_view(m)->streaming) { CHECK(0, "a streamed set builds"); return; }
    v = mosaic_view(m); all.n = units.n = 0; k = mosaic_composer_new(m, put, NULL, &all, 0); mosaic_compose_all(k); mosaic_composer_free(k);
    units.k = k = mosaic_composer_new(m, put, NULL, &units, 0); units.st = mosaic_stream_open(m, 1);
    for (long u = 0; u < v->stream_nch; u++) { units.pieces = mosaic_stream_owner(m, u); mosaic_stream_run(units.st, u, piece, &units); }
    if (v->stream_opt) mosaic_compose_skip(k);
    CHECK(v->stream_opt && same(&all, &units), "mosaic_stream_open, _run, _owner, mosaic_compose_piece, mosaic_compose_skip: the candidates of mosaic_compose_all");
    units.n = 0; for (long u = 0; u < v->nunits; u++) mosaic_compose_unit(k, u);
    CHECK(same(&all, &units), "mosaic_compose_unit: the units of a streamed set, the one without it included");
    one.pieces = 0; one.st = units.st; mosaic_stream_run(units.st, 0, piece_stop, &one);
    CHECK(one.pieces == 1, "mosaic_stream_stop from the piece function: the unit ends at once");
    char *smp[4]; int nsm = mosaic_stream_sample(m, smp, 4), from = nsm > 0;
    for (int i = 0; i < nsm; i++) { from &= !strcmp(smp[i], "p1") || !strcmp(smp[i], "q2") || !strcmp(smp[i], "r3"); free(smp[i]); }
    CHECK(from, "mosaic_stream_sample: pieces of the stream");
    p = mosaic_device_prepare(m, &lim); dev = (Tasks){ .p = p, .base = p->nstrings, .n = 2 };
    CHECK(!p->why[0] && p->stream_cap > 0 && mosaic_device_stream(m, p, p->nstrings, 2, task, &dev) == 0 && dev.b.n && !dev.foreign,
          "mosaic_device_stream: tasks that name the pieces loaded on the device");
    mosaic_device_free(p); mosaic_stream_close(units.st); mosaic_composer_free(k); mosaic_free(m);
    static const char *const DEV[] = {      /* the set that the device goes over: before another one, optional, last, cut into units, with floating sets around, streamed; and a cross where it has none */
        "[a] {range(1, 5000)}\n[b] {range(1, 9)}\n[c] {x, yy}\n[k] cross(a, b, c?)\n  sep {\"\", \"-\"}\n", "[a] {range(1, 200)}\n[b] {range(1, 90)}\n[k] cross(a?, b?, a?)\n  sep {\"\", \"-\"}\n  where len <= 5\n",
        "[a] {range(1, 30)}\n[b] {range(1, 30)}\n[c] {range(100, 999)}\n[k] cross(a, b?, c?)\n  directions both\n", "[a] {range(1, 90000)}\n[b] {p}\n[k] cross(a, b?)\n  tail {\"\", \"!\", \"??\"}\n",
        "[a] {range(1, 70)}\n[b] {range(1, 60)}\n[c] {p, qq}\n[d] {r, s, t}\n[k] cross(a?, b, c, floating(d))\n  sep {\"\", \"_\"}\n  directions both\n", "[b] {p, q}\n[a] {x, y}\n[c] {1, 2, 3}\n[d] {4}\n[k] cross(a, b?, floating(c?), floating(d))\n  sep {\"\", \".\"}\n",
        "[a] {x, y}\n[w] file(\"words.txt\")\n[b] {range(1, 9)}\n[k] cross(a?, w, b?)\n  sep {\"\", \"-\"}\n", "[w] file(\"words.txt\") capitalize\n[c] {1, 22}\n[k] cross(w, floating(c))\n  directions both\n" };
    int dev_ok = 1; for (size_t i = 0; i < sizeof DEV / sizeof *DEV; i++) { dev_runs = 0; dev_ok &= decoder(dir, DEV[i]) && (dev_runs > 0) == (i != 5); }
    CHECK(dev_ok, "mosaic_device_source on the CPU: the tasks of every unit give the candidates of the composer, the largest set gone over by the device");
    static Buf plain, with_trace;                                    /* the trace of the hashes does not change the order of the candidates of a streamed set that has no hash */
    for (int tr = 0; tr < 2; tr++) {
        Buf *b = tr ? &with_trace : &plain; b->n = 0; MosaicOptions ot; mosaic_options_init(&ot); ot.base_dir = dir; ot.trace = tr ? MOSAIC_TRACE_HASHES : 0;
        ot.sets_text = "[a] {x, y, z}\n[w] file(\"words.txt\") capitalize\n[c] cross(a, w)\n"; m = mosaic_new(&ot);
        if (m && !mosaic_build(m) && !mosaic_prepare(m, 1)) { MosaicComposer *kt = mosaic_composer_new(m, put, NULL, b, 0); mosaic_compose_all(kt); mosaic_composer_free(kt); }
        mosaic_free(m);
    }
    CHECK(plain.n > 0 && !strcmp(plain.s, with_trace.s) && !strncmp(plain.s, "xp1\nxP1\nxq2\n", 12), "MOSAIC_TRACE_HASHES: a streamed set without a hash gives its candidates in the same order, block after block");
    /* a task whose candidates are more than 32 bits can count comes in parts: one after the other, each within the 32 bits, every piece once */
    mosaic_options_init(&o); o.sets_text = "[w] file(\"words.txt\")\n[c] {range(1, 3000)}\n[d] {range(1, 3000)}\n[candidate] cross(w, floating(c), floating(d))\n"; o.base_dir = dir;
    m = mosaic_new(&o); if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { CHECK(0, "a cross with large floating sets builds"); return; }
    p = mosaic_device_prepare(m, &lim); Parts pa = { .p = p, .ok = !p->why[0] }; mosaic_device_stream(m, p, p->nstrings, 1000, part, &pa);      /* 1000 pieces of 54 million candidates */
    CHECK(pa.ok && pa.pieces == 1000 && pa.parts == 13, "mosaic_device_stream: a task of more than 2^32 candidates comes in parts, every piece once"); mosaic_device_free(p); mosaic_free(m);
    /* the signatures: the configuration does not depend on the elements that a file gives, the content does (the elements written in the sets file are in its canonical text) */
    uint64_t sg[3][2];
    for (int i = 0; i < 3; i++) {
        FILE *af = fopen(wp, "w"); if (af) { fputs(i == 1 ? "x\nw\n" : "x\ny\n", af); fclose(af); }
        o.sets_text = i == 2 ? "[a] file(\"words.txt\") uppercase\n[b] cross(a, {1, 22})\n" : "[a] file(\"words.txt\")\n[b] cross(a, {1, 22})\n";
        m = mosaic_new(&o); sg[i][0] = sg[i][1] = 0;
        if (m && !mosaic_build(m) && !mosaic_prepare(m, 1)) { sg[i][0] = mosaic_signature(m); sg[i][1] = mosaic_content_signature(m); }
        mosaic_free(m);
    }
    CHECK(sg[0][0] && sg[1][0] == sg[0][0] && sg[1][1] != sg[0][1] && sg[2][0] != sg[0][0], "mosaic_signature, mosaic_content_signature: other elements in the file change the content only, a function the configuration");
}
/* V3: mosaic_explain names a set written in parentheses by its text, as mosaic_print_sets does; LT-b: a list in braces as it is written; B6-a and B4b-6: a render whose
 * repeat is computed to 0 times, or whose left keeps 0 characters, gives the empty text */
static char how[200], how2[200];
static void explain_red3(void *u, const char *s, int len) { (void)len; if (!strcmp(s, "RED3")) mosaic_explain((const MosaicComposer *)*(void **)u, NULL, how, sizeof how); }
static void explain_y1(void *u, const char *s, int len) { (void)len; if (!strcmp(s, "y1")) mosaic_explain((const MosaicComposer *)*(void **)u, NULL, how2, sizeof how2); }
static void explain_and_renders(void) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = "[colour] {red, blue}\n[digit] {1, 2, 3}\n[candidate] cross(colour uppercase, digit)\n"; o.renders = "repeat(len - 1)\nleft(len / 2)";
    MosaicCtx *m = mosaic_new(&o); void *k = NULL;
    if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { CHECK(0, "the sets of the explanation build"); return; }
    k = mosaic_composer_new(m, explain_red3, NULL, &k, 0); mosaic_compose_all((MosaicComposer *)k); mosaic_composer_free((MosaicComposer *)k);
    CHECK(!strcmp(how, "pieces: (colour uppercase) = \"RED\", digit = \"3\""), "mosaic_explain: a set in parentheses by its text, (colour uppercase) = \"RED\"");
    { MosaicOptions o2; mosaic_options_init(&o2); o2.sets_text = "[b] {1}\n[c] cross({x,  y}, b)\n"; MosaicCtx *m2 = mosaic_new(&o2); void *k2 = NULL;
      if (m2 && !mosaic_build(m2) && !mosaic_prepare(m2, 1)) { k2 = mosaic_composer_new(m2, explain_y1, NULL, &k2, 0); mosaic_compose_all((MosaicComposer *)k2); mosaic_composer_free((MosaicComposer *)k2); }
      CHECK(!strcmp(how2, "pieces: {x,  y} = \"y\", b = \"1\""), "mosaic_explain: a list in braces among the pieces as it is written, {x,  y} = \"y\"");
      mosaic_free(m2); }
    char r1[400], r2[400], r3[400]; int l1 = mosaic_render(m, 0, "a", 1, r1, sizeof r1), l2 = mosaic_render(m, 0, "ab", 2, r2, sizeof r2), l3 = mosaic_render(m, 0, "abc", 3, r3, sizeof r3);
    CHECK(l1 == 0 && !strcmp(r1, "") && l2 == 2 && !strcmp(r2, "ab") && l3 == 6 && !strcmp(r3, "abcabc"), "mosaic_render of repeat(len - 1): 0 times the empty text, once the string, twice");
    l1 = mosaic_render(m, 1, "a", 1, r1, sizeof r1); l2 = mosaic_render(m, 1, "abcd", 4, r2, sizeof r2);
    CHECK(l1 == 0 && !strcmp(r1, "") && l2 == 2 && !strcmp(r2, "ab"), "mosaic_render of left(len / 2): of one character the empty text, of four the first two");
    mosaic_free(m);
}
/* the candidates handed out and those left out by the conditions (the skip callback) make the count of mosaic_count_candidates, also when a condition on a piece fails
 * before a big slot that a unit walks only a piece of (VP1), and when it fails with no piece chosen, outside the first cell (the empty text and the candidates of one piece) */
static uint64_t inv_pass, inv_skip;
static void inv_cand(void *u, const char *s, int len) { (void)u; (void)s; (void)len; inv_pass++; }
static void inv_skip_fn(void *u, uint64_t n) { (void)u; inv_skip += n; }
static void left_out(void) {
    static const struct { const char *text; uint64_t pass; } T[] = {
        { "[a] {p, q}\n[n] {range(1, 70000)}\n[z] {x, y}\n[candidate] cross(a, n, z)\n  where a = \"p\"\n", 140000 },
        { "[a] {x, y}\n[b] {1, 2}\n[candidate] cross(a?, b?)\n  sep {\"\", -}\n  where a = \"x\"\n", 5 },
        { "[a] {x, y}\n[b] {1, 2}\n[j] {Z}\n[candidate] cross(a?, b?, floating(j?))\n  sep {\"\", -}\n  where b = \"1\"\n", 21 },
        { "[a] {p, q}\n[n] {range(1, 70000)}\n[candidate] permute(a?, n?)\n  sep {\"\", -}\n  where a = \"p\"\n", 280001 },          /* (no backbone: the units walk n in pieces) */
        { "[a] {p, q}\n[n] {range(1, 70000)}\n[candidate] permute(a, n)\n  sep {\"\", -}\n  where a = \"p\"\n", 280000 } };
    for (int i = 0; i < (int)(sizeof T / sizeof *T); i++) {
        MosaicOptions o; mosaic_options_init(&o); o.sets_text = T[i].text; MosaicCtx *m = mosaic_new(&o); char what[160];
        if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { CHECK(0, "the sets of the count of what is left out build"); return; }
        inv_pass = inv_skip = 0; MosaicComposer *k = mosaic_composer_new(m, inv_cand, inv_skip_fn, NULL, 0); mosaic_compose_all(k); mosaic_composer_free(k);
        snprintf(what, sizeof what, "case %d: the candidates handed out (%llu) and those left out (%llu) make mosaic_count_candidates (%.0Lf)", i + 1, (unsigned long long)inv_pass,
                 (unsigned long long)inv_skip, mosaic_count_candidates(m));
        CHECK((!T[i].pass || inv_pass == T[i].pass) && inv_pass + inv_skip == (uint64_t)mosaic_count_candidates(m), what);
        mosaic_free(m);
    }
}
/* EF11: a candidate with no backbone (permute): its units are cut on the floating sets; the hook gives its only prefix, the empty one, once for each separator; a stop from the callback
 * ends the walk of the floating sets too */
static void stop_at_once(void *u, const char *s, int len) { (void)s; (void)len; inv_pass++; mosaic_composer_stop(*(MosaicComposer **)u); }
static void no_backbone(void) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = "[x] {a}\n[n] {range(1, 40000)}\n[candidate] permute(x, n)\n  sep {\"\", -}\n"; MosaicCtx *m = mosaic_new(&o);
    if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { CHECK(0, "the sets of a permute build"); return; }
    const MosaicView *v = mosaic_view(m); MosaicComposer *k = NULL; k = mosaic_composer_new(m, stop_at_once, NULL, &k, 0);
    prefixes.n = 0; npfx = 0; mosaic_composer_hook(k, prefix); for (long u = 0; u < v->nunits; u++) mosaic_compose_unit(k, u);
    CHECK(v->nunits >= 8 && npfx == 2 && !pfx[0].n && !pfx[1].n && pfx[0].first && !pfx[1].first && !strcmp(pfx[1].sep, "-"), "a permute: more than one unit for each separator, one empty prefix for each");
    mosaic_composer_hook(k, NULL); inv_pass = 0; mosaic_compose_unit(k, 1);
    CHECK(inv_pass >= 1 && inv_pass <= 2, "mosaic_composer_stop from the callback: the walk of the floating sets ends at the element it is at");
    mosaic_composer_free(k); mosaic_free(m);
}
/* SM-c: every candidate with several threads (mosaic_compose_parallel): whole lines, one block at a time; with 1 thread the order of mosaic_compose_all; fn stops it */
typedef struct { char *s; size_t n; uint64_t lines, calls; int whole, stop_at; } Lines;
static int on_block(void *u, const char *b, size_t n, uint64_t nl) {
    Lines *L = (Lines *)u; uint64_t k = 0;
    for (size_t i = 0; i < n; i++) k += b[i] == '\n';
    L->whole &= n > 0 && b[n - 1] == '\n' && k == nl; L->s = (char *)realloc(L->s, L->n + n + 1); memcpy(L->s + L->n, b, n); L->n += n; L->s[L->n] = 0; L->lines += nl; L->calls++;
    return L->stop_at && L->calls >= (uint64_t)L->stop_at;
}
static void put_all(void *u, const char *s, int len) {             /* the line of a candidate as mosaic_print_text writes it (here only a tab needs an escape) */
    Lines *L = (Lines *)u; L->s = (char *)realloc(L->s, L->n + 4 * (size_t)len + 2);
    for (int i = 0; i < len; i++) { unsigned char c = (unsigned char)s[i]; if (c == '\t') { L->s[L->n++] = '\\'; L->s[L->n++] = 't'; } else L->s[L->n++] = (char)c; }
    L->s[L->n++] = '\n'; L->s[L->n] = 0; L->lines++; }
static int cmp_line(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int same_lines(char *a, char *b, uint64_t n) {             /* the same lines in any order (the texts are cut into lines in place) */
    char **la = (char **)malloc(sizeof(char *) * (size_t)n), **lb = (char **)malloc(sizeof(char *) * (size_t)n); uint64_t na = 0, nb = 0; int eq = 1;
    for (char *t = strtok(a, "\n"); t && na < n; t = strtok(NULL, "\n")) la[na++] = t;
    for (char *t = strtok(b, "\n"); t && nb < n; t = strtok(NULL, "\n")) lb[nb++] = t;
    eq = na == nb && na == n; qsort(la, (size_t)na, sizeof *la, cmp_line); qsort(lb, (size_t)nb, sizeof *lb, cmp_line);
    for (uint64_t i = 0; i < na && eq; i++) eq = !strcmp(la[i], lb[i]);
    free(la); free(lb); return eq;
}
static void parallel(void) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = "[a] {range(0, 999), \"t\\tab\"}\n[b] {range(0, 499)}\n[candidate] cross(a, b?)\n  sep {\"\", -}\n";
    MosaicCtx *m = mosaic_new(&o);
    if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { CHECK(0, "the sets of mosaic_compose_parallel build"); return; }
    Lines all = { NULL, 0, 0, 0, 1, 0 }, one = all, four = all, stop = all; stop.stop_at = 2;
    MosaicComposer *k = mosaic_composer_new(m, put_all, NULL, &all, 0); mosaic_compose_all(k); mosaic_composer_free(k);
    uint64_t n1 = mosaic_compose_parallel(m, 1, on_block, &one), n4 = mosaic_compose_parallel(m, 4, on_block, &four), ns = mosaic_compose_parallel(m, 3, on_block, &stop);
    CHECK(all.lines > 1000000 && n1 == all.lines && one.lines == all.lines && one.whole && one.calls > 2 && !strcmp(one.s, all.s), "mosaic_compose_parallel with 1 thread: whole lines, the order of mosaic_compose_all (an escape for the tab)");
    CHECK(n4 == all.lines && four.whole && same_lines(four.s, all.s, all.lines), "mosaic_compose_parallel with 4 threads: whole lines, every candidate once");
    CHECK(stop.calls == 2 && ns == stop.lines && ns < all.lines && stop.whole, "mosaic_compose_parallel: fn returns 1 and no block comes after it");
    free(all.s); free(one.s); free(four.s); free(stop.s); mosaic_free(m);
}
/* what a host asks more rarely: a string of its own against the conditions, the string a digest came from, the content of a cross generated on the fly */
static char traced[200];
static void explain_traced(void *u, const char *s, int len) { Buf *b = (Buf *)u; (void)s; if (len == 33) mosaic_explain(b->k, b->st, traced, sizeof traced); }
static void on_request(void) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = "[a] {x, yy}\n[c] cross(a, {1, 2})\n  where len = 3 and not like \"%2\"\n";
    MosaicCtx *m = mosaic_new(&o);
    CHECK(m && !mosaic_build(m) && !mosaic_prepare(m, 1) && mosaic_candidate_ok(m, "yy1", 3) && !mosaic_candidate_ok(m, "yy2", 3) && !mosaic_candidate_ok(m, "x1", 2),
          "mosaic_candidate_ok: the length window and the where of the candidate");
    mosaic_free(m);
    o.trace = MOSAIC_TRACE_HASHES;
    for (int way = 0; way < 3; way++) {                              /* (the digests of a set in memory, those made line by line by a cursor of the program, and by the composer's) */
        int fly = way > 0; o.ram_budget = fly; o.sets_text = "[w] {ab, cd} uppercase md5 only where like \"%\"\n[c] cross(w, {!})\n"; m = mosaic_new(&o); static Buf b; traced[0] = 0;
        if (m && !mosaic_build(m) && !mosaic_prepare(m, 1) && mosaic_view(m)->streaming == fly) {
            b.k = mosaic_composer_new(m, explain_traced, NULL, &b, 0); b.st = way == 1 ? mosaic_stream_open(m, 1) : NULL; b.pieces = -1;
            if (way == 1) for (long u = 0; u < mosaic_view(m)->stream_nch; u++) mosaic_stream_run(b.st, u, piece, &b); else mosaic_compose_all(b.k);
            mosaic_stream_close(b.st); mosaic_composer_free(b.k);
        }
        CHECK(!strcmp(traced, "pieces: w = md5(\"CD\"), {!} = \"!\""), fly ? "mosaic_explain with trace, a set made while it is read (by the program, or by the composer)" : "mosaic_explain with trace, a set in memory: the string of the digest");
        mosaic_free(m);
    }
    o.trace = 0; uint64_t h[3];
    for (int i = 0; i < 3; i++) {
        o.ram_budget = 1; o.sets_text = i == 1 ? "[a] {x, y}\n[b] {1, 2}\n[c] cross(a, b, a?) uppercase\n[d] cross(c, {z})\n" : "[a] {x, y}\n[b] {1, 2}\n[c] cross(a, b) uppercase\n[d] cross(c, {z})\n";
        m = mosaic_new(&o); h[i] = m && !mosaic_build(m) && !mosaic_prepare(m, 1) && mosaic_view(m)->streaming ? mosaic_content_signature(m) : 0; mosaic_free(m);
    }
    CHECK(h[0] && h[0] == h[2] && h[1] && h[1] != h[0], "mosaic_content_signature of a cross generated on the fly: the same for the same cross, another for another");
}
/* the hash library: the digests of "abc\" against FIPS 180-4 and RFC 1321, the portable compressions and those of the CPU (mh_cpu) the same on 1000 bytes */
static void hashes(void) {
    static const char *const want[5] = { "", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "900150983cd24fb0d6963f7d28e17f72", "a9993e364706816aba3e25717850c26c9cd0d89d",
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f" };
    MhCpu c0 = mh_cpu(1), c1 = mh_cpu(0); char hx[129], h2[129]; uint8_t d[64], big[1000]; int ok = 1, same_cpu = 1;
    for (int i = 0; i < 1000; i++) big[i] = (uint8_t)(i * 7 + 3);
    for (int kind = 1; kind <= 4; kind++) {
        ok &= mosaic_hash_hex(&c0, kind, "abc", 3, hx) == (int)strlen(want[kind]) && !strcmp(hx, want[kind]);
        mosaic_hash_hex(&c0, kind, (const char *)big, sizeof big, hx); mosaic_hash_hex(&c1, kind, (const char *)big, sizeof big, h2); same_cpu &= !strcmp(hx, h2);
    }
    CHECK(ok, "mosaic_hash_hex: sha256, md5, sha1, sha512 of \"abc\"");
    CHECK(same_cpu, "mh_cpu(0) (the SHA instructions when the CPU has them) and mh_cpu(1) (portable): the same digests");
    mh_md5((const uint8_t *)"abc", 3, d); mh_hex(d, 16, hx); ok = !strcmp(hx, want[2]);
    mh_sha1(&c1, (const uint8_t *)"abc", 3, d); mh_hex(d, 20, hx); ok &= !strcmp(hx, want[3]);
    mh_sha256(&c1, (const uint8_t *)"abc", 3, d); mh_hex(d, 32, hx); ok &= !strcmp(hx, want[1]);
    mh_sha512((const uint8_t *)"abc", 3, d); ok &= mh_hex(d, 64, hx) == 128 && !strcmp(hx, want[4]);
    CHECK(ok, "mh_md5, mh_sha1, mh_sha256, mh_sha512 and mh_hex");
    uint32_t h5[5], h8[8], h4[4]; uint64_t h64[8]; memcpy(h4, MH_HMD5, sizeof h4); memcpy(h5, MH_H1, sizeof h5); memcpy(h8, MH_H256, sizeof h8); memcpy(h64, MH_H512, sizeof h64);
    mh_blocks(big, sizeof big, 64, 8, 0, mh_md5_block, h4); mh_blocks(big, sizeof big, 64, 8, 1, mh_sha1_block_c, h5); mh_blocks(big, sizeof big, 64, 8, 1, mh_sha256_block_c, h8);
    mh_blocks(big, sizeof big, 128, 16, 1, mh_sha512_block, h64);
    uint8_t r4[16], r5[20], r8[32], r64[64]; mh_md5(big, sizeof big, r4); mh_sha1(&c0, big, sizeof big, r5); mh_sha256(&c0, big, sizeof big, r8); mh_sha512(big, sizeof big, r64);
    ok = (uint8_t)h4[0] == r4[0] && (uint8_t)(h5[0] >> 24) == r5[0] && (uint8_t)(h8[7]) == r8[31] && (uint8_t)(h64[7]) == r64[63];
    CHECK(ok, "mh_blocks with mh_md5_block, mh_sha1_block_c, mh_sha256_block_c, mh_sha512_block: the states of the digests");
    CHECK(mh_agree(mh_sha256_block_c, mh_sha256_block_c, MH_H256, 32) && !mh_agree(mh_sha1_block_c, mh_sha256_block_c, MH_H256, 20), "mh_agree: a compression agrees with itself, not with another");
#ifdef MH_HAVE_SHANI
    if (mh_have_shani()) CHECK(mh_agree(mh_sha256_block_ni, mh_sha256_block_c, MH_H256, 32) && mh_agree(mh_sha1_block_ni, mh_sha1_block_c, MH_H1, 20), "mh_sha256_block_ni, mh_sha1_block_ni agree with the portable ones");
    else printf("     (mh_have_shani: this CPU has no SHA instructions, mh_sha256_block_ni and mh_sha1_block_ni are not run)\n");
#endif
}
int main(int argc, char **argv) {
    printf("stringmosaic %s\n", mosaic_version());
    CHECK(!strcmp(mosaic_version(), STRINGMOSAIC_VERSION), "the library and the header have the same version");
    { Msgs m = { 0 }; Cands c = { "", 0 }; MosaicCtx *x = ctx("[a] {x}\n[b] {y}\n[candidate] cross(a?, b)\n  sep {\"\", -}\n", NULL, &m, NULL);
      CHECK(x && mosaic_build(x) == 0, "sets_text: the sets as a text build");
      mosaic_prepare(x, 1); MosaicComposer *k = mosaic_composer_new(x, on_cand, NULL, &c, 0); mosaic_compose_all(k); mosaic_composer_free(k);
      CHECK(!strcmp(c.out, "y xy x-y "), "sets_text: the candidates");
      char *plan = mosaic_plan_save(x); CHECK(plan && !strncmp(plan, "PLAN RAM ", 9), "mosaic_plan_save gives the plan as text");
      Msgs m2 = { 0 }; MosaicCtx *y = ctx("[a] {x}\n[b] {y}\n[candidate] cross(a?, b)\n  sep {\"\", -}\n", NULL, &m2, plan);
      CHECK(y && mosaic_build(y) == 0 && m2.n == 0, "the saved plan of the same sets is taken back without a message");
      mosaic_free(y);
      Msgs m4 = { 0 }; y = ctx("# a comment\n[a] {x}\n\n[b] {y}   # another\n[candidate] cross(a?, b)\n  sep {\"\", -}\n", NULL, &m4, plan);
      CHECK(y && mosaic_build(y) == 0 && m4.n == 0, "the saved plan holds for the same text with other comments and empty lines, as the signature does");
      mosaic_free(y);
      Msgs m3 = { 0 }; MosaicCtx *z = ctx("[a] {other}\n", NULL, &m3, plan);
      CHECK(z && mosaic_build(z) == 0 && m3.code == MOSAIC_MSG_SAVED_PLAN && m3.level == MOSAIC_LEVEL_NOTE, "a saved plan of other sets: a note with its code");
      mosaic_free(z); free(plan); mosaic_free(x); }
    { Msgs m = { 0 }; MosaicCtx *x = ctx(NULL, NULL, &m, NULL);
      CHECK(x && mosaic_build(x) != 0 && m.code == MOSAIC_MSG_NO_SETS && m.level == MOSAIC_LEVEL_ERROR, "no sets file: an error with its code"); mosaic_free(x); }
    { Msgs m = { 0 }; MosaicCtx *x = ctx(NULL, "/nonexistent/sets.txt", &m, NULL);
      CHECK(x && mosaic_build(x) != 0 && m.code == MOSAIC_MSG_CANNOT_OPEN, "a sets file that cannot be opened: an error with its code"); mosaic_free(x); }
    { Msgs m = { 0 }; MosaicCtx *x = ctx("[a] {x}\n\n[b] bogus_function {y}\n", NULL, &m, NULL);
      CHECK(x && mosaic_build(x) != 0 && m.level == MOSAIC_LEVEL_ERROR && m.line == 3, "a syntax error: level error, line 3"); printf("     (%s)\n", m.first); mosaic_free(x); }
    { Msgs m = { 0 }; MosaicCtx *x = ctx("[a] {ab} where len > 5\n[b] cross(a?, {c})\n", NULL, &m, NULL);
      CHECK(x && mosaic_build(x) == 0 && m.level == MOSAIC_LEVEL_WARNING, "a set that loses every element: a warning"); mosaic_free(x); }
    { MosaicOptions o; memset(&o, 0, sizeof o); o.sets_text = "[a] {x}\n";
      CHECK(mosaic_new(&o) == NULL, "options not prepared by mosaic_options_init are refused"); }
    CHECK(oom_in_a(0) == 40, "out of memory in mosaic_candidate_ok on A, B made after it: the message and on_oom of A");
    CHECK(oom_in_a(1) == 40, "out of memory in mosaic_render on A, B made after it: the message and on_oom of A");
    CHECK(nested(), "a context made, walked and freed inside the callbacks of another one");
    interface(argc > 1 ? argv[1] : "."); explain_and_renders(); left_out(); no_backbone(); parallel(); on_request(); hashes();
    return bad;
}
