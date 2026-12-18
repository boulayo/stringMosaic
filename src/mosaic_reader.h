/* mosaic_reader.h - reads the sets file: the headers, the clause lines, the sections and the options that come with them; then the checks and the streamed set (check_sets).
 * Nothing about the sets is in the code: names, order, roles (optional, off), functions and sources all come from the file (their state: mosaic_sets.h).
 * The header of a set is read once by the parser of mosaic_ast.h and built by mosaic_header.h into a chain of steps (mosaic_steps.h) and the roles (hdr_build); the rest of the language is described where it is applied: the
 * functions in mosaic_functions.h and mosaic_expand.h, the partitions (classes, extract, drop) in mosaic_pieceexpr.h, the composites (cross, permute, union) in mosaic_composite.h (comb_*),
 * the picks in mosaic_pickset.h. See docs/LANGUAGE.md. */

/* the partitions of a set (classes, units, extract, drop): the lists in braces kept by the header become the definition of the classes and the operations of the steps */
/* the strings of several characters in the sets of the classes: the pieces to recognize (the longest wins); again when the sets named there get their elements (fx_srefs_steps) */
static void pd_tokens(PartDef *d) {
    for (int k = 0; k < d->ntok; k++) free(d->tok[k]);
    int n = 0, max = 0; d->ntok = 0; for (int c = 0; c < d->ncls; c++) max += px_nel(d->cx[c]);
    char **el = (char **)xmalloc(sizeof(char *) * (size_t)(max + 1)); for (int c = 0; c < d->ncls; c++) px_elems(d->cx[c], el, &n);
    n = px_unique(el, n);
    for (int e = 0; e < n; e++) {
        int nch = 0; for (int q = 0; el[e][q]; q += u8_clen((const unsigned char *)el[e] + q, (int)strlen(el[e]) - q)) nch++;
        if (nch > 1) { d->tok = (char **)xrealloc(d->tok, sizeof(char *) * (size_t)(d->ntok + 1)); d->tok[d->ntok++] = xstrdup(el[e]); }
    }
    free(el); free(d->ix); d->ix = px_index(d->tok, d->ntok);
}
static int part_resolve(MosaicCtx *sx, int cur) {
    PartDef *d = NULL;
    for (int k = 0; k < NPART_LISTS[cur]; k++) {
        PBr *b = &PART_LISTS[cur][k];
        if (b->kind != PK_CLASSES && b->kind != PK_UNITS) continue;
        if (!d) { d = (PartDef *)xcalloc(1, sizeof *d); PART_DEF[cur] = d; }                /* owned by the slot from now on (also on an error below) */
        if (b->kind == PK_CLASSES) { if (bd_classes_line(sx, cur, d, &b->u)) return -2; }
        else {                                                                             /* units("-"): the pieces are the parts between this text */
            char *sep = hc_plain(ut_s(&b->u), (size_t)ut_n(&b->u));                       /* (the header has checked it) */
            free(d->sep); d->sep = sep; d->seplen = (int)strlen(sep);
        }
    }
    if (d) pd_tokens(d);
    if (d) for (Step *st = STEPS[cur]; st; st = (Step *)st->next) if (st->fns) ((StepFns *)st->fns)->part_def = d;      /* substring follows the pieces of the set */
    for (int k = 0; k < NPART_LISTS[cur]; k++) {
        PBr *b = &PART_LISTS[cur][k];
        if (b->kind < PK_EXTRACT) continue;
        PartOp *op = (PartOp *)xcalloc(1, sizeof *op);
        op->kind = b->kind; op->def = d;
        if (bd_counts_line(sx, op, d, &b->u)) { partop_free(op); return -2; }
        Step *s = STEPS[cur]; for (int q = 0; q < b->stage; q++) s = (Step *)s->next;              /* (the step of extract / drop: the header made it) */
        const PartOp **na = (const PartOp **)xrealloc((void *)s->pops, sizeof(PartOp *) * (size_t)(s->npops + 1));
        na[s->npops++] = op; s->pops = na;
    }
    return 0;
}
/* cross(...) where(COND) of the set j, before any function: COND is the first where of the cross, before its lines (wfront), on the concatenations (its columns, the pushdown);
 * in the candidate too, before its functions */
static void comb_front(MosaicCtx *sx, int j, CombSpec *cs) {
    Step *h = STEPS[j]; if (cs->uni || !h || !h->fns || h->rl || h->npops || !fns_only_where(h->fns)) return;
    AstUnit *u = (AstUnit *)xmalloc(sizeof *u * (size_t)(cs->nwu + 1));
    if (!cs->nwu) cs->wline = HEADER_LINE[j]; else memcpy(u + 1, cs->wu, sizeof *u * (size_t)cs->nwu);
    u[0] = h->fns->wu[0]; free(cs->wu); cs->wu = u; cs->nwu++; cs->wfront = 1;
    STEPS[j] = (Step *)h->next; h->next = NULL; steps_free(h);
}
/* SET j READY TO BE BUILT, once: its classes, its where(...) right after cross(...), the lines under a cross or a union and the where of its functions (of the candidate's:
 * filt_chain), then the numeric arguments. At the end of the file in the order of the sets, or before, when a condition names the set (it is built then). 0 or -2 */
static int set_ready(MosaicCtx *sx, int j) {
    if (READY[j]) return 0;
    READY[j] = 1;
    if (NPART_LISTS[j] && part_resolve(sx, j)) return -2;
    if (COMPOSITE[j]) comb_front(sx, j, COMPOSITE[j]);
    return (COMPOSITE[j] && comb_clauses(sx, j)) || (j == sx->cfn - 1 && filt_chain(sx)) || (HEADER_TEXT[j] && fx_where_compile_chain(sx, j)) ? -2 : 0;
}

/* a header built (H, its text as HEADER_TEXT) becomes the state of the set cur: its steps, partitions (resolved at the end of the file: part_resolve), composite, roles, source
 * and elements (hidden: a set written in parentheses, which is never a piece of the candidates) */
static void hdr_install(MosaicCtx *sx, HdrCanon *H, int cur, int lineno, char *text, int hidden) {
    free(PART_LISTS[cur]); PART_LISTS[cur] = H->pbr; NPART_LISTS[cur] = H->npbr; H->pbr = NULL; H->npbr = 0;
    if (H->cmb) { COMPOSITE[cur] = H->cmb; COMPOSITE[cur]->lineno = lineno; H->cmb = NULL; }                           /* cross / permute / union: the composite passes to the slot */
    steps_free(STEPS[cur]); STEPS[cur] = H->steps; H->steps = H->last = NULL;                                     /* the steps of the functions */
    if (H->off) { OFF[cur] = 1; USER_OFF[cur] = 1; } if (H->optional || hidden) REQUIRED[cur] = 0;                 /* the roles */
    if (H->file) { SPATH[cur] = H->file; H->file = NULL; }                                                 /* the source of the elements (one per set) */
    if (H->tx) { TEXT_SPEC[cur] = H->tx; H->tx = NULL; }
    if (H->pk_from && !H->off) { char pn[40]; pk_name(sx, cur, "pick", pn, sizeof pn); PICK_NAME[cur] = xstrdup(pn); }   /* 'pick SIZE from POOL': the pick is named like the set (one switched off is not made) */
    hc_gen_apply(sx, cur, H->gen, H->ngen);                                                            /* range / dates: the elements are born here */
    HEADER_TEXT[cur] = text;
    SetIdx ix; si_init(sx, &ix, cur);                                                                 /* [pool] {A, B, B}: the elements written in the header (a repeated one is a copy) */
    for (int k = 0; k < H->ninl; k++) if (!si_add(sx, &ix, cur, H->inl[k], 1)) set_dup(sx, cur);
    H->ninl = 0;                                                                                       /* (the elements are the set's now) */
    si_free(&ix);
    if (H->pk_from) { pk_register(sx, cur, lineno, H->pk_mask, H->pk_from, H->pk_repl); H->pk_from = NULL; }
    hc_free(H);
}
/* THE HEADER of the set cur, or a set written in a line (cur < 0: the set x, its name in *paren, hc_setname: sep s union {"."}, in (a uppercase)), built by mosaic_header.h
 * from its tree t (read once; x: its first item, pre: "[name]" as written, or the word before the set); the sets written in it become hidden sets <N> (in parentheses, the
 * pool of a pick, ...), then the set itself. A syntax error of a header (x: the items read before it) is the message, unless it is where the next item starts and an item
 * before it has an error of its own, which comes first (remove 1: remove without its parentheses). 0, or -2 after the message: the text and a '^' under the place */
static int hdr_build(MosaicCtx *sx, const char *pre, AstTree *t, AstNode *x, int cur, char **paren, int sign) {
    char msg[480] = ""; HB H; memset(&H, 0, sizeof H); H.sx = sx; H.t = t; H.line = t->line; H.n0 = sx->nanon; H.cur = cur; H.sign = sign; HdrCanon o; memset(&o, 0, sizeof o); int rc = -2;
    int a = cur < 0 ? x->pos : 0, e = cur < 0 ? (int)(ast_end(t->src, x) - t->src) : (int)strlen(t->src); char keep = t->src[e]; t->src[e] = 0;    /* (a set in a line: its text alone) */
    AstNode *l = x; while (l && l->next) l = l->next;
    if (t->nerr && l && hc_ws(ast_end(t->src, l)) == t->src + t->epos) {
        HB P = H; P.part = 1; HdrCanon y; sx->hc_cap = msg;
        if (bh_items(&P, x, NULL, t->epos, 0, &y)) H.epos = P.epos; else hc_free(&y);
        for (int k = 0; k < P.nhid; k++) { hc_free(&P.hid[k].h); free(P.hid[k].text); }
        free(P.hid);
    }
    sx->hc_cap = msg;
    if (t->nerr) { if (!msg[0]) { H.epos = t->epos; strcpy(msg, LX_SYNTAX); } }
    else rc = cur >= 0 ? bh_items(&H, x, NULL, e, 0, &o) : (*paren = hc_setname(&H, x)) ? 0 : -2;  /* one operand, or the set it is: a union, a set with its functions */
    sx->hc_cap = NULL;
    if (rc) hb_diag(sx, pre, t, a, H.epos, msg);
    t->src[e] = keep;
    for (int k = 0; k < H.nhid; k++) {                                                                /* the hidden sets, in the order of their numbers */
        if (rc || (cur >= 0 && o.off)) { hc_free(&H.hid[k].h); free(H.hid[k].text); continue; }   /* (a set switched off makes no sets of its own: it uses none) */
        int c = new_set_slot(sx, H.hid[k].name); HEADER_LINE[c] = t->line; sx->nanon++;
        hdr_install(sx, &H.hid[k].h, c, t->line, H.hid[k].text, 1);
    }
    if (!rc && cur >= 0) hdr_install(sx, &o, cur, t->line, bh_text(&H, 0, e), 0);
    hc_free(&o); free(H.hid); return rc;
}
/* a line of the file read once into a tree (rd_tree): the unit of all of it, or its syntax error (t NULL after the message; pre: what the line is, before the other messages of the line) */
static AstUnit rd_line(MosaicCtx *sx, int kind, int set, int start, const char *text, int line, const char *pre) {
    AstTree *t = rd_tree(sx, kind, set, start, text, line); AstUnit u = { NULL, NULL, 0, 0 };
    if (t->nerr) ut_diag(sx, NULL, t, 0, t->epos, pre, LX_SYNTAX); else u = (AstUnit){ t, t->root, 0, (int)strlen(t->src) };
    return u;
}
/* THE BLOCKS: what a line under a header or in a section is. The header goes on to the first line that starts with a clause word (lx_more); from there every line
 * is a clause of the block (cl: CL_* bits), read on while a bracket is open, and any other line is a syntax error; in [@renders] a line is a chain. A where line holds on
 * the picks; under a list, a file or a union as written at the end of the header, after the functions, and under a cross after them too (comb_clauses) */
enum { BK_LIST, BK_STREAM, BK_UNION, BK_CROSS, BK_PICK, BK_RENDERS };
static const int BLK[] = { CL_WHERE, CL_WHERE, CL_WHERE, CL_WHERE | CL_SEP | CL_TAIL | CL_DIR, CL_WHERE | CL_SEP, 0 };
typedef struct { int blk, cur; StepFns *wl; } LsBlock;     /* the block being read: its kind, its set, the step of its where lines (a list) */
/* A LINE of the block b (line: as read, its end removed; S: the file, for a clause that goes on in the next lines; lj: room for it). 0, or -2 after the message */
static int body_line(MosaicCtx *sx, LxSrc *S, LsBlock *b, char *line, Sb *lj) {
    int l0 = S->lineno, k = lx_clause(line, BLK[b->blk]), cur = b->cur;
    if (b->blk == BK_RENDERS) {                                                                /* a render: its tree, read as a chain at the end of the file, the section written twice adds up */
        lx_strip_comment(line); sx->rd_full = line; sx->rd_off = 0;
        return !*hc_ws(line) || rd_line(sx, LXK_RENDERS, -1, AST_CHAIN, line, l0, "[@renders]: ").t ? 0 : -2;
    }
    lx_join(S, line, 1, lj); const char *full = lj->s, *t = hc_ws(full), *p = k < 0 ? t : hc_ws(t + strlen(LX_WORDTAB[CL_KW[k]].w));
    if (k < 0 || !*p) return lx_syntax(sx, l0, lx_col(full, p), full);                            /* not a line of this block, or a clause without what it takes */
    sx->rd_full = k == 3 ? NULL : full; sx->rd_off = (int)(p - full);                           /* the line its tree is a part of, for the messages (directions has no tree) */
    if (b->blk == BK_PICK) {                                                                    /* where [per X], sep: the lines of the pick, read at the end of the file (pk_clauses) */
        PkSet *q = &sx->pks[pk_find(sx, cur)];
        if (q->ncl >= q->capl) { q->capl = q->capl ? q->capl * 2 : 8; q->cl = (PkClause *)xrealloc(q->cl, sizeof(PkClause) * (size_t)q->capl); }
        PkClause *c = &q->cl[q->ncl]; memset(c, 0, sizeof *c);
        if (k ? sep_line(sx, LXK_SEP, cur, p, l0, &c->sep) : !(c->u = rd_line(sx, LXK_WHERE, cur, AST_PICKWHERE, p, l0, NULL)).t) return -2;
        c->kind = k ? PKC_SEP : PKC_WHERE; q->ncl++; return 0;
    }
    CombSpec *cs = COMPOSITE[cur];
    if (k == 3) {                                                                              /* directions both: the fixed sets in the reverse order too */
        if (cs->dirln) return lx_diag(sx, "sets: ", l0, lx_col(full, t), full, "'directions' is already written at line %d", cs->dirln);
        if (!lx_is(p, strlen(p), LXK_BOTH)) return lx_syntax(sx, l0, lx_col(full, p), full);
        cs->dir = 2; cs->dirln = l0; return 0;
    }
    if (k) {                                                                                   /* sep and tail under a cross: the sets they name give their texts at the end of the file */
        SepLine sl, **a = k == 1 ? &cs->sl : &cs->tl; int *n = k == 1 ? &cs->nsl : &cs->ntl;
        if (sep_line(sx, CL_KW[k], cur, p, l0, &sl)) return -2;
        if (sl.cond.n && k == 2) {                                                             /* a tail goes at the end of the candidate: it has no 'at' */
            const char *s = sl.cond.t->src; int at = (int)(hc_ws(ast_end(s, sl.cond.t->root->kid)) - s); sep_line_free(&sl); return lx_syntax(sx, l0, lx_col(full, p + at), full);
        }
        *a = (SepLine *)xrealloc(*a, sizeof(SepLine) * (size_t)(*n + 1)); (*a)[(*n)++] = sl; return 0;
    }
    AstUnit u = rd_line(sx, LXK_WHERE, cur, AST_EXPR, p, l0, NULL); if (!u.t) return -2;  /* the where lines of the block: all of them must hold */
    if (b->blk == BK_CROSS) { if (!cs->nwu) cs->wline = l0; ut_add(&cs->wu, &cs->nwu, u); return 0; }
    Step *h = STEPS[cur]; while (h && h->next) h = (Step *)h->next;                           /* under a list, a file or a union a where line holds as written at the end of the header */
    if (!b->wl && h && h->fns && fns_only_where(h->fns) && !h->rl && !h->npops) b->wl = (StepFns *)h->fns;   /* (after the functions: with a where(...) written there) */
    if (!b->wl) { Step *s = (Step *)xcalloc(1, sizeof *s); s->fns = b->wl = (StepFns *)xcalloc(1, sizeof(StepFns)); if (h) h->next = s; else STEPS[cur] = s; }
    ut_add(&b->wl->wu, &b->wl->nwu, u); return 0;
}
/* the name written between the brackets of a header, in place: without the spaces around it */
static char *decl_name(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
    return s;
}
/* j is used by a set outside in[0, nin) (the sets that read it part after part) or by the candidate, as the sets cite it, not as their text: a component of a cross, a
 * permute or a union, or change / insert(K, j), of a set that is not switched off; named in a condition or used as a list of values (a pool, sep: the citations) */
static int set_user(MosaicCtx *sx, int j, const int *in, int nin) {
    if (cite_by(sx, j, in, nin)) return 1;
    for (int i = 0; i < NSETS; i++) {
        if (USER_OFF[i] || int_in(in, nin, i)) continue;
        for (int k = 0; COMPOSITE[i] && k < COMPOSITE[i]->nit; k++) if (COMPOSITE[i]->it[k].tok && name_eq(COMPOSITE[i]->it[k].tok, SETNAME[j])) return 1;
        for (const Step *s = STEPS[i]; s; s = s->next) if (s->fns && s->fns->chref && name_eq(s->fns->chref, SETNAME[j])) return 1;
    }
    return 0;
}
/* THE NAMES IN THE LINES OF THE FILE (read, not bound yet), read once: for each name (folded, nm_fold) up to three of the sets whose lines name it, by[4 i] how many
 * (-1, -2: a section; -3: the pool of a pick) */
typedef struct { PkHash h; int *by, n; } LwNames;
static void lw_cite(LwNames *W, const char *s, size_t n, int set) {
    char *f = nm_fold(s, n); int i = pkh_get(&W->h, f);
    if (i < 0) { i = W->n++; W->by = (int *)xrealloc(W->by, sizeof(int) * 4 * (size_t)W->n); W->by[4 * i] = 0; pkh_put(&W->h, f, i); } else free(f);
    int *e = W->by + 4 * i; if (e[0] < 3 && !int_in(e + 1, e[0], set)) e[++e[0]] = set;
}
static void lw_cites(LwNames *W, const AstNode *n, int set) {
    for (; n; n = n->next) {
        const char *x = n->s; int k = n->kind == AK_QNAME ? ast_qtrim(n, &x) : n->n;
        if (n->kind == AK_NAME || n->kind == AK_QNAME) lw_cite(W, x, (size_t)k, set);
        lw_cites(W, n->kid, set);
    }
}
/* the set called name is cited AS A SET in the node n of a line: in the set after an 'in' (where a in s, count(in s)), or anywhere when the whole line is a set (in_set: sep,
 * tail); not as a column (where a = "x") */
static int lw_set_cite(const AstNode *n, const char *name, int in_set) {
    if (in_set && (n->kind == AK_NAME || n->kind == AK_QNAME)) { const char *x = n->s; int k = n->kind == AK_QNAME ? ast_qtrim(n, &x) : n->n; char *f = nm_fold(x, (size_t)k); int eq = name_eq(name, f); free(f); if (eq) return 1; }
    for (const AstNode *q = n->kid; q; q = q->next) if (lw_set_cite(q, name, in_set || (n->kind == AK_IN && !q->next))) return 1;
    return 0;
}
static void lw_names_free(LwNames *W) { for (size_t i = 0; i < W->h.cap; i++) free((char *)W->h.k[i]); pkh_free(&W->h); free(W->by); }
/* set j is named in a line of the file that is not of j nor of x (nor of a set switched off): a component, a pool, a condition, sep NAME, change(K, NAME), a render;
 * or it is the pool of a pick (also of one switched off: pk_finish) */
static int lw_named(MosaicCtx *sx, const LwNames *W, int j, int x) {
    char *f = nm_fold(SETNAME[j], strlen(SETNAME[j])); int i = pkh_get(&W->h, f); free(f);
    for (int q = 1; i >= 0 && q <= W->by[4 * i]; q++) if (W->by[4 * i + q] != j && W->by[4 * i + q] != x) return 1;
    return 0;
}
/* a component of the candidate that is not a set of its own (written more than once, named elsewhere, a text, a list in braces): a copy, a hidden union of it */
static int lw_copy(MosaicCtx *sx, const CItem *it, int line) {
    char nm[32]; snprintf(nm, sizeof nm, "<%d>", ++sx->nanon); int j = new_set_slot(sx, nm); HEADER_LINE[j] = line; HEADER_TEXT[j] = xstrdup(it->tok ? it->tok : it->txt ? it->txt : "");
    CombSpec *u = (CombSpec *)xcalloc(1, sizeof *u); u->uni = 1; u->lineno = line; u->nit = 1; u->it = (CItem *)xcalloc(1, sizeof(CItem)); COMPOSITE[j] = u;
    CItem *c = u->it; c->set = -1; c->lo = c->hi = 1; c->tok = it->tok ? xstrdup(it->tok) : NULL; c->lit = it->lit ? xstrdup(it->lit) : NULL; c->ninl = it->ninl;
    if (it->inl) { c->inl = (char **)xmalloc(sizeof(char *) * ((size_t)c->ninl + 1)); for (int e = 0; e < c->ninl; e++) c->inl[e] = xstrdup(it->inl[e]); }   /* (also {}: the empty set) */
    return j;
}
/* THE PIECES OF THE CANDIDATE (lw_ord). When the only set that no line names (its elements would be the candidates) is a cross(...) or a permute(...) (a
 * where(...) right after it is its first where; the functions after it are those of the candidate), it is lowered to the plan of the candidate: its components become the pieces in its order (x?: optional; floating(x) and permute:
 * floating; a component written more than once or named elsewhere, a text or a list in braces: a copy of its own, a hidden union of it), its lines those of the candidate
 * (sep, tail, directions, where), and the cross is never built. Otherwise the candidate is the cross of the sets of the file in their order (those that nothing uses: the
 * ingredients are off when the sets are built, merge_groups) */
static void lw_lower(MosaicCtx *sx) {
    int c = -1, nc = 0; LwNames W; memset(&W, 0, sizeof W);
    for (int k = 0; k < sx->nlines; k++) { const RdLine *l = &sx->lines[k]; if (l->set < 0 || !USER_OFF[l->set]) lw_cites(&W, l->t->root, l->set); }
    for (int k = 0; k < sx->npks; k++) if (sx->pks[k].from && !USER_OFF[sx->pks[k].set]) lw_cite(&W, sx->pks[k].from, strlen(sx->pks[k].from), -3);
    for (int i = 0; i < NSETS; i++) if (!USER_OFF[i] && SETNAME[i][0] != '<' && HEADER_LINE[i] && !lw_named(sx, &W, i, i)) { c = i; nc++; }
    CombSpec *cs = nc == 1 && REQUIRED[c] && !NPART_LISTS[c] ? COMPOSITE[c] : NULL; int ok = cs && !cs->uni && cs->nit;
    int *set = (int *)xmalloc(sizeof(int) * (size_t)(2 * (cs ? cs->nit : 0) + 1)), *cp = cs ? set + cs->nit : set, np = 0;     /* the set of each component; cp: it becomes a copy of its own */
    for (int k = 0; ok && k < cs->nit; k++) { const CItem *it = &cs->it[k]; int j = set[k] = set_find(sx, it->tok); np += it->hi; ok = !it->tok || (j >= 0 && j != c && !USER_OFF[j] && (SETNAME[j][0] == '<' || REQUIRED[j])); }
    for (int k = 0; ok && k < cs->nit; k++) {                                                  /* a set in more pieces, floating or optional twice, would give each candidate more times: the cross stays a set */
        int n = 0, opt = 0, fl = 0; for (int q = 0; q < cs->nit; q++) if (set[q] >= 0 && set[q] == set[k]) { n += cs->it[q].hi; opt += cs->it[q].hi - cs->it[q].lo; fl |= cs->it[q].fl || cs->perm; }
        ok = n < 2 || (opt < 2 && !fl);
    }
    if (!ok) { free(set); lw_names_free(&W); sx->lw_ord = (int *)xmalloc(sizeof(int) * (size_t)(NSETS + 1)); for (int i = 0; i < NSETS; i++) if (!USER_OFF[i] && SETNAME[i][0] != '<' && HEADER_LINE[i]) sx->lw_ord[sx->nlw++] = i; return; }
    for (int k = 0; k < cs->nit; k++) { int j = set[k]; cp[k] = j < 0 || cs->it[k].hi > 1 || (SETNAME[j][0] != '<' && (lw_named(sx, &W, j, c) || set_user(sx, j, &c, 1))); for (int q = 0; q < cs->nit; q++) cp[k] |= q != k && set[q] == j; }   /* (set_user: also a set in parentheses in the cross) */
    for (int k = 0; k < cs->nit; k++) for (int q = 0; !cp[k] && SETNAME[set[k]][0] != '<' && q < sx->nlines; q++) {   /* a piece that a line of the candidate cites as a set (sep s, tail s, in s): a copy, so that s is their ingredient and the copy the piece */
        const RdLine *l = &sx->lines[q];
        if (l->set == c) for (const AstNode *r = l->t->root; r && !cp[k]; r = r->next) cp[k] = lw_set_cite(r, SETNAME[set[k]], l->kind == LXK_SEP || l->kind == LXK_TAIL);
    }
    lw_names_free(&W);
    if (STEPS[c] && !STEPS[c]->next) comb_front(sx, c, cs);                                  /* (a where(...) before its functions is one of them: filt_chain) */
    for (int k = 0; k < cs->nwu; k++) ut_add(&sx->fu, &sx->nfu, cs->wu[k]);
    cs->nwu = 0; sx->lw_name = SETNAME[c]; sx->lw_cs = cs; COMPOSITE[c] = NULL; OFF[c] = USER_OFF[c] = 1;   /* (its sep, tail and directions lines: those of the candidate) */
    if (sx->only_set && name_eq(sx->only_set, SETNAME[c])) { free(sx->only_set); sx->only_set = NULL; }   /* only_set naming it: the candidates */
    if (STEPS[c] && !sx->only_set) sx->cfn = c + 1;                                           /* its functions are applied to each candidate as to an element of a set */
    else { free(HEADER_TEXT[c]); HEADER_TEXT[c] = NULL; steps_free(STEPS[c]); STEPS[c] = NULL; }   /* (only_set naming another set: that set without them) */
    for (int k = 0; k < sx->nlines; k++) if (sx->lines[k].set == c) sx->lines[k].set = -1;       /* its header and its lines are those of the candidate */
    if (c == NSETS - 1 && !sx->cfn) NSETS--; else SETNAME[c] = xstrdup("<candidate>");         /* (the last set: its slot is given back, the arrays per set are those of the sets alone; a set after it, or its functions: it stays, hidden and off) */
    sx->lw_ord = (int *)xmalloc(sizeof(int) * (size_t)np);
    for (int k = 0; k < cs->nit; k++) for (int r = 0; r < cs->it[k].hi; r++) {                  /* (x, x?, x?: one component from 1 to 3 times, three pieces) */
        const CItem *it = &cs->it[k]; int j = cp[k] ? lw_copy(sx, it, cs->lineno) : set[k];
        sx->lw_ord[sx->nlw++] = j; REQUIRED[j] = r < it->lo; ISFLOATING[j] = it->fl || cs->perm; OFF[j] = 0;
    }
    free(set);
}
/* reads the sets file (or the text of MosaicOptions.sets_text). 0 = ok, -1 = file missing, -2 = format error (already reported). */
static int load_sets(MosaicCtx *sx, const char *path) {
    LxSrc S; if (lx_src_open(sx, &S, path)) return -1;
    if (bom16((const unsigned char *)S.mem)) { mosaic_msg(sx, "sets (%s): the file is UTF-16\n", path); lx_src_close(&S); return -2; }   /* (its zeros are no NUL of a UTF-8 file) */
    if (S.nul) { mosaic_msg(sx, "sets: line %d: the line has a NUL byte\n", S.nul); lx_src_close(&S); return -2; }
    snprintf(USED_SETS_FILE, sizeof USED_SETS_FILE, "%s", path);
    plan_init(sx);                                                                     /* the memory cap (and the plan of a saved state): the sets built while the file is read keep to it */
    pd_corpus_save(sx, path);                                                          /* MosaicTestOptions.dump_corpus: a copy of the text for the tests of the readers (mosaic_pdump.h) */
    LsBlock b = { -1, -1, NULL }; Sb lj = { NULL, 0, 0 };                                  /* the block being read; lj: a logical line (a header, a clause) read to its end */
    int lineno = 0;
#define LS_FAIL() do { lx_src_close(&S); free(lj.s); return -2; } while (0)
    for (char *line; (line = lx_src_line(&S)); ) {
        lineno = S.lineno; int kind = lx_line_kind(line);
        if (kind == LL_BLANK) continue;                                                    /* empty (also only spaces) or comment */
        if (kind != LL_TEXT) {                                                             /* [name] and its header, or the section [@renders] */
            char *rb = strchr(line, ']'), *name = line + 1;
            if (!rb) { lx_syntax(sx, lineno, 1, line); LS_FAIL(); }
            *rb = 0;
            b.wl = NULL; b.cur = -1;                                                                           /* a new block */
            if (name[0] == '@' && lx_kw(name + 1, strlen(name + 1)) == LXK_RENDERS) { if (!sx->rs_line) sx->rs_line = lineno; b.blk = BK_RENDERS; continue; }   /* the renders to try: the lines are read at the end */
            Sb pre = { NULL, 0, 0 }; sb_add(&pre, "[%s]", name);                                                /* the header in the messages: [name] and what follows, as written */
            { const char *nb = decl_name(name), *at;                                                           /* [ a ] = [a]: the spaces around the name do not count */
              if (lx_qname_bad(nb, strlen(nb), &at)) { lx_syntax(sx, lineno, lx_col(pre.s, pre.s + 1 + (at - name)), pre.s); free(pre.s); LS_FAIL(); }   /* (also [] and a section that does not exist) */
              int k = nm_find(sx, nb); if (k >= 0) {                                                          /* [Names] and [names] are the same name (a set in parentheses, <N>, has no letter) */
                  mosaic_msg(sx, "sets: line %d: the set '%s' is already defined at line %d\n", lineno, nb, HEADER_LINE[k]); free(pre.s); LS_FAIL(); }
              b.cur = new_set_slot(sx, nb); }
            int cur = b.cur; HEADER_LINE[cur] = lineno;
            int sign = 0; const char *h = rb + 1;
            for (const char *q; *(q = hc_ws(h)) == '?' || *q == '!'; h = q + 1) {                        /* [a]? optional, [a]! switched off, [a]?! both: each sign once */
                int bit = *q == '?' ? 1 : 2; if (sign & bit) { *rb = ']'; lx_syntax(sx, lineno, lx_col(line, q), line); free(pre.s); LS_FAIL(); }
                sign |= bit;
            }
            sb_add(&pre, "%.*s", (int)(h - rb - 1), rb + 1);
            int hl0 = lineno; lx_join(&S, h, 0, &lj); lx_more(&S, &lj); lineno = S.lineno;                   /* the header without its comment, up to the next declaration or clause */
            sx->rd_off = (int)pre.n; sb_add(&pre, "%s", lj.s ? lj.s : ""); sx->rd_full = pre.s;                           /* (the line as written, for the messages) */
            AstTree *t = rd_tree(sx, 0, cur, AST_HEADER, lj.s ? lj.s : "", hl0); pre.s[sx->rd_off] = 0; int hrc = hdr_build(sx, pre.s, t, t->root ? t->root->kid : NULL, cur, NULL, sign); free(pre.s);
            if (hrc) { LS_FAIL(); }
            b.blk = pk_find(sx, cur) >= 0 ? BK_PICK : COMPOSITE[cur] ? BK_UNION + !COMPOSITE[cur]->uni : IS_STREAMSPEC(cur) ? BK_STREAM : BK_LIST;
            continue;
        }
        if (b.blk < 0) { lx_syntax(sx, lineno, lx_col(line, hc_ws(line)), line); LS_FAIL(); }               /* a line before the first header */
        if (body_line(sx, &S, &b, line, &lj)) { LS_FAIL(); }
    }
    lx_src_close(&S); free(lj.s);
    int on = 0; for (int i = 0; i < NSETS; i++) on |= !USER_OFF[i];
    if (NSETS && !on) { mosaic_msg(sx, "sets: every set of the file is switched off (!)\n"); return -2; }   /* as a file without sets */
    lw_lower(sx);                                                                     /* the candidate written as a cross (with only_set too: its components are not ingredients) */
    for (int i = 0; i < NSETS; i++) if (!(USER_OFF[i] && SETNAME[i][0] != '<') && set_ready(sx, i)) return -2;   /* the names are known now: classes, where(...), the lines under cross(...);
                                                                                       a set switched off (!) is read, but as if its lines were not there: it uses no set */
    int only = sx->only_set ? hc_find_set(sx, sx->only_set) : -1;                     /* MosaicOptions.only_set: one set alone, the only piece, without the lines of the candidate */
    if (sx->only_set && only < 0) { mosaic_msg(sx, "sets: there is no set named \"%s\"\n", sx->only_set); return -2; }
    if (only >= 0) { for (int i = 0; i < NSETS; i++) OFF[i] = i != only; USER_OFF[only] = ISFLOATING[only] = 0; REQUIRED[only] = 1; sx->lw_ord = (int *)xrealloc(sx->lw_ord, sizeof(int)); sx->lw_ord[0] = only; sx->nlw = 1; sx->only1 = only + 1; }
    else if (asm_seps(sx) || ((sx->nfu || sx->filt_x) && filt_finish(sx))) return -2;                  /* the candidate: its separators and tails, its where lines */
    if (rn_setup(sx)) return -2;                                                       /* the renders: [@renders], or the host's */
    if (pk_finish(sx)) return -2;                       /* 'pick N from POOL' sets: translated into pools and picks */
    return 0;
}
#undef LS_FAIL
/* the sets: the text of MosaicOptions.sets_text, or the file sets_path (the programs choose a default name, not the library) */
static int load_sets_default(MosaicCtx *sx) {
    if (sx->sets_text) return load_sets(sx, "(sets text)");
    if (!SETS_PATH) { mosaic_msg_tag(sx, MOSAIC_LEVEL_ERROR, MOSAIC_MSG_NO_SETS); mosaic_msg(sx, "sets: no sets file was given\n"); return -2; }
    int r = load_sets(sx, SETS_PATH); if (r == -1) { mosaic_msg_tag(sx, MOSAIC_LEVEL_ERROR, MOSAIC_MSG_CANNOT_OPEN); mosaic_msg(sx, "sets: cannot open %s\n", SETS_PATH); return -2; }
    return r;
}
/* THE LINES OF THE FILE of set j become its elements in memory, as a list written in the file (a line written again is a copy), within the memory limit: they count
 * in it. 0, or -2 after the message */
static int file_to_list(MosaicCtx *sx, int j) {
    FILE *f = sys_fopen(SPATH[j], "rb"); if (!f) { mosaic_msg(sx, "sets: '%s': cannot read the file %s\n", set_lbl(sx, j), path_shown(sx, SPATH[j])); ERR = 1; return -2; }
    char *line = NULL; size_t cap = 0; SetIdx ix; si_init(sx, &ix, j); skip_bom(f); uint64_t room = ram_room(sx), by = 0; long long n = 0, k = 0;
    while ((!room || by <= room) && (n = read_line(f, &line, &cap)) >= 0) {
        const char *e = file_line_elem(line); k++;
        if (e && si_add(sx, &ix, j, e, 0)) by += strlen(e) + 49; else if (e) set_dup(sx, j);
    }
    si_free(&ix); free(line); fclose(f);
    if (n == -2) { mosaic_msg(sx, "sets: '%s': the file %s has a NUL byte at line %lld\n", set_lbl(sx, j), path_shown(sx, SPATH[j]), k + 1); ERR = 1; return -2; }
    if (room && by > room) { char b[32]; mosaic_msg(sx, "sets: '%s': the file %s does not fit in the memory limit (%s)\n", set_lbl(sx, j), path_shown(sx, SPATH[j]), mb_str(RAM_BUDGET, b)); ERR = 1; return -2; }
    RAM_USED += by; free(SPATH[j]); SPATH[j] = NULL; return 0;
}
/* a set j that another one uses (a component, a list of values): a 'file' set that is not the one read part after part is read into memory now. 0, or -2 after the message */
static int file_use(MosaicCtx *sx, int j) { return j >= 0 && SPATH[j] && !USER_OFF[j] && j != STREAMSET && UNION_GROUP[j] < 0 ? file_to_list(sx, j) : 0; }
/* THE BYTES that the set s reads part after part, if no set but up (the union s is a part of) uses it: a 'file' or a 'text' set, or a union with such parts (also in the unions
 * written in parentheses inside it, which are read with it); -1: none. A text counts as more bytes than any file. mem: the files are read into memory instead */
static long long stream_bytes(MosaicCtx *sx, int s, int up, int mem, int depth) {
    if (s < 0 || OFF[s] || depth > 6) return -1;
    const CombSpec *cs = COMPOSITE[s] && COMPOSITE[s]->uni && (!depth || union_nested(sx, s)) ? COMPOSITE[s] : NULL;
    if ((!cs && !SPATH[s] && !TEXT_SPEC[s]) || set_user(sx, s, &up, up >= 0)) return -1;
    if (TEXT_SPEC[s]) return LLONG_MAX / 8;
    if (SPATH[s]) { if (mem) return file_to_list(sx, s); FILE *f = sys_fopen(SPATH[s], "rb"); long long z = 0; if (f) { MOSAIC_FSEEK(f, 0, SEEK_END); z = MOSAIC_FTELL(f); fclose(f); } return z; }
    long long n = -1;
    for (int k = 0; k < cs->nit; k++) { long long z = stream_bytes(sx, set_find(sx, cs->it[k].tok), s, mem, depth + 1); if (z >= 0) n = (n < 0 ? 0 : n) + z; }
    return n;
}
/* structure checks after reading, and THE STREAMED SET. The pieces of the candidates that read a file or a text are slots of the backbone: a lone set, or a union (its
 * parts are alternatives: the stream is the sources one after the other). The slot with a text, otherwise the one that reads the most bytes (the first of them), not floating
 * (a streamed set belongs in the backbone), is read part after part, and the files of the others are read into memory. A text is never read into memory (with another text it
 * would be a product of two streams: not supported): the errors below. 0 or -2. */
static int check_sets(MosaicCtx *sx) {
    if (NSETS == 0) { mosaic_msg(sx, "sets: the file contains no sets\n"); return -2; }
    int win = -1; long long best = -1;
    for (int i = 0; i < NSETS; i++) { long long z = ISFLOATING[i] ? -1 : stream_bytes(sx, i, -1, 0, 0); if (z > best) { best = z; win = i; } }
    for (int i = 0; i < NSETS; i++) if (i != win && stream_bytes(sx, i, -1, 0, 0) >= 0) stream_bytes(sx, i, -1, 1, 0);      /* the other slots into memory */
    for (int i = 0; i < NSETS && !ERR; i++) if (COMPOSITE[i] && stream_bytes(sx, i, -1, 0, 0) >= 0 && union_to_group(sx, i, COMPOSITE[i])) return -2;   /* a union still streamed */
    if (ERR) return -2;
    int slot = -1;
    for (int i = 0; i < NSETS; i++) {
        if (!IS_STREAMSPEC(i) || OFF[i] || set_user(sx, i, NULL, 0)) continue;       /* (a set another one uses is read into memory then) */
        const char *kind = TEXT_SPEC[i] ? "text" : "file";
        if (ISFLOATING[i]) { mosaic_msg(sx, "sets: '%s' with '%s' cannot be 'floating'\n", SETNAME[i], kind); return -2; }
        int rep = UNION_GROUP[i] >= 0 ? UNION_GROUP[i] : i;
        if (slot >= 0 && slot != rep) { mosaic_msg(sx, "sets: only one 'file' or 'text' set is allowed (streamed), or one union of them; the other is '%s'\n", SETNAME[slot]); return -2; }
        slot = rep;
        if (UNION_GROUP[i] >= 0) STREAM_GROUP = UNION_GROUP[i];
    }
    if (slot >= 0 && STREAM_GROUP < 0) { STREAMSET = slot; NEL[slot] = 1; STREAM_OPT = !REQUIRED[slot]; REQUIRED[slot] = 1; }   /* optional unless 'required' (STREAM_OPT: the unit "without the line" is separate). Sentinel: in the count and in the order it is ONE required piece (one variant of the line).
                                                  The functions (remove/swap/leet/change/case/reverse) apply line by line (see the stream). A group becomes the streamed set in merge_groups. */
    return 0;
}
/* the separators and the tails of a candidate without sep or tail lines: none; with lines that give none, the empty set */
static void finalize_seps_tails(MosaicCtx *sx) {
    const CombSpec *cs = sx->lw_cs; for (int i = 0; cs && i < cs->nsl && !NSEPS; i++) sx->nosep |= !cs->sl[i].cond.n;    /* sep {} and tail {} are the empty set */
    if (NSEPS == 0) sc_push(&SEPS, &NSEPS, &SEPCAP, xstrdup(""), NULL, 0);                    /* (sep {}: "" with no joint to take it, cm_prepare) */
    if (NTAILS == 0 && !(cs && cs->ntl)) sc_push(&TAILS, &NTAILS, &TAILCAP, xstrdup(""), NULL, 0);
}
