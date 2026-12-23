/* mosaic_functions.h - the functions of a step and the mode only, which the pipeline runs (mosaic_pipeline.h).
 *
 * Each function is a step (Step) and works on EVERYTHING the previous steps produced; every function ADDS its results (S -> S + f(S)), and with only they take the place of the
 * strings (S -> f(S)): a string stays only if the function itself produces it. The functions that make changes (remove, swap, change, insert, leet, swapcase, replace with
 * (K) or (min, max)) produce the strings with from min to max changes (K: exactly K), zero changes (the string itself) when min is 0. The where(...) filter has no mode. */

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
/* insert(min, max, {..}): characters of the set inserted at any position (also at the head and at the tail, also next to each other). Each string comes from a single path:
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
static void fx_substring(ExpCtx *c, const char *s, const StepFns *x, char **bb, size_t *bc) {
    int n = (int)strlen(s); int *bs = exp_ibuf(c, ((size_t)n + 2) * 3);
    int *be = bs + n + 2, *bnd = be + n + 2; int L;
    const PartDef *d = (const PartDef *)x->part_def;
    if (d && (d->seplen || d->ntok)) L = px_units(s, d->sep, d->seplen, d->tok, d->ix, bs, be);       /* the pieces of the set: strings of the classes, parts between separators */
    else { L = u8_bounds(s, n, bnd); for (int k = 0; k < L; k++) { bs[k] = bnd[k]; be[k] = bnd[k + 1]; } }
    char *buf = exp_buf(bb, bc, (size_t)n + 2);
    if (x->kw != LXK_SUBSTRING) {                                              /* left(min, max): the substrings that start at the first character; right(min, max): those that end at the last one */
        long lo = fn_len(x->mn, L), hi = fn_len(x->mx, L);                     /* lengths beyond the element give the whole element, as LEFT('anna', 5) in SQL and 'anna'[:5] in Python; negative ones all but as many */
        for (long len = lo; len <= hi; len++) {
            int left = x->kw == LXK_LEFT, b0 = !len ? 0 : left ? bs[0] : bs[L - len], b1 = !len ? 0 : left ? be[len - 1] : be[L - 1];
            memcpy(buf, s + b0, (size_t)(b1 - b0)); buf[b1 - b0] = 0; exp_add(c, buf);
        }
        return;
    }
    if (!x->mn) exp_add(c, "");                                                /* (no character, at any place) */
    long a1 = 1, a2 = L;
    if (a1 <= a2 && fx_sub_windows(c, s, x, bs, be, L, a1, a2, bb, bc)) return;   /* a where(...) right after: only the windows that can pass it */
    buf = exp_buf(bb, bc, (size_t)n + 2);
    for (long a = a1; a <= a2; a++) {
        long maxlen = (long)L - a + 1, hi = x->mx > maxlen ? maxlen : x->mx;
        for (long len = x->mn ? x->mn : 1; len <= hi; len++) {
            int b0 = bs[a - 1], b1 = be[a - 2 + len];
            memcpy(buf, s + b0, (size_t)(b1 - b0)); buf[b1 - b0] = 0; exp_add(c, buf);
        }
    }
}
static int fx_keep(MosaicCtx *sx, const ExpCtx *c, const StepFns *x, const char *v) {           /* where: does the variant stay? */
    if (x->widx) return 1;                                                                        /* a where with idx: applied to the listed elements before the functions (expand_one) */
    return x->wcol ? fx_where_cols(sx, x, v, c->cols, c->npc) : fx_where_ok(sx, x, v);
}
static void fx_filter(ExpCtx *c, const unsigned char *keep) {                  /* keeps the variants with keep[i] (the order is preserved) and rebuilds the hash */
    int k = 0;
    for (int i = 0; i < c->n; i++) {
        if (c->tr_in && i < c->tr_cap) { if (keep[i]) { c->tr_in[k] = c->tr_in[i]; c->tr_k[k] = c->tr_k[i]; if (k != i) { c->tr_in[i] = NULL; c->tr_k[i] = 0; } } else { free(c->tr_in[i]); c->tr_in[i] = NULL; c->tr_k[i] = 0; } }
        if (keep[i]) c->v[k++] = c->v[i];
    }
    c->n = k;
    if (++c->gen == 0) { for (unsigned i = 0; i < c->hsize; i++) c->hs[i].gen = 0; c->gen = 1; }
    for (int x = 0; x < c->n; x++) { unsigned hh = exp_hash(c->v[x]), sl = hh & (unsigned)c->hmask; while (c->hs[sl].gen == (unsigned)c->gen) sl = (sl + 1) & (unsigned)c->hmask; c->hs[sl].idx = x; c->hs[sl].hash = hh; c->hs[sl].gen = (unsigned)c->gen; }
}
/* THE FUNCTION OF A STEP ON ONE ELEMENT v (x: the step with its numbers for v): its results are added */
static void fx_apply(MosaicCtx *sx, ExpCtx *c, const Step *s, const StepFns *x, const char *v, char **bb, size_t *bc) {
    int n = (int)strlen(v), nch, need = x->mn < 1 ? 1 : (int)x->mn, mx = (int)x->mx, *bnd; char *o;
    if (x->one.op && x->cref) {                                                     /* pad, interleave with a set: a result for each of its elements */
        MosaicRenderStep f = x->one; int j = x->cdone - 1;
        for (int e = 0; e < NEL[j]; e++) { f.text = SET[j][e]; o = exp_buf(bb, bc, fn_maxlen(&f, (size_t)n) + 1); fn_apply(sx, &f, v, n, o); exp_add(c, o); }
        return;
    }
    if (x->one.op) {                                                                /* a function that gives one string (mosaic_onefn.h) */
        o = exp_buf(bb, bc, fn_maxlen(&x->one, (size_t)n) + 1); fn_apply(sx, &x->one, v, n, o);
        if (exp_add(c, o) == 1 && c->trace && x->one.op == MOSAIC_RS_HASH) exp_trace_put(c, c->n - 1, v, x->one.a);   /* the trace: which string the digest came from */
        return;
    }
    if (x->mn > x->mx && x->kw != LXK_LEFT && x->kw != LXK_RIGHT) return;
    if (c->track && !x->mn && fns_changes(x)) exp_add(c, v);                        /* no change: the string itself (it is there already: only 'only' has to know it) */
    switch (x->kw) {
    case LXK_REMOVE: exp_remove_one(c, v, mx, need, bb, bc); return;
    case LXK_SWAP: exp_swaps_one(c, v, mx, x->dist, need); return;
    case LXK_CHANGE: if (x->cset && *x->cset) exp_change_one(c, v, mx, need, x->cset, bb, bc); return;
    case LXK_REPLACE: exp_replace_each(c, s->rl, v, n, exp_buf(bb, bc, (size_t)n * (size_t)s->rl->tmax + 2), mx, need); return;
    case LXK_ROTATE:                                                                /* every rotation once: after the last one they begin again */
        o = exp_buf(bb, bc, (size_t)n + 2); bnd = exp_ibuf(c, (size_t)n + 2); nch = u8_bounds(v, n, bnd);
        for (long k = 0; k <= x->mx - x->mn && (!k || k < nch); k++) { fn_rot_apply(v, n, nch ? bnd[fn_mod(x->mn + k, nch)] : 0, o); exp_add(c, o); }
        return;
    case LXK_REPEAT:
        for (long r = x->mn; r <= x->mx && (size_t)n * (size_t)r <= ((size_t)1 << 28); r++) {      /* over 256 MB for a single string: no use as a candidate */
            o = exp_buf(bb, bc, (size_t)n * (size_t)r + 2); for (long q = 0; q < r; q++) memcpy(o + (size_t)q * (size_t)n, v, (size_t)n);
            o[(size_t)n * (size_t)r] = 0; exp_add(c, o);
        }
        return;
    case LXK_INSERT: {
        int sl = x->cset ? (int)strlen(x->cset) : 0; if (!sl) return;
        bnd = exp_ibuf(c, (size_t)n + (size_t)sl + 4); int *cb = bnd + n + 2, ncs = u8_bounds(x->cset, sl, cb); nch = u8_bounds(v, n, bnd);   /* the bounds of the element, then those of the list */
        fx_insrec(c, v, bnd, nch, x->cset, cb, ncs, 0, mx, need, exp_buf(bb, bc, (size_t)n + (size_t)mx * 4 + 2), 0); return;
    }
    case LXK_SWAPCASE: bnd = exp_ibuf(c, (size_t)n + 2); nch = u8_bounds(v, n, bnd); fx_casek(c, v, bnd, nch, 0, mx, need, exp_buf(bb, bc, (size_t)n * 4 + 4), 0); return;
    default: fx_substring(c, v, x, bb, bc);                                         /* substring, left, right */
    }
}
/* the function of the step, on everything there is */
static void fx_pass(MosaicCtx *sx, ExpCtx *c, const Step *s, char **bb, size_t *bc) {
    const StepFns *x = s->fns; int snap = c->n; StepFns xr;
    if (x->kw == LXK_SWAP && !x->hasx && !x->mn) {                                  /* all the elements together: a string reached from two of them is made once */
        for (int k = 0; k < snap && c->track; k++) exp_add(c, c->v[k]);
        exp_swaps_bfs(c, (int)x->mx, x->dist, 0, NULL); return;
    }
    for (int k = 0; k < snap; k++) fx_apply(sx, c, s, fx_resolve(x, c->v[k], &xr), c->v[k], bb, bc);
}
/* only and where: pre/post of a step */
typedef struct { int kind, n0; unsigned char *pm; } FxSnap;      /* kind: 0 nothing (the results are added), 1 = only: of the originals keep only those that the function produces, 2 = where */
static void fx_pre(ExpCtx *c, const Step *s, FxSnap *sn) {
    memset(sn, 0, sizeof *sn); const StepFns *x = s->fns;
    if (x->nwu) { sn->kind = 2; return; }
    if (!x->only || s->npops) return;                                   /* (a partition with only replaces the strings itself: exp_pass_part) */
    sn->kind = 1; sn->n0 = c->n; sn->pm = (unsigned char *)exp_buf((char **)&c->kb, &c->kbn, (size_t)c->n + 1); memset(sn->pm, 0, (size_t)c->n + 1);
    c->pm = sn->pm; c->tn0 = c->n; c->track = 1;
}
static void fx_post(MosaicCtx *sx, ExpCtx *c, const Step *s, FxSnap *sn) {
    if (!sn->kind) return;
    unsigned char *keep = (unsigned char *)exp_buf((char **)&c->kb, &c->kbn, (size_t)c->n + 1);
    if (sn->kind == 1) { c->track = 0; c->pm = NULL; for (int i = sn->n0; i < c->n; i++) keep[i] = 1; }       /* (the flags of the originals are there already: the new variants stay) */
    else for (int i = 0; i < c->n; i++) keep[i] = (unsigned char)fx_keep(sx, c, s->fns, c->v[i]);
    fx_filter(c, keep);
}
