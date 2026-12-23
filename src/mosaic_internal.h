/* mosaic_internal.h - what the files of the module share (the host never includes it): the messages, the prototypes of the functions used before the file that defines them,
 * and the small hot-path helpers. The prefix of a name says its topic (hc_ header, exp_ expansion, comb_ composite, pe_ pick engine, cm_ composer, ...): the
 * table is in docs/INTEGRATION.md § A. The state of the sets is read through the macros of mosaic_state.h (SET, NEL, STEPS, ...). */
#ifndef MOSAIC_INTERNAL_H
#define MOSAIC_INTERNAL_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>

/* ---- the messages of the module: errors, warnings and notes go to the host's callback (MosaicOptions.message), one line at a time, or to stderr.
 * A print that does not end with a newline is a PART of a line: it waits in the context until the part that ends it (as it would on stderr). ---- */
/* The context in use by this thread: the ONLY variable of the module outside the contexts. MOSAIC_CUR sets it at the start of a public function (and of the module's own threads)
 * and gives back the one before at its end, so that a callback of the host can use another context. The allocations read it: whose block it is, and to whom to say that the memory
 * ran out. Per thread, so contexts in different threads do not see each other; tests/t_nostate.py allows this one name. */
static _Thread_local MosaicCtx *mosaic_tls_cur;
static MosaicCtx *cur_set(MosaicCtx *c) { MosaicCtx *was = mosaic_tls_cur; mosaic_tls_cur = c; return was; }
static void cur_back(MosaicCtx **was) { mosaic_tls_cur = *was; }
#define MOSAIC_CUR(c) __attribute__((cleanup(cur_back), unused)) MosaicCtx *cur_was = cur_set(c)
static MemList *mem_list(void) { return &mosaic_tls_cur->mem; }
/* the level of a message from its first words (WARNING..., note: ...; the rest are errors, unless the caller said otherwise with mosaic_msg_tag) and the line of the sets file it names */
static int msg_level_of(const char *s) {
    if (!strncmp(s, "WARNING", 7)) return MOSAIC_LEVEL_WARNING;
    if (!strncmp(s, "note:", 5)) return MOSAIC_LEVEL_NOTE;
    return MOSAIC_LEVEL_ERROR;
}
static int msg_line_of(const char *s) {                                                  /* "sets: line 12: ...", "renders: [@renders], line 3: ..." */
    const char *c = strchr(s, ':'); if (!c || c - s > 24) return 0;
    c++; while (*c == ' ') c++;
    if (*c == '[') { const char *k = strstr(c, "], line "); if (!k || k - c > 24) return 0; c = k + 2; }
    if (strncmp(c, "line ", 5)) return 0;
    return atoi(c + 5);
}
static void mosaic_vmsg_locked(MosaicCtx *sx, const char *fmt, va_list ap) {
    va_list ap2; va_copy(ap2, ap); int need = vsnprintf(NULL, 0, fmt, ap); if (need < 0) { va_end(ap2); return; }
    Sb *b = &sx->msgbuf;
    if (b->n + (size_t)need + 1 > b->cap) { size_t nc = b->cap ? b->cap : 256; while (nc < b->n + (size_t)need + 1) nc *= 2; b->s = (char *)xrealloc(b->s, nc); b->cap = nc; }
    vsnprintf(b->s + b->n, b->cap - b->n, fmt, ap2); va_end(ap2); b->n += (size_t)need;
    if (b->n == 0 || b->s[b->n - 1] != '\n') return;                                   /* a part: the rest of the line will come */
    b->s[--b->n] = 0;
    for (char *p = b->s, *e; p; p = e ? e + 1 : NULL) {                                    /* one call per line */
        e = strchr(p, '\n'); if (e) *e = 0;
        int first = p[0] != ' ' || !sx->msg_level;                                         /* a line that starts with a space continues the message */
        if (first) { sx->msg_level = sx->msg_plevel ? sx->msg_plevel : msg_level_of(p); sx->msg_code = sx->msg_pcode; sx->msg_line = msg_line_of(p); sx->msg_plevel = sx->msg_pcode = 0; }
        if (sx->msg_level == MOSAIC_LEVEL_WARNING && ERR) continue;                    /* after an error the build goes on to its end, and its warnings say nothing more */
        if (sx->msg_fn) { MosaicMessage m = { sx->msg_level, sx->msg_code, sx->msg_line, first, p }; sx->msg_fn(sx->msg_user, &m); }
        else { fputs(p, stderr); fputc('\n', stderr); }
    }
    b->n = 0;
}
static void mosaic_vmsg(MosaicCtx *sx, const char *fmt, va_list ap) { sys_mutex_lock(&sx->msg_lock); mosaic_vmsg_locked(sx, fmt, ap); sys_mutex_unlock(&sx->msg_lock); }
static void mosaic_msg(MosaicCtx *sx, const char *fmt, ...) { va_list ap; va_start(ap, fmt); mosaic_vmsg(sx, fmt, ap); va_end(ap); }
/* the level and the code of the next message (the message that the next first line starts); without it the level comes from the text */
static void mosaic_msg_tag(MosaicCtx *sx, int level, int code) { sx->msg_plevel = level; sx->msg_pcode = code; }

/* ---- THE FUNCTIONS USED BEFORE THE FILE THAT DEFINES THEM: stringmosaic.c includes the files in the order of the pipeline (lexicon, syntax tree, expressions, the
 * functions of the sets, the binder and the readers, the build, the composition), and these are the calls that go back, each for a reason ---- */
/* -- mosaic_pieceexpr.h: count(P) of a text, evaluated by pe_xobj (and P on each piece by pe_xobj) -- */
static long long pe_tcount(const XN *n, const char *text);
/* -- mosaic_reader.h: a set written inside a condition or after 'sep' is read now as a header of its own (a recursion of the readers), and made ready -- */
static int hdr_build(MosaicCtx *sx, struct AstTree *t, struct AstNode *x, int cur, char **paren);
static int set_ready(MosaicCtx *sx, int j);
/* -- mosaic_build.h: the readers build on demand the sets they name (a pool, sep NAME, a set in a condition), also while the file is read -- */
static const char *set_cited(MosaicCtx *sx, int j, int owner);
static int set_values(MosaicCtx *sx, int owner, int j, const char *w, int line, const char *use, int built);
static void fx_srefs_where(MosaicCtx *sx, const StepFns *w, int owner);
static void fx_resolve_change(MosaicCtx *sx, int i);
static int comb_nok(MosaicCtx *sx, const XN *wn, int n);
/* -- mosaic_composite.h: a set built on demand can be a composite, whose components are built on demand in turn -- */
static int comb_finish(MosaicCtx *sx, int x);
/* -- mosaic_compose.h: the plan of a walk, of the candidate or of a cross in memory (comb_compose) -- */
static void cm_plan(MosaicCtx *sx, int pieces);
static void cm_plan_free(MosaicCompPlan *P);
static void cm_all_cells(MosaicComposer *k);   /* every direction and separator, in one walk (a cross in memory needs no units) */
/* -- mosaic_pdump.h: the tools of the tests, called from the readers and from build_all; only in a module compiled with MOSAIC_TESTING (the tool stringmosaic), otherwise
 *    they do nothing -- */
#ifdef MOSAIC_TESTING
static void pd_corpus_save(MosaicCtx *sx, const char *path);   /* MosaicTestOptions.dump_corpus: the copy of the sets text and of its data files */
static void pd_corpus_data(MosaicCtx *sx, const char *rel);
static void pd_stage(MosaicCtx *sx, FILE *o, const char *stage);   /* the structures of the readers, printed */
#else
static void pd_corpus_save(MosaicCtx *sx, const char *path) { (void)sx; (void)path; }
static void pd_corpus_data(MosaicCtx *sx, const char *rel) { (void)sx; (void)rel; }
static void pd_stage(MosaicCtx *sx, FILE *o, const char *stage) { (void)sx; (void)o; (void)stage; }
#endif

/* ---- small hot-path helpers ---- */
static unsigned exp_hash(const char *s) { unsigned h = 2166136261u; for (const unsigned char *p = (const unsigned char *)s; *p; p++) { h ^= *p; h *= 16777619u; } return h; }   /* FNV-1a: the hash of every table of strings in the module */

#endif
