/* mosaic_expand.h - the VARIANTS of the elements of a set: the functions applied step after step (remove, swap, change, replace and leet, the partitions, the functions of
 * mosaic_functions.h), with the expansion context (the table of the variants, its arena) and the pipeline that runs the chain of steps of a set, also on several threads. */
/* ------------------------------------------------------------------ per-set transformations ---------- */
/* The variants of a set: the functions of its header applied step after step, in the written order (mosaic_steps.h): each step works on everything the previous
 * ones produced and adds its variants (with only they take the place of the strings). The functions of this file are the historical ones (remove, swap, change,
 * replace and leet, extract / drop); the others are in mosaic_functions.h.
 * Duplicate variants are eliminated with a hash table (open addressing); the empty string is a variant like the others (B4b-6: a function can give it). No cap on the
 * variants per set.
 * All of this before the parts of a union are joined (each part filtered on its own). */
/* Reusable expansion context. Two modes:
 *  - arena == NULL  : every variant is an xstrdup (used once per set in expand_one, then the pointers
 *                     pass to the set). The tables start small and double (no cap).
 *  - arena != NULL  : the variants are copied into a fixed arena, NO malloc per line (used in streaming, for
 *                     every line of the file). The reset zeroes the arena and, with a generation counter, the hash
 *                     without having to clear it every time. Small hash (enough for the few variants of a line). */
static void exp_alloc_default(ExpCtx *c) {         /* context not allocated yet (global GEXP, PE_COLL, accumulators): small initial tables, then they grow */
    c->cap = 4096; c->v = (char **)malloc(sizeof(char *) * (size_t)c->cap);
    c->hsize = 1 << 13; c->hmask = c->hsize - 1; c->hs = (ExpSlot *)calloc((size_t)c->hsize, sizeof(ExpSlot));
    if (!c->v || !c->hs) exp_oom();
}
/* the trace of the hash functions: for the variant idx, the string it was computed from and the hash kind (only when the context traces) */
static void exp_trace_put(ExpCtx *c, int idx, const char *in, int kind) {
    if (c->tr_cap < c->cap) { int nc = c->cap; c->tr_in = (char **)xrealloc(c->tr_in, sizeof(char *) * (size_t)nc); c->tr_k = (unsigned char *)xrealloc(c->tr_k, (size_t)nc);
        memset(c->tr_in + c->tr_cap, 0, sizeof(char *) * (size_t)(nc - c->tr_cap)); memset(c->tr_k + c->tr_cap, 0, (size_t)(nc - c->tr_cap)); c->tr_cap = nc; }
    if (c->tr_in[idx]) free(c->tr_in[idx]);
    c->tr_in[idx] = xstrdup(in); c->tr_k[idx] = (unsigned char)kind;
}
static void exp_trace_clear(ExpCtx *c, int n) { if (c->tr_in) for (int i = 0; i < n && i < c->tr_cap; i++) { free(c->tr_in[i]); c->tr_in[i] = NULL; c->tr_k[i] = 0; } }
static void exp_reset(ExpCtx *c) {     /* empties the context for a new seed/a new line */
    if (!c->v) exp_alloc_default(c);
    if (c->tr_in) exp_trace_clear(c, c->n);
    c->n = 0; c->alen = 0; c->bytes = 0; c->ovf = 0; c->pqn = c->pqi = 0;
    if (c->nxa) { for (int i = 0; i < c->nxa; i++) free(c->xa[i]); c->nxa = 0; }
    if (c->arena0) { c->arena = c->arena0; c->acap = c->acap0; }
    if (++c->gen == 0) { for (unsigned i = 0; i < c->hsize; i++) c->hs[i].gen = 0; c->gen = 1; }   /* generation: no memset */
}
/* PER-LINE expansion context (one per thread), in arena mode: no malloc per line. The tables start small
 * (the variants of ONE line are enough) and grow by themselves: no cap per line. */
#define EXP_LINE_HSIZE (1 << 15)        /* initial hash slots per line (doubles by itself) */
#define EXP_LINE_CAP   16384            /* initial variants per line (grows by itself) */
#define EXP_LINE_ARENA (16u << 20)      /* 16 MB of arena per thread; if a line produces more, another one is opened (no malloc per line in the normal case) */
/* a context with a first arena of 'arena' bytes (the next ones, if a reset does not come first, are as big) */
static ExpCtx *exp_ctx_new_arena(size_t arena) {
    ExpCtx *c = (ExpCtx *)calloc(1, sizeof *c); if (!c) return NULL;
    c->cap = EXP_LINE_CAP; c->hsize = EXP_LINE_HSIZE; c->hmask = EXP_LINE_HSIZE - 1; c->gen = 0; c->acap = arena; c->alen = 0;
    c->v = (char **)malloc(sizeof(char *) * (size_t)c->cap);
    c->hs = (ExpSlot *)calloc((size_t)c->hsize, sizeof(ExpSlot));   /* gen 0; the first exp_reset moves to 1, so no "valid" slot */
    c->arena = (char *)malloc(c->acap); c->arena0 = c->arena; c->acap0 = c->acap;
    if (!c->v || !c->hs || !c->arena) { free(c->v); free(c->hs); free(c->arena); free(c); return NULL; }
    return c;
}
static ExpCtx *exp_ctx_new(void) { return exp_ctx_new_arena(EXP_LINE_ARENA); }
static void exp_ctx_free(ExpCtx *c);
/* frees the tables of an expansion context and zeroes it (without freeing the structure: it is also needed for the embedded ones, like GEXP) */
static void exp_ctx_wipe(ExpCtx *c) { if (c->tr_in) { exp_trace_clear(c, c->tr_cap); free(c->tr_in); free(c->tr_k); c->tr_in = NULL; c->tr_k = NULL; c->tr_cap = 0; } exp_ctx_free((ExpCtx *)c->tmp); exp_ctx_free((ExpCtx *)c->post); for (int i = 0; i < c->nxa; i++) free(c->xa[i]); for (int i = 0; i < 16; i++) free(c->pq[i]); free(c->xa); free(c->v); free(c->hs); free(c->arena0); free(c->wb); free(c->ib); free(c->kb); memset(c, 0, sizeof *c); }
static void exp_ctx_free(ExpCtx *c) { if (!c) return; exp_ctx_wipe(c); free(c); }
static void exp_grow_hash(ExpCtx *c) {             /* table half full: doubles and reinserts the current variants */
    if (c->hsize >= (1u << 31)) exp_oom();             /* (more than a billion variants in one table) */
    unsigned ns = c->hsize * 2, nm = ns - 1; ExpSlot *nh = (ExpSlot *)calloc((size_t)ns, sizeof(ExpSlot));
    if (!nh) exp_oom();
    for (unsigned i = 0; i < c->hsize; i++) if (c->hs[i].gen == c->gen) { unsigned sl = c->hs[i].hash & (unsigned)nm; while (nh[sl].gen == (unsigned)c->gen) sl = (sl + 1) & (unsigned)nm; nh[sl] = c->hs[i]; }
    free(c->hs); c->hs = nh; c->hsize = ns; c->hmask = nm;
}
static void exp_reserve(ExpCtx *c, long n) {           /* room for about n variants: the hash and the array are sized now instead of doubling many times */
    if (n <= c->cap && (size_t)n * 2 <= (size_t)c->hsize) return;
    if (n > c->cap) { char **nv = (char **)realloc(c->v, sizeof(char *) * (size_t)n); if (!nv) exp_oom(); c->v = nv; c->cap = (int)n; }
    while ((size_t)n * 2 > (size_t)c->hsize) exp_grow_hash(c);
}
static int exp_add_x(ExpCtx *c, const char *s, unsigned hh, char *own) {       /* hh = exp_hash(s). 1 = new, 0 = already present. It no longer has a cap: it grows as long as there is memory (if it runs out, a clear error) */
    unsigned slot = hh & (unsigned)c->hmask;
    while (c->hs[slot].gen == (unsigned)c->gen) { const ExpSlot *e = &c->hs[slot]; if (e->hash == hh && !strcmp(c->v[e->idx], s)) { if (c->track && e->idx < c->tn0) c->pm[e->idx] = 1; return 0; } slot = (slot + 1) & (unsigned)c->hmask; }
    if (c->blimit && !c->arena) { c->bytes += strlen(s) + 49; if (c->bytes > c->blimit) { c->ovf = 1; return -1; } }   /* memory cap (string + malloc + pointer + hash + element of the set) */
    if (c->n >= c->cap) { if (c->cap > INT_MAX / 2) exp_oom(); int nc = c->cap * 2; char **nv = (char **)realloc(c->v, sizeof(char *) * (size_t)nc); if (!nv) exp_oom(); c->v = nv; c->cap = nc; }
    char *cp;
    if (c->arena) {
        size_t len = strlen(s) + 1;
        if (c->alen + len > c->acap) {                 /* arena full: another one is opened (the old one stays, with the strings already handed out) */
            size_t nsz = c->acap0 ? c->acap0 : ((size_t)1 << 20); if (nsz < len) nsz = len;
            char *na = (char *)malloc(nsz); if (!na) exp_oom();
            if (c->nxa >= c->cxa) { c->cxa = c->cxa ? c->cxa * 2 : 8; c->xa = (char **)realloc(c->xa, sizeof(char *) * (size_t)c->cxa); if (!c->xa) exp_oom(); }
            c->xa[c->nxa++] = na; c->arena = na; c->acap = nsz; c->alen = 0;
        }
        cp = c->arena + c->alen; memcpy(cp, s, len); c->alen += len; c->bytes += len - 1;
    }
    else cp = own ? own : xstrdup(s);
    c->v[c->n] = cp; c->hs[slot].idx = c->n; c->hs[slot].hash = hh; c->hs[slot].gen = (unsigned)c->gen; c->n++;
    if ((size_t)c->n * 2 > (size_t)c->hsize) exp_grow_hash(c);
    return 1;
}
static int exp_add(ExpCtx *c, const char *s) { return exp_add_x(c, s, exp_hash(s), NULL); }
/* the same as exp_add, for long runs of insertions (the composites): the string waits in a ring of 16 while the slot of the table it hashes to is brought into the cache
 * (the table of millions of variants is far bigger than the cache: the probe was the whole cost). exp_flush enters the strings still waiting: before reading c->n or c->v */
static void exp_flush(ExpCtx *c) { while (c->pqn) { int i = c->pqi; exp_add_x(c, c->pq[i], c->pqh[i], NULL); c->pqi = (i + 1) & 15; c->pqn--; } }
static void exp_add_pf(ExpCtx *c, const char *s, size_t len) {
    unsigned hh = exp_hash(s); __builtin_prefetch(&c->hs[hh & (unsigned)c->hmask]);
    if (c->pqn == 16) { int i = c->pqi; exp_add_x(c, c->pq[i], c->pqh[i], NULL); c->pqi = (i + 1) & 15; c->pqn--; }
    int w = (c->pqi + c->pqn) & 15;
    if (len + 1 > c->pqc[w]) { c->pqc[w] = len * 2 + 32; c->pq[w] = (char *)xrealloc(c->pq[w], c->pqc[w]); }
    memcpy(c->pq[w], s, len + 1); c->pqh[w] = hh; c->pqn++;
}
/* the integer work buffer of the context: at least n entries (kept between calls, as exp_buf) */
static int *exp_ibuf(ExpCtx *c, size_t n) {
    if (n > c->ibn) { size_t nc = c->ibn ? c->ibn : 64; while (nc < n) nc *= 2; int *nb = (int *)realloc(c->ib, nc * sizeof(int)); if (!nb) exp_oom(); c->ib = nb; c->ibn = nc; }
    return c->ib;
}
/* emits all the subsequences of s[0..n) deleting from 'need' (the minimum deletions still to do) to 'budget' characters (keep/delete recursion) */
static int exp_sub(ExpCtx *c, const char *s, int n, int i, int budget, int need, char *out, int m) {
    if (need > n - i) return 0;                                           /* not enough characters left to delete */
    if (i == n) { out[m] = 0; return exp_add(c, out) == -1 ? -1 : 0; }
    out[m] = s[i];
    if (exp_sub(c, s, n, i + 1, budget, need, out, m + 1) == -1) return -1;    /* keep s[i] */
    if (budget > 0 && exp_sub(c, s, n, i + 1, budget - 1, need > 0 ? need - 1 : 0, out, m) == -1) return -1;  /* delete s[i] */
    return 0;
}
/* change: up to 'budget' positions replaced with a character of the list cs[0..ncs) (length unchanged) */
static int exp_change(ExpCtx *c, const char *s, int n, int i, int budget, int need, const char *cs, int ncs, char *out) {
    if (need > n - i) return 0;
    if (i == n) { out[n] = 0; return exp_add(c, out) == -1 ? -1 : 0; }
    out[i] = s[i];
    if (exp_change(c, s, n, i + 1, budget, need, cs, ncs, out) == -1) return -1;          /* keep s[i] */
    if (budget > 0) for (int k = 0; k < ncs; k++) {                                 /* or replace (consumes 1) */
        if (cs[k] == s[i]) continue;                                                /* null replacement: already covered by 'keep' */
        out[i] = cs[k];
        if (exp_change(c, s, n, i + 1, budget - 1, need > 0 ? need - 1 : 0, cs, ncs, out) == -1) return -1;
    }
    return 0;
}
/* swaps (adjacent if any==0, otherwise any two positions): level-by-level BFS up to 'budget' */
static int exp_swaps_bfs(ExpCtx *c, int budget, int maxd, int minc, int *keep_from) {   /* level-by-level BFS; *keep_from = where level minc begins (-1 = never reached) */
    char *buf = NULL; size_t bcap = 0;
    int fs = 0, fe = c->n; if (keep_from) *keep_from = minc == 0 ? 0 : -1;
    for (int d = 0; d < budget && fs < fe; d++) {
        for (int x = fs; x < fe; x++) {
            const char *s = c->v[x]; int n = (int)strlen(s);
            exp_buf(&buf, &bcap, (size_t)n + 1);
            if (!ascii_only(s)) {                                  /* UTF-8: whole characters are swapped */
                int *bnd = exp_ibuf(c, (size_t)n + 2);
                int nch = u8_bounds(s, n, bnd);
                for (int p = 0; p < nch; p++) {
                    long long qq = (long long)p + 1 + maxd; int qhi = qq > nch ? nch : (int)qq;
                    for (int q = p + 1; q < qhi; q++) {
                        int lp = bnd[p + 1] - bnd[p], lq = bnd[q + 1] - bnd[q];
                        if (lp == lq && !memcmp(s + bnd[p], s + bnd[q], (size_t)lp)) continue;      /* null swap */
                        int m = 0;
                        memcpy(buf + m, s, (size_t)bnd[p]); m += bnd[p];
                        memcpy(buf + m, s + bnd[q], (size_t)lq); m += lq;
                        memcpy(buf + m, s + bnd[p + 1], (size_t)(bnd[q] - bnd[p + 1])); m += bnd[q] - bnd[p + 1];
                        memcpy(buf + m, s + bnd[p], (size_t)lp); m += lp;
                        memcpy(buf + m, s + bnd[q + 1], (size_t)(n - bnd[q + 1])); m += n - bnd[q + 1];
                        buf[m] = 0; exp_add(c, buf);
                    }
                }
                continue;
            }
            for (int p = 0; p < n; p++) {
                long long qq = (long long)p + 1 + maxd; int qhi = qq > n ? n : (int)qq;     /* maximum distance maxd (1: only q=p+1); never q>=n */
                for (int q = p + 1; q < qhi; q++) {
                    if (s[p] == s[q]) continue;                        /* null swap */
                    memcpy(buf, s, (size_t)n); char t = buf[p]; buf[p] = buf[q]; buf[q] = t; buf[n] = 0;
                    exp_add(c, buf);
                }
            }
        }
        fs = fe; fe = c->n;
        if (keep_from && d + 1 == minc) *keep_from = fs;
    }
    free(buf);
    return 0;
}
/* swaps (adjacent, or at maximum distance maxd) up to 'budget'; minc >= 1: only the strings that require AT LEAST minc swaps (the minimum distance from the starting one), seed by seed */
/* remove per character (UTF-8) */
static int exp_sub_u(ExpCtx *c, const char *s, const int *bnd, int nch, int i, int budget, int need, char *out, int m) {
    if (c->ovf) return -1;
    if (need > nch - i) return 0;
    if (i == nch) { out[m] = 0; exp_add(c, out); return 0; }
    int l = bnd[i + 1] - bnd[i];
    memcpy(out + m, s + bnd[i], (size_t)l);
    exp_sub_u(c, s, bnd, nch, i + 1, budget, need, out, m + l);                       /* keep the character */
    if (budget > 0) exp_sub_u(c, s, bnd, nch, i + 1, budget - 1, need > 0 ? need - 1 : 0, out, m);       /* delete it */
    return 0;
}
static void exp_remove_one(ExpCtx *c, const char *s, int R, int need, char **bb, size_t *bc) {      /* the subsequences of s with need..R characters deleted */
    int n = (int)strlen(s); char *buf = exp_buf(bb, bc, (size_t)n + 2);
    if (ascii_only(s)) { exp_sub(c, s, n, 0, R, need, buf, 0); return; }
    int *bnd = exp_ibuf(c, (size_t)n + 2);
    int nch = u8_bounds(s, n, bnd); exp_sub_u(c, s, bnd, nch, 0, R, need, buf, 0);
}
/* change by characters (UTF-8): the list is made of whole characters */
static int exp_change_u(ExpCtx *c, const char *s, const int *bnd, int nch, int i, int budget, int need, const U8Unit *cu, int ncu, char *out, int m) {
    if (c->ovf) return -1;
    if (need > nch - i) return 0;
    if (i == nch) { out[m] = 0; exp_add(c, out); return 0; }
    int l = bnd[i + 1] - bnd[i];
    memcpy(out + m, s + bnd[i], (size_t)l);
    exp_change_u(c, s, bnd, nch, i + 1, budget, need, cu, ncu, out, m + l);           /* keep the character */
    if (budget > 0) for (int k = 0; k < ncu; k++) {                             /* or replace it (consumes 1) */
        if (cu[k].l == l && !memcmp(cu[k].p, s + bnd[i], (size_t)l)) continue;  /* null replacement */
        memcpy(out + m, cu[k].p, (size_t)cu[k].l);
        exp_change_u(c, s, bnd, nch, i + 1, budget - 1, need > 0 ? need - 1 : 0, cu, ncu, out, m + cu[k].l);
    }
    return 0;
}
static void exp_change_one(ExpCtx *c, const char *s, int K, int need, const char *chset, char **bb, size_t *bc) {
    int n = (int)strlen(s), ncs = (int)strlen(chset);
    if (ascii_only(s) && ascii_only(chset)) { char *buf = exp_buf(bb, bc, (size_t)n + 2); exp_change(c, s, n, 0, K, need, chset, ncs, buf); return; }
    char *buf = exp_buf(bb, bc, (size_t)n * 4 + 4);                              /* each character can become a 4-byte one */
    int *bnd = exp_ibuf(c, (size_t)n + 2); U8Unit *cu = (U8Unit *)xmalloc(sizeof(U8Unit) * (size_t)(ncs + 1));
    int nch = u8_bounds(s, n, bnd), ncu = 0;
    for (int i = 0; i < ncs; ) { int l = u8_clen((const unsigned char *)chset + i, ncs - i); cu[ncu].p = chset + i; cu[ncu].l = l; ncu++; i += l; }
    exp_change_u(c, s, bnd, nch, 0, K, need, cu, ncu, buf, 0); free(cu);
}
/* 1 if the set has at least one function (a step that does something) */
static int has_transform(MosaicCtx *sx, int i) { for (const Step *s = STEPS[i]; s; s = s->next) if (step_active(s)) return 1; return 0; }       /* the set has functions (any step does something) */
/* replace(each ...) and leet: each occurrence replaced or not (all the combinations), from need to budget of them; mt[i]: the rule that matches at i, found once per string */
typedef struct { ExpCtx *c; const ReplaceList *L; const char *s; const int *mt; char *out; int n; } RepWalk;
static int rep_each(const RepWalk *W, int i, int m, int budget, int need) {
    if (need > W->n - i) return 0;
    if (i == W->n) { W->out[m] = 0; return exp_add(W->c, W->out) == -1 ? -1 : 0; }
    int r = W->mt[i];
    W->out[m] = W->s[i]; if (rep_each(W, i + 1, m + 1, budget, need) == -1) return -1;   /* keep the character */
    if (r < 0 || budget <= 0) return 0;
    int tl = W->L->tlen[r]; if (tl == 1) W->out[m] = W->L->to[r][0]; else memcpy(W->out + m, W->L->to[r], (size_t)tl);          /* (one byte, as leet: no call) */
    return rep_each(W, i + W->L->flen[r], m + tl, budget - 1, need > 0 ? need - 1 : 0);
}
static void exp_replace_each(ExpCtx *c, const ReplaceList *L, const char *s, int n, char *out, int budget, int need) {
    int *mt = exp_ibuf(c, (size_t)n + 1); for (int i = 0; i < n; i++) mt[i] = replace_match(L, s, n, i);
    RepWalk W = { c, L, s, mt, out, n }; rep_each(&W, 0, 0, budget, need);
}
/* the steps of the pipeline, all "in place": each starts from what is in c (originals and variants from before) and ADDS its variants. A step is this sequence; the first
 * step starts from the seeds (see exp_pipeline_impl), the others from what the previous ones left. */
/* ---- PARTITIONS: application. extract and drop REPLACE the current variants with those that satisfy the counts (the original stays only if it satisfies them) ---------------------- */
static void pu_free(PUnits *u) { free(u->bs); free(u->be); free(u->mem); free(u->rr); }
static void part_units(const PartDef *d, const char *s, PUnits *u) {
    int slen = (int)strlen(s);
    u->bs = (int *)xmalloc(sizeof(int) * (size_t)(slen + 2)); u->be = (int *)xmalloc(sizeof(int) * (size_t)(slen + 2)); u->rr = (int *)xmalloc(sizeof(int) * (size_t)(slen + 2)); u->mem = (uint64_t *)xmalloc(((size_t)slen + 2) * (2 * sizeof(uint64_t) + 2));   /* after mem: the pieces as strings */
    memset(u->mem, 0, ((size_t)slen + 2) * sizeof(uint64_t));
    u->n = px_units(s, d->sep, d->seplen, d->tok, d->ix, u->bs, u->be);        /* the pieces: the parts between separators, or the characters / strings of the classes (the longest wins) */
    const char **ps = (const char **)(u->mem + slen + 2); SlotCtx z; XEnv e; px_objects(s, u->bs, u->be, u->n, (char *)(ps + u->n + 1), ps, &z, &e);
    for (int c = 0; c < d->ncls; c++) for (int k = 0; k < u->n; k++) { z.pos = k + 1; e.str = ps[k]; if (pe_xobj(d->cx[c], &e)) u->mem[k] |= (uint64_t)1 << c; }       /* a piece is in EVERY class that holds for it */
    for (int k = u->n - 1; k >= 0; k--) {
        int same = k + 1 < u->n && u->mem[k] == u->mem[k + 1] && u->be[k] - u->bs[k] == u->be[k + 1] - u->bs[k + 1] && !memcmp(s + u->bs[k], s + u->bs[k + 1], (size_t)(u->be[k] - u->bs[k]));
        u->rr[k] = same ? u->rr[k + 1] + 1 : 0;
    }
}
/* ps: the piece before is IDENTICAL to this one and was skipped. Among identical and adjacent pieces it does not matter WHICH ones are kept (the result is the same): the first ones are always kept, so a row of
 * equal pieces does not multiply the choices (C(52,10) choices of 'a' in 'aaaa...' become one). The feasibility takes into account that, once a piece is skipped, the rest of its row is lost.
 * A piece in none of the classes of the operation is not a choice: extract skips it, drop keeps it. A piece in several of them counts in each. */
static void part_dfs(MosaicCtx *sx, PDfs *D, int i, size_t m, int nk, int ps) {
    const PUnits *u = D->u;
    if (++D->steps == 200000000ULL) { if (!sx->pe_warn_steps) { sx->pe_warn_steps = 1; mosaic_msg(sx, "WARNING: '%s' on an element of %d pieces is exploring a very large number of choices (more than 2e8 steps):\n"
                                                                                                             "  it may take a lot of time and memory.\n", D->kind == PK_DROP ? "drop" : "extract", u->n); } }
    if (D->nfull == D->n1) {                                         /* no piece of the named classes can be kept any more: the rest is decided (only those to be always kept are kept) */
        if (D->s3[i]) for (int j = i; j < u->n; j++) if (D->kind == PK_DROP && !(u->mem[j] & D->named)) {
            if (D->d->seplen && nk > 0) { memcpy(D->out + m, D->d->sep, (size_t)D->d->seplen); m += (size_t)D->d->seplen; }
            memcpy(D->out + m, D->s + u->bs[j], (size_t)(u->be[j] - u->bs[j])); m += (size_t)(u->be[j] - u->bs[j]); nk++;
        }
        D->out[m] = 0; exp_add(D->t, D->out); return;
    }
    if (i == u->n) { for (int c = 0; c < D->nc; c++) if (((D->named >> c) & 1) && D->cnt[c] < D->klo[c]) return; D->out[m] = 0; exp_add(D->t, D->out); return; }
    uint64_t mk = u->mem[i] & D->named; int ul = u->be[i] - u->bs[i], rr = u->rr[i], can_keep, can_skip;
    if (!mk) { can_keep = D->kind == PK_DROP; can_skip = !can_keep; }
    else {
        can_keep = !ps; can_skip = 1;
        for (uint64_t b = mk; b; b &= b - 1) {
            int c = __builtin_ctzll(b);
            if (D->cnt[c] >= D->khi[c]) can_keep = 0;
            if (D->cnt[c] + D->suf[(size_t)(i + 1) * D->nc + c] - rr < D->klo[c]) can_skip = 0;
        }
    }
    if (can_keep) {
        size_t m2 = m;
        if (D->d->seplen && nk > 0) { memcpy(D->out + m2, D->d->sep, (size_t)D->d->seplen); m2 += (size_t)D->d->seplen; }
        memcpy(D->out + m2, D->s + u->bs[i], (size_t)ul); m2 += (size_t)ul;
        for (uint64_t b = mk; b; b &= b - 1) { int c = __builtin_ctzll(b); D->cnt[c]++; if (D->cnt[c] == D->khi[c]) D->nfull++; }
        part_dfs(sx, D, i + 1, m2, nk + 1, 0);
        for (uint64_t b = mk; b; b &= b - 1) { int c = __builtin_ctzll(b); if (D->cnt[c] == D->khi[c]) D->nfull--; D->cnt[c]--; }
    }
    if (can_skip) part_dfs(sx, D, i + 1, m, nk, rr > 0);
}
static void part_apply_one(MosaicCtx *sx, ExpCtx *t, const PartOp *op, const char *s) {
    const PartDef *d = op->def; PUnits u; part_units(d, s, &u);
    int nc = d->ncls, slen = (int)strlen(s);
    int *buf = (int *)xcalloc((size_t)nc * 5 + (size_t)(u.n + 2) * (size_t)nc, sizeof(int));
    int *cn = buf, *klo = buf + nc, *khi = buf + 2 * nc, *cnt = buf + 3 * nc, *lst = buf + 4 * nc, *suf = buf + 5 * nc; uint64_t named = 0;
    for (int q = 0; q < op->ncon; q++) named |= (uint64_t)1 << op->cls[q];
    for (int k = 0; k < u.n; k++) for (uint64_t b = u.mem[k]; b; b &= b - 1) cn[__builtin_ctzll(b)]++;
    for (int k = u.n - 1; k >= 0; k--) { for (int c = 0; c < nc; c++) suf[(size_t)k * nc + c] = suf[(size_t)(k + 1) * nc + c] + (int)((u.mem[k] >> c) & 1); }
    int ok = 1;
    for (int q = 0; q < op->ncon && ok; q++) {                        /* required count reduced to this element: 'all' = as many as there are, open hi = as many as there are */
        int c = op->cls[q]; long L = op->all[q] ? cn[c] : op->lo[q], H = op->all[q] ? cn[c] : (op->hi[q] < 0 ? cn[c] : op->hi[q]);
        if (H > cn[c]) H = cn[c];
        if (L > cn[c] || L > H) { ok = 0; break; }
        lst[c] = 1;
        if (op->kind == PK_DROP) { klo[c] = (int)(cn[c] - H); khi[c] = (int)(cn[c] - L); }               /* removing between L and H = keeping between n-H and n-L */
        else { klo[c] = (int)L; khi[c] = (int)H; }
    }
    if (ok) {
        int *s3 = (int *)xcalloc((size_t)u.n + 1, sizeof(int));     /* s3[i]: pieces to keep always (those of no named class, in 'drop') from i onwards */
        for (int k = u.n - 1; k >= 0; k--) s3[k] = s3[k + 1] + (op->kind == PK_DROP && !(u.mem[k] & named));
        int n1 = 0, nfull = 0; for (int c = 0; c < nc; c++) if (lst[c]) { n1++; if (khi[c] == 0) nfull++; }
        char *out = (char *)xmalloc((size_t)slen + 1);
        PDfs D = { t, s, &u, d, named, nc, klo, khi, cnt, suf, out, nfull, n1, s3, 0, op->kind }; part_dfs(sx, &D, 0, 0, 0, 0);
        free(out); free(s3);
    }
    free(buf); pu_free(&u);
}
static void exp_pass_part(MosaicCtx *sx, ExpCtx *c, const Step *p) {               /* the operations of the step, in the written order: each adds its results (with only they take the place of the variants) */
    for (int k = 0; k < p->npops; k++) {
        ExpCtx *t = (ExpCtx *)c->tmp; if (!t) { t = exp_ctx_new(); if (!t) exp_oom(); c->tmp = t; }
        exp_reset(t);
        for (int x = 0; x < c->n; x++) part_apply_one(sx, t, p->pops[k], c->v[x]);
        if (p->fns->only) { if (!c->arena) for (int x = 0; x < c->n; x++) free(c->v[x]); exp_reset(c); }
        for (int y = 0; y < t->n; y++) exp_add(c, t->v[y]);
    }
}
static void exp_pass_replace(ExpCtx *c, const Step *p, char **bb, size_t *bc) {   /* replace with a count and leet, on everything that is there */
    const ReplaceList *L = p->rl; int snap = L ? c->n : 0; StepFns xr;
    for (int x = 0; x < snap; x++) {
        const char *s = c->v[x]; int n = (int)strlen(s); char *buf = exp_buf(bb, bc, (size_t)n * (size_t)L->tmax + 2); const StepFns *xe = fx_for(p->fns, s, &xr);
        if (xe == p->fns) exp_replace_each(c, L, s, n, buf, L->maxk > 0 ? L->maxk : INT_MAX, L->mink);
        else if (xe) exp_replace_each(c, L, s, n, buf, xe->cmx < INT_MAX ? (int)xe->cmx : INT_MAX, xe->mincnt);
    }
}
static void exp_pass_remove(ExpCtx *c, const StepFns *x, char **bb, size_t *bc) {     /* (zero deletions give the string itself, which is there already: only with only it counts) */
    int n0 = c->n; StepFns xr;
    for (int k = 0; k < n0; k++) { const StepFns *xe = fx_for(x, c->v[k], &xr); if (xe) exp_remove_one(c, c->v[k], xe->remove, xe->mincnt ? xe->mincnt : !c->track, bb, bc); }
}
/* swap(...) with a minimum, or when its numbers depend on len: seed by seed (the order of the variants is that of the levels of each seed) */
static void exp_swaps_each(ExpCtx *c, const StepFns *x) {
    int snap = c->n; StepFns xr; ExpCtx *t = (ExpCtx *)c->tmp; if (!t) { t = exp_ctx_new(); if (!t) exp_oom(); c->tmp = t; }
    for (int k = 0; k < snap; k++) {
        const StepFns *xe = fx_for(x, c->v[k], &xr); if (!xe) continue;
        char *seed = xstrdup(c->v[k]); int kf;
        exp_reset(t); exp_add(t, seed); free(seed);
        exp_swaps_bfs(t, xe->swap ? xe->swap : xe->swapany, xe->swap ? (xe->swapd ? xe->swapd : 1) : INT_MAX, xe->mincnt, &kf);
        if (kf >= 0) for (int q = kf; q < t->n; q++) exp_add(c, t->v[q]);
    }
}
static void exp_pass_rest(ExpCtx *c, const Step *p, char **bb, size_t *bc) {   /* swap, swapany, change */
    const StepFns *x = p->fns; if (!x) return;
    if ((x->hasx || x->mincnt > 0) && (x->swap > 0 || x->swapany > 0)) exp_swaps_each(c, x);
    else if (x->swap > 0) exp_swaps_bfs(c, x->swap, x->swapd ? x->swapd : 1, 0, NULL);         /* adjacent swaps (or at maximum distance k) */
    else if (x->swapany > 0) exp_swaps_bfs(c, x->swapany, INT_MAX, 0, NULL);                   /* swaps of any two characters */
    if (x->change > 0 && x->chset && x->chset[0]) {
        int snap = c->n;
        StepFns xr;
        for (int k = 0; k < snap; k++) { const StepFns *xe = fx_for(x, c->v[k], &xr); if (xe) exp_change_one(c, c->v[k], xe->change, xe->mincnt, x->chset, bb, bc); }
    }
}

