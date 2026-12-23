/* mosaic_pickcond.h - the conditions of the picks: context of a position, the nodes of the expressions and their evaluation (at object level and on intervals); the expressions are read
 * by the reader of the conditions (mosaic_ast.h, mosaic_bind.h).
 * Part of the engine of the picks: stringmosaic.c includes it before mosaic_pickengine.h (see there), and it is not a header of its own. */

/* ---------------------------------------------------------------------------------------------------- context of a position */
static const int PE_CTXKW[] = { LXK_POS, 0, LXK_N, LXK_SEG, LXK_SPOS, LXK_NSEG, LXK_SN, LXK_IDX };     /* the position from the end is n - pos + 1: no name of its own (the entry keeps the CV_ numbering: first(P) and last(P) use it) */

/* ---------------------------------------------------------------------------------------------------- expressions */
/* the numeric properties of the TEXT of an object (always available, unless there is an attribute/rank with the same name) and the predicates on strings */
static const int PE_SPKW[] = { LXK_LEN, LXK_BYTES };
#define PE_ERR(...) do { mosaic_msg(sx, "sets: line %d: ", lineno); mosaic_msg(sx, __VA_ARGS__); mosaic_msg(sx, "\n"); return -2; } while (0)
/* the fingerprint of the pools and the picks (part of the signature of the sets: mosaic_sig.h): the texts that define them, one after the other */
static int pe_find_attr(const PePool *D, const char *n) { for (int a = 0; a < D->na; a++) if (name_eq(D->at[a].name, n)) return a; return -1; }     /* a column: a name, in any case */
static int pe_find_val(const PeAttr *A, const char *v) { for (int i = 0; i < A->nv; i++) if (!strcmp(A->val[i], v)) return i; return -1; }         /* a value: an element, its case counts */
static int pe_find_ctx(const char *w) { int k = lx_kw_exact(w); for (int i = 0; k && i < (int)(sizeof PE_CTXKW / sizeof PE_CTXKW[0]); i++) if (PE_CTXKW[i] == k) return i; return -1; }

/* every expression node and every aggregate is registered in the context: mosaic_release frees them all, whatever became of the tree they belonged to (parse garbage, clones, dropped intermediates) */
static void *pe_reg(void *p, void ***arr, size_t *n, size_t *cap) {
    if (!p) oom();
    if (*n == *cap) { *cap = *cap ? *cap * 2 : 256; *arr = (void **)xrealloc(*arr, *cap * sizeof(void *)); }
    (*arr)[(*n)++] = p; return p;
}
static XN *pe_new(MosaicCtx *sx, int kind, int type) { XN *n = (XN *)pe_reg(xcalloc(1, sizeof *n), &sx->xn_all, &sx->xn_n, &sx->xn_cap); n->kind = kind; n->type = type; return n; }
static XN *pe_num_node(MosaicCtx *sx, long long v) { XN *n = pe_new(sx, X_NUM, T_N); n->num = v; return n; }
static XN *pe_bin(MosaicCtx *sx, int kind, int type, XN *a, XN *b) { XN *n = pe_new(sx, kind, type); n->a = a; n->b = b; return n; }
static XN *pe_neg(MosaicCtx *sx, XN *n, int neg) { if (!neg) return n; XN *w = pe_new(sx, X_NOT, T_B); w->a = n; return w; }               /* not n, when neg */
static XN *pe_set_node(MosaicCtx *sx, int who) { XN *n = pe_new(sx, X_SET, T_B); n->who = who; n->set = (TSet *)xcalloc(1, sizeof(TSet)); return n; }     /* X_SET: the object is one of a set of types */
/* the words of the language and the names of the user do not care about case, the elements (values, objects) do; a name or an element written like a word wins (a value 'N' stays
 * the value, not the count n) */
/* the item of the pool with this name, -1 if none (the names of the items are distinct) */
static int pe_item_find(const PePool *D0, const char *w) { PePool *D = (PePool *)D0; for (int t = D->ix.n; t < D->nt; t++) pkh_put(&D->ix, D->name0[t], t); return pkh_get(&D->ix, w); }      /* (its index: made at the first question, D->ix emptied when the names change) */
static int pe_cmp_ll(const void *a, const void *b) { long long x = *(const long long *)a, y = *(const long long *)b; return x < y ? -1 : (x > y); }
static int pe_u8len(const char *t) { return u8_clen((const unsigned char *)t, 4); }      /* bytes of the character at t, as everywhere else (u8_clen: 1 if it is not valid; 4 is safe, the terminating zero is not a continuation byte) */
/* the text t matches the LIKE pattern p (see pe_text): % = any sequence of characters (also empty), _ = exactly one character (a whole UTF-8 character); everything else must be equal. Linear in the common cases */
static int pe_like(const char *p, const char *t) {
    const char *star = NULL, *ts = NULL;
    while (*t) {
        if (*p == 1) { star = p++; ts = t; continue; }
        if (*p == 2) { t += pe_u8len(t); p++; continue; }
        if (*p && *p == *t) { p++; t++; continue; }
        if (star) { p = star + 1; ts += pe_u8len(ts); t = ts; continue; }
        return 0;
    }
    while (*p == 1) p++;
    return *p == 0;
}
static int pe_strcmp_q(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
/* X_STRIN, THE TEXT OF THE OBJECT IS ONE OF A SET: an element of one character is its code (found by halves among the codes; an ASCII one also a bit), a longer one a text found
 * by halves among the texts, so a set of thousands of characters costs a few comparisons and one of ASCII characters one test. pe_char: the code of the text t when it is one
 * character (an ASCII byte or a valid UTF-8 character), -1 otherwise */
static long pe_char(const char *t) { const unsigned char *p = (const unsigned char *)t; int l = !*p ? 0 : *p < 0x80 ? 1 : u8_clen(p, 4); return l && !p[l] && (l > 1 || *p < 0x80) ? (long)u8_dec(p, l) : -1; }
static int pe_inlist(const long long *v, int n, long long x) { for (int lo = 0, hi = n - 1; lo <= hi; ) { int m = (lo + hi) >> 1; if (v[m] == x) return 1; if (v[m] < x) lo = m + 1; else hi = m - 1; } return 0; }   /* v sorted */
static int pe_strin_has(const XN *x, const char *t) {
    unsigned char a = (unsigned char)*t; long c;
    if (a && a < 0x80 && !t[1]) return (int)(x->asc[a >> 6] >> (a & 63) & 1);
    if ((c = pe_char(t)) >= 0) return pe_inlist(x->list, x->nlist, c);
    for (int lo = 0, hi = x->nslist - 1; lo <= hi; ) { int m = (lo + hi) / 2; const char *u = x->slist[m]; int d = *t != *u ? (unsigned char)*t - (unsigned char)*u : strcmp(t, u); if (!d) return 1; if (d < 0) hi = m - 1; else lo = m + 1; }
    return 0;
}
static void pe_strin_fill(XN *x, char *const *s, int n) {                                    /* (again when the set it names gets its elements: fx_srefs) */
    for (int i = 0; i < x->nslist; i++) free(x->slist[i]);
    free(x->slist); free(x->list); x->nslist = x->nlist = 0; x->asc[0] = x->asc[1] = 0;
    x->slist = (char **)xmalloc(sizeof(char *) * (size_t)(n ? n : 1)); x->list = (long long *)xmalloc(sizeof(long long) * (size_t)(n ? n : 1));
    for (int i = 0; i < n; i++) {
        long c = pe_char(s[i]);
        if (c < 0) x->slist[x->nslist++] = xstrdup(s[i]); else { x->list[x->nlist++] = c; if (c < 128) x->asc[c >> 6] |= 1ull << (c & 63); }
    }
    qsort(x->slist, (size_t)x->nslist, sizeof(char *), pe_strcmp_q); qsort(x->list, (size_t)x->nlist, sizeof(long long), pe_cmp_ll);
}
static XN *pe_strin_node(MosaicCtx *sx, char *const *list, int n, int who) { XN *x = pe_new(sx, X_STRIN, T_B); x->who = who; pe_strin_fill(x, list, n); return x; }
static XN *pe_agg_node(MosaicCtx *sx, PeAgg *ag) { XN *n = pe_new(sx, X_AGG, T_N); n->agg = ag; return n; }
static PeAgg *pe_agg_new(MosaicCtx *sx, int kind) { PeAgg *a = (PeAgg *)pe_reg(xcalloc(1, sizeof *a), &sx->ag_all, &sx->ag_n, &sx->ag_cap); a->kind = kind; return a; }
static XN *pe_cmp_n(MosaicCtx *sx, XN *a, int op, long long v) { XN *n = pe_bin(sx, X_CMP, T_B, a, pe_num_node(sx, v)); n->op = op; return n; }
static XN *pe_key_node(MosaicCtx *sx, long long *tab, int who) { XN *n = pe_new(sx, X_KEY, T_N); n->key = tab; n->who = who; return n; }
static XN *pe_at(MosaicCtx *sx, int who, XN *child) { XN *n = pe_new(sx, X_AT, child->type); n->who = who; n->a = child; return n; }

/* ---------------------------------------------------------------------------------------------------- evaluation at object level */
static long long pe_ctxval(int var, const SlotCtx *c, int t) {
    switch (var) { case CV_POS: return c->pos; case CV_RPOS: return c->rpos; case CV_N: return c->n; case CV_SEG: return c->seg; case CV_SPOS: return c->spos; case CV_NSEG: return c->nseg; case CV_SN: return c->sn; default: return t + 1; }
}
/* 1 if the expression depends on the position of the object (pos, rpos, seg, spos, sn) */
static int pe_ctxdep(const XN *n) {
    if (!n) return 0;
    if (n->kind == X_CTX) return n->num != CV_N && n->num != CV_NSEG && n->num != CV_IDX;
    return pe_ctxdep(n->a) || pe_ctxdep(n->b) || pe_ctxdep(n->c);
}
static const char *pe_objstr(const XEnv *e, int who) { if (who >= PE_COLW && e->cols) return e->cols[who - PE_COLW] ? e->cols[who - PE_COLW] : ""; if ((who == 0 || who >= PE_COLW) && e->str) return e->str; int t = who == 1 ? e->A : (who == 2 ? e->B : e->cur); return e->D->name0[t] ? e->D->name0[t] : ""; }
/* THE NUMBER A TEXT WRITES: an integer (a sign, digits), at most 10^15; LLONG_MIN if it is none */
static long long pe_num(const char *t) {
    const char *p = t + (*t == '-' || *t == '+'); long long v = 0; if (!*p) return LLONG_MIN;
    for (; *p; p++) { if (*p < '0' || *p > '9') return LLONG_MIN; v = v * 10 + (*p - '0'); if (v > PE_POS) v = PE_POS; }
    return *t == '-' ? -v : v;
}
/* two columns: the numbers by their value, then the texts in alphabetical order (that of their bytes, as in SQL) */
static int pe_vcmp(const char *a, const char *b) { long long x = pe_num(a), y = pe_num(b); return x == y ? strcmp(a, b) : x == LLONG_MIN ? 1 : y == LLONG_MIN ? -1 : x < y ? -1 : 1; }
static int pe_op(int op, long long x, long long y) { switch (op) { case OP_GE: return x >= y; case OP_GT: return x > y; case OP_LE: return x <= y; case OP_LT: return x < y; case OP_EQ: return x == y; default: return x != y; } }
static long long pe_sprop(int prop, const char *t) {
    if (prop == SP_BYTES) return (long long)strlen(t);
    if (prop >= SP_NUMV) { long long v = pe_num(t); return v == LLONG_MIN && prop == SP_NUM0 ? 0 : v; }
    long long c = 0; for (const unsigned char *p = (const unsigned char *)t; *p; c++) p += u8_clen(p, 4);       /* len: the CHARACTERS, counted as u8_clen counts them everywhere (a byte that is not valid UTF-8 is one character); bytes: the bytes */
    return c;
}
static long long pe_xobj(const XN *n, const XEnv *e);
/* X_AT, a at another object: of a pair (who), or the piece at the place b (a function of its own: the frame of pe_xobj stays small) */
static __attribute__((noinline)) long long pe_xat(const XN *n, const XEnv *e) {
    XEnv e2 = *e; SlotCtx z;
    if (n->b) { long long v = pe_xobj(n->b, e); if (v < 1 || v > e->cc->n) return 0; z = *e->cc; z.pos = (int)v; e2.cc = &z; e2.str = e->cols[v - 1]; }
    else if (n->who == 1) { e2.cur = e->A; e2.cc = e->ca; } else { e2.cur = e->B; e2.cc = e->cb; }
    return pe_xobj(n->a, &e2);
}
static long long pe_xobj(const XN *n, const XEnv *e) {
    switch (n->kind) {
    case X_NUM: return n->num;
    case X_ATTR: { int t = n->who == 1 ? e->A : (n->who == 2 ? e->B : e->cur); return e->D->av[t][n->attr] + 1; }
    case X_KEY: { int t = n->who == 1 ? e->A : (n->who == 2 ? e->B : e->cur); return n->key[t]; }
    case X_CTX: { const SlotCtx *c = n->who == 1 ? e->ca : (n->who == 2 ? e->cb : e->cc); int t = n->who == 1 ? e->A : (n->who == 2 ? e->B : e->cur); return pe_ctxval((int)n->num, c, t); }
    case X_SET: { int t = n->who == 1 ? e->A : (n->who == 2 ? e->B : e->cur); return ts_has(n->set, t); }
    case X_ADD: case X_SUB: case X_MUL: case X_DIV: case X_MOD: case X_POW: return pe_arith(n->kind, pe_xobj(n->a, e), pe_xobj(n->b, e));
    case X_ABS: case X_SQRT: return pe_arith(n->kind, pe_xobj(n->a, e), 0);
    case X_NEG: return -pe_xobj(n->a, e);
    case X_CMP: { long long x = pe_xobj(n->a, e), y = pe_xobj(n->b, e); return x == LLONG_MIN || y == LLONG_MIN ? n->op == OP_NE : pe_op(n->op, x, y); }     /* (LLONG_MIN: a text that is no number, or no value: equal to nothing) */
    case X_INL: return pe_inlist(n->list, n->nlist, pe_xobj(n->a, e));                    /* the list is sorted (bd_codes) */
    case X_AND: return pe_xobj(n->a, e) && pe_xobj(n->b, e);
    case X_OR: return pe_xobj(n->a, e) || pe_xobj(n->b, e);
    case X_NOT: return !pe_xobj(n->a, e);
    case X_IF: return pe_xobj(n->a, e) ? pe_xobj(n->b, e) : pe_xobj(n->c, e);
    case X_SPROP: return pe_sprop((int)n->attr, pe_objstr(e, n->who));
    case X_SPRED: { const char *t = pe_objstr(e, n->who);
                    return n->attr == SQ_MATCHES ? rx_search((const RxProg *)n->rx, t) : pe_like(n->str, t); }
    case X_TCOUNT: return pe_tcount(n, pe_objstr(e, n->who));
    case X_SCMP: { const char *t = pe_objstr(e, n->who); return pe_op(n->op, n->str ? strcmp(t, n->str) : pe_vcmp(t, pe_objstr(e, (int)n->num)), 0); }        /* a column and a text (str), or another column (num) */
    case X_STRIN: return pe_strin_has(n, pe_objstr(e, n->who));
    case X_AT: return pe_xat(n, e);
    default: return 0;
    }
}

/* ---------------------------------------------------------------------------------------------------- the conditions on the text
 * where(CONDITION), the where lines on the elements, under a cross and of the candidate, and the numeric arguments of the functions: an object that is one text, in the pool of
 * the text (FXW_D); the reader of the conditions (mosaic_bind.h: bd_where, bd_numx_line) compiles them once, they are evaluated on every variant */
static void fxw_init(MosaicCtx *sx) {                                                                              /* the pool of the conditions on the text of an element (also used by the numeric arguments of the functions) */
    if (FXW_D) return;
    FXW_D = (PePool *)xcalloc(1, sizeof(PePool)); FXW_D->strmode = 1; FXW_D->built = 1; FXW_D->fin = 1; FXW_D->pset = -1; snprintf(FXW_D->name, sizeof FXW_D->name, "%s", "text");
}
/* THE EXPRESSION n ON THE TEXT v, an object of the pool D (FXW_D, or the pool of a numeric argument) at the place k of its list (idx = k + 1), with the pieces cols of the
 * columns of a cross and how many are present (n; NULL, 0: none). The four uses below: a numeric argument of a function (rotate(len / 2), pad(count(in digits) + 2, 0)), a condition,
 * with the columns, with idx */
static long long pe_xtext(const PePool *D, const XN *n, const char *v, int k, const char *const *cols, int npc) { SlotCtx z; memset(&z, 0, sizeof z); z.n = npc; XEnv e = { D, k, 0, 0, &z, &z, &z, v, cols }; return pe_xobj(n, &e); }
static void nx_free(NumX *x) { free(x); }
static long nx_eval(const NumX *x, const char *v) { long long r = pe_xtext(x->D, x->n, v, 0, NULL, 0); return r > 2147483647LL ? 2147483647L : r < -2147483647LL ? -2147483647L : (long)r; }
static int fx_where_ok(MosaicCtx *sx, const StepFns *x, const char *v) { return (int)pe_xtext(FXW_D, (const XN *)x->wx, v, 0, NULL, 0); }
static int fx_where_cols(MosaicCtx *sx, const StepFns *x, const char *v, const char *const *cols, int npc) { return (int)pe_xtext(FXW_D, (const XN *)x->wx, v, 0, cols, npc); }
static int fx_where_idx(MosaicCtx *sx, const StepFns *x, const char *v, int k) { return (int)pe_xtext(FXW_D, (const XN *)x->wx, v, k, NULL, 0); }

/* ---------------------------------------------------------------------------------------------------- evaluation on intervals */
static inline Iv iv(long long a, long long b) { Iv r; r.lo = a; r.hi = b; return r; }
static Iv iv_cmp(Iv a, Iv b, int op) {
    switch (op) {
    case OP_GE: return a.lo >= b.hi ? iv(1, 1) : (a.hi < b.lo ? iv(0, 0) : iv(0, 1));
    case OP_GT: return a.lo > b.hi ? iv(1, 1) : (a.hi <= b.lo ? iv(0, 0) : iv(0, 1));
    case OP_LE: return a.hi <= b.lo ? iv(1, 1) : (a.lo > b.hi ? iv(0, 0) : iv(0, 1));
    case OP_LT: return a.hi < b.lo ? iv(1, 1) : (a.lo >= b.hi ? iv(0, 0) : iv(0, 1));
    case OP_EQ: return (a.lo == a.hi && b.lo == b.hi && a.lo == b.lo) ? iv(1, 1) : ((a.hi < b.lo || a.lo > b.hi) ? iv(0, 0) : iv(0, 1));
    default:    return (a.lo == a.hi && b.lo == b.hi && a.lo == b.lo) ? iv(0, 0) : ((a.hi < b.lo || a.lo > b.hi) ? iv(1, 1) : iv(0, 1));
    }
}
static long long ll_min(long long a, long long b) { return a < b ? a : b; }
static long long ll_max(long long a, long long b) { return a > b ? a : b; }
