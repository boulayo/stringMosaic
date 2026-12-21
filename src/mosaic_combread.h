/* mosaic_combread.h - THE LINES UNDER A COMPOSITE (cross, permute, union) and the where lines of the candidate, which are read as those of a cross: compiled at the end
 * of the file, when every set is known (set_ready, load_sets). */
/* ---- the lines under a cross(...) / permute(...) header (read by body_line): the same 'where' and 'sep' of the pick-sets ---------------------------------------------------------------
 *     [s] cross(word, year)
 *       where len <= 12            the strings that pass, after the functions of the header (all the lines hold)
 *       sep {"", "-"}              exactly these separators, the same at all the joints (without 'sep' lines: no separator)
 *       sep {/} at pos == 1        this separator at the joints where the condition holds (pos = pieces before the joint, n = pieces in all) */
/* a union written in parentheses inside another one (<N>, named only there): its parts join the group too, with its 'where' and functions as a stage of their own */
static int union_nested(MosaicCtx *sx, int j) {
    if (j < 0 || !COMPOSITE[j] || !COMPOSITE[j]->uni || COMPOSITE[j]->nodup || SETNAME[j][0] != '<') return 0;
    int refs = 0; for (int i = 0; i < NSETS; i++) if (COMPOSITE[i]) for (int k = 0; k < COMPOSITE[i]->nit; k++) if (COMPOSITE[i]->it[k].tok && !strcmp(COMPOSITE[i]->it[k].tok, SETNAME[j])) refs++;
    return refs == 1;
}
/* the union u becomes a UNION_GROUP read one part after the other (the stream): UNION_GROUP[part] = the leading union, GPARENT[part] = the union that contains it. Every part keeps its own
 * functions; the 'where' (UNION_WHERE) and the functions of each union above it apply to every piece afterwards (they are per element: (a union b) f = (a f) union (b f)).
 * The parts that are lists in braces become hidden sets. 0 or -2. */
static int union_to_group_in(MosaicCtx *sx, int u, CombSpec *cs, int lead, int depth, const int *chain, int nchain) {
    if (cs->nodup) return hc_err(sx, HEADER_LINE[u], "'%s': 'distinct' needs the whole union in memory, but it is read part after part", set_lbl(sx, u));
    if (depth > 6) return hc_err(sx, HEADER_LINE[u], "'%s': too many unions one inside the other to read them part after part", set_lbl(sx, u));
    if (cs->wstep && cs->wstep->widx) return hc_err(sx, cs->wline, "'%s': idx (the place of an element) needs the whole union in memory", set_lbl(sx, u));
    fx_srefs_where(sx, cs->wstep, u);                                                          /* the sets it cites */
    UNION_WHERE[u] = cs->wstep; cs->wstep = NULL;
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
        if (j < 0) return hc_err(sx, HEADER_LINE[u], "'%s': there is no set named \"%s\"", set_lbl(sx, u), it->tok);
        if (UNION_GROUP[j] >= 0 && UNION_GROUP[j] != lead) return hc_err(sx, HEADER_LINE[u], "'%s': the set '%s' is already in another union read part after part", set_lbl(sx, u), set_lbl(sx, j));
        UNION_GROUP[j] = lead; ISFLOATING[j] = ISFLOATING[lead]; REQUIRED[j] = REQUIRED[lead]; OFF[j] = 0; PARENT_COMPOSITE[j] = 0;
        if (union_nested(sx, j)) { if (union_to_group_in(sx, j, COMPOSITE[j], lead, depth + 1, ch, nchain + 1)) return -2; continue; }
        sx->gocc = (GOcc *)xrealloc(sx->gocc, sizeof(GOcc) * (size_t)(sx->ngocc + 1)); GOcc *o = &sx->gocc[sx->ngocc++]; memset(o, 0, sizeof *o); o->set = j;
        for (int q = 0; q <= nchain && q < 8; q++) o->sset[o->nstage++] = ch[q];                        /* the 'where' and the functions of each are picked up in merge_groups */
    }
    UNION_GROUP[u] = lead; if (u == lead) REQUIRED[u] = 1;
    for (int k = 0; k < cs->nit; k++) { free(cs->it[k].lit); free(cs->it[k].tok); free(cs->it[k].txt); hc_items_free(cs->it[k].inl, cs->it[k].ninl); }
    free(cs->it); free(cs->wu); free(cs); COMPOSITE[u] = NULL;
    return 0;
}
static int union_to_group(MosaicCtx *sx, int u, CombSpec *cs) { return union_to_group_in(sx, u, cs, u, 0, NULL, 0); }
/* under cross(...) the name of a component is its column (who = PE_COLW + k), and so is the name of a set of the candidate (the piece it gave to the string): the columns a
 * condition reads, in used[], and whether it reads the whole text */
static void comb_cols(const XN *n, unsigned char *used, int *whole) {
    if (!n) return;
    if (n->kind == X_SPROP || n->kind == X_SPRED || n->kind == X_TCOUNT || n->kind == X_STRIN || n->kind == X_NAME) { if (n->who < PE_COLW) *whole = 1; else used[n->who - PE_COLW] = 1; }
    comb_cols(n->a, used, whole); comb_cols(n->b, used, whole); comb_cols(n->c, used, whole);
}
/* the columns of cs: its components, and sep and tail where they are words of its conditions (colsep) */
static int comb_ncols(const CombSpec *cs) { return cs->colsep && cs->colsep + 1 > cs->nit ? cs->colsep + 1 : cs->nit; }
/* the name of column k of cs, for a message */
static const char *comb_colname(const CombSpec *cs, int k) { return cs->colsep && k == cs->colsep - 1 ? "sep" : cs->colsep && k == cs->colsep ? "tail" : cs->it[k].tok ? cs->it[k].tok : "?"; }
static void comb_conj(XN *n, XN ***v, int *nv, int *cap) {                 /* the parts joined by 'and' at the top */
    if (n->kind == X_AND) { comb_conj(n->a, v, nv, cap); comb_conj(n->b, v, nv, cap); return; }
    if (*nv == *cap) { *cap = *cap ? *cap * 2 : 8; *v = (XN **)xrealloc(*v, sizeof(XN *) * (size_t)*cap); }
    (*v)[(*nv)++] = n;
}
/* n in the where of a cross is the number of its components present in the concatenation, of the pieces present in the candidate: its conjuncts are taken out of the
 * where st into *wn (the concatenation or the candidate is left out as soon as its pieces are chosen). They can use only n and numbers. 0, or -2 after the message */
static int nx_uses_n(const XN *x) { return x && ((x->kind == X_CTX && x->num == CV_N) || nx_uses_n(x->a) || nx_uses_n(x->b) || nx_uses_n(x->c)); }
static int nx_only_n(const XN *x) {
    if (!x) return 1;
    if (x->kind == X_CTX) return x->num == CV_N;
    if (x->kind != X_NUM && x->kind != X_CMP && x->kind != X_INL && x->kind != X_AND && x->kind != X_OR && x->kind != X_NOT && x->kind != X_IF && x->kind != X_NEG
        && (x->kind < X_ADD || x->kind > X_MOD) && (x->kind < X_POW || x->kind > X_SQRT)) return 0;
    return nx_only_n(x->a) && nx_only_n(x->b) && nx_only_n(x->c);
}
static XN *xn_and(MosaicCtx *sx, XN *a, XN *b) { return a && b ? pe_bin(sx, X_AND, T_B, a, b) : a ? a : b; }     /* a and b (NULL: none) */
static int comb_nsplit(MosaicCtx *sx, StepFns *st, void **wn, int line, const char *who) {
    if (!st || !nx_uses_n((const XN *)st->wx)) return 0;
    XN **c = NULL, *rest = NULL, *cn = NULL; int nc = 0, cap = 0; comb_conj((XN *)st->wx, &c, &nc, &cap);
    for (int q = 0; q < nc; q++) {
        XN **to = !nx_uses_n(c[q]) ? &rest : nx_only_n(c[q]) ? &cn : NULL;
        if (!to) { free(c); return hc_err(sx, line, "'%s': a condition on n (the components present) can name nothing else", who); }
        *to = xn_and(sx, *to, c[q]);
    }
    free(c); st->wx = rest; *wn = cn; return 0;
}
static int comb_nok(MosaicCtx *sx, const XN *wn, int n) { SlotCtx z; memset(&z, 0, sizeof z); z.n = n; XEnv e = { FXW_D, 0, 0, 0, &z, &z, &z, "", NULL }; return !wn || pe_xobj(wn, &e) != 0; }   /* wn holds with n */
/* the conditions of a cross (or of the candidate) split by column, one rule for both: the conjuncts of the where of st that read some of the n columns go to v[0..return), each
 * with its columns in u[q * n + k]; the others stay in st->wx. A conjunct that also reads the whole text: with mix it goes to v too (the candidate checks it when it is
 * whole), otherwise -1, *bad = its first column (the caller says it) */
static int comb_split(MosaicCtx *sx, StepFns *st, int n, int mix, XN ***v, unsigned char **u, int *bad) {
    int nc = 0, cap = 0, nv = 0, w = 0; XN **c = NULL, *rest = NULL; *v = NULL; *u = (unsigned char *)xcalloc((size_t)n + 1, 1);
    comb_cols((const XN *)st->wx, *u, &w); if (!memchr(*u, 1, (size_t)n)) return 0;                /* (no column: the where stays as it is) */
    comb_conj((XN *)st->wx, &c, &nc, &cap); *v = (XN **)xmalloc(sizeof(XN *) * (size_t)nc); *u = (unsigned char *)xrealloc(*u, (size_t)nc * (size_t)n + 1);
    for (int q = 0; q < nc; q++) {
        unsigned char *r = *u + (size_t)nv * (size_t)n; memset(r, 0, (size_t)n); w = 0; comb_cols(c[q], r, &w); const unsigned char *k = (const unsigned char *)memchr(r, 1, (size_t)n);
        if (!k) rest = xn_and(sx, rest, c[q]);
        else if (w && !mix) { *bad = (int)(k - r); free(c); return -1; }
        else (*v)[nv++] = c[q];
    }
    free(c); st->wx = rest; return nv;
}
/* THE WHERE OF A CROSS WITH FUNCTIONS, where its pieces are not at hand: a where(...) after a function of the header or before those of the candidate, the where
 * lines after them. Each where of the chain *at (a step that is a where and nothing else) of the cross i (-1: the candidate; cs: its columns) names the columns as the where
 * lines do; its conjuncts on n and on the columns alone give the same answer at any moment: they join st, which the pieces check; those that read the text stay in the step
 * (none: it goes). In the step of the where lines of a cross (lines) a conjunct that reads a column and the text goes into cs->wmix: the cross is then composed with its
 * functions, as the candidate with its own, and checks it after them (comb_compose). 0, or -2 after the message (such a conjunct in a where(...)) */
static int comb_apart(MosaicCtx *sx, Step **at, int i, CombSpec *cs, StepFns *st, const Step *lines) {
    for (Step *s; (s = *at); at = *at == s ? (Step **)&s->next : at) {
        StepFns *w = (StepFns *)s->fns; int line, bad = 0, nv, mix = s == lines, nc = comb_ncols(cs); void *wn = NULL; XN **v = NULL; unsigned char *c = NULL;
        if (!w || !fns_only_where(w) || s->rl || s->npops) continue;
        if (bd_where(sx, w, w->wu, w->nwu, 0, i, cs) || comb_nsplit(sx, w, &wn, line = w->wu->t->line, set_lbl(sx, i))) return -2;      /* (the conditions on n) */
        if ((nv = comb_split(sx, w, nc, mix, &v, &c, &bad)) < 0) { free(v); free(c); return hc_err(sx, line, "'%s': with functions in the header, a condition that names "
            "the column '%s' cannot also talk about the whole text", set_lbl(sx, i), comb_colname(cs, bad)); }
        for (int q = 0, wh; q < nv; q++) {
            wh = 0; comb_cols(v[q], c + (size_t)q * (size_t)nc, &wh);
            if (wh) { if (!cs->wmix) cs->wmix = (StepFns *)xcalloc(1, sizeof(StepFns)); cs->wmix->wx = xn_and(sx, (XN *)cs->wmix->wx, v[q]); }
            else st->wx = xn_and(sx, (XN *)st->wx, v[q]);
        }
        st->wx = xn_and(sx, (XN *)st->wx, (XN *)wn); free(v); free(c);
        if (!w->wx) { *at = (Step *)s->next; s->next = NULL; steps_free(s); }
    }
    return 0;
}
/* the conditions on one column are moved onto that component: a hidden copy of it with that 'where' takes its place in the cross, so its elements are filtered once, before the
 * concatenations (nothing useless is built, also on the fly). What talks about the whole text stays under the cross. 0 or -2. */
static int comb_pushdown(MosaicCtx *sx, int i, CombSpec *cs) {
    StepFns *st = cs->wstep; XN **v = NULL, *wcol = NULL, *filt[64] = { 0 }; unsigned char *u = NULL; int bad = 0, nv, nc = comb_ncols(cs);
    if (!st || !st->wx || (nv = comb_split(sx, st, nc, 1, &v, &u, &bad)) == 0) { free(u); return 0; }
    if (cs->nit > 64) { free(v); free(u); return hc_err(sx, cs->wline, "'%s': columns are available with at most 64 components", set_lbl(sx, i)); }
    for (int q = 0; q < nv; q++) {
        unsigned char *r = u + (size_t)q * (size_t)nc; int k = (int)((unsigned char *)memchr(r, 1, (size_t)nc) - r), w = 0; comb_cols(v[q], r, &w);
        XN **to = w || k >= cs->nit || memchr(r + k + 1, 1, (size_t)(nc - k - 1)) ? &wcol : &filt[k];  /* two or more columns, sep, tail or the whole text too: checked on the concatenation */
        *to = xn_and(sx, *to, v[q]);
    }
    free(v); free(u);
    if (wcol) { StepFns *w = (StepFns *)xcalloc(1, sizeof *w); w->wx = wcol; cs->wcols = w; }
    if (!st->wx) { free(st); cs->wstep = NULL; }
    for (int k = 0; k < cs->nit && k < 64; k++) {
        if (!filt[k]) continue;
        if (!cs->it[k].lo) { StepFns t; memset(&t, 0, sizeof t); t.wx = filt[k]; const char *cv[64] = { 0 }; if (!fx_where_cols(sx, &t, "", cv)) cs->it[k].lo = 1; }   /* an optional column whose "" fails is never absent */
        char nm[32]; snprintf(nm, sizeof nm, "<%d>", ++sx->nanon);
        int h = new_set_slot(sx, nm); HEADER_LINE[h] = cs->wline; Sb lb = { NULL, 0, 0 }; sb_add(&lb, "%s where (a condition of '%s')", cs->it[k].tok, SETNAME[i]); HEADER_TEXT[h] = lb.s;
        CombSpec *hc = (CombSpec *)xcalloc(1, sizeof *hc); hc->uni = 1; hc->lineno = cs->lineno; hc->wline = cs->wline; hc->nit = 1;
        hc->it = (CItem *)xcalloc(1, sizeof(CItem)); hc->it[0].set = -1; hc->it[0].lo = hc->it[0].hi = 1; hc->it[0].tok = xstrdup(cs->it[k].tok);
        StepFns *w = (StepFns *)xcalloc(1, sizeof *w); w->wx = filt[k]; hc->wstep = w;
        COMPOSITE[h] = hc;
        free(cs->it[k].tok); cs->it[k].tok = xstrdup(nm);
    }
    return 0;
}
/* set i is a pool of a pick (named after 'from', or a part of a union that is): its 'where' lines talk about the attributes, the pick engine reads them */
static int comb_in_pool(MosaicCtx *sx, int i, int u, int depth) {
    if (u < 0 || depth > 8) return 0;
    if (u == i) return 1;
    if (COMPOSITE[u] && COMPOSITE[u]->uni && SETNAME[u][0] == '<') for (int k = 0; k < COMPOSITE[u]->nit; k++) if (COMPOSITE[u]->it[k].tok && comb_in_pool(sx, i, set_find(sx, COMPOSITE[u]->it[k].tok), depth + 1)) return 1;
    return 0;
}
static int comb_is_pool(MosaicCtx *sx, int i) {
    for (int k = 0; k < sx->npks; k++) if (sx->pks[k].from && comb_in_pool(sx, i, set_find(sx, sx->pks[k].from), 0)) return 1;
    return 0;
}
/* the 'sep' lines of the cross x, now that every set is known: the separators in the order of the lines, each once (an empty text "" is the joint without separator), and those
 * and the conditions of the 'sep ... at' lines (the cross switched off: only the separators written in the lines) */
static int comb_sep_resolve(MosaicCtx *sx, int x, CombSpec *cs) {
    int rc = 0, atl = 0, e[2][2] = { { 0, 0 }, { 0, 0 } };
    for (int i = 0; i < cs->nsl + cs->ntl && !rc; i++) {                                     /* the sep lines, then the tail lines (texts after the last piece, without a separator) */
        int tl = i >= cs->nsl; SepLine *s = tl ? &cs->tl[i - cs->nsl] : &cs->sl[i]; char **v = NULL, ***a = tl ? &cs->tail : &cs->sep; int n = 0, *na = tl ? &cs->ntail : &cs->nsep;
        if (!s->cond.n) *(tl ? &cs->tailexact : &cs->sepexact) = 1;
        if ((USER_OFF[x] && s->name) || (rc = sep_take(sx, x, tl ? "tail" : "sep", s, &v, &n, &cs->atsep, &cs->natsep, &atl, e))) continue;
        if (s->cond.n) ut_add(&cs->atu, &cs->ncut, s->cond);
        else for (int k = 0; k < n; k++) {
            int dup = 0; for (int f = 0; f < *na && !dup; f++) dup = !strcmp((*a)[f], v[k]);
            if (!dup) { *a = (char **)xrealloc(*a, sizeof(char *) * (size_t)(*na + 1)); (*a)[(*na)++] = v[k]; v[k] = NULL; }
        }
        hc_items_free(v, n);
    }
    if (!rc) sep_empty(sx, e);
    for (int i = 0; i < cs->nsl + cs->ntl; i++) sep_line_free(i < cs->nsl ? &cs->sl[i] : &cs->tl[i - cs->nsl]);
    free(cs->sl); free(cs->tl); cs->sl = cs->tl = NULL; cs->nsl = cs->ntl = 0; return rc;
}
/* the condition of the 'sep ... at' line c at the joint after the k-th of npc pieces */
static int comb_at(MosaicCtx *sx, const CombSpec *cs, int c, int k, int npc) { SlotCtx gc; memset(&gc, 0, sizeof gc); gc.pos = k; gc.rpos = npc - k; gc.n = npc; XEnv e = { FXW_D, 0, 0, 0, &gc, &gc, &gc, NULL, NULL }; return pe_xobj((const XN *)cs->atx[c], &e) != 0; }
/* THE LINES UNDER the composite i (set_ready): the separators of the 'sep' lines; the 'where' lines (a condition on one column moves onto it); the condition of 'sep ... at'.
 * 0 or -2 */
static int comb_clauses(MosaicCtx *sx, int i) {
    CombSpec *cs = COMPOSITE[i];
    if ((cs->nsl || cs->ntl) && comb_sep_resolve(sx, i, cs)) return -2;
    int pool = pk_cols(sx, i) && comb_is_pool(sx, i), fn = STEPS[i] && !cs->uni && !pool;          /* a pool with columns: the pick engine checks every object with them */
    if (!cs->uni && !pool) cs->colsep = cs->nit + 1;                                              /* sep and tail: the columns after the components, as in the candidate */
    if (cs->nwu || fn) {
        StepFns *st = (StepFns *)xcalloc(1, sizeof *st); cs->wstep = st; if (!cs->wline) cs->wline = HEADER_LINE[i];
        int nb = fn ? cs->nwu - cs->wfront : 0; Step **at = &STEPS[i], *lines = NULL; while (*at) at = (Step **)&(*at)->next;   /* with functions the where lines hold after them */
        if (nb) { Step *s = lines = *at = (Step *)xcalloc(1, sizeof *s); StepFns *w = (StepFns *)xcalloc(1, sizeof *w); s->fns = w; for (int k = cs->wfront; k < cs->nwu; k++) ut_add(&w->wu, &w->nwu, cs->wu[k]); }
        if (bd_where(sx, st, cs->wu, cs->nwu - nb, cs->wfront, i, cs->uni ? NULL : cs) || (fn && comb_apart(sx, &STEPS[i], i, cs, st, lines))) return -2;
        if (!cs->uni && !pool && comb_nsplit(sx, st, &cs->wn, cs->wline, set_lbl(sx, i))) return -2;
        if (pool && nx_uses_n((const XN *)st->wx)) return hc_err(sx, cs->wline, "'%s': n is not a column of the pool", set_lbl(sx, i));
        if (!st->wx) { free(st); cs->wstep = NULL; }                                            /* (only conditions on n) */
        else if (!cs->uni && !pool && comb_pushdown(sx, i, cs)) return -2;
    }
    if (!cs->ncut || cs->atx) return 0;
    int n0 = 0, np = 0; for (int k = 0; k < cs->nit; k++) { n0 += cs->it[k].lo; np += cs->it[k].hi; }       /* the joints are 63 bits; beyond them 'sep ... at' is an error, not nothing */
    cs->atx = (void **)xcalloc((size_t)cs->ncut, sizeof(void *));
    for (int c = 0; c < cs->ncut; c++) {
        if (!(cs->atx[c] = bd_cut_line(sx, NULL, &cs->atu[c]))) return -2;
        for (int n = n0 > 65 ? n0 : 65; n <= np; n++) for (int k = 64; k < n; k++) if (comb_at(sx, cs, c, k, n))
            return hc_err(sx, cs->atu[c].t->line, "'%s': 'sep ... at' holds at the joint after piece %d of %d: a cross puts the separator of 'at' only in its first 63 joints", set_lbl(sx, i), k, n);
    }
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
/* the where of the functions of the candidate (set_ready), as those of a cross: on its columns they join its lines in sx->filt_x (comb_apart) */
static int filt_chain(MosaicCtx *sx) {
    StepFns *st = (StepFns *)xcalloc(1, sizeof *st); CombSpec *fcs = filt_colspec(sx); int rc = comb_apart(sx, &STEPS[sx->cfn - 1], -1, fcs, st, NULL); filt_colspec_free(fcs);
    if (st->wx) sx->filt_x = st; else free(st);
    return rc;
}
static int filt_finish(MosaicCtx *sx) {
    StepFns *st = sx->filt_x ? (StepFns *)sx->filt_x : (StepFns *)xcalloc(1, sizeof *st), l; memset(&l, 0, sizeof l); sx->filt_x = st; int line = sx->nfu ? sx->fu[0].t->line : HEADER_LINE[sx->cfn - 1];
    CombSpec *fcs = filt_colspec(sx); int rc = bd_where(sx, &l, sx->fu, sx->nfu, 0, -1, fcs); filt_colspec_free(fcs); st->wx = xn_and(sx, (XN *)l.wx, (XN *)st->wx);
    if (rc || comb_nsplit(sx, st, &sx->filt_n, line, set_lbl(sx, -1))) return -2;
    XN **v; unsigned char *u; int bad = 0, nc = NSETS + 2, nv = comb_split(sx, st, nc, 1, &v, &u, &bad);     /* conditions on pieces: the conjuncts that name sets are kept apart (the composer checks them) */
    if (nv) sx->fpc = (FiltPc *)xcalloc((size_t)nv, sizeof(FiltPc));
    for (int q = 0; q < nv; q++) {
        FiltPc *f = &sx->fpc[sx->nfpc++]; f->x = v[q]; f->sets = (int *)xmalloc(sizeof(int) * (size_t)nc); comb_cols(v[q], u + (size_t)q * (size_t)nc, &f->whole);   /* (whole: it reads the whole text too) */
        for (int i = 0; i < nc; i++) if (u[(size_t)q * (size_t)nc + i]) f->sets[f->nsets++] = i;
    }
    free(v); free(u);
    WBounds w; wb_collect((const XN *)st->wx, &w); int empty = 0;                                 /* bounds that no length meets give no candidate, as under a cross */
    for (int i = 0; i < w.nb; i++) if (w.b[i].kind == WB_LEN) {
        if (w.b[i].lo > 0x7FFFFFFFLL || (w.b[i].hi != LLONG_MAX && w.b[i].hi > 0x7FFFFFFFLL)) { mosaic_msg(sx, "sets: line %d: length too large\n", line); return -2; }
        if (w.b[i].lo > LMIN) LMIN = (int)w.b[i].lo;
        if (w.b[i].hi != LLONG_MAX) { if (w.b[i].hi < 1) empty = 1; else if (LMAX <= 0 || w.b[i].hi < LMAX) LMAX = (int)w.b[i].hi; }     /* several bounds: the tightest (len <= 0: the condition itself) */
    }
    sx->filt_gen = st->wx ? !filt_pure((const XN *)st->wx) || empty : 0;
    return 0;
}
