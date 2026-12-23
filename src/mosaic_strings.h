/* mosaic_strings.h - a table of strings, each once: the elements of a set, the variants of an element */
#define EXP_LINE_HSIZE (1 << 15)        /* initial hash slots per line (doubles by itself) */
#define EXP_LINE_CAP   16384            /* initial variants per line (grows by itself) */
#define EXP_LINE_ARENA (16u << 20)      /* 16 MB of arena per thread; if a line produces more, another one is opened (no malloc per line in the normal case) */
static void exp_alloc_default(ExpCtx *c) {         /* context not allocated yet (global GEXP, PE_COLL, accumulators): small initial tables, then they grow */
    c->cap = 32; c->v = (char **)xmalloc(sizeof(char *) * (size_t)c->cap);
    if (!c->hs) { c->hsize = 64; c->hmask = c->hsize - 1; c->hs = (ExpSlot *)xcalloc((size_t)c->hsize, sizeof(ExpSlot)); }
    c->acap0 = c->acap = 512; c->arena0 = c->arena = (char *)xmalloc(c->acap); c->alen = 0;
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
/* PER-LINE expansion context (one per thread): no malloc per line. The tables start small
 * (the variants of ONE line are enough) and grow by themselves: no cap per line. */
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
static void exp_ctx_wipe(ExpCtx *c) { if (c->tr_in) { exp_trace_clear(c, c->tr_cap); free(c->tr_in); free(c->tr_k); c->tr_in = NULL; c->tr_k = NULL; c->tr_cap = 0; } exp_ctx_free((ExpCtx *)c->tmp); exp_ctx_free((ExpCtx *)c->post); for (int i = 0; i < c->nxa; i++) free(c->xa[i]); for (int i = 0; i < 16; i++) free(c->pq[i]); free(c->xa); free(c->copies); free(c->v); free(c->hs); free(c->arena0); free(c->wb); free(c->ib); free(c->kb); memset(c, 0, sizeof *c); }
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
/* the string k came again n times more: it stays one, and the table remembers it (the copies of a pool: [urn] {B, B, R}) */
static void exp_copy(ExpCtx *c, int k, int n) {
    if (!n) return;
    if (c->ncopies <= k) { int nn = 2 * (k + 1); c->copies = (int *)xrealloc(c->copies, sizeof(int) * (size_t)nn); memset(c->copies + c->ncopies, 0, sizeof(int) * (size_t)(nn - c->ncopies)); c->ncopies = nn; }
    c->copies[k] = c->copies[k] + n < 1000000 ? c->copies[k] + n : 1000000;
}
static int exp_add_x(ExpCtx *c, const char *s, unsigned hh) {       /* hh = exp_hash(s). 1 = new, 0 = already present. It grows as long as there is memory (if it runs out, a clear error) */
    unsigned slot = hh & (unsigned)c->hmask;
    while (c->hs[slot].gen == (unsigned)c->gen) { const ExpSlot *e = &c->hs[slot]; if (e->hash == hh && !strcmp(c->v[e->idx], s)) { if (c->track && e->idx < c->tn0) c->pm[e->idx] = 1; if (c->count) exp_copy(c, e->idx, 1); return 0; } slot = (slot + 1) & (unsigned)c->hmask; }
    size_t len = strlen(s) + 1;
    if (c->blimit && c->bytes + len + 48 > c->blimit) { c->ovf = 1; c->bytes = c->blimit + 1; return -1; }          /* the memory cap */
    if (c->n >= c->cap) { if (c->cap > INT_MAX / 2) exp_oom(); int nc = c->cap * 2; char **nv = (char **)realloc(c->v, sizeof(char *) * (size_t)nc); if (!nv) exp_oom(); c->v = nv; c->cap = nc; }
    if (c->alen + len > c->acap) {                     /* arena full: another one is opened, twice as big (the old one stays, with the strings already handed out) */
        size_t nsz = c->acap < EXP_LINE_ARENA ? c->acap * 2 : c->acap; if (nsz < len) nsz = len;
        if (c->nxa >= c->cxa) { c->cxa = c->cxa ? c->cxa * 2 : 8; c->xa = (char **)xrealloc(c->xa, sizeof(char *) * (size_t)c->cxa); }
        c->arena = c->xa[c->nxa++] = (char *)xmalloc(nsz); c->acap = nsz; c->alen = 0;
    }
    char *cp = (char *)memcpy(c->arena + c->alen, s, len); c->alen += len; c->bytes += len + 48;
    c->v[c->n] = cp; c->hs[slot].idx = c->n; c->hs[slot].hash = hh; c->hs[slot].gen = (unsigned)c->gen; c->n++;
    if ((size_t)c->n * 2 > (size_t)c->hsize) exp_grow_hash(c);
    return 1;
}
static int exp_add(ExpCtx *c, const char *s) { return exp_add_x(c, s, exp_hash(s)); }
/* the same as exp_add, for long runs of insertions (the composites): the string waits in a ring of 16 while the slot of the table it hashes to is brought into the cache
 * (the table of millions of variants is far bigger than the cache: the probe was the whole cost). exp_flush enters the strings still waiting: before reading c->n or c->v */
static void exp_flush(ExpCtx *c) { while (c->pqn) { int i = c->pqi; exp_add_x(c, c->pq[i], c->pqh[i]); c->pqi = (i + 1) & 15; c->pqn--; } }
static void exp_add_pf(ExpCtx *c, const char *s, size_t len) {
    unsigned hh = exp_hash(s); __builtin_prefetch(&c->hs[hh & (unsigned)c->hmask]);
    if (c->pqn == 16) { int i = c->pqi; exp_add_x(c, c->pq[i], c->pqh[i]); c->pqi = (i + 1) & 15; c->pqn--; }
    int w = (c->pqi + c->pqn) & 15;
    if (len + 1 > c->pqc[w]) { c->pqc[w] = len * 2 + 32; c->pq[w] = (char *)xrealloc(c->pq[w], c->pqc[w]); }
    memcpy(c->pq[w], s, len + 1); c->pqh[w] = hh; c->pqn++;
}
