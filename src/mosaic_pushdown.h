/* mosaic_pushdown.h - a where(...) used INSIDE the generator that comes before it, so that the strings that cannot pass are not even built:
 *
 *   substring(1, all) where(count(in M) == 7 and count(in F) == 20)    the windows: for every start, only the lengths whose counts can be right (prefix sums, binary search)
 *   cross(a, b, c) where(len <= 8 and like "ab%")                  the concatenations: a prefix is dropped as soon as no completion can satisfy the bounds
 *   the candidate where len <= 8 and like "ab%"                         the same bounds (CombPrune) on the prefixes of the candidates (mosaic_compose.h)
 *
 * Only the bounds that are certain are used: a conjunct of the top-level 'and' that compares len, bytes or count(SET) with a number (or 'in {...}'), and the fixed start of a 'like'.
 * The where itself still runs afterwards on what is produced: the bounds only skip strings that it would reject anyway, so the result is the same, only cheaper. */

enum { WB_LEN, WB_BYTES, WB_COUNT };
#define WB_MAX 16
typedef struct { int kind; const XN *n; long long lo, hi; } WBnd;
typedef struct { int nb; WBnd b[WB_MAX]; const char *pre; int prelen; } WBounds;      /* pre: the bytes a matching text must start with (like "ab%"), prelen 0 = none */

/* a measure of the text that is a sum over its pieces: len, bytes, or count(SET) of a set that looks neither at the position nor at the other pieces */
static int wb_measure_kind(const XN *n) {
    if (n->kind == X_SPROP && n->who == 0) return n->attr == SP_LEN ? WB_LEN : (n->attr == SP_BYTES ? WB_BYTES : -1);
    if (n->kind == X_TCOUNT && n->who == 0 && !px_dynamic((const XN *)n->tsx)) return WB_COUNT;
    return -1;
}
static void wb_add(WBounds *w, int kind, const XN *n, long long lo, long long hi) {
    for (int i = 0; i < w->nb; i++) if (w->b[i].n == n || (kind != WB_COUNT && w->b[i].kind == kind)) { if (lo > w->b[i].lo) w->b[i].lo = lo; if (hi < w->b[i].hi) w->b[i].hi = hi; return; }
    if (w->nb >= WB_MAX) return;
    w->b[w->nb].kind = kind; w->b[w->nb].n = n; w->b[w->nb].lo = lo; w->b[w->nb].hi = hi; w->nb++;
}
static void wb_walk(const XN *c, WBounds *w) {
    if (c->kind == X_AND) { wb_walk(c->a, w); wb_walk(c->b, w); return; }
    if (c->kind == X_CMP) {
        const XN *m = c->a, *k = c->b; int op = c->op;
        if (m->kind == X_NUM && k->kind != X_NUM) { const XN *t = m; m = k; k = t; switch (op) { case OP_GE: op = OP_LE; break; case OP_GT: op = OP_LT; break; case OP_LE: op = OP_GE; break; case OP_LT: op = OP_GT; break; default: break; } }
        int kind = wb_measure_kind(m); if (kind < 0 || k->kind != X_NUM) return;
        long long v = k->num, lo = 0, hi = LLONG_MAX;
        switch (op) { case OP_EQ: lo = hi = v; break; case OP_GE: lo = v; break; case OP_GT: lo = v + 1; break; case OP_LE: hi = v; break; case OP_LT: hi = v - 1; break; default: return; }
        wb_add(w, kind, m, lo, hi); return;
    }
    if (c->kind == X_INL && c->nlist > 0) {
        int kind = wb_measure_kind(c->a); if (kind < 0) return;
        long long lo = LLONG_MAX, hi = LLONG_MIN; for (int i = 0; i < c->nlist; i++) { if (c->list[i] < lo) lo = c->list[i]; if (c->list[i] > hi) hi = c->list[i]; }
        wb_add(w, kind, c->a, lo, hi); return;
    }
    if (c->kind == X_SPRED && c->attr == SQ_LIKE && c->who == 0 && !w->pre) {     /* the fixed start of the pattern: up to the first % or _ */
        int k = 0; while (c->str[k] && c->str[k] != 1 && c->str[k] != 2) k++;
        if (k > 0) { w->pre = c->str; w->prelen = k; }
    }
}
/* the usable bounds of a compiled where; 0 = none */
static int wb_collect(const XN *root, WBounds *w) { memset(w, 0, sizeof *w); if (root) wb_walk(root, w); return w->nb > 0 || w->prelen > 0; }
/* the measure of one piece of text: t NUL-terminated, or s[0..n) */
static long long wb_measure0(const WBnd *b, const char *t) { return b->kind == WB_BYTES ? (long long)strlen(t) : (b->kind == WB_LEN ? pe_sprop(SP_LEN, t) : pe_tcount(b->n, t)); }
static long long wb_measure(const WBnd *b, const char *s, int n, char **tmp, size_t *tcap) {
    if (b->kind == WB_BYTES) return n;
    if ((size_t)n + 1 > *tcap) { *tcap = (size_t)n * 2 + 64; *tmp = (char *)xrealloc(*tmp, *tcap); }
    memcpy(*tmp, s, (size_t)n); (*tmp)[n] = 0;
    return wb_measure0(b, *tmp);
}
/* the text s[0..l) written at byte m of a concatenation: does it still agree with the fixed start of the like? */
static int wb_pre_ok(const WBounds *w, int m, const char *s, int l) { return m >= w->prelen || !memcmp(s, w->pre + m, (size_t)(l < w->prelen - m ? l : w->prelen - m)); }
/* count(SET) of a window is the sum over its pieces only if the count cuts the text into the same pieces as substring: the same separator, or (without one) no element of
 * several characters that the pieces of substring do not know */
static int wb_count_cut_ok(const XN *n, const PartDef *d) {
    int seplen = d ? d->seplen : 0;
    if (seplen) return n->str && !strcmp(n->str, d->sep);
    if (n->str) return 0;
    for (int i = 0; i < n->nslist; i++) {
        int l = (int)strlen(n->slist[i]); if (u8_clen((const unsigned char *)n->slist[i], l) == l) continue;      /* one character */
        int known = 0; if (d) for (int k = 0; k < d->ntok; k++) if (!strcmp(d->tok[k], n->slist[i])) { known = 1; break; }
        if (!known) return 0;
    }
    if (d) for (int k = 0; k < d->ntok; k++) { int in = 0; for (int i = 0; i < n->nslist; i++) if (!strcmp(n->slist[i], d->tok[k])) { in = 1; break; } if (!in) return 0; }
    return 1;
}

/* ---- substring followed by where: the windows of pieces [a, a + len) of s, start a in [a1, a2] (from 1), len in [lo, hi]. 1 = done here, 0 = not applicable (the caller enumerates) */
static int fx_sub_windows(ExpCtx *c, const char *s, const StepFns *x, const int *bs, const int *be, int L, long a1, long a2, char **bb, size_t *bc) {
    if (!x->wnext || !x->wnext->wx || L <= 0) return 0;
    WBounds w; if (!wb_collect((const XN *)x->wnext->wx, &w)) return 0;
    const PartDef *d = (const PartDef *)x->part_def;
    int nb = 0; WBnd b[WB_MAX];
    for (int i = 0; i < w.nb; i++) if (w.b[i].kind != WB_COUNT || wb_count_cut_ok(w.b[i].n, d)) b[nb++] = w.b[i];
    if (nb == 0 && w.prelen == 0) return 0;
    long long *P = (long long *)xmalloc(sizeof(long long) * (size_t)(nb > 0 ? nb : 1) * (size_t)(L + 1)); if (!P) exp_oom();
    char *tmp = NULL; size_t tcap = 0; long long sepm[WB_MAX];
    for (int k = 0; k < nb; k++) {                                                    /* p[i]: the measure of pieces 0..i-1, each followed by the separator of units("-") (len and bytes count it, count does not) */
        sepm[k] = d && d->seplen && b[k].kind != WB_COUNT ? wb_measure(&b[k], d->sep, d->seplen, &tmp, &tcap) : 0;
        long long *p = P + (size_t)k * (L + 1); p[0] = 0; for (int i = 0; i < L; i++) p[i + 1] = p[i] + wb_measure(&b[k], s + bs[i], be[i] - bs[i], &tmp, &tcap) + sepm[k];
    }
    free(tmp);
    char *buf = exp_buf(bb, bc, strlen(s) + 2);
    for (long a = a1; a <= a2; a++) {
        if (w.prelen && (be[L - 1] - bs[a - 1] < w.prelen || memcmp(s + bs[a - 1], w.pre, (size_t)w.prelen))) continue;       /* the window must start with the fixed start of the like */
        long maxlen = (long)L - a + 1; long lo = x->sn0, hi = x->sn1 == LONG_MAX || x->sn1 > maxlen ? maxlen : x->sn1;
        for (int k = 0; k < nb && lo <= hi; k++) {                                   /* the measure grows with the length: the good lengths are an interval, found by bisection */
            const long long *p = P + (size_t)k * (L + 1); long long base = p[a - 1] + sepm[k];      /* a window of pieces has one separator less than its pieces */
            long l0 = lo, h0 = hi;                                                     /* first length with measure >= b.lo */
            while (l0 < h0) { long mid = (l0 + h0) / 2; if (p[a - 1 + mid] - base >= b[k].lo) h0 = mid; else l0 = mid + 1; }
            if (p[a - 1 + l0] - base < b[k].lo) { lo = hi + 1; break; }
            lo = l0;
            if (b[k].hi != LLONG_MAX) {                                               /* last length with measure <= b.hi */
                long l1 = lo, h1 = hi; if (p[a - 1 + l1] - base > b[k].hi) { lo = hi + 1; break; }
                while (l1 < h1) { long mid = (l1 + h1 + 1) / 2; if (p[a - 1 + mid] - base <= b[k].hi) l1 = mid; else h1 = mid - 1; }
                hi = l1;
            }
        }
        for (long len = lo; len <= hi; len++) {
            int b0 = bs[a - 1], b1 = len > 0 ? be[a - 2 + len] : bs[a - 1];
            memcpy(buf, s + b0, (size_t)(b1 - b0)); buf[b1 - b0] = 0; exp_add(c, buf);
        }
    }
    free(P); return 1;
}

/* ---- the bounds checked on every prefix of a concatenation: cross(...) followed by where, and the candidate with its where lines (mosaic_compose.h).
 * The measures of the elements of the sets are computed once; the tables of an arrangement (CombArr) say what the pieces still to come can add. */
typedef struct { long long *cur, *smin, *smax, sepv[WB_MAX], atv[WB_MAX]; const char *sep_s; int cap; } CombArr;   /* the measures of the prefix after each piece; the least / most that the pieces from i on (and the end) can still add; the separators (sep_s: that of the plain joints, atv: that of 'sep ... at') */
typedef struct CombPrune {
    WBounds w; int nb; WBnd b[WB_MAX];
    long long **mv; int nsets;                    /* mv[j][e * nb + k]: measure k of element e of set j, then (from NEL[j] * nb) the least and the most of the set (NULL: set not used) */
    long long end[2 * WB_MAX];                    /* the least and the most that the end of every concatenation adds (the tails of the candidate) */
    const StepFns *where; CombArr a;              /* a cross: the where (applied to the complete concatenations), the tables of the arrangement being generated */
    long long nodes, budget; int abort; double outbytes, maxbytes;
} CombPrune;
static long long comb_pr_text(const CombPrune *pr, int k, const char *t) { return wb_measure0(&pr->b[k], t); }
/* the bounds of the where wx that are sums over the pieces (utf8: every piece is whole UTF-8, otherwise only bytes add up; pd: how count cuts the text); 0 = none */
static int comb_prune_bounds(CombPrune *pr, const XN *wx, int utf8, const PartDef *pd) {
    memset(pr, 0, sizeof *pr);
    if (!wx || !wb_collect(wx, &pr->w)) return 0;
    for (int i = 0; i < pr->w.nb; i++) {
        const WBnd *bd = &pr->w.b[i];
        if (bd->kind != WB_BYTES && !utf8) continue;
        if (bd->kind == WB_COUNT && (!wb_count_cut_ok(bd->n, pd) || (pd && (pd->ntok || pd->seplen)))) continue;     /* pieces of several characters could straddle two components */
        if (bd->kind == WB_COUNT) { const XN *n = bd->n; int multi = 0; for (int t = 0; t < n->nslist; t++) { int l = (int)strlen(n->slist[t]); if (u8_clen((const unsigned char *)n->slist[t], l) != l) multi = 1; } if (multi || n->str) continue; }
        pr->b[pr->nb++] = *bd;
    }
    return pr->nb > 0 || pr->w.prelen > 0;
}
/* the measures of the elements of set j (once), and their least and most */
static void comb_prune_set(MosaicCtx *sx, CombPrune *pr, int j) {
    if (j < 0 || pr->mv[j]) return;
    int nb = pr->nb; long long *v = pr->mv[j] = (long long *)xmalloc(sizeof(long long) * ((size_t)NEL[j] + 2) * (size_t)(nb > 0 ? nb : 1)), *lo = v + (size_t)NEL[j] * nb, *hi = lo + nb;
    for (int q = 0; q < nb; q++) { lo[q] = NEL[j] ? LLONG_MAX : 0; hi[q] = 0; }
    for (int e = 0; e < NEL[j]; e++) for (int q = 0; q < nb; q++) { long long m = v[(size_t)e * nb + q] = comb_pr_text(pr, q, SET[j][e]); if (m < lo[q]) lo[q] = m; if (m > hi[q]) hi[q] = m; }
}
/* the first step of the composite x is only a where, and it has bounds that are sums over the pieces of the concatenation: its bounds and the measures of the elements (NULL: none) */
static CombPrune *comb_prune_new(MosaicCtx *sx, int x, const CombSpec *cs) {
    const Step *p = STEPS[x]; const StepFns *wx = cs->wstep;                           /* the 'where' lines under the header filter the concatenations themselves */
    if (!wx) { wx = p ? p->fns : NULL; if (!wx || !wx->wx || !fns_only_where(wx) || p->rl || p->npops) return NULL; }
    int utf8 = 1;                                                                     /* len and count add up over the pieces only if every piece is whole UTF-8 */
    for (int k = 0; k < cs->nit && utf8; k++) {
        const CItem *it = &cs->it[k];
        if (it->set >= 0) { for (int e = 0; e < NEL[it->set] && utf8; e++) if (!hc_utf8_ok(SET[it->set][e])) utf8 = 0; }
        else if (it->lit && !hc_utf8_ok(it->lit)) utf8 = 0;
    }
    for (int s = 0; s < cs->nsep && utf8; s++) if (!hc_utf8_ok(cs->sep[s])) utf8 = 0;
    for (int s = 0; s < cs->natsep && utf8; s++) if (!hc_utf8_ok(cs->atsep[s])) utf8 = 0;
    CombPrune *pr = (CombPrune *)xcalloc(1, sizeof *pr);
    if (!comb_prune_bounds(pr, (const XN *)wx->wx, utf8, PART_DEF ? PART_DEF[x] : NULL)) { free(pr); return NULL; }
    pr->where = wx; pr->nsets = NSETS; pr->mv = (long long **)xcalloc((size_t)NSETS + 1, sizeof(long long *));
    for (int k = 0; k < cs->nit; k++) comb_prune_set(sx, pr, cs->it[k].set);
    pr->budget = 50000000LL;                                                          /* prefixes visited: beyond this the bounds do not prune enough, and the usual plan decides */
    pr->maxbytes = RAM_BUDGET ? (double)ram_room(sx) / 2.0 : 4e9;
    return pr;
}
static void comb_arr_free(CombArr *a) { own_free(a->cur); own_free(a->smin); own_free(a->smax); memset(a, 0, sizeof *a); }
static void comb_prune_done(CombPrune *pr) {
    if (!pr) return;
    if (pr->mv) for (int j = 0; j < pr->nsets; j++) free(pr->mv[j]);
    free(pr->mv); comb_arr_free(&pr->a); free(pr);
}
/* the tables of an arrangement of npc pieces (piece i: an element of the set ps[i], or the text pl[i] when ps[i] < 0; opt[i]: it may be missing, NULL: none may), with the separator sep
 * between them (amask: the joints that take asep instead): the least and the most that the pieces from i on, their separators and the end add */
static void comb_prune_arr(MosaicCtx *sx, const CombPrune *pr, CombArr *a, const int *ps, const char *const *pl, const unsigned char *opt, int npc, const char *sep, uint64_t amask, const char *asep) {
    int nb = pr->nb > 0 ? pr->nb : 1;
    if (npc + 1 > a->cap) {
        a->cap = npc + 1; size_t sz = sizeof(long long) * (size_t)a->cap * (size_t)nb;
        a->smin = (long long *)own_realloc(a->smin, sz); a->smax = (long long *)own_realloc(a->smax, sz); a->cur = (long long *)own_realloc(a->cur, sz);   /* (own: those of a composer are written for every piece) */
    }
    a->sep_s = sep;
    for (int k = 0; k < pr->nb; k++) { a->smin[(size_t)npc * nb + k] = pr->end[k]; a->smax[(size_t)npc * nb + k] = pr->end[WB_MAX + k]; a->cur[k] = 0; a->sepv[k] = sep ? comb_pr_text(pr, k, sep) : 0; a->atv[k] = asep ? comb_pr_text(pr, k, asep) : 0; }
    for (int i = npc - 1; i >= 0; i--) for (int k = 0; k < pr->nb; k++) {
        long long mn, mx;
        if (ps[i] < 0) mn = mx = comb_pr_text(pr, k, pl[i]);
        else { const long long *v = pr->mv[ps[i]] + (size_t)NEL[ps[i]] * pr->nb; mn = v[k]; mx = v[pr->nb + k]; }
        if (i > 0) { long long sv = i < 64 && ((amask >> i) & 1u) ? a->atv[k] : a->sepv[k]; mn += sv; mx += sv; }      /* the separator of joint i */
        if (opt && opt[i]) mn = 0;
        a->smin[(size_t)i * nb + k] = a->smin[(size_t)(i + 1) * nb + k] + mn;
        a->smax[(size_t)i * nb + k] = mx > LLONG_MAX / 4 || a->smax[(size_t)(i + 1) * nb + k] > LLONG_MAX / 4 ? LLONG_MAX / 4 : a->smax[(size_t)(i + 1) * nb + k] + mx;
    }
}
/* can a concatenation whose first pieces measure cur, with the pieces from i on still to come, satisfy the bounds? */
static int comb_prune_fits(const CombPrune *pr, const CombArr *a, int i, const long long *cur) {
    int nb = pr->nb > 0 ? pr->nb : 1;
    for (int k = 0; k < pr->nb; k++) {
        long long lo = cur[k] + a->smin[(size_t)i * nb + k], hi = cur[k] + a->smax[(size_t)i * nb + k];
        if (lo > pr->b[k].hi || hi < pr->b[k].lo) return 0;
    }
    return 1;
}
/* piece i (element e of set j, or the fixed text lit) has just been written after the prefix: its measures are added; 0 = no completion can pass, or the budget is spent */
static int comb_prune_step(CombPrune *pr, const char *buf, size_t m, int i, int j, int e, const char *lit, const char *sep) {
    if (pr->abort) return 0;
    if (++pr->nodes > pr->budget) { pr->abort = 1; return 0; }
    int nb = pr->nb > 0 ? pr->nb : 1; const long long *cin = pr->a.cur + (size_t)i * nb; long long *cout = pr->a.cur + (size_t)(i + 1) * nb;
    for (int k = 0; k < pr->nb; k++) cout[k] = cin[k] + (j >= 0 ? pr->mv[j][(size_t)e * pr->nb + k] : comb_pr_text(pr, k, lit)) + (!sep ? 0 : (sep == pr->a.sep_s ? pr->a.sepv[k] : pr->a.atv[k]));
    return wb_pre_ok(&pr->w, 0, buf, (int)m) && comb_prune_fits(pr, &pr->a, i + 1, cout);
}
/* a complete concatenation: it is kept only if it passes the where; beyond the memory room the attempt stops */
static int comb_prune_leaf(MosaicCtx *sx, CombPrune *pr, const char *buf, size_t m) {
    if (pr->abort || !fx_where_ok(sx, pr->where, buf)) return 0;
    pr->outbytes += (double)m + 49.0; if (pr->outbytes > pr->maxbytes) { pr->abort = 1; return 0; }
    return 1;
}

