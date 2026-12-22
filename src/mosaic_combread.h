/* mosaic_combread.h - THE PARTS AND THE CONDITIONS OF A CROSS, and those of the candidate, which are read as those of a cross: compiled at the end of the file, when every set is
 * known (set_ready, load_sets).
 *     [s] cross(word, year)
 *         sep {"", "-"}              exactly these separators, the same at all the joints (without 'sep': no separator)
 *         sep {/} at pos = 1         this separator at the joints where the condition holds (pos = pieces before the joint, n = pieces in all)
 *         where len <= 12            the strings that pass; the functions that follow are applied to them */
/* a union written in parentheses inside another one (<N>, named only there): its parts join the group too, with its 'where' and functions as a stage of their own */
static int union_nested(MosaicCtx *sx, int j) {
    if (j < 0 || !COMPOSITE[j] || !COMPOSITE[j]->uni || COMPOSITE[j]->nodup || SETNAME[j][0] != '<') return 0;
    int refs = 0; for (int i = 0; i < NSETS; i++) if (COMPOSITE[i]) for (int k = 0; k < COMPOSITE[i]->nit; k++) if (COMPOSITE[i]->it[k].tok && !strcmp(COMPOSITE[i]->it[k].tok, SETNAME[j])) refs++;
    return refs == 1;
}
/* the union u becomes a UNION_GROUP read one part after the other (the stream): UNION_GROUP[part] = the leading union, GPARENT[part] = the union that contains it. Every part keeps its own
 * functions; the steps of each union above it (functions and where) apply to every piece afterwards (they are per element: (a union b) f = (a f) union (b f)).
 * The parts that are lists in braces become hidden sets. 0 or -2. */
static int union_to_group_in(MosaicCtx *sx, int u, CombSpec *cs, int lead, int depth, const int *chain, int nchain) {
    if (cs->nodup) return hc_err(sx, HEADER_LINE[u], "'%s': 'distinct' needs the whole union in memory, but it is read part after part", set_lbl(sx, u));
    if (depth > 6) return hc_err(sx, HEADER_LINE[u], "'%s': too many unions one inside the other to read them part after part", set_lbl(sx, u));
    if (STEPS[u] && STEPS[u]->fns->widx) return hc_err(sx, HEADER_LINE[u], "'%s': idx (the place of an element) needs the whole union in memory", set_lbl(sx, u));
    int ch[8]; ch[0] = u; for (int q = 0; q < nchain && q < 7; q++) ch[q + 1] = chain[q];              /* the unions above a part, innermost first */
    for (int k = 0; k < cs->nit; k++) {
        CItem *it = &cs->it[k]; int j = -1;
        if (it->tok) j = set_find(sx, it->tok);
        else {                                                                                  /* a list in braces: a hidden member */
            j = new_set_slot(sx, "<inline>"); HEADER_LINE[j] = HEADER_LINE[u]; HEADER_TEXT[j] = xstrdup(""); SetIdx ix; si_init(sx, &ix, j);
            if (it->lit) si_add(sx, &ix, j, it->lit, 0);
            for (int e = 0; e < it->ninl; e++) si_add(sx, &ix, j, it->inl[e], 0);
            si_free(&ix);
        }
        if (j < 0) return no_set(sx, u, HEADER_LINE[u], it->tok);
        if (UNION_GROUP[j] >= 0 && UNION_GROUP[j] != lead) return hc_err(sx, HEADER_LINE[u], "'%s': the set '%s' is already in another union read part after part", set_lbl(sx, u), set_lbl(sx, j));
        UNION_GROUP[j] = lead; ISFLOATING[j] = ISFLOATING[lead]; REQUIRED[j] = REQUIRED[lead]; OFF[j] = 0; PARENT_COMPOSITE[j] = 0;
        if (union_nested(sx, j)) { if (union_to_group_in(sx, j, COMPOSITE[j], lead, depth + 1, ch, nchain + 1)) return -2; continue; }
        sx->gocc = (GOcc *)xrealloc(sx->gocc, sizeof(GOcc) * (size_t)(sx->ngocc + 1)); GOcc *o = &sx->gocc[sx->ngocc++]; memset(o, 0, sizeof *o); o->set = j;
        for (int q = 0; q <= nchain && q < 8; q++) o->sset[o->nstage++] = ch[q];                        /* the steps of each are picked up in merge_groups */
    }
    UNION_GROUP[u] = lead; if (u == lead) REQUIRED[u] = 1;
    for (int k = 0; k < cs->nit; k++) { free(cs->it[k].lit); free(cs->it[k].tok); free(cs->it[k].txt); hc_items_free(cs->it[k].inl, cs->it[k].ninl); }
    free(cs->it); free(cs); COMPOSITE[u] = NULL;
    return 0;
}
static int union_to_group(MosaicCtx *sx, int u, CombSpec *cs) { return union_to_group_in(sx, u, cs, u, 0, NULL, 0); }
/* under cross(...) the name of a component is its column (who = PE_COLW + k), and so is the name of a set of the candidate (the piece it gave to the string): the columns a
 * condition reads, in used[] (NULL: not asked), and what it reads, in *bits: 1 the whole text, 2 n (the components present), 4 a column */
static void comb_col(int who, unsigned char *used, int *bits) { if (who < PE_COLW) *bits |= 1; else { *bits |= 4; if (used) used[who - PE_COLW] = 1; } }
static void comb_cols(const XN *n, unsigned char *used, int *bits) {
    if (!n) return;
    if (n->kind == X_CTX && n->num == CV_N) *bits |= 2;
    if (n->kind == X_SPROP || n->kind == X_SPRED || n->kind == X_TCOUNT || n->kind == X_STRIN || n->kind == X_SCMP) { comb_col(n->who, used, bits); if (n->kind == X_SCMP && !n->str) comb_col((int)n->num, used, bits); }
    comb_cols(n->a, used, bits); comb_cols(n->b, used, bits); comb_cols(n->c, used, bits);
}
static int comb_reads(const XN *n) { int b = 0; comb_cols(n, NULL, &b); return b; }
/* the columns of cs: its components, and sep and tail where they are words of its conditions (colsep) */
static int comb_ncols(const CombSpec *cs) { return cs->colsep && cs->colsep + 1 > cs->nit ? cs->colsep + 1 : cs->nit; }
static void comb_conj(XN *n, XN ***v, int *nv, int *cap) {                 /* the parts joined by 'and' at the top */
    if (n->kind == X_AND) { comb_conj(n->a, v, nv, cap); comb_conj(n->b, v, nv, cap); return; }
    if (*nv == *cap) { *cap = *cap ? *cap * 2 : 8; *v = (XN **)xrealloc(*v, sizeof(XN *) * (size_t)*cap); }
    (*v)[(*nv)++] = n;
}
static XN *xn_and(MosaicCtx *sx, XN *a, XN *b) { return a && b ? pe_bin(sx, X_AND, T_B, a, b) : a ? a : b; }     /* a and b (NULL: none) */
/* n in the where of a cross is the number of its components present in the concatenation, of the pieces present in the candidate: the conjuncts of the where of st on n alone are taken
 * out of it into *wn (the concatenation or the candidate is left out as soon as its pieces are chosen) */
static void comb_nsplit(MosaicCtx *sx, StepFns *st, void **wn) {
    if (!(comb_reads((const XN *)st->wx) & 2)) return;
    XN **c = NULL, *rest = NULL, *cn = NULL; int nc = 0, cap = 0; comb_conj((XN *)st->wx, &c, &nc, &cap);
    for (int q = 0; q < nc; q++) { XN **to = comb_reads(c[q]) == 2 ? &cn : &rest; *to = xn_and(sx, *to, c[q]); }
    free(c); st->wx = rest; *wn = cn;
}
static int comb_nok(MosaicCtx *sx, const XN *wn, int n) { SlotCtx z; memset(&z, 0, sizeof z); z.n = n; XEnv e = { FXW_D, 0, 0, 0, &z, &z, &z, "", NULL }; return !wn || pe_xobj(wn, &e) != 0; }   /* wn holds with n */
/* the conditions of a cross (or of the candidate) on its pieces: the conjuncts of the where of st that read a column or n go to *v, the others stay. How many; *v to free */
static int comb_split(MosaicCtx *sx, StepFns *st, XN ***v) {
    int nc = 0, cap = 0, nv = 0; XN **c = NULL, *rest = NULL; *v = NULL;
    if (!(comb_reads((const XN *)st->wx) & 6)) return 0;
    comb_conj((XN *)st->wx, &c, &nc, &cap);
    for (int q = 0; q < nc; q++) if (comb_reads(c[q]) & 6) c[nv++] = c[q]; else rest = xn_and(sx, rest, c[q]);
    *v = c; st->wx = rest; return nv;
}
/* THE WHERE STEPS AMONG THE FUNCTIONS of the cross i (-1: the candidate; cs: its columns). The conjuncts on n and on the columns alone give the same answer at any moment: they join st,
 * which the pieces check; those that read the text stay in their step (none: it goes), with the columns and n if they name them (wcol). 0 or -2 */
static int comb_apart(MosaicCtx *sx, Step **at, int i, CombSpec *cs, StepFns *st) {
    for (Step *s; (s = *at); at = *at == s ? (Step **)&s->next : at) {
        StepFns *w = (StepFns *)s->fns; XN **c = NULL, *rest = NULL; int nc = 0, cap = 0;
        if (!fns_only_where(w) || s->rl || s->npops) continue;
        if (bd_where(sx, w, i, cs)) return -2;
        comb_conj((XN *)w->wx, &c, &nc, &cap);
        for (int q = 0; q < nc; q++) {
            int b = comb_reads(c[q]), on = (b & 6) && !(b & 1); XN **to = on ? (XN **)&st->wx : &rest;
            *to = xn_and(sx, *to, c[q]); if (!on && (b & 6)) w->wcol = 1;
        }
        free(c); w->wx = rest; if (!rest) { *at = (Step *)s->next; s->next = NULL; steps_free(s); }
    }
    return 0;
}
/* the conditions on one column are moved onto that component: a hidden copy of it with that 'where' takes its place in the cross, so its elements are filtered once, before the
 * concatenations (nothing useless is built, also on the fly). What talks about the whole text stays in the where of the cross, and what names two or more columns, sep, tail or the text
 * or n too is checked on the concatenation (wcols; when the functions are applied while it is composed, a condition that reads the text is a step before them) */
static void comb_pushdown(MosaicCtx *sx, int i, CombSpec *cs) {
    StepFns *st = cs->wstep; XN **v, *wcol = NULL; int nc = comb_ncols(cs), nv = comb_split(sx, st, &v), in = steps_wcol(STEPS[i]); if (!nv) return;
    XN **filt = (XN **)xcalloc((size_t)nc, sizeof(XN *)); unsigned char *r = (unsigned char *)xmalloc((size_t)nc); const char **cv = (const char **)xcalloc((size_t)nc, sizeof(char *));
    for (int q = 0; q < nv; q++) {
        int b = 0, k = -1, m = 0; memset(r, 0, (size_t)nc); comb_cols(v[q], r, &b); for (int c = 0; c < nc; c++) if (r[c]) { k = c; m++; }
        XN **to = &wcol; if (in && (b & 1)) { to = (XN **)&st->wx; st->wcol = 1; } else if (!(b & 3) && m == 1 && k < cs->nit) to = &filt[k];
        *to = xn_and(sx, *to, v[q]);
    }
    if (wcol) { cs->wcols = (StepFns *)xcalloc(1, sizeof(StepFns)); cs->wcols->wx = wcol; }
    for (int k = 0; k < cs->nit; k++) {
        if (!filt[k]) continue;
        StepFns *w = (StepFns *)xcalloc(1, sizeof *w); w->wx = filt[k];
        if (!cs->it[k].lo && !fx_where_cols(sx, w, "", cv, 0)) cs->it[k].lo = 1;                      /* an optional column whose "" fails is never absent */
        char nm[32]; snprintf(nm, sizeof nm, "<%d>", ++sx->nanon);
        int h = new_set_slot(sx, nm); HEADER_LINE[h] = cs->wline; Sb lb = { NULL, 0, 0 }; sb_add(&lb, "%s where (a condition of '%s')", cs->it[k].tok, SETNAME[i]); HEADER_TEXT[h] = lb.s;
        CombSpec *hc = (CombSpec *)xcalloc(1, sizeof *hc); hc->uni = 1; hc->lineno = cs->lineno; hc->wline = cs->wline; hc->nit = 1; hc->wstep = w;
        hc->it = (CItem *)xcalloc(1, sizeof(CItem)); hc->it[0].set = -1; hc->it[0].lo = hc->it[0].hi = 1; hc->it[0].tok = xstrdup(cs->it[k].tok);
        COMPOSITE[h] = hc; free(cs->it[k].tok); cs->it[k].tok = xstrdup(nm);
    }
    free(v); free(filt); free(r); free((void *)cv);
}
/* the 'sep' and the 'tail' of the cross x, now that every set is known: the separators in the order they are written, each once (an empty text "" is the joint without separator), and
 * those and the conditions of 'sep ... at' */
static int comb_sep_resolve(MosaicCtx *sx, int x, CombSpec *cs) {
    int rc = 0, atl = 0, e[2][2] = { { 0, 0 }, { 0, 0 } };
    for (int i = 0; i < cs->nsl + cs->ntl && !rc; i++) {                                     /* the separators, then the tails (texts after the last piece, without a separator) */
        int tl = i >= cs->nsl; SepLine *s = tl ? &cs->tl[i - cs->nsl] : &cs->sl[i]; char **v = NULL, ***a = tl ? &cs->tail : &cs->sep; int n = 0, *na = tl ? &cs->ntail : &cs->nsep;
        if (!s->cond.n) *(tl ? &cs->tailexact : &cs->sepexact) = 1;
        if ((rc = sep_take(sx, x, tl ? "tail" : "sep", s, &v, &n, &cs->atsep, &cs->natsep, &atl, e))) continue;
        if (s->cond.n) ut_add(&cs->atu, &cs->ncut, s->cond);
        else for (int k = 0; k < n; k++) {
            int dup = 0; for (int f = 0; f < *na && !dup; f++) dup = !strcmp((*a)[f], v[k]);
            if (!dup) { *a = (char **)xrealloc(*a, sizeof(char *) * (size_t)(*na + 1)); (*a)[(*na)++] = v[k]; v[k] = NULL; }
        }
        hc_items_free(v, n);
    }
    if (!rc) sep_empty(sx, e);
    sep_lines_free(cs->sl, cs->nsl); sep_lines_free(cs->tl, cs->ntl); cs->sl = cs->tl = NULL; cs->nsl = cs->ntl = 0; return rc;
}
/* THE PARTS AND THE CONDITIONS of the composite i (set_ready): the separators; the where before its functions (a condition on one column moves onto it) and those among them; the
 * condition of 'sep ... at'. 0 or -2 */
static int comb_clauses(MosaicCtx *sx, int i) {
    CombSpec *cs = COMPOSITE[i]; if (cs->uni) return 0;                                          /* (its where is a step like the others) */
    if ((cs->nsl || cs->ntl) && comb_sep_resolve(sx, i, cs)) return -2;
    cs->colsep = cs->nit + 1;                                                                     /* sep and tail: the columns after the components, as in the candidate */
    if (cs->wstep || STEPS[i]) {
        if (!cs->wstep) { cs->wstep = (StepFns *)xcalloc(1, sizeof(StepFns)); cs->wline = HEADER_LINE[i]; } else if (bd_where(sx, cs->wstep, i, cs)) return -2;
        if (comb_apart(sx, &STEPS[i], i, cs, cs->wstep)) return -2;
        comb_nsplit(sx, cs->wstep, &cs->wn); comb_pushdown(sx, i, cs);
        if (!cs->wstep->wx) { stepfns_free(cs->wstep); cs->wstep = NULL; }
    }
    if (!cs->ncut || cs->atx) return 0;
    cs->atx = (void **)xcalloc((size_t)cs->ncut, sizeof(void *));
    for (int c = 0; c < cs->ncut; c++) if (!(cs->atx[c] = comb_at(sx, cs, set_lbl(sx, i), &cs->atu[c]))) return -2;
    return 0;
}
/* the candidate: the conditions are compiled once the file is read. The bounds on len of the top-level 'and' become the length window (the fast check, also on the GPU);
 * if the conditions say more than that, every candidate goes through them (fx_where_ok) */
static int filt_pure(const XN *c) {
    if (c->kind == X_AND) return filt_pure(c->a) && filt_pure(c->b);
    if (c->kind == X_CMP) { const XN *m = c->a, *k = c->b; if (m->kind == X_NUM) { const XN *t = m; m = k; k = t; } return k->kind == X_NUM && wb_measure_kind(m) == WB_LEN && c->op != OP_NE; }
    if (c->kind == X_INL) { if (wb_measure_kind(c->a) != WB_LEN || c->nlist == 0) return 0; for (int i = 1; i < c->nlist; i++) if (c->list[i] != c->list[i - 1] + 1) return 0; return 1; }
    return 0;
}
/* the components of the candidate written as a cross as the columns of a cross (its pieces, a copy by the name it copies): its conditions are read as those of a cross
 * (bd_where, one rule). The columns of a walk (the candidate, a cross in memory: mosaic_compose.h) do not move when sets are added: 0 and 1 are the separator and the tail
 * (the words sep and tail), 2 + i the piece of set i */
static CombSpec *filt_colspec(MosaicCtx *sx) {
    CombSpec *cs = (CombSpec *)xcalloc(1, sizeof *cs); cs->nit = NSETS + 2; cs->colsep = 1; cs->it = (CItem *)xcalloc((size_t)NSETS + 3, sizeof(CItem));
    for (int i = 0; i < NSETS + 2; i++) { cs->it[i].set = i - 2; cs->it[i].lo = cs->it[i].hi = 1; }
    for (int k = 0, q = 0; sx->lw_cs && k < sx->lw_cs->nit; k++) for (int r = 0; r < sx->lw_cs->it[k].hi; r++, q++) {
        const char *t = sx->lw_cs->it[k].tok; if (t && t[0] != '<') cs->it[2 + sx->lw_ord[q]].tok = xstrdup(t);
    }
    return cs;
}
static void filt_colspec_free(CombSpec *cs) { for (int i = 0; i < cs->nit; i++) free(cs->it[i].tok); free(cs->it); free(cs); }
/* a condition on the pieces of a walk of w columns: those it reads, and whether it reads the whole text or n too */
static void filt_pc(FiltPc *f, XN *x, int w) {
    unsigned char *u = (unsigned char *)xcalloc((size_t)w, 1); int b = 0; comb_cols(x, u, &b); memset(f, 0, sizeof *f); f->x = x; f->whole = b & 3; f->sets = (int *)xmalloc(sizeof(int) * (size_t)w);
    for (int i = 0; i < w; i++) if (u[i]) f->sets[f->nsets++] = i;
    free(u);
}
/* the where among the functions of the candidate (set_ready), as those of a cross: on its columns they join its last one in sx->filt_x (comb_apart) */
static int filt_chain(MosaicCtx *sx) {
    if (!sx->filt_x) sx->filt_x = xcalloc(1, sizeof(StepFns));
    CombSpec *fcs = filt_colspec(sx); StepFns *st = (StepFns *)sx->filt_x; int rc = comb_apart(sx, &STEPS[sx->cfn - 1], -1, fcs, st); filt_colspec_free(fcs);
    if (!st->wx && !st->nwu) { free(st); sx->filt_x = NULL; }
    return rc;
}
static int filt_finish(MosaicCtx *sx) {
    StepFns *st = (StepFns *)sx->filt_x; XN *h = (XN *)st->wx, **v; int line = st->nwu ? ut_line(st->wu) : HEADER_LINE[sx->cfn - 1]; st->wx = NULL;
    CombSpec *fcs = filt_colspec(sx); int rc = bd_where(sx, st, -1, fcs); filt_colspec_free(fcs); if (rc) return -2;
    st->wx = xn_and(sx, (XN *)st->wx, h); comb_nsplit(sx, st, &sx->filt_n);
    int nv = comb_split(sx, st, &v);                                                              /* conditions on pieces: the conjuncts that name sets or n are kept apart (the composer checks them) */
    if (nv) sx->fpc = (FiltPc *)xmalloc((size_t)nv * sizeof(FiltPc));
    for (int q = 0; q < nv; q++) filt_pc(&sx->fpc[sx->nfpc++], v[q], NSETS + 2);
    free(v);
    WBounds w; wb_collect((const XN *)st->wx, &w); int empty = 0;                                 /* bounds that no length meets give no candidate, as under a cross */
    for (int i = 0; i < w.nb; i++) if (w.b[i].kind == WB_LEN) {
        if (w.b[i].lo > 0x7FFFFFFFLL || (w.b[i].hi != LLONG_MAX && w.b[i].hi > 0x7FFFFFFFLL)) { mosaic_msg(sx, "sets: line %d: length too large\n", line); return -2; }
        if (w.b[i].lo > LMIN) LMIN = (int)w.b[i].lo;
        if (w.b[i].hi != LLONG_MAX) { if (w.b[i].hi < 1) empty = 1; else if (LMAX <= 0 || w.b[i].hi < LMAX) LMAX = (int)w.b[i].hi; }     /* several bounds: the tightest (len <= 0: the condition itself) */
    }
    sx->filt_gen = st->wx ? !filt_pure((const XN *)st->wx) || empty : 0;
    return 0;
}
