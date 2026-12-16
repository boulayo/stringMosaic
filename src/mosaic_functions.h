/* mosaic_functions.h - the functions of a step and the mode only, which the pipeline runs (mosaic_pipeline.h).
 *
 * Each function is a step (Step) and works on EVERYTHING the previous steps produced; every function ADDS its results (S -> S + f(S)), and with only they take the place of the
 * strings (S -> f(S)): a string stays only if the function itself produces it. The functions that make a number of changes (remove, swap, change, insert, leet(K), swapcase(K),
 * replace(K, ...)) produce the strings with from min to max changes, zero changes (the string itself) when min is 0. The where(...) filter has no mode. */

static int fx_flip(uint32_t c) { uint32_t u = cp_upper(c); return (int)(u != c ? u : cp_lower(c)); }
/* swapcase(min, max): every letter may change case, from "need" to "budget" letters (budget = INT_MAX: all the combinations) */
static int fx_casek(ExpCtx *c, const char *s, const int *bnd, int nch, int i, int budget, int need, char *out, int m) {
    if (c->ovf) return -1;
    if (need > nch - i) return 0;
    if (i == nch) { out[m] = 0; return exp_add(c, out) == -1 ? -1 : 0; }
    const unsigned char *p = (const unsigned char *)s + bnd[i]; int l = bnd[i + 1] - bnd[i];
    memcpy(out + m, p, (size_t)l);
    if (fx_casek(c, s, bnd, nch, i + 1, budget, need, out, m + l) == -1) return -1;                  /* as it is */
    if (budget > 0 && !(l == 1 && p[0] >= 0x80)) {
        uint32_t cp = u8_dec(p, l); uint32_t f = (uint32_t)fx_flip(cp);
        if (f != cp) { int nm = m + u8_enc(f, out + m); if (fx_casek(c, s, bnd, nch, i + 1, budget - 1, need > 0 ? need - 1 : 0, out, nm) == -1) return -1; }   /* changed */
    }
    return 0;
}
/* insert(K, {..}): up to K characters of the set inserted at any position (also at the head and at the tail, also next to each other). Each string comes from a single path:
 * in every "gap" between the characters (g = 0..nch) zero or more characters are inserted in sequence, then we move on; the duplicates of a STRING (same string from two paths) are removed by exp_add */
static int fx_insrec(ExpCtx *c, const char *s, const int *bnd, int nch, const char *cs, const int *cb, int ncs, int g, int r, int need, char *out, int m) {
    if (c->ovf) return -1;
    if (need > r) return 0;                                                   /* not enough characters can be inserted any more */
    if (g == nch) { if (need <= 0) { out[m] = 0; if (exp_add(c, out) == -1) return -1; } }
    else { int l = bnd[g + 1] - bnd[g]; memcpy(out + m, s + bnd[g], (size_t)l); if (fx_insrec(c, s, bnd, nch, cs, cb, ncs, g + 1, r, need, out, m + l) == -1) return -1; }
    if (r > 0) for (int k = 0; k < ncs; k++) { int l = cb[k + 1] - cb[k]; memcpy(out + m, cs + cb[k], (size_t)l); if (fx_insrec(c, s, bnd, nch, cs, cb, ncs, g, r - 1, need > 0 ? need - 1 : 0, out, m + l) == -1) return -1; }
    return 0;
}
/* substring: the substrings of n characters (range) at every position (sany); left / right (subend = 1 / -1): those that start at the first / end at the last character. A number can be a calculation on the element: len
 * in it is the number of characters of the element, also when the set has pieces (the numbers themselves count pieces) */
static void fx_substring(ExpCtx *c, const char *s, const StepFns *x0, char **bb, size_t *bc) {
    int n = (int)strlen(s); int *bs = exp_ibuf(c, ((size_t)n + 2) * 3);
    int *be = bs + n + 2, *bnd = be + n + 2; int L;
    const PartDef *d = (const PartDef *)x0->part_def;
    if (d && (d->seplen || d->ntok)) L = px_units(s, d->sep, d->seplen, d->tok, d->ix, bs, be);       /* the pieces of the set: strings of the classes, parts between separators */
    else { L = u8_bounds(s, n, bnd); for (int k = 0; k < L; k++) { bs[k] = bnd[k]; be[k] = bnd[k + 1]; } }
    StepFns xr; const StepFns *x = x0; if (x0->hasx) { if (fx_resolve(x0, s, &xr)) return; x = &xr; }
    if (!x->sany) {                                                            /* left(min, max): subend = 1, the substrings that start at the first character; right(min, max): subend = -1, those that end at the last one */
        long st = x->subend; char *buf = exp_buf(bb, bc, (size_t)n + 2);    /* lengths beyond the element give the whole element, as LEFT('anna', 5) in SQL and 'anna'[:5] in Python */
        for (long len = x->sn0 < L ? x->sn0 : L, hi = x->sn1 > L ? L : x->sn1; len <= hi; len++) {
            int b0 = !len ? 0 : st > 0 ? bs[0] : bs[L - len], b1 = !len ? 0 : st > 0 ? be[len - 1] : be[L - 1];
            memcpy(buf, s + b0, (size_t)(b1 - b0)); buf[b1 - b0] = 0; exp_add(c, buf);
        }
        return;
    }
    long a1 = 1, a2 = L;
    if (a1 <= a2 && fx_sub_windows(c, s, x, bs, be, L, a1, a2, bb, bc)) return;   /* a where(...) right after: only the windows that can pass it */
    char *buf = exp_buf(bb, bc, (size_t)n + 2);
    for (long a = a1; a <= a2; a++) {
        long maxlen = (long)L - a + 1; long lo = x->sn0, hi = x->sn1 == LONG_MAX || x->sn1 > maxlen ? maxlen : x->sn1;
        for (long len = lo; len <= hi; len++) {
            int b0 = bs[a - 1], b1 = len > 0 ? be[a - 2 + len] : bs[a - 1];
            memcpy(buf, s + b0, (size_t)(b1 - b0)); buf[b1 - b0] = 0; exp_add(c, buf);
        }
    }
}
static int fx_keep(MosaicCtx *sx, const StepFns *x, const char *v) {                            /* where(...): does the variant stay? */
    if (x->widx) return 1;                                                                        /* a where with idx: applied to the listed elements before the functions (expand_one) */
    return fx_where_ok(sx, x, v);
}
static void fx_filter(ExpCtx *c, const unsigned char *keep) {                  /* keeps the variants with keep[i] (the order is preserved) and rebuilds the hash */
    int k = 0;
    for (int i = 0; i < c->n; i++) {
        if (c->tr_in && i < c->tr_cap) { if (keep[i]) { c->tr_in[k] = c->tr_in[i]; c->tr_k[k] = c->tr_k[i]; if (k != i) { c->tr_in[i] = NULL; c->tr_k[i] = 0; } } else { free(c->tr_in[i]); c->tr_in[i] = NULL; c->tr_k[i] = 0; } }
        if (keep[i]) c->v[k++] = c->v[i]; else if (!c->arena) free(c->v[i]);
    }
    c->n = k;
    if (++c->gen == 0) { for (unsigned i = 0; i < c->hsize; i++) c->hs[i].gen = 0; c->gen = 1; }
    for (int x = 0; x < c->n; x++) { unsigned hh = exp_hash(c->v[x]), sl = hh & (unsigned)c->hmask; while (c->hs[sl].gen == (unsigned)c->gen) sl = (sl + 1) & (unsigned)c->hmask; c->hs[sl].idx = x; c->hs[sl].hash = hh; c->hs[sl].gen = (unsigned)c->gen; }
}
/* the new functions of the step, on everything there is */
static void fx_pass(MosaicCtx *sx, ExpCtx *c, const Step *s, char **bb, size_t *bc) {
    const StepFns *x = s->fns; if (!x) return;
    int snap = c->n; StepFns xr;                                                    /* xr: the step with the numbers that depend on len, for one element (fx_for) */
    if (x->one.op) for (int k = 0; k < snap; k++) {                                 /* a function that gives one string (mosaic_onefn.h); a number computed outside its field: the element as it is */
        const char *v = c->v[k]; int n = (int)strlen(v); const StepFns *xe = fx_for(x, v, &xr); if (!xe) { exp_add(c, v); continue; }
        char *o = exp_buf(bb, bc, fn_maxlen(&xe->one, (size_t)n) + 1); fn_apply(sx, &xe->one, v, n, o);
        if (exp_add(c, o) == 1 && c->trace && x->one.op == MOSAIC_RS_HASH) exp_trace_put(c, c->n - 1, v, x->one.a);   /* the trace: which string the digest came from */
    }
    if (x->rotall) for (int k = 0; k < snap; k++) {                                 /* rotate(all): every rotation */
        const char *v = c->v[k]; int n = (int)strlen(v); char *o = exp_buf(bb, bc, (size_t)n + 2); int *bnd = exp_ibuf(c, (size_t)n + 2), nch = u8_bounds(v, n, bnd);
        for (int r = 1; r < nch; r++) { fn_rot_apply(v, n, bnd[r], o); exp_add(c, o); }
    }
    if (x->rep0) for (int k = 0; k < snap; k++) {
        const char *v = c->v[k]; size_t n = strlen(v);
        const StepFns *xe = fx_for(x, v, &xr); if (!xe) continue;
        for (long r = xe->rep0; r <= xe->rep1; r++) {
            if (n * (size_t)r > ((size_t)1 << 28)) break;                                       /* over 256 MB for a single string: no use as a candidate */
            char *o = exp_buf(bb, bc, n * (size_t)r + 2); for (long q = 0; q < r; q++) memcpy(o + (size_t)q * n, v, n);
            o[n * (size_t)r] = 0; exp_add(c, o);
        }
    }
    if (x->insK > 0 && x->insset && x->insset[0]) for (int k = 0; k < snap; k++) {
        const char *v = c->v[k]; int n = (int)strlen(v), sl = (int)strlen(x->insset); int *bnd = exp_ibuf(c, (size_t)n + (size_t)sl + 4), *cb = bnd + n + 2;   /* the bounds of the element, then those of the list */
        const StepFns *xe = fx_for(x, v, &xr); if (!xe) continue;
        int nch = u8_bounds(v, n, bnd);
        int ncs = u8_bounds(x->insset, sl, cb); char *o = exp_buf(bb, bc, (size_t)n + (size_t)xe->insK * 4 + 2);
        fx_insrec(c, v, bnd, nch, x->insset, cb, ncs, 0, xe->insK, xe->mincnt, o, 0);
    }
    if (x->casek > 0) for (int k = 0; k < snap; k++) {
        const char *v = c->v[k]; int n = (int)strlen(v); int *bnd = exp_ibuf(c, (size_t)n + 2);
        const StepFns *xe = fx_for(x, v, &xr); if (!xe) continue;
        int nch = u8_bounds(v, n, bnd); char *o = exp_buf(bb, bc, (size_t)n * 4 + 4);
        fx_casek(c, v, bnd, nch, 0, xe->casek, xe->mincnt, o, 0);
    }
    if (x->hassub) for (int k = 0; k < snap; k++) fx_substring(c, c->v[k], x, bb, bc);
}
/* only and where: pre/post of a step */
typedef struct { int kind, n0; unsigned char *pm; } FxSnap;      /* kind: 0 nothing (the results are added), 1 = only: of the originals keep only those that the function produces, 2 = where */
static void fx_pre(ExpCtx *c, const Step *s, FxSnap *sn) {
    memset(sn, 0, sizeof *sn); const StepFns *x = s->fns;
    if (!x) return;
    if (x->nwu) { sn->kind = 2; return; }
    if (!x->only || s->npops) return;                                   /* (a partition with only replaces the strings itself: exp_pass_part) */
    sn->kind = 1; sn->n0 = c->n; sn->pm = (unsigned char *)exp_buf((char **)&c->kb, &c->kbn, (size_t)c->n + 1); memset(sn->pm, 0, (size_t)c->n + 1);
    c->pm = sn->pm; c->tn0 = c->n; c->track = 1;
    if (x->lx[LX_MAX].n || x->lx[LX_REP0].n || x->lx[LX_REP1].n) { StepFns xr; for (int i = 0; i < c->n; i++) sn->pm[i] = fx_resolve(x, c->v[i], &xr) > 0; }   /* a count or a repeat computed to "no change": the element as it is (M1-c) */
    else if ((x->swap > 0 || x->swapany > 0 || x->swapd) && !x->mincnt) for (int i = 0; i < c->n; i++) sn->pm[i] = 1;      /* the "up to K" swaps include zero swaps (the other functions regenerate the original by themselves: see exp_add) */
}
static void fx_post(MosaicCtx *sx, ExpCtx *c, const Step *s, FxSnap *sn) {
    if (!sn->kind) return;
    unsigned char *keep = (unsigned char *)exp_buf((char **)&c->kb, &c->kbn, (size_t)c->n + 1);
    if (sn->kind == 1) { c->track = 0; c->pm = NULL; for (int i = sn->n0; i < c->n; i++) keep[i] = 1; }       /* (the flags of the originals are there already: the new variants stay) */
    else for (int i = 0; i < c->n; i++) keep[i] = (unsigned char)fx_keep(sx, s->fns, c->v[i]);
    fx_filter(c, keep);
}
