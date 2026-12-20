/* mosaic_header.h - THE HEADER of a set: the items of its syntax tree (mosaic_ast.h, AK_HEADER: English words, arguments in parentheses, lists in braces) built into what the
 * engine uses (HdrCanon), then given to the set by the reader of the file (mosaic_reader.h, hdr_build).
 *
 *     [names] ? uppercase remove(1) swap(0, 2, 1) change(1, {0, 1}) replace({a => 4}) where(len >= 4 and len <= 12)   # comment
 *
 * bh_items builds a header item by item: the chain of STEPS (Step: one per function, in the written order, each with its StepFns, its replace lists and its extract/drop
 * operations), the source of the elements (a list, range, dates, cross / permute / union, file, text or pick: one kind per set), the composite and the elements in
 * braces. A word of the header is the word of its table (HC_FNS: only, the functions, the sources) wherever it is written, whatever is declared: a set
 * with that name is written [reverse]. Any other word, and [name], is the name of a set. The SETS OF THEIR OWN written in a header (a set in parentheses, distinct(...), a cross
 * next to union, the pool of a pick written as a list, in parentheses or as a cross, a pick followed by union) become hidden sets <N>, the inner ones first (bh_set).
 * The checks of a header are made here, at the item that breaks them, so that the message can show it (hc_err keeps the message, H->epos the place).
 *
 * The texts (the rules of the lexicon are in mosaic_lex.h; the decisions of the language below):
 *   - the words of the language are case-insensitive, and so are the NAMES chosen by the user (name_eq in mosaic_util.h); only the elements keep their case;
 *   - a text is written in double quotes, the apostrophe is a character; inside a text the escapes \\ \" \' \n \r \t \uXXXX \u{X...} are valid and '\' + a sign = that sign;
 *   - an element of a list in braces is data: a text in quotes, or the text up to the comma without the spaces at its ends (the empty text is written "");
 *   - a bare argument that is a text (interleave, pad, range, dates, units) is read as an element of a list: in quotes, or bare with ' and # as characters;
 *   - file paths are always LITERAL (no escapes), with or without quotes;
 *   - named arguments are written name = value, after the unnamed ones;
 *   - a word without arguments is written bare: empty parentheses are allowed and change nothing (cap = cap()). */

typedef struct HdrCanon {
    Step *steps, *last; int nsteps; /* the chain of the steps, in the written order */
    int stfn;                         /* stfn: the current step already has a function */
    PBr *pbr; int npbr;               /* the lists in braces of the partitions (classes, units, extract, drop), with the step they belong to */
    CombSpec *cmb;                    /* cross(...) / permute(...) / a union b */
    HcGen *gen; int ngen;             /* range / dates: the element generators */
    TxSpec *tx;                       /* text(...): the text source */
    char *file;                       /* file(PATH) */
    char **inl; int ninl;             /* the elements written in braces in the header: [pool] {A, B} */
    char *pk_from; int pk_repl;       /* 'pick SIZE from POOL [with replacement]' (mosaic_pickset.h) */
    unsigned __int128 pk_mask;        /* the sizes of the pick (the bit of each) */
    int off, optional;                /* the roles: the signs ! and ? after the name */
    int pf;                           /* the item before: 0 not a function, 1 a function, 2 where (no only after it), 4 only */
    int pxtr;                         /* where the first extract or drop is written (the place of a message) */
} HdrCanon;
typedef struct { int pos, end; char name[16]; char *text; HdrCanon h; } BHid;     /* a hidden set: where it is written, its name, its text (HEADER_TEXT), what it is */
typedef struct { MosaicCtx *sx; AstTree *t; int line, n0, cur, epos, part, sign; BHid *hid; int nhid; } HB;   /* a header being built: its tree, its line, the hidden sets numbered before it (n0), its set, the place of the item; part: only the items before a syntax error (no checks of the end); sign: ? (1) and ! (2) after the name */

/* the message of an error; while a header is built (sx->hc_cap) the first message is kept there and the reader of the header writes it with the place */
static int hc_err(MosaicCtx *sx, int lineno, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    if (sx->hc_cap) { if (!sx->hc_cap[0]) vsnprintf(sx->hc_cap, 480, fmt, ap); va_end(ap); return -2; }
    sys_mutex_lock(&sx->msg_lock);                                                                   /* one line, written in three parts */
    mosaic_msg(sx, "sets: line %d: ", lineno); mosaic_vmsg(sx, fmt, ap); mosaic_msg(sx, "\n");
    sys_mutex_unlock(&sx->msg_lock); va_end(ap); return -2;
}

#define HC_NARGS "'%s': wrong number of arguments"
/* the message of an error at pos of a header (or of a set written in a line: its text from a, its end marked): the text after pre, with a '^' under the place */
static void hb_diag(MosaicCtx *sx, const char *pre, const AstTree *t, int a, int pos, const char *msg) {
    if (t->full) { lx_diag(sx, "sets: ", t->line, lx_col(t->full, t->full + t->off + pos), t->full, "%s", msg); return; }
    Sb f = { NULL, 0, 0 }; sb_add(&f, "%s%s", pre, t->src + a); lx_diag(sx, "sets: ", t->line, lx_col(f.s, f.s + strlen(pre) + pos - a), f.s, "%s", msg); free(f.s);
}
static void *hc_xmalloc(size_t n) { void *p = xmalloc(n ? n : 1); return p; }
static char *hc_dup(const char *s, size_t n) { char *r = (char *)hc_xmalloc(n + 1); memcpy(r, s, n); r[n] = 0; return r; }

/* ---- texts ----------------------------------------------------------------------------------------------------------------------------------------------------------------- */
/* a text written as an argument or as a bare name (s[0..n), without the spaces at its edges), read as an element of a list (the parser has checked it): a text in
 * quotes, or a bare text in which ' and # are characters like the others; the escapes decoded. A copy, to free */
static char *hc_plain(const char *s, size_t n) { char *o = (char *)hc_xmalloc(n + 1); int bad; lx_decode(s, s + n, o, &bad); return o; }
typedef struct { char **a; char **nm; AstNode **nd; int n, np; } HcArgs;      /* a[i] = raw text (without spaces at the edges); nm[i] = name of the named argument (lowercase), NULL for the others; nd[i]: its node (of the tree of a header); np = how many are unnamed (the first ones) */
static void hc_args_free(HcArgs *g) { for (int i = 0; i < g->n; i++) { free(g->a[i]); free(g->nm[i]); } free(g->a); free(g->nm); free(g->nd); memset(g, 0, sizeof *g); }
/* a named argument is given once (the parser has checked that the name is one of its word: hc_argname) */
static int hc_names_ok(MosaicCtx *sx, const HcArgs *g, int lineno, const char *fname) {
    for (int i = g->np; i < g->n; i++) {
        for (int j = g->np; j < i; j++) if (!strcmp(g->nm[j], g->nm[i])) return hc_err(sx, lineno, "'%s': argument '%s' is given twice", fname, g->nm[i]);
    }
    return 0;
}
static const int HC_TEXT_NAMES[] = { LXK_MAX, LXK_MIN, LXK_BOUNDARIES, LXK_MAX_WORDS, LXK_VIEWS, 0 };
static int hc_named(const HcArgs *g, int kw) { for (int i = g->np; i < g->n; i++) if (lx_kw(g->nm[i], strlen(g->nm[i])) == kw) return i; return -1; }   /* the named argument kw of g: its index, -1 */
static int hc_isall(const char *s) { s = hc_ws(s); size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\t')) n--; return lx_is(s, n, LXK_ALL); }
/* a bound of range written in quotes is its text: a calculation made only of numbers is that number (range("08", "12")); its value in *v, 1 = it is one */
static int hc_const(const char *s, long long *v) { AstTree t; *v = 0; ast_parse(&t, AST_EXPR, s, 0); int k = !t.nerr && ast_const(t.root, v); ast_free(&t); return k; }
/* the argument i of g as a unit: its node and its text as written, without the spaces at its ends */
static AstUnit hc_unit(const HB *H, const HcArgs *g, int i) {
    const AstNode *v = g->nd[i]; const char *s = H->t->src; int a = v->tb, e = v->te; while (a < e && lx_space(s[a])) a++; while (e > a && lx_space(s[e - 1])) e--;
    return (AstUnit){ H->t, (AstNode *)v, a, e };
}
/* a number the header writes for a calculation (the other end of a count): a node of its own */
static AstUnit hc_numunit(const HB *H, long v) {
    AstNode *n = (AstNode *)ast_alloc(H->t, sizeof *n); char *b = (char *)ast_alloc(H->t, 24); memset(n, 0, sizeof *n); n->kind = AK_NUM; n->n = snprintf(b, 24, "%ld", v); n->s = b;
    return (AstUnit){ H->t, n, 0, 0 };
}
/* The reading of EVERY integer argument of a function that refers to an element (the one place that reads them), the argument i of g: a calculation made only of numbers is the
 * number (v), any other is a numeric expression on the element (len, bytes, count(in vowels), count(in {a, e}), numbers, + - * / % and brackets: the language of the conditions),
 * its node (x). The expression is compiled by the reader of the conditions (bd_numx_line) when the sets have been read, and computed for each element (fx_resolve, fn_apply): a
 * value outside the field of the function leaves the element as it is (rotate, pad, interleave) or gives nothing for it. The range of a number is checked by the function that
 * reads it. 0 = ok, -2 = error */
typedef struct { long v; AstUnit x; } HcInt;                       /* x.n: the expression; otherwise the number v */
static int hc_int(const HB *H, const HcArgs *g, int i, HcInt *r, const char *fname) {
    const char *s = g->a[i]; long long v; memset(r, 0, sizeof *r);
    if (ast_const(g->nd[i], &v)) { if (v > 0x7FFFFFFFL || v < -0x7FFFFFFFL) return hc_err(H->sx, H->line, "'%s': the number %s is too large", fname, s); r->v = (long)v; g->nd[i]->fl |= AF_VALUE; return 0; }
    if (strlen(s) + 1 >= 160) { return hc_err(H->sx, H->line, "'%s': the calculation \"%.30s...\" is too long", fname, s); }
    r->x = hc_unit(H, g, i); return 0;
}
/* the text of a calculation without its spaces (outside quotes): the same calculation written with other spaces is the same configuration (its fingerprint); a copy, to free */
static char *hc_nospace(const char *s) {
    char *o = xstrdup(s), qc = 0; size_t k = 0;
    for (const char *p = s; *p; p++) { char c = *p; if (qc) { if (c == qc) qc = 0; } else if (c == '"') qc = c; else if (c == ' ' || c == '\t') continue; o[k++] = c; }
    o[k] = 0; return o;
}
static void hc_xset(StepFns *x, int slot, const HcInt *r) { x->lx[slot] = r->x; x->hasx = 1; }       /* the argument of the function in slot is an expression with len */
static void hc_one(StepFns *x, int op, const HcInt *r, int slot, char *text) { x->one.op = op; x->one.a = r->x.n ? 1 : (int)r->v; x->one.text = text; if (r->x.n) hc_xset(x, slot, r); }   /* rotate, pad, interleave */
static int hc_num(MosaicCtx *sx, const HcArgs *g, int i, long *v, int lineno, const char *fname) {          /* the argument i of g: an integer >= 0 that is not about an element (range, text, ...) */
    long long x; int ok = ast_const(g->nd[i], &x) && x >= 0 && x <= 0x7FFFFFFFL; *v = (long)x; g->nd[i]->fl |= AF_VALUE;
    return ok ? 0 : hc_err(sx, lineno, "'%s': expected an integer >= 0 (found \"%s\")", fname, g->a[i]);
}
/* a count of changes: K (from 0 to K) or min, max. 'all' (only where allowed) as the maximum = no limit (INT_MAX). g->a[i] (and g->a[i + 1] if n == 2). Numbers: mn, mx. If one of them is an expression with len
 * it is in mnx / mxx (the other end there too, as a number) and the number (the maximum 1, the minimum 0) is only a placeholder: hc_cnt_store puts both in the step */
typedef struct { long mn, mx; AstUnit mnx, mxx; } HcCnt;
static int hc_count(const HB *H, const char *fname, const HcArgs *g, int i, int n, HcCnt *c, int allow_all) {
    MosaicCtx *sx = H->sx; int lineno = H->line; HcInt a, b; memset(c, 0, sizeof *c);
    if (n == 1) {
        if (hc_isall(g->a[i])) { if (!allow_all) return hc_err(sx, lineno, "'%s': 'all' is not accepted here", fname); c->mn = 0; c->mx = INT_MAX; return 0; }
        if (hc_int(H, g, i, &a, fname)) return -2;
        if (a.x.n) { c->mxx = a.x; c->mn = 0; c->mx = 1; return 0; }
        if (a.v < 0 || a.v > 0x7FFFFFFFL) return hc_err(sx, lineno, "'%s': expected an integer >= 0 (found \"%s\")", fname, hc_ws(g->a[i]));
        if (a.v == 0) return hc_err(sx, lineno, "'%s': the maximum number of changes must be at least 1 (found 0)", fname);
        c->mn = 0; c->mx = a.v; return 0;
    }
    if (hc_int(H, g, i, &a, fname)) return -2;
    int ball = hc_isall(g->a[i + 1]);
    if (ball) { if (!allow_all) return hc_err(sx, lineno, "'%s': 'all' is not accepted here", fname); b.v = INT_MAX; b.x.n = NULL; }
    else if (hc_int(H, g, i + 1, &b, fname)) return -2;
    if (!a.x.n && (a.v < 0 || a.v > 0x7FFFFFFFL)) return hc_err(sx, lineno, "'%s': expected an integer >= 0 (found \"%s\")", fname, hc_ws(g->a[i]));
    if (!b.x.n && (b.v < 0 || b.v > 0x7FFFFFFFL)) return hc_err(sx, lineno, "'%s': expected an integer >= 0 (found \"%s\")", fname, hc_ws(g->a[i + 1]));
    if (!a.x.n && !b.x.n && (b.v == 0 || b.v < a.v)) return hc_err(sx, lineno, "'%s': expected min <= max and max >= 1 (found %ld, %ld)", fname, a.v, b.v);
    if (!a.x.n && !b.x.n) { c->mn = a.v; c->mx = b.v; return 0; }
    c->mn = a.x.n ? 0 : a.v; c->mx = b.x.n ? 1 : b.v;                                                 /* with an expression: the other number as it is, as a node of its own */
    c->mnx = a.x.n ? a.x : hc_numunit(H, a.v); c->mxx = b.x.n ? b.x : hc_numunit(H, ball ? (long)INT_MAX : b.v);
    return 0;
}
/* the counts that depend on len go to the step: both ends (with an expression hc_count gives the other number too; K alone is from 0 to K), computed for each element */
static void hc_cnt_store(const HB *H, StepFns *x, const HcCnt *c) {
    if (!c->mxx.n) return;
    x->lx[LX_MIN] = c->mnx.n ? c->mnx : hc_numunit(H, 0); x->lx[LX_MAX] = c->mxx; x->hasx = 1;
}
/* a set in braces: {a, b, "c d"}. s on the '{'. Returns the elements (copies, decoded). 0 = ok */
static void hc_items_free(char **it, int n) { for (int i = 0; i < n; i++) free(it[i]); free(it); }
/* the step of range and dates, the argument i of g when it is written (otherwise 1): an integer >= 1. 0 or -2 */
static int hc_step(MosaicCtx *sx, const HcArgs *g, int i, long *step, int lineno, const char *fname) {
    *step = 1; if (i >= g->np) return 0;
    if (hc_num(sx, g, i, step, lineno, fname)) return -2;
    return *step < 1 ? hc_err(sx, lineno, "'%s': the step must be at least 1", fname) : 0;
}
/* range(FROM, TO[, STEP]) (the step without a name): its arguments (hb_args) -> a generator, the one rule of range everywhere: two integers, also negative, give the numbers; two characters the
 * characters between them by code, also from a digit to a letter (range(0, a)). cap = the most elements allowed (one message for an error, wherever range is written). A FROM written with leading zeros keeps their number of digits (range(08, 12), range(-02, 01) is -02 ... 01). 0 = ok, -2 = error (already printed) */
static int hc_range_gen(MosaicCtx *sx, const HcArgs *g, int lineno, HcGen *gg, double cap) {
    if (g->np < 2 || g->np > 3) return hc_err(sx, lineno, HC_NARGS, "range");
    int rc = -2; memset(gg, 0, sizeof *gg); gg->step = 1;
    char *ta = hc_plain(g->a[0], strlen(g->a[0])), *tb = hc_plain(g->a[1], strlen(g->a[1]));
    int l1 = (int)strlen(ta), l2 = (int)strlen(tb); long long lo, hi;
    if (hc_const(ta, &lo) && hc_const(tb, &hi)) {
        gg->lo = (long)lo; gg->hi = (long)hi; gg->kind = 1;
        if (llabs(lo) > 999999999LL || llabs(hi) > 999999999LL) { hc_err(sx, lineno, "'range': the numbers go from -999999999 to 999999999"); goto out; }
        const char *d = ta + (ta[0] == '-'); if (d[0] == '0' && d[1] && strspn(d, "0123456789") == strlen(d)) gg->pad = (int)strlen(d);
    } else if (l1 && l2 && u8_clen((const unsigned char *)ta, l1) == l1 && u8_clen((const unsigned char *)tb, l2) == l2) {
        gg->kind = 2; gg->c0 = u8_dec((const unsigned char *)ta, l1); gg->c1 = u8_dec((const unsigned char *)tb, l2);
    } else { hc_err(sx, lineno, "'range': the bounds are two integers or two characters"); goto out; }
    if (gg->kind == 1 ? gg->hi < gg->lo : gg->c1 < gg->c0) { hc_err(sx, lineno, "'range': the end is before the start"); goto out; }
    if (hc_step(sx, g, 2, &gg->step, lineno, "range")) goto out;
    double cn = gg->kind == 2 ? (double)(gg->c1 - gg->c0 + 1) / (double)gg->step : (double)(gg->hi - gg->lo) / (double)gg->step + 1;
    if (cn > cap) { hc_err(sx, lineno, "'range': %.3g elements are too many (at most %.3g here)", cn, cap); goto out; }
    rc = 0;
out:
    free(ta); free(tb); return rc;
}
/* ---- the tree of the header: the text of a node as written, the arguments of a call, the elements of a list */
typedef struct { char ***it; int *k, *cap; } HcItemsAcc;
static void hc_items_push(void *u, const char *el) { HcItemsAcc *a = (HcItemsAcc *)u; if (*a->k == *a->cap) { *a->cap = *a->cap ? *a->cap * 2 : 16; *a->it = (char **)xrealloc(*a->it, sizeof(char *) * (size_t)*a->cap); } (*a->it)[(*a->k)++] = xstrdup(el); }
static char *hb_span(const AstTree *t, int a, int e) { const char *s = t->src; while (a < e && lx_space(s[a])) a++; while (e > a && lx_space(s[e - 1])) e--; return hc_dup(s + a, (size_t)(e - a)); }
/* the arguments of a call of the tree t (a word without parentheses has none): the text of each as written (a), the name of a named one (nm, in lower case) and its node (nd) */
static void hb_args(const AstTree *t, const AstNode *call, HcArgs *g) {
    const AstNode *k0 = call->kind == AK_CALL ? call->kid : NULL; int cap = 1; for (const AstNode *k = k0; k; k = k->next) cap++;
    memset(g, 0, sizeof *g); g->a = (char **)xcalloc((size_t)cap, sizeof(char *)); g->nm = (char **)xcalloc((size_t)cap, sizeof(char *)); g->nd = (AstNode **)xcalloc((size_t)cap, sizeof(AstNode *));
    for (const AstNode *k = k0; k; k = k->next, g->n++) {
        const AstNode *v = k->kind == AK_NAMED ? k->kid : k;
        g->a[g->n] = hb_span(t, v->tb, v->te); g->nd[g->n] = (AstNode *)v;
        if (k->kind != AK_NAMED) { g->np++; continue; }
        g->nm[g->n] = hc_dup(k->s, (size_t)k->n); for (char *c = g->nm[g->n]; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
    }
}
/* {a, }: an error, the empty text is written "" (*epos: the place of the message) */
static int hb_trail(MosaicCtx *sx, const AstTree *t, const AstNode *L, int *epos) {
    if (!(L->fl & AF_TRAIL)) return 0;
    *epos = ast_trail(t, L); return hc_err(sx, t->line, LX_SYNTAX);
}
/* a CombSpec as the header built it (its items, their lists, its separators); the clauses under the header (where, sep ... at) come later and are freed by rel_comb */
static void comb_spec_free(CombSpec *cs) {
    if (!cs) return;
    for (int i = 0; i < cs->nit; i++) { free(cs->it[i].lit); free(cs->it[i].tok); free(cs->it[i].txt); hc_items_free(cs->it[i].inl, cs->it[i].ninl); }
    free(cs->it); hc_items_free(cs->sep, cs->nsep); free(cs);
}
static void hc_free(HdrCanon *o) {
    steps_free(o->steps); free(o->file);
    free(o->pbr);
    for (int i = 0; i < o->ngen; i++) { for (int k = 0; k < o->gen[i].nfmt; k++) free(o->gen[i].fmt[k]); free(o->gen[i].fmt); }
    free(o->gen);
    tx_spec_free(o->tx);
    for (int i = 0; i < o->ninl; i++) free(o->inl[i]);
    free(o->inl); free(o->pk_from);
    comb_spec_free(o->cmb);
    memset(o, 0, sizeof *o);
}
/* ---- the steps: every function is a step; a step holds one function (plus its only and its minimum count), the table of a replace with a count and its extract/drop operations */
static StepFns *hc_step_new(HdrCanon *o) {
    Step *n = (Step *)xcalloc(1, sizeof *n); n->fns = (StepFns *)xcalloc(1, sizeof(StepFns));
    if (o->last) o->last->next = n; else o->steps = n;
    o->last = n; o->nsteps++; o->stfn = 0; return (StepFns *)n->fns;
}
static StepFns *hc_fn(HdrCanon *o) { if (!o->last || o->stfn) hc_step_new(o); o->stfn = 1; return (StepFns *)o->last->fns; }      /* the step of a function just read */
static StepFns *hc_cur(HdrCanon *o) { if (!o->last) hc_step_new(o); return (StepFns *)o->last->fns; }                                        /* the current step (only, the minimum count) */
/* ---- Gregorian calendar (days since 1-1-1970), for 'dates' */
static long hc_days(int y, int m, int d) {
    y -= m <= 2; long era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1), doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}
static void hc_civil(long z, int *y, int *m, int *d) {
    z += 719468; long era = (z >= 0 ? z : z - 146096) / 146097; unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; long yy = (long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1); *m = (int)(mp < 10 ? mp + 3 : mp - 9); *y = (int)(yy + (*m <= 2));
}
static int hc_mdays(int y, int m) { static const int D[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : D[m - 1]; }
/* 'YYYY-MM-DD' -> days; -1 with *bad = 1 if it is not a valid date */
static long hc_date_tok(const char *s, size_t n, int *bad) {
    int y, m, d; char tail;
    char b[16]; if (n >= sizeof b) { *bad = 1; return 0; } memcpy(b, s, n); b[n] = 0;
    if (sscanf(b, "%4d-%2d-%2d%c", &y, &m, &d, &tail) != 3 || n != 10 || b[4] != '-' || b[7] != '-' || y < 0 || m < 1 || m > 12 || d < 1 || d > hc_mdays(y, m)) { *bad = 1; return 0; }
    return hc_days(y, m, d);
}
/* the placeholder of a date format at p (YYYY YY MM DD M D, in either case: dd/mm = DD/MM): its length, its index in *k; 0 for a character of text */
static int hc_date_ph(const char *p, int *k) {
    static const char *const PH[] = { "YYYY", "YY", "MM", "DD", "M", "D" };
    for (int i = 0; i < 6; i++) { int j = 0; while (PH[i][j] && (p[j] & ~0x20) == PH[i][j]) j++; if (!PH[i][j]) { *k = i; return j; } }
    return 0;
}
/* the format of a date: the placeholders, the rest is text. 0 = ok */
static int hc_date_fmt_ok(MosaicCtx *sx, const char *f, int lineno) {
    for (const char *p = f; *p; ) {
        int k, l = hc_date_ph(p, &k);
        if (*p == '\n' || *p == '\r') return hc_err(sx, lineno, "'dates': a newline is not allowed in the format");
        if (!l && (*p & ~0x20) == 'Y') return hc_err(sx, lineno, "'dates': the year of the format is YYYY or YY");
        p += l ? l : 1;
    }
    return 0;
}
static void hc_date_fmt(const char *f, int y, int m, int d, Sb *o) {
    for (const char *p = f; *p; ) {
        int k, l = hc_date_ph(p, &k), v[] = { y, y % 100, m, d, m, d };
        if (l) sb_add(o, k == 0 ? "%04d" : k < 4 ? "%02d" : "%d", v[k]); else sb_add(o, "%c", *p);
        p += l ? l : 1;
    }
}
/* the elements of a generator, one by one, to fn (numbers with their leading zeros, characters, dates in each format) */
static void hc_gen_walk(const HcGen *g, void (*fn)(void *u, const char *el), void *u) {
    char buf[64];
    if (g->kind == 1) { for (long long v = g->lo; v <= g->hi; v += g->step) { snprintf(buf, sizeof buf, "%s%0*lld", v < 0 ? "-" : "", g->pad, v < 0 ? -v : v); fn(u, buf); } }
    else if (g->kind == 2) { for (long long cp = g->c0; cp <= g->c1; cp += g->step) { int l = u8_enc((uint32_t)cp, buf); buf[l] = 0; fn(u, buf); } }
    else for (long long z = g->lo; z <= g->hi; z += g->step) {
        int y, m, d; hc_civil((long)z, &y, &m, &d);
        for (int f = 0; f < g->nfmt; f++) { Sb o = { NULL, 0, 0 }; hc_date_fmt(g->fmt[f], y, m, d, &o); if (o.s) fn(u, o.s); free(o.s); }
    }
}
/* THE READER OF THE LISTS (the header, the conditions, the sep lines, the size of a pick): the elements of the list in braces L of the tree t, or of the one element L (a text, a
 * word, a number, range(...)), as texts: decoded, and for a range(...) the numbers or the characters it stands for (the one rule of range: hc_range_gen). fname: the list, for
 * the messages. *items (hc_items_free) and *n; 0, or -2 after the message, *epos the place of the element */
static int ls_items(MosaicCtx *sx, AstTree *t, const AstNode *L, const char *fname, char ***items, int *n, int *epos) {
    int list = L->kind == AK_LIST, cap = 1, k = 0, rc = 0; *epos = L->pos;
    if (hb_trail(sx, t, L, epos)) return -2;
    for (const AstNode *e = list ? L->kid : L; e; e = list ? e->next : NULL) cap++;
    char **it = (char **)xmalloc(sizeof(char *) * (size_t)cap);
    for (const AstNode *e = list ? L->kid : L; e && !rc; e = list ? e->next : NULL) {
        *epos = e->pos;
        if (e->kind == AK_CALL) {                                                                  /* range(FROM, TO[, STEP]) */
            HcArgs g; hb_args(t, e, &g); HcGen gg; rc = hc_range_gen(sx, &g, t->line, &gg, 1e6); hc_args_free(&g);
            if (!rc) { HcItemsAcc acc = { &it, &k, &cap }; hc_gen_walk(&gg, hc_items_push, &acc); }
            continue;
        }
        if (k == cap) { cap *= 2; it = (char **)xrealloc(it, sizeof(char *) * (size_t)cap); }
        int bad; it[k] = (char *)xmalloc((size_t)e->n + 1); lx_decode(e->s, e->s + e->n, it[k], &bad);       /* (as ast_entry, without a copy in the tree) */
        if (!hc_utf8_ok(it[k])) { free(it[k]); rc = hc_err(sx, t->line, "'%s': an element in braces is not valid UTF-8", fname); continue; }
        k++;
    }
    if (rc) { hc_items_free(it, k); return -2; }
    *items = it; *n = k; return 0;
}
/* adds to the set cur the elements of the generators (without duplicates) */
typedef struct { MosaicCtx *sx; SetIdx *ix; int cur; } HcGenAdd;
static void hc_gen_add(void *u, const char *el) { HcGenAdd *a = (HcGenAdd *)u; si_add(a->sx, a->ix, a->cur, el, 0); }
static void hc_gen_apply(MosaicCtx *sx, int cur, const HcGen *G, int ng) {
    SetIdx ix; si_init(sx, &ix, cur); HcGenAdd a = { sx, &ix, cur };
    for (int gi = 0; gi < ng; gi++) hc_gen_walk(&G[gi], hc_gen_add, &a);
    si_free(&ix);
}
/* the path of file(...) / text(...): LITERAL (no escapes: Windows paths have backslashes), quoted or bare. Copy; NULL = error */
static char *hc_path(MosaicCtx *sx, const char *raw, int lineno, const char *fname) {
    size_t n = strlen(raw); char *r;
    if (n && raw[0] == '"') {
        const char *e = strchr(raw + 1, raw[0]);
        if (!e || e != raw + n - 1) { hc_err(sx, lineno, LX_SYNTAX); return NULL; }
        r = hc_dup(raw + 1, n - 2);
    } else r = hc_dup(raw, n);
    if (!*r) { free(r); hc_err(sx, lineno, "'%s': the path is empty", fname); return NULL; }
    int absolute = r[0] == '/' || r[0] == '\\' || (isalpha((unsigned char)r[0]) && r[1] == ':');      /* /x, \\server\x, C:\x, C:x */
    if (!absolute) pd_corpus_data(sx, r);                                                              /* MosaicTestOptions.dump_corpus: the file goes with the copy of the sets (mosaic_pdump.h) */
    if (BASE_DIR && !absolute) {                                                                       /* MosaicOptions.base_dir: the relative paths start there */
        size_t nb = strlen(BASE_DIR), nr = strlen(r); int slash = nb && (BASE_DIR[nb - 1] == '/' || BASE_DIR[nb - 1] == '\\');
        char *j = (char *)xmalloc(nb + 1 + nr + 1); memcpy(j, BASE_DIR, nb); if (!slash) j[nb++] = '/'; memcpy(j + nb, r, nr + 1);
        free(r); r = j;
    }
    if (file_utf16(r)) { hc_err(sx, lineno, "%s(%s): the file is UTF-16", fname, path_shown(sx, r)); free(r); return NULL; }
    return r;
}
/* two components of cross(...) are the same (same set by name, same fixed text or same list in braces) and none is floating */
static int hc_citem_same(const CItem *a, const CItem *b) {
    if (a->fl || b->fl) return 0;
    if (a->tok && b->tok) return name_eq(a->tok, b->tok);
    if (a->lit && b->lit) return !strcmp(a->lit, b->lit);
    if (a->inl && b->inl && a->ninl == b->ninl) { for (int i = 0; i < a->ninl; i++) if (strcmp(a->inl[i], b->inl[i])) return 0; return 1; }
    return 0;
}
/* A PART of the union of o (created here: a copy is a union of one): a list in braces as it is (one element is a fixed text), any other set by its name (hc_setname). 0 or -2 */
static char *hc_setname(HB *H, AstNode *a);
static int hc_part(HB *H, HdrCanon *o, AstNode *x) {
    CItem it; memset(&it, 0, sizeof it); it.set = -1; it.lo = it.hi = 1;
    if (x->kind == AK_LIST) { if (ls_items(H->sx, H->t, x, "the list of the elements", &it.inl, &it.ninl, &H->epos)) return -2; if (it.ninl == 1) { it.lit = it.inl[0]; free(it.inl); it.inl = NULL; it.ninl = 0; } }
    else if (!(it.tok = hc_setname(H, x))) return -2;
    if (!o->cmb) { o->cmb = (CombSpec *)xcalloc(1, sizeof(CombSpec)); o->cmb->uni = 1; }
    CombSpec *cs = o->cmb; cs->it = (CItem *)xrealloc(cs->it, sizeof(CItem) * (size_t)(cs->nit + 1)); cs->it[cs->nit++] = it; return 0;
}
/* ---- THE WORDS OF THE HEADER: one row per word (only, the functions, the sources written as a call), with the kinds of its arguments, how many,
 * its named arguments and its messages. One check for all of them (hc_word): the source, the parentheses, the names and the number of the arguments, then the integers, the counts
 * and the texts read in their order; what each function fills stays one case per function (a function without arguments is a field and a value of the row). */
#define HF_NOARGS 1u      /* no arguments ('()' changes nothing): the row sets the field off to val */
#define HF_PAREN 2u       /* the arguments are written in parentheses */
#define HF_STEP 4u        /* a function: a step of its own */
#define HF_ONLY 16u       /* only: the field is in the step right before */
#define HF_SRC 32u        /* a source of the elements, a set where a set goes */
#define HF_ANCHOR 64u     /* the last kind is the last argument: the count before it takes one or two */
#define HF_ALL 128u       /* the count accepts 'all' */
typedef struct { int kw; unsigned fl; unsigned char arg[3]; int nmin, nmax; int off, val; const int *named; } HcFn;
#define HC_NOARG(w, fl, field, v) { LXK_##w, HF_NOARGS | (fl), { 0 }, 0, 0, (int)offsetof(StepFns, field), v, NULL }
#define HC_MANY (1 << 30)
static const HcFn HC_FNS[] = {
    HC_NOARG(ONLY, HF_ONLY, only, 1),
    { LXK_SWAPCASE,   HF_STEP | HF_ALL, { HA_CNT, HA_CNT }, 0, 2, 0, 0, NULL },
    { LXK_LEET,       HF_STEP | HF_ALL, { HA_CNT, HA_CNT }, 0, 2, 0, 0, NULL },
    { LXK_ROTATE,     HF_PAREN | HF_STEP, { HA_INTALL }, 1, 1, 0, 0, NULL },
    { LXK_REPEAT,     HF_PAREN | HF_STEP, { HA_INT, HA_INT }, 1, 2, 0, 0, NULL },
    { LXK_SUBSTRING,  HF_PAREN | HF_STEP, { HA_INT, HA_INTALL }, 1, 2, 0, 0, NULL },
    { LXK_LEFT,       HF_PAREN | HF_STEP, { HA_INT, HA_INTALL }, 1, 2, 0, 0, NULL },
    { LXK_RIGHT,      HF_PAREN | HF_STEP, { HA_INT, HA_INTALL }, 1, 2, 0, 0, NULL },
    { LXK_INTERLEAVE, HF_PAREN | HF_STEP, { HA_INT, HA_TEXT }, 2, 2, 0, 0, NULL },
    { LXK_PAD,        HF_PAREN | HF_STEP, { HA_INT, HA_TEXT }, 2, 2, 0, 0, NULL },
    { LXK_REMOVE,     HF_PAREN | HF_STEP | HF_ALL, { HA_CNT, HA_CNT }, 1, 2, 0, 0, NULL },
    { LXK_SWAP,       HF_PAREN | HF_STEP | HF_ALL, { HA_CNT, HA_CNT, HA_INT }, 1, 3, 0, 0, NULL },
    { LXK_CHANGE,     HF_PAREN | HF_STEP | HF_ALL | HF_ANCHOR, { HA_CNT, HA_CNT, HA_SET }, 2, 3, 0, 0, NULL },
    { LXK_INSERT,     HF_PAREN | HF_STEP | HF_ALL | HF_ANCHOR, { HA_CNT, HA_CNT, HA_SET }, 2, 3, 0, 0, NULL },
    { LXK_REPLACE,    HF_PAREN | HF_STEP | HF_ALL | HF_ANCHOR, { HA_CNT, HA_CNT, HA_TABLE }, 1, 3, 0, 0, NULL },
    { LXK_EXTRACT,    HF_PAREN | HF_STEP, { HA_BODY }, 1, 1, PK_EXTRACT, 0, NULL },
    { LXK_DROP,       HF_PAREN | HF_STEP, { HA_BODY }, 1, 1, PK_DROP, 0, NULL },
    { LXK_CLASSES,    HF_PAREN, { HA_BODY }, 1, 1, PK_CLASSES, 0, NULL },
    { LXK_UNITS,      HF_PAREN, { HA_BODY }, 1, 1, PK_UNITS, 0, NULL },
    { LXK_CROSS,      HF_PAREN | HF_SRC, { HA_COMP }, 1, HC_MANY, 0, 0, NULL },
    { LXK_PERMUTE,    HF_PAREN | HF_SRC, { HA_COMP }, 1, HC_MANY, 0, 0, NULL },
    { LXK_RANGE,      HF_PAREN | HF_SRC, { HA_VALUE, HA_VALUE }, 2, 3, 0, 0, NULL },               /* (its step: hc_range_gen) */
    { LXK_DATES,      HF_PAREN | HF_SRC, { HA_DATE, HA_DATE, HA_VALUE }, 3, 4, 0, 0, NULL },
    { LXK_FILE,       HF_PAREN | HF_SRC, { HA_PATH }, 1, 1, 0, 0, NULL },
    { LXK_DISTINCT,   HF_PAREN | HF_SRC, { HA_SET }, 1, 1, 0, 0, NULL },      /* (a set of its own: bh_set) */
    { LXK_TEXT,       HF_PAREN | HF_SRC, { HA_PATH }, 1, HC_MANY, 0, 0, HC_TEXT_NAMES },
};
static const HcFn HC_ONE = { 0, HF_NOARGS | HF_STEP, { 0 }, 0, 0, -1, 0, NULL };     /* the row of the words of FN_WORDS: a function that gives one string, no arguments */
static const HcFn *hc_row(int kw) { for (size_t i = 0; kw && i < sizeof HC_FNS / sizeof HC_FNS[0]; i++) if (HC_FNS[i].kw == kw) return &HC_FNS[i]; return fn_word(kw) ? &HC_ONE : NULL; }
/* the kind of the argument i of n: the one in its place (the last kind repeats), the last one for the last argument of an anchored row */
static int hc_kind(const HcFn *f, int i, int n) { int k = (f->fl & HF_ANCHOR) && i == n - 1 ? 2 : i > 2 ? 2 : i; while (k && !f->arg[k]) k--; return f->arg[k]; }
static int hc_argkind(int kw, int i, int last) { const HcFn *f = hc_row(kw); return kw == LXK_FLOATING ? HA_COMP : f ? hc_kind(f, i, last ? i + 1 : i + 2) : 0; }   /* (floating(x): a component) */
static int hc_argname(int kw, int name) { const HcFn *f = hc_row(kw); for (const int *k = f ? f->named : NULL; k && *k; k++) if (*k == name) return 1; return !f || (f->fl & HF_NOARGS) || kw == LXK_CLASSES; }
static int hc_wordkind(int kw) { const HcFn *f = hc_row(kw); return !f ? 0 : f->fl & HF_SRC ? 1 : 2; }
#define ATTACH_MIN(x, c) do { if ((c).mn > 0) (x)->mincnt = (int)(c).mn; hc_cnt_store(H, x, &(c)); } while (0)
static int bh_set(HB *H, AstNode *n);
/* THE SET WRITTEN AT a where a set goes (the one reader of the sets, in a header, a condition, a line): a name or [name] is the name of a declared set, found at the end of
 * the file; any other set (a list, a call, a pick, a set in parentheses or written without them) is a set of its own <N>. Its name, a copy; NULL after the error */
static char *hc_setname(HB *H, AstNode *a) {
    if (a->kind != AK_NAME && a->kind != AK_QNAME) { int k = bh_set(H, a); return k < 0 ? NULL : xstrdup(H->hid[k].name); }
    const char *x = a->s; int k = a->kind == AK_QNAME ? ast_qtrim(a, &x) : a->n; a->fl |= AF_FOLD; return hc_dup(x, (size_t)k);
}
/* a component of cross(...) / permute(...) (a: its node) is added to cs; two equal ones in a row are one repeated. 0 or -2 */
static int hc_component(HB *H, CombSpec *cs, AstNode *a, const char *w) {
    MosaicCtx *sx = H->sx; CItem it; memset(&it, 0, sizeof it); it.set = -1; it.lo = it.hi = 1; int rc = -2;
    H->epos = a->pos;
    if (a->kind == AK_OPTQ) { it.lo = 0; a = a->kid; }                                      /* x?: optional */
    if (a->kind == AK_CALL && lx_kw(a->s, (size_t)a->n) == LXK_FLOATING) {                  /* floating(x)  floating(x?)  floating(x)? */
        if (!a->kid || a->kid->next) return hc_err(sx, H->line, "'%s': floating(...) takes one set", w);
        it.fl = 1; a = a->kid; if (a->kind == AK_OPTQ) { it.lo = 0; a = a->kid; }
    }
    if (cs->perm) it.fl = 1;
    if (a->kind == AK_LIST) {                                                                 /* a set in braces: each element once, one element is a fixed text */
        char **inl; int ni; if (ls_items(H->sx, H->t, a, w, &inl, &ni, &H->epos)) return -2;
        int nu = 0; PkHash u = { NULL, NULL, 0, 0 }; for (int e = 0; e < ni; e++) if (pkh_get(&u, inl[e]) >= 0) free(inl[e]); else { pkh_put(&u, inl[e], 0); inl[nu++] = inl[e]; }
        pkh_free(&u);
        if (nu == 1) { it.lit = inl[0]; free(inl); } else { it.inl = inl; it.ninl = nu; }
        it.txt = hb_span(H->t, a->pos, (int)(ast_end(H->t->src, a) - H->t->src));
    } else if (!(it.tok = hc_setname(H, a))) goto out;
    if (cs->nit > 0 && !cs->perm && hc_citem_same(&cs->it[cs->nit - 1], &it)) {       /* equal and adjacent components (a, a?, a?) = a single component from 1 to 3 times: same string, but without duplicates to discard */
        CItem *pv = &cs->it[cs->nit - 1]; pv->lo += it.lo; pv->hi += it.hi;
        if (pv->hi <= 100000) rc = 0; else hc_err(sx, H->line, "'%s': too many repetitions of the same component", w);
        goto out;
    }
    cs->it = (CItem *)xrealloc(cs->it, sizeof(CItem) * (size_t)(cs->nit + 1)); cs->it[cs->nit++] = it; memset(&it, 0, sizeof it); rc = 0;
out:
    free(it.tok); free(it.lit); free(it.txt); hc_items_free(it.inl, it.ninl); return rc;
}
/* the argument i of g as a list (its node is a list in braces) or as one text. i < 0 (not written): NULL items, 0; -2 = error */
static int hc_arg_list(HB *H, const HcArgs *g, int i, char ***it, int *ni, const char *fname) {
    *it = NULL; *ni = 0;
    if (i < 0) return 0;
    if (g->nd[i]->kind == AK_LIST) return ls_items(H->sx, H->t, g->nd[i], fname, it, ni, &H->epos);
    *it = (char **)hc_xmalloc(sizeof(char *)); (*it)[0] = hc_plain(g->a[i], strlen(g->a[i])); *ni = 1; return 0;
}
/* dates(FROM, TO, FORMAT[, STEP]) (the format and the step without a name): the generator. 0 or -2 */
static int hc_dates(HB *H, const HcArgs *g, HcGen *gg, const char *w) {
    MosaicCtx *sx = H->sx; int lineno = H->line; memset(gg, 0, sizeof *gg); gg->step = 1;
    char *ta = hc_plain(g->a[0], strlen(g->a[0])), *tb = hc_plain(g->a[1], strlen(g->a[1])); int bad = 0, rc = -2; char **it = NULL; int ni = 0;
    gg->kind = 3; gg->lo = hc_date_tok(ta, strlen(ta), &bad); gg->hi = hc_date_tok(tb, strlen(tb), &bad);
    if (bad) { hc_err(sx, lineno, "'dates': a bound is not a date YYYY-MM-DD that exists"); goto out; }
    if (gg->hi < gg->lo) { hc_err(sx, lineno, "'dates': the end date is before the start date"); goto out; }
    if (hc_step(sx, g, 3, &gg->step, lineno, "dates") || hc_arg_list(H, g, 2, &it, &ni, "dates")) goto out;
    if (!ni) { hc_err(sx, lineno, "'dates': the format cannot be empty"); goto out; }
    for (int k = 0; k < ni && !bad; k++) if (!*it[k] || hc_date_fmt_ok(sx, it[k], lineno)) { if (!*it[k]) hc_err(sx, lineno, "'dates': the format cannot be empty"); bad = 1; }
    if (bad) goto out;
    gg->fmt = it; gg->nfmt = ni; it = NULL; ni = 0;
    double cn = ((double)(gg->hi - gg->lo) / (double)gg->step + 1) * gg->nfmt;
    if (cn > 5e7) { hc_err(sx, lineno, "'%s': %.3g elements are too many for one set", w, cn); hc_items_free(gg->fmt, gg->nfmt); gg->fmt = NULL; goto out; }
    rc = 0;
out:
    hc_items_free(it, ni); free(ta); free(tb); return rc;
}
/* text(PATH, ..., max = N, min = N, boundaries = any|words, max_words = N, views = {flow, flow_accents, exact}): the source. 0 or -2 */
static int hc_textsrc(HB *H, HdrCanon *o, const HcArgs *g) {
    MosaicCtx *sx = H->sx; int lineno = H->line;
    TxSpec *t = (TxSpec *)hc_xmalloc(sizeof *t); memset(t, 0, sizeof *t); t->minc = 1; t->views = 1; t->lineno = lineno;
    o->tx = t; t->path = (char **)hc_xmalloc(sizeof(char *) * (size_t)g->np);
    for (int i = 0; i < g->np; i++) { if (!(t->path[i] = hc_path(sx, g->a[i], lineno, "text"))) return -2; t->npath++; }
    int vmax = hc_named(g, LXK_MAX), vmin = hc_named(g, LXK_MIN), vb = hc_named(g, LXK_BOUNDARIES), vmw = hc_named(g, LXK_MAX_WORDS);
    long n;
    if (vmax < 0) return hc_err(sx, lineno, "'text' has no max");
    if (hc_num(sx, g, vmax, &n, lineno, "text: max")) return -2;
    if (n < 1 || n > TX_MAXC) return hc_err(sx, lineno, "'text': max must be between 1 and %d (found %ld)", TX_MAXC, n);
    t->maxc = (int)n;
    if (vmin >= 0) { if (hc_num(sx, g, vmin, &n, lineno, "text: min")) return -2; if (n < 1 || n > t->maxc) return hc_err(sx, lineno, "'text': min must be between 1 and max (found %ld)", n); t->minc = (int)n; }
    if (vb >= 0) {
        char *bv = hc_plain(g->a[vb], strlen(g->a[vb]));
        int bk = lx_kw(bv, strlen(bv)); if (bk == LXK_WORDS) t->words = 1; else if (bk != LXK_ANY) { H->epos = g->nd[vb]->pos; free(bv); return hc_err(sx, lineno, LX_SYNTAX); }
        free(bv);
    }
    if (vmw >= 0) {                                                              /* max_words = K alone: whole words, at most K */
        if (hc_num(sx, g, vmw, &n, lineno, "text: max_words")) return -2;
        if (n < 1) return hc_err(sx, lineno, "'text': max_words must be at least 1");
        if (vb >= 0 && !t->words) return hc_err(sx, lineno, "'text': max_words counts whole words: it cannot go with boundaries = any");
        t->words = 1; t->maxwords = (int)n;
    }
    char **va; int vn, rc = 0; if (hc_arg_list(H, g, hc_named(g, LXK_VIEWS), &va, &vn, "text: views")) return -2;
    if (va) {
        t->views = 0;
        for (int i = 0; i < vn && !rc; i++) {
            int vk = lx_kw(va[i], strlen(va[i])); if (vk == LXK_FLOW) t->views |= TX_V_FLOW; else if (vk == LXK_FLOW_ACCENTS) t->views |= TX_V_FLOWA; else if (vk == LXK_EXACT) t->views |= TX_V_EXACT;
            else { const AstNode *e = g->nd[hc_named(g, LXK_VIEWS)]->kid; for (int k = 0; k < i && e && e->next; k++) e = e->next; if (e) H->epos = e->pos; rc = hc_err(sx, lineno, LX_SYNTAX); }   /* not a view */
        }
        hc_items_free(va, vn);
        if (!rc && !t->views) rc = hc_err(sx, lineno, "'text': views is empty");
    }
    return rc;
}
/* change(..., LIST) / insert(..., LIST): the characters of the list, each once (the whole UTF-8 character); change(..., NAME): the name of the set (a: the node of the argument). 0 or -2 */
static int hc_chars(HB *H, StepFns *x, AstNode *a, const HcCnt *cnt, int isins, const char *w) {
    MosaicCtx *sx = H->sx; int lineno = H->line;
    H->epos = a->pos;
    if (a->kind != AK_LIST) {                                            /* the name of a set: the characters are read from its elements before the expansion */
        char *nm = hc_setname(H, a); if (!nm) return -2;
        x->chK = (int)cnt->mx; x->mincnt = (int)cnt->mn; x->chref = nm; x->chins = isins; hc_cnt_store(H, x, cnt); return 0;
    }
    char **it; int ni; if (ls_items(H->sx, H->t, a, w, &it, &ni, &H->epos)) return -2;
    Sb cs = { NULL, 0, 0 }; int rc = 0;
    for (int k = 0; k < ni && !rc; k++) {
        int l = (int)strlen(it[k]);
        if (l == 0 || u8_clen((const unsigned char *)it[k], l) != l) rc = hc_err(sx, lineno, "'%s': each element of the list must be ONE character (found \"%s\")", w, it[k]);
        else if (it[k][0] == '\n' || it[k][0] == '\r') rc = hc_err(sx, lineno, "'%s': a newline is not allowed in the list", w);
        else if (!cs.s || !strstr(cs.s, it[k])) sb_add(&cs, "%s", it[k]);
    }
    hc_items_free(it, ni);
    if (rc) { free(cs.s); return rc; }
    x->mincnt = (int)cnt->mn; hc_cnt_store(H, x, cnt);
    if (isins) { x->insK = (int)cnt->mx; x->insset = cs.s ? cs.s : xstrdup(""); } else { x->change = (int)cnt->mx; x->chset = cs.s ? cs.s : xstrdup(""); }
    return 0;
}
/* the table of replace or leet, with the n rules rule[2k] => rule[2k + 1], indexed by the first byte of their left sides; cnt: the count of the occurrences (zero: none) */
static ReplaceList *hc_rlist(const HcCnt *cnt, const char *const *rule, int n) {
    ReplaceList *L = (ReplaceList *)xcalloc(1, sizeof *L);
    L->maxk = cnt->mx != INT_MAX ? (int)cnt->mx : 0; L->mink = (int)cnt->mn; L->n = n; L->tmax = 1;
    L->from = (char **)xmalloc(sizeof(char *) * (size_t)n); L->to = (char **)xmalloc(sizeof(char *) * (size_t)n);
    L->flen = (int *)xmalloc(sizeof(int) * (size_t)n * 3); L->tlen = L->flen + n; L->nxt = L->tlen + n;      /* (one block) */
    for (int k = 0; k < n; k++) {
        L->from[k] = xstrdup(rule[2 * k]); L->to[k] = xstrdup(rule[2 * k + 1]); L->flen[k] = (int)strlen(L->from[k]); L->tlen[k] = (int)strlen(L->to[k]);
        int *h = &L->lead[(unsigned char)L->from[k][0]]; L->nxt[k] = *h; *h = k + 1; if (L->tlen[k] > L->tmax) L->tmax = L->tlen[k];
    }
    return L;
}
/* replace(..., {FROM => TO, ...}) (a: the node of the table): with a count (each) the table of the step, without a function that gives one string, with the table as written. 0 or -2 */
static int hc_replace(HB *H, HdrCanon *o, StepFns *x, AstNode *a, int each, const HcCnt *cnt) {
    MosaicCtx *sx = H->sx; int lineno = H->line, n = 0;
    H->epos = a->pos;
    if (a->kind != AK_TABLE) return hc_err(sx, lineno, LX_SYNTAX);
    if (hb_trail(sx, H->t, a, &H->epos)) return -2;
    if (!a->kid) return hc_err(sx, lineno, "'replace': the table is empty");
    for (const AstNode *r = a->kid; r; r = r->next) n++;
    char **side = (char **)xmalloc(sizeof(char *) * (size_t)n * 2); n = 0;
    for (const AstNode *r = a->kid; r; r = r->next) {                         /* each rule: from => to (two texts, the second may also be empty) */
        side[n] = ast_entry(H->t, r->kid); side[n + 1] = ast_entry(H->t, r->kid->next);
        if (!*side[n]) { H->epos = r->pos; free(side); return hc_err(sx, lineno, LX_SYNTAX); }
        n += 2;
    }
    ReplaceList *L = hc_rlist(cnt, (const char *const *)side, n / 2); Sb tb = { NULL, 0, 0 };
    if (each) o->last->rl = L;
    else { for (int k = 0; k < n; k += 2) { sb_add(&tb, k ? ", " : "{"); fn_quoted(&tb, side[k]); sb_add(&tb, " => "); fn_quoted(&tb, side[k + 1]); } sb_add(&tb, "}"); x->one = (MosaicRenderStep){ MOSAIC_RS_REPLACE, 0, tb.s, NULL, L }; }
    free(side); return 0;
}
/* THE CHECK AND THE READING OF A WORD OF THE TABLE (f) written at n (a word, or a call with its arguments): the source, the parentheses, the names and the number of the arguments,
 * the integers, the counts and the texts in their order, then what the word fills. 0, or -2 after the message */
static int hc_word(HB *H, HdrCanon *o, const HcFn *f, AstNode *nd) {
    MosaicCtx *sx = H->sx; int lineno = H->line, kw = lx_kw(nd->s, (size_t)nd->n), n = 0, ncnt = 0, all = 0, rc = -2, call = nd->kind == AK_CALL; const char *w = LX_WORDTAB[kw].w, *src = H->t->src;
    HcArgs g; memset(&g, 0, sizeof g); HcInt v[3]; memset(v, 0, sizeof v); char *t[3] = { NULL, NULL, NULL }; HcCnt cnt; memset(&cnt, 0, sizeof cnt); StepFns *x = NULL;
    if (f->fl & HF_NOARGS) {                                                    /* only, a function without arguments: a field */
        if (call && nd->kid) return hc_err(sx, lineno, "'%s' takes no arguments", w);
        if ((f->fl & HF_ONLY) && o->pf != 1) return hc_err(sx, lineno, o->pf == 2 ? "'where' does not accept only" : (o->pf == 4 ? "'%s' is written once, right after the function" : "'%s' must come right after a function"), w);
        if (f->off < 0) { x = hc_fn(o); x->one.op = fn_word(kw)->op; x->one.a = fn_word(kw)->a; }
        else *(int *)((char *)(f->fl & HF_ONLY ? (void *)hc_cur(o) : (void *)hc_fn(o)) + f->off) = f->val;
        o->pf = f->fl & HF_ONLY ? 4 : f->fl & HF_STEP ? 1 : 0; return 0;
    }
    if ((f->fl & HF_PAREN) && !call) return hc_err(sx, lineno, "'%s' takes its arguments in parentheses", w);
    hb_args(H->t, nd, &g); n = g.np;
    if (kw != LXK_CLASSES && hc_names_ok(sx, &g, lineno, w)) goto out;                     /* NAME = value: the names of its row */
    if (f->arg[0] == HA_BODY) {                                                 /* classes(...), units(...), extract(...), drop(...): what is between the brackets, read by part_resolve */
        const char *op = hc_ws(src + nd->pos + nd->n), *ce = ast_end(src, nd) - 1, *cs = hc_ws(op + 1); while (ce > cs && lx_space(ce[-1])) ce--;
        if (ce == cs) { hc_err(sx, lineno, HC_NARGS, w); goto out; }
        if (kw == LXK_CLASSES && n) { H->epos = g.nd[0]->pos; hc_err(sx, lineno, LX_SYNTAX); goto out; }                 /* (each class is NAME = condition) */
        if (kw == LXK_UNITS) { char *u = hc_plain(cs, (size_t)(ce - cs)); int empty = !*u; free(u); if (empty) { hc_err(sx, lineno, "units: the separator is empty"); goto out; } }
        if (f->fl & HF_STEP) { hc_fn(o); if (!o->pxtr) o->pxtr = nd->pos + 1; }   /* extract / drop are functions (a step); classes / units are definitions */
        o->pbr = (PBr *)xrealloc(o->pbr, sizeof(PBr) * (size_t)(o->npbr + 1)); PBr *b = &o->pbr[o->npbr++]; b->kind = f->off; b->stage = f->fl & HF_STEP ? o->nsteps - 1 : 0; b->u = (AstUnit){ H->t, kw == LXK_CLASSES ? nd : nd->kid, (int)(cs - src), (int)(ce - src) };   /* (the classes: the call, whose arguments they are) */
        o->pf = f->fl & HF_STEP ? 1 : 0; rc = 0; goto out;
    }
    if (n < f->nmin || n > f->nmax) { hc_err(sx, lineno, HC_NARGS, w); goto out; }
    if (kw == LXK_INSERT && hc_isall(g.a[n - 2])) { hc_err(sx, lineno, "'insert': 'all' is not accepted"); goto out; }
    for (int i = 0; i < n; i++) if (hc_kind(f, i, n) <= HA_CNT && g.nd[i]->xerr) { H->epos = g.nd[i]->xpos; hc_err(sx, lineno, LX_SYNTAX); goto out; }   /* (left(len -)) */
    for (int i = 0; i < n; i++) if (hc_kind(f, i, n) == HA_CNT) ncnt++;
    for (int i = 0; i < n; i++) switch (H->epos = g.nd[i]->pos, hc_kind(f, i, n)) {   /* the integers, the count and the texts, in their order */
    case HA_INTALL: if (hc_isall(g.a[i])) { all |= 1 << i; break; } /* fall through */
    case HA_INT: if (hc_int(H, &g, i, &v[i], w)) goto out; break;
    case HA_CNT: if (i == 0 && hc_count(H, w, &g, 0, ncnt, &cnt, (f->fl & HF_ALL) != 0)) goto out; break;
    case HA_TEXT: t[i] = hc_plain(g.a[i], strlen(g.a[i])); break;
    default: break;
    }
    H->epos = nd->pos;
    if (f->fl & HF_STEP) x = hc_fn(o);
    rc = 0;
    switch (kw) {                                                               /* what the word fills */
    case LXK_SWAPCASE:
        if (!n) x->one.op = MOSAIC_RS_SWAPCASE;
        else { x->casek = (int)cnt.mx; x->mincnt = (int)cnt.mn; hc_cnt_store(H, x, &cnt); }
        break;
    case LXK_LEET: {                                                            /* leet(...) is replace(..., {a => 4, A => 4, e => 3, ...}), leet alone replace(all, ...) */
        static const char *const LEET[] = { "a", "4", "A", "4", "e", "3", "E", "3", "i", "1", "I", "1", "o", "0", "O", "0", "s", "5", "S", "5", "t", "7", "T", "7" };
        if (!n) { cnt.mn = 0; cnt.mx = INT_MAX; }
        o->last->rl = hc_rlist(&cnt, LEET, 12); ATTACH_MIN(x, cnt); break;
    }
    case LXK_ROTATE:                                                            /* rotate(K) / rotate(all): the characters slide in a circle */
        if (all) x->rotall = 1;
        else if (!v[0].x.n && !fn_ok_rot(v[0].v)) rc = hc_err(sx, lineno, "'rotate': expected a nonzero integer (found \"%s\")", g.a[0]);
        else hc_one(x, MOSAIC_RS_ROTATE, &v[0], LX_ROT, NULL);
        break;
    case LXK_REPEAT: {                                                          /* repeat(n) / repeat(min, max): the string repeated n times */
        const HcInt *r0 = &v[0], *r1 = &v[n - 1];
        if ((!r0->x.n && !fn_ok_rep(r0->v)) || (!r1->x.n && !fn_ok_rep(r1->v)) || (!r0->x.n && !r1->x.n && r1->v < r0->v)) { rc = hc_err(sx, lineno, "repeat: the number of repetitions must be from 2 to 100 (and min <= max)"); break; }
        x->rep0 = r0->x.n ? 2 : r0->v; x->rep1 = r1->x.n ? 2 : r1->v;
        if (r0->x.n) hc_xset(x, LX_REP0, r0);
        if (r1->x.n) hc_xset(x, LX_REP1, r1);
        break;
    }
    case LXK_SUBSTRING: case LXK_LEFT: case LXK_RIGHT: {                        /* substring(min, max): the substrings of min to max characters at every position; left / right (min, max): the first / the last ones */
        HcInt s1 = v[n - 1]; if (all) s1.v = LONG_MAX;
        if ((!v[0].x.n && v[0].v < 1) || (!s1.x.n && s1.v < 1) || (!v[0].x.n && !s1.x.n && s1.v < v[0].v)) { rc = hc_err(sx, lineno, "%s: the length must be >= 1, and min <= max", w); break; }
        x->hassub = 1; x->sany = kw == LXK_SUBSTRING; x->subend = kw == LXK_LEFT ? 1 : kw == LXK_RIGHT ? -1 : 0; x->sn0 = v[0].x.n ? 1 : v[0].v; x->sn1 = s1.x.n ? 1 : s1.v;
        if (v[0].x.n) hc_xset(x, LX_SN0, &v[0]);
        if (s1.x.n) hc_xset(x, LX_SN1, &s1);
        break;
    }
    case LXK_INTERLEAVE:                                                        /* interleave(K, TEXT): TEXT after every K characters (the number first) */
        if ((!v[0].x.n && !fn_ok_il(v[0].v)) || !*t[1]) { rc = hc_err(sx, lineno, "interleave(K, TEXT): TEXT must not be empty and K must be at least 1"); break; }
        hc_one(x, MOSAIC_RS_INTERLEAVE, &v[0], LX_IL, t[1]); t[1] = NULL; break;
    case LXK_PAD: {                                                             /* pad(N, CHAR): up to |N| characters with CHAR; N > 0 on the right, N < 0 on the left */
        int bnd[8], cl = (int)strlen(t[1]);
        if (cl == 0 || cl > 4 || u8_bounds(t[1], cl, bnd) != 1) { rc = hc_err(sx, lineno, "pad(N, CHAR): CHAR must be exactly one character"); break; }
        if (!v[0].x.n && !fn_ok_pad(v[0].v)) { rc = hc_err(sx, lineno, "pad(N, CHAR): N goes from 1 to 4096 (fill on the right) or from -1 to -4096 (on the left)"); break; }
        hc_one(x, MOSAIC_RS_PAD, &v[0], LX_PAD, t[1]); t[1] = NULL; break;
    }
    case LXK_REMOVE: x->remove = (int)cnt.mx; ATTACH_MIN(x, cnt); break;
    case LXK_SWAP: {
        const HcInt *d = &v[2];
        if (n == 3 && !d->x.n && d->v < 1) { rc = hc_err(sx, lineno, "swap: maxdistance must be >= 1"); break; }
        if (d->x.n) { x->swap = (int)cnt.mx; hc_xset(x, LX_DIST, d); }
        else if (d->v == 0) x->swapany = (int)cnt.mx; else { x->swap = (int)cnt.mx; if (d->v > 1) x->swapd = (int)(d->v > 0x7FFFFFFFL ? 0x7FFFFFFFL : d->v); }
        ATTACH_MIN(x, cnt); break;
    }
    case LXK_CHANGE: case LXK_INSERT:
        if (kw == LXK_INSERT && cnt.mx > 8) { rc = hc_err(sx, lineno, "insert: at most 8 characters can be inserted"); break; }
        rc = hc_chars(H, x, g.nd[n - 1], &cnt, kw == LXK_INSERT, w); break;
    case LXK_REPLACE: rc = hc_replace(H, o, x, g.nd[n - 1], n > 1, &cnt); if (!rc && n > 1) ATTACH_MIN(x, cnt); break;
    case LXK_CROSS: case LXK_PERMUTE:                                           /* cross(...) / permute(...): the components */
        o->cmb = (CombSpec *)xcalloc(1, sizeof(CombSpec)); o->cmb->perm = kw == LXK_PERMUTE;
        for (int k = 0; k < n && !rc; k++) rc = hc_component(H, o->cmb, g.nd[k], w);
        break;
    case LXK_RANGE: case LXK_DATES: {                                           /* the element generators: range(FROM, TO[, STEP]), dates(FROM, TO, FORMAT[, STEP]) */
        HcGen gg; memset(&gg, 0, sizeof gg);
        if (kw == LXK_RANGE ? hc_range_gen(sx, &g, lineno, &gg, 5e7) : hc_dates(H, &g, &gg, w)) { rc = -2; break; }
        o->gen = (HcGen *)xrealloc(o->gen, sizeof(HcGen) * (size_t)(o->ngen + 1)); o->gen[o->ngen++] = gg;
        break;
    }
    case LXK_FILE: if (!(o->file = hc_path(sx, g.a[0], lineno, w))) rc = -2; break;
    case LXK_TEXT: rc = hc_textsrc(H, o, &g); break;
    }
    if (!rc) o->pf = x ? 1 : 0;
out:
    hc_args_free(&g); for (int i = 0; i < 3; i++) free(t[i]);
    return rc;
}
/* ---- the other items of a header */
/* where(CONDITION), or where CONDITION without parentheses up to the end of the header (hend): the condition, with the text it is written with */
static void hc_where(HB *H, HdrCanon *o, AstNode *W, int hend) {
    const char *src = H->t->src, *q = hc_ws(src + W->pos + 5), *cs = q, *ce = src + hend; StepFns *x = hc_fn(o);
    if (!(W->fl & AF_BAREFORM)) { cs = hc_ws(q + 1); ce = lx_close(src, q); }
    while (ce > cs && lx_space(ce[-1])) ce--;
    ut_add(&x->wu, &x->nwu, (AstUnit){ H->t, W->kid, (int)(cs - src), (int)(ce - src) }); o->pf = 2;
}
/* the size of a pick (z, written txt): a number (a calculation of numbers too: pick 1 + 1), range(...) or a list of numbers and ranges, read by the reader of the lists: the bit
 * of each size in *mask. 0 or -2 */
static int hc_size(HB *H, const AstNode *z, const char *txt, unsigned __int128 *mask) {
    char **it = NULL; int n = 0, rc = 0, list = z->kind == AK_LIST || (z->kind == AK_CALL && lx_kw(z->s, (size_t)z->n) == LXK_RANGE); long long m;
    const char *form = "'pick N': \"%.20s\" is not a number"; *mask = 0; H->epos = z->pos;
    if (!list && !ast_const(z, &m)) return hc_err(H->sx, H->line, form, txt);
    if (list && ls_items(H->sx, H->t, z, "pick", &it, &n, &H->epos)) return -2;
    for (int i = 0; i < (list ? n : 1) && !rc; i++) {
        char *e = NULL; if (list) m = strtoll(it[i], &e, 10);
        if (list && (*e || e == it[i])) rc = hc_err(H->sx, H->line, form, it[i]);
        else if (m < 1 || m > PE_MAXM) rc = hc_err(H->sx, H->line, "'pick N': N goes from 1 to %d", PE_MAXM);
        else *mask |= (unsigned __int128)1 << m;
    }
    if (!rc && !*mask) rc = hc_err(H->sx, H->line, "'pick N': N is missing");
    hc_items_free(it, n); return rc;
}
/* pick SIZE from POOL [with replacement]: its sizes (the message shows the size as written), the pool (a name, or a set of its own: a list, a set in parentheses, cross(...)).
 * 0 or -2 */
static int hc_pick(HB *H, HdrCanon *o, AstNode *P) {
    const char *q = hc_ws(H->t->src + P->pos + 4); AstNode *pool = P->kid->next; char t[24]; snprintf(t, sizeof t, "%.*s", (int)(ast_end(H->t->src, P->kid) - q), q);
    if (hc_size(H, P->kid, t, &o->pk_mask)) return -2;
    H->epos = pool->pos;
    if (!(o->pk_from = hc_setname(H, pool))) return -2;
    o->pk_repl = (P->fl & AF_REPL) != 0; o->pf = 0; return 0;
}
/* the end of a header: extract and drop need the classes */
static int hc_end(HB *H, HdrCanon *o) {
    MosaicCtx *sx = H->sx; int lineno = H->line;
    int cls = 0; for (int k = 0; k < o->npbr; k++) cls |= o->pbr[k].kind == PK_CLASSES;
    if (o->pxtr && !cls) { H->epos = o->pxtr - 1; return hc_err(sx, lineno, "extract and drop need classes(...) in the same header"); }
    return 0;
}
/* ---- THE SETS OF THEIR OWN: a set written where a set goes that is not a name is a hidden set <N>, with its own header; its text (HEADER_TEXT) is the text it is written with,
 * the hidden sets inside it replaced by their names */
static int bh_items(HB *H, AstNode *first, AstNode *stop, int hend, int hidden, HdrCanon *o);
/* the text src[a, e) with the hidden sets written in it replaced by their names (a space before a name that would touch a word); a copy, to free */
static char *bh_text(const HB *H, int a, int e) {
    const char *src = H->t->src; Sb o = { NULL, 0, 0 };
    for (int p = a; p < e; ) {
        int k = -1, q = e; for (int i = 0; i < H->nhid; i++) if (H->hid[i].pos >= p && H->hid[i].end <= e && (k < 0 || H->hid[i].pos < q || (H->hid[i].pos == q && H->hid[i].end > H->hid[k].end))) { k = i; q = H->hid[i].pos; }
        sb_add(&o, "%.*s", q - p, src + p); p = q;                                                /* the text up to the next hidden set, then its name */
        if (k >= 0) { sb_add(&o, "%s%s", p > a && hc_isid(src[p - 1]) ? " " : "", H->hid[k].name); p = H->hid[k].end; }
    }
    return o.s ? o.s : xstrdup("");
}
/* a hidden set written at pos..end, whose text is src[ta, te): the items [first, stop) built as a header of their own, or h (already built) with the text text. Its index; -1 */
static int bh_hidden(HB *H, AstNode *first, AstNode *stop, int pos, int end, int ta, int te, const HdrCanon *h, char *text) {
    HdrCanon x; if (h) x = *h; else if (bh_items(H, first, stop, te, 1, &x)) return -1;
    if (!text) text = bh_text(H, ta, te);
    H->hid = (BHid *)xrealloc(H->hid, sizeof(BHid) * (size_t)(H->nhid + 1)); BHid *d = &H->hid[H->nhid++];
    d->pos = pos; d->end = end; d->h = x; d->text = text; snprintf(d->name, sizeof d->name, "<%d>", H->n0 + H->nhid); return H->nhid - 1;
}
/* A SET OF ITS OWN written at n: a set in parentheses or written without them (also inside the '?' of a component), distinct(X) (the set without the copies of X: a union of
 * one), a source where a set goes (cross(...), range(...), file(...), ...), a pick, a list (the pool of a pick). Its index; -1 after the error */
static int bh_set(HB *H, AstNode *n) {
    const char *src = H->t->src; if (n->kind == AK_OPTQ) n = n->kid;
    int end = (int)(ast_end(src, n) - src), kw = n->kind == AK_CALL ? lx_kw(n->s, (size_t)n->n) : 0;
    H->epos = n->pos;
    int par = !(n->fl & AF_BAREFORM);                                                          /* a set in parentheses, or written without them where a set goes */
    if (n->kind == AK_GROUP) return bh_hidden(H, n->kid->kid, NULL, n->pos, end, n->pos + par, end - par, NULL, NULL);
    if (kw == LXK_DISTINCT) {
        if (!n->kid || n->kid->next) { hc_err(H->sx, H->line, HC_NARGS, "distinct"); return -1; }   /* distinct(X): one set */
        HdrCanon d; memset(&d, 0, sizeof d); if (hc_part(H, &d, n->kid)) { hc_free(&d); return -1; }
        char *x = bh_text(H, n->kid->pos, (int)(ast_end(src, n->kid) - src)); Sb t = { NULL, 0, 0 }; sb_add(&t, "distinct %s", x); free(x);
        d.cmb->nodup = 1; return bh_hidden(H, NULL, NULL, n->pos, end, 0, 0, &d, t.s);
    }
    if (n->kind == AK_PICK || n->kind == AK_LIST || (hc_wordkind(kw) == 1 && n->kind == AK_CALL)) return bh_hidden(H, n, n->next, n->pos, end, n->pos, end, NULL, NULL);
    hc_err(H->sx, H->line, LX_SYNTAX); return -1;                                                  /* not a set */
}
/* THE SOURCE of a set, the operands [first, stop) joined by union: one operand is the set's own source (a list, range, dates, cross, permute, file, text, a pick), a name
 * or any other set a copy (a union of one); several are a union, each operand a part. 0 or -2 */
static int hc_source(HB *H, HdrCanon *o, AstNode *first, AstNode *stop) {
    int kw = first->kind == AK_CALL ? lx_kw(first->s, (size_t)first->n) : 0, rc = 0; o->pf = 0;
    if (first->next == stop && first->kind == AK_LIST) return ls_items(H->sx, H->t, first, "the list of the elements", &o->inl, &o->ninl, &H->epos);
    if (first->next == stop && first->kind == AK_PICK) return hc_pick(H, o, first);
    if (first->next == stop && kw && kw != LXK_DISTINCT) return hc_word(H, o, hc_row(kw), first);
    for (AstNode *x = first; !rc; x = x->next->next) { H->epos = x->pos; rc = hc_part(H, o, x); if (x->next == stop) break; }
    return rc;
}
/* THE ITEMS of a header [first, stop) (it ends at hend; hidden: the header of a set in parentheses) -> o: the signs, the steps in their order and the source (the parser
 * has read one, its operands next to each other). 0, or -2 with the message in sx->hc_cap and the place in H->epos */
static int bh_items(HB *H, AstNode *first, AstNode *stop, int hend, int hidden, HdrCanon *o) {
    int rc = 0; memset(o, 0, sizeof *o); if (!hidden) { o->optional = H->sign & 1; o->off = H->sign >> 1; }        /* the signs after the name */
    for (AstNode *it = first; it != stop && !rc; it = it->next) {
        int kw = it->kind == AK_NAME || it->kind == AK_CALL ? lx_kw(it->s, (size_t)it->n) : 0; const HcFn *f = hc_row(kw);
        H->epos = it->pos;
        if (it->kind == AK_WHERE) hc_where(H, o, it, hend);
        else if (f && !(it->kind == AK_CALL && (f->fl & HF_SRC))) rc = hc_word(H, o, f, it);                    /* a function, only */
        else { AstNode *e = it; while (e->next != stop && e->next->kind == AK_UNION) e = e->next->next; rc = hc_source(H, o, it, e->next); it = e; }
    }
    if (!rc && (hidden || !H->part)) rc = hc_end(H, o);
    if (rc) hc_free(o);
    return rc;
}
