/* mosaic_free.h - the deep release of everything the reader built (mosaic_free -> mosaic_release). The structures are full of shared pointers (a clone of an expression node shares its
 * children, the lists of replacements are held by the set and by the steps...), so every pointer goes through a set of the pointers already freed: it is freed ONCE, whoever reaches it first.
 * Everything here runs at the end of the life of a context only; nothing is used after it. */

typedef struct { void **k; size_t n, cap; } PtrSet;
/* 1 if p was not in the set (and now is) */
static int ps_new(PtrSet *s, const void *p) {
    if (!p) return 0;
    if (s->n * 2 >= s->cap) {
        size_t nc = s->cap ? s->cap * 2 : 1024; void **nk = (void **)calloc(nc, sizeof(void *)); if (!nk) return 0;     /* out of memory while releasing: leak rather than risk a double free */
        for (size_t i = 0; i < s->cap; i++) if (s->k[i]) { size_t h = ((uintptr_t)s->k[i] >> 4) * 0x9E3779B97F4A7C15ULL; h &= nc - 1; while (nk[h]) h = (h + 1) & (nc - 1); nk[h] = s->k[i]; }
        free(s->k); s->k = nk; s->cap = nc;
    }
    size_t h = (((uintptr_t)p >> 4) * 0x9E3779B97F4A7C15ULL) & (s->cap - 1);
    while (s->k[h]) { if (s->k[h] == p) return 0; h = (h + 1) & (s->cap - 1); }
    s->k[h] = (void *)p; s->n++; return 1;
}
static void rel_free(PtrSet *s, const void *p) { if (p && ps_new(s, p)) free((void *)p); }
static void rel_strs(PtrSet *s, char **v, int n) { if (!v) return; for (int i = 0; i < n; i++) rel_free(s, v[i]); rel_free(s, v); }

/* the expression nodes and the aggregates are all in the registries of the context (pe_new, pe_clone, pe_agg_new): freed here, whatever tree they were in. Clones share the payloads (lists, keys,
 * regular expressions, strings) of the node they were copied from: each payload is freed once. */
static void rel_nodes(PtrSet *s, MosaicCtx *sx) {
    for (size_t i = 0; i < sx->ag_n; i++) {
        PeAgg *a = (PeAgg *)sx->ag_all[i];
        rel_free(s, a->tv); rel_free(s, a->tf); rel_free(s, a->pt);
        for (int d = 0; d <= PE_MAXM; d++) rel_free(s, a->reach[d]);
        rel_free(s, a->strans); rel_free(s, a->sacc); rel_free(s, a->sokd); rel_free(s, a->ckey); rel_free(s, a->dixT); rel_free(s, a->availd);
        free(a);
    }
    for (size_t i = 0; i < sx->xn_n; i++) {
        XN *n = (XN *)sx->xn_all[i];
        rel_free(s, n->list); rel_free(s, n->key); rel_free(s, n->set); rel_free(s, n->ix);
        if (n->rx && ps_new(s, n->rx)) rx_free((RxProg *)n->rx);
        rel_free(s, n->str);
        if (n->slist && ps_new(s, n->slist)) { for (int k = 0; k < n->nslist; k++) rel_free(s, n->slist[k]); free(n->slist); }
        free(n);
    }
    free(sx->xn_all); free(sx->ag_all); sx->xn_all = NULL; sx->ag_all = NULL; sx->xn_n = sx->ag_n = 0;
}
static void rel_plan(PtrSet *s, PePlan *P) {
    if (!P) return;
    for (int i = 0; i < P->m; i++) rel_free(s, P->allow[i]);
    rel_free(s, P->jrank); for (int j = 0; j < P->njc; j++) rel_free(s, P->jsuf[j]);
    if (P->chain) { for (int c = 0; c < P->nchain; c++) { rel_free(s, P->chain[c].key); for (int p = 0; p < P->m; p++) rel_free(s, P->chain[c].ks[p]); } rel_free(s, P->chain); }
    rel_free(s, P);
}
static void rel_pick(PtrSet *s, PePick *E) {
    rel_strs(s, E->ssimple, E->nsimple); rel_strs(s, E->sat, E->nat);
}
static void rel_pool(PtrSet *s, PePool *D) {
    for (int a = 0; a < D->na; a++) for (int v = 0; v < D->at[a].nv; v++) rel_free(s, D->at[a].val[v]);
    rel_free(s, D->tpl);
    for (int t = 0; t < D->nt; t++) rel_free(s, D->name0[t]);
    for (int g = 0; g < D->ntog; g++) rel_free(s, D->tog[g]);
    rel_free(s, D->tog);
    for (int e = 0; e < D->next; e++) rel_free(s, D->ext[e].name);
}

static void rel_replacelist(PtrSet *s, ReplaceList *L) {
    if (!L || !ps_new(s, L)) return;
    for (int r = 0; r < L->n; r++) { rel_free(s, L->from[r]); rel_free(s, L->to[r]); }
    rel_free(s, L->from); rel_free(s, L->to); rel_free(s, L->flen); free(L);
}
static void rel_stepfns(PtrSet *s, StepFns *x) {
    if (!x || !ps_new(s, x)) return;
    rel_free(s, x->chref); rel_free(s, x->insset); rel_free(s, x->one.text); for (int k = 0; k < LX_N; k++) rel_free(s, x->lxn[k]); rel_free(s, x->wu); rel_free(s, x->chset);
    if (x->one.op == MOSAIC_RS_REPLACE) rel_replacelist(s, (ReplaceList *)x->one.code);
    free(x);
}
static void rel_partop(PtrSet *s, PartOp *o) {
    if (!o || !ps_new(s, o)) return;
    rel_free(s, o->cls); rel_free(s, o->lo); rel_free(s, o->hi); rel_free(s, o->all); free(o);
}
/* a chain of steps (Step): the functions, the tables of replace and the extract/drop operations of every step */
static void rel_steps(PtrSet *s, Step *p) {
    while (p) {
        Step *nx = (Step *)p->next;
        rel_replacelist(s, (ReplaceList *)p->rl);
        for (int k = 0; k < p->npops; k++) rel_partop(s, (PartOp *)p->pops[k]);
        rel_free(s, (void *)p->pops); rel_stepfns(s, (StepFns *)p->fns);
        rel_free(s, p); p = nx;
    }
}

static void rel_comb(PtrSet *s, CombSpec *c) {
    if (!c || !ps_new(s, c)) return;
    for (int k = 0; k < c->nit; k++) { CItem *it = &c->it[k]; rel_free(s, it->lit); rel_free(s, it->tok); rel_free(s, it->txt); rel_strs(s, it->inl, it->ninl); }
    for (int k = 0; k < c->nsl + c->ntl; k++) { SepLine *l = k < c->nsl ? &c->sl[k] : &c->tl[k - c->nsl]; rel_strs(s, l->v, l->n); rel_free(s, l->name); }
    rel_free(s, c->sl); rel_free(s, c->tl);
    rel_free(s, c->it); rel_strs(s, c->sep, c->nsep); rel_strs(s, c->tail, c->ntail); rel_free(s, c->wu); rel_strs(s, c->atsep, c->natsep); rel_free(s, c->atu); rel_free(s, c->atx); rel_stepfns(s, c->wstep); rel_stepfns(s, c->wcols); rel_stepfns(s, c->wmix); free(c);
}
static void rel_partdef(PtrSet *s, PartDef *d) {
    if (!d || !ps_new(s, d)) return;
    for (int c = 0; c < d->ncls; c++) rel_free(s, d->name[c]);                       /* (the conditions of the classes are nodes of the context) */
    rel_free(s, d->name); rel_free(s, d->cx); rel_free(s, d->sep); rel_strs(s, d->tok, d->ntok); rel_free(s, d->ix); free(d);
}
/* Frees everything the context owns and zeroes it (it can be used again after mosaic_init). */
static void mosaic_release(MosaicCtx *sx) {
    PtrSet S = { NULL, 0, 0 }, *s = &S;
    free(sx->msgbuf.s); sx->msgbuf.s = NULL; sx->msgbuf.n = sx->msgbuf.cap = 0;
    free(sx->pd_entry); free(sx->pd_dir); sx->pd_entry = sx->pd_dir = NULL;
    free(sx->saved_plan); sx->saved_plan = NULL; free(sx->sets_text); sx->sets_text = NULL; free(sx->only_set); sx->only_set = NULL; free(sx->lw_ord); free(sx->lw_name); rel_comb(s, sx->lw_cs); sx->lw_ord = NULL; sx->lw_name = NULL; sx->lw_cs = NULL; sx->nlw = 0; free(sx->opt_renders); free(sx->opt_default_renders); sx->opt_renders = sx->opt_default_renders = NULL; rn_free(sx); free(BASE_DIR); BASE_DIR = NULL; free(sx->shown); sx->shown = NULL;
    /* the picks: plans, units, extractions and pools */
    for (int p = 0; p < PE_NP; p++) rel_plan(s, PE_PLANS[p]);
    for (int p = 0; p < sx->pe_ndropped; p++) rel_plan(s, sx->pe_dropped[p]);
    rel_free(s, sx->pe_dropped);
    rel_free(s, PE_PLANS); rel_free(s, PE_UNITS);
    for (int e = 0; e < PE_NPICKS; e++) rel_pick(s, &PE_PICKS[e]);
    for (int d = 0; d < PE_NPOOLS; d++) rel_pool(s, &PE_POOLS[d]);
    rel_free(s, PE_POOLS);
    /* the conditions of where(...) */
    rel_free(s, FXW_D);
    rel_nodes(s, sx);
    /* a set generated on the fly by make_lazy: its source owns the list of its strings, and the strings lie in the arenas of the set (freed with the set, below) */
    for (int q = 0; q < NSRC; q++) if (SRC[q].owned && NARENAS && SRC[q].set >= 0 && SRC[q].set < NSETS && NARENAS[SRC[q].set]) { rel_free(s, SRC[q].seeds); SRC[q].seeds = NULL; SRC[q].nseeds = 0; SRC[q].owned = 0; }
    /* the sets, one by one: elements, names, functions, composites, partitions */
    for (int i = 0; i < NSETS; i++) {
        if (SET && SET[i]) { if (NARENAS && NARENAS[i]) { for (int b = 0; b < NARENAS[i]; b++) rel_free(s, ARENAS[i][b]); rel_free(s, ARENAS[i]); } else for (int k = 0; k < NEL[i]; k++) rel_free(s, SET[i][k]); rel_free(s, SET[i]); }
        else if (NARENAS && NARENAS[i]) { for (int b = 0; b < NARENAS[i]; b++) rel_free(s, ARENAS[i][b]); rel_free(s, ARENAS[i]); }
        if (COPIES) rel_free(s, COPIES[i]);
        if (TRACE_IN && TRACE_IN[i]) { for (int k = 0; k < NEL[i]; k++) rel_free(s, TRACE_IN[i][k]); rel_free(s, TRACE_IN[i]); rel_free(s, TRACE_K[i]); }
        if (SETNAME) rel_free(s, SETNAME[i]);
        if (HEADER_TEXT) rel_free(s, HEADER_TEXT[i]);
        if (PICK_NAME) rel_free(s, PICK_NAME[i]);
        if (STEPS) rel_steps(s, STEPS[i]);
        if (COMPOSITE) rel_comb(s, COMPOSITE[i]);
        if (PART_LISTS) rel_free(s, PART_LISTS[i]);
        if (PART_DEF) rel_partdef(s, PART_DEF[i]);
    }
    pk_free(sx);
    rel_free(s, COPIES); rel_free(s, NCOPIES); rel_free(s, SET); rel_free(s, TRACE_IN); rel_free(s, TRACE_K); rel_free(s, NEL); rel_free(s, SET_CAP); rel_free(s, ARENAS); rel_free(s, NARENAS); rel_free(s, SETNAME); rel_free(s, HEADER_TEXT); rel_free(s, PICK_NAME); rel_free(s, REQUIRED);
    rel_free(s, STEPS); rel_free(s, PART_LISTS); rel_free(s, NPART_LISTS); rel_free(s, PART_DEF); rel_free(s, COMPOSITE);
    rel_free(s, PARENT_COMPOSITE); rel_free(s, EXPDONE); rel_free(s, CBSTATE); rel_free(s, READY); rel_free(s, USER_OFF); rel_free(s, HEADER_LINE); rel_free(s, OFF);
    rel_free(s, UNION_GROUP); rel_free(s, ISFLOATING); rel_free(s, MERGED_INTO); rel_free(s, BACKBONE); rel_free(s, FLOATING);
    /* separators and tails (index 0 is a literal), the lazy composite, the streamed set */
    if (SEPS) for (int k = 0; k < NSEPS; k++) rel_free(s, SEPS[k]);
    if (TAILS) for (int k = 0; k < NTAILS; k++) rel_free(s, TAILS[k]);
    rel_strs(s, sx->aat, sx->naat); rel_free(s, sx->acut); sx->aat = NULL; sx->acut = NULL; sx->naat = sx->nacut = 0;
    rel_free(s, SEPS); rel_free(s, TAILS);
    rel_free(s, LZ.lay); rel_free(s, LZ.narr); rel_free(s, LZ.cum);
    for (int q = 0; q < NSRC; q++) if (SRC[q].owned) { for (long long k = 0; k < SRC[q].nseeds; k++) rel_free(s, SRC[q].seeds[k]); rel_free(s, SRC[q].seeds); }     /* the lists that belong to a source */
    rel_free(s, SRC);
    rel_free(s, sx->txf);
    /* what the parsing left in the context */
    if (UNION_WHERE) for (int i = 0; i < NSETS; i++) rel_stepfns(s, UNION_WHERE[i]);
    rel_free(s, UNION_WHERE); rel_free(s, sx->gocc); UNION_WHERE = NULL; sx->gocc = NULL; sx->ngocc = 0;
    for (int k = 0; k < sx->npkw; k++) for (StepFns *x = (StepFns *)sx->pkw[k], *nx; x; x = nx) { nx = (StepFns *)x->wnext; rel_stepfns(s, x); }
    rel_free(s, sx->pkw); sx->pkw = NULL; sx->npkw = 0; for (int k = 0; k < sx->nlab; k++) rel_free(s, sx->lab[k]); rel_free(s, sx->lab); sx->lab = NULL; sx->nlab = 0; rel_free(s, sx->cite); sx->cite = NULL; sx->ncite = 0; for (size_t i = 0; i < sx->nmix.cap; i++) free((char *)sx->nmix.k[i]); pkh_free(&sx->nmix);
    rel_free(s, sx->fu); sx->fu = NULL; sx->nfu = 0; if (sx->filt_x) { rel_stepfns(s, (StepFns *)sx->filt_x); sx->filt_x = NULL; } sx->filt_n = NULL; sx->filt_gen = 0;
    for (int c = 0; c < sx->nfpc; c++) rel_free(s, sx->fpc[c].sets);
    rel_free(s, sx->fpc); sx->fpc = NULL; sx->nfpc = 0;
    for (int k = 0; k < sx->nlines; k++) { ast_free(sx->lines[k].t); free(sx->lines[k].t); }       /* the trees of the lines */
    rel_free(s, sx->lines); sx->lines = NULL; sx->nlines = 0;
    { MosaicCompPlan *P = &sx->cplan; rel_free(s, P->dir[0]); rel_free(s, P->dir[1]); rel_free(s, P->seplen); rel_free(s, P->taillen); rel_free(s, P->fw); rel_free(s, P->nok); rel_free(s, P->cseps); rel_free(s, P->cat); rel_free(s, P->cmask); comb_prune_done(P->pr); P->pr = NULL;
      if (P->elen) { for (int i = 0; i < P->nelen; i++) rel_free(s, P->elen[i]); } rel_free(s, P->elen); }
    if (TEXT_INDEX && TEXT_SPEC && SPATH) for (int i = 0; i < NSETS; i++) { tx_free(TEXT_INDEX[i]); tx_spec_free(TEXT_SPEC[i]); rel_free(s, SPATH[i]); }
    rel_free(s, TEXT_INDEX); rel_free(s, TEXT_SPEC); rel_free(s, SPATH); rel_free(s, TEXT_POSITIONAL);
    free(S.k);
    exp_ctx_wipe(&GEXP); exp_ctx_wipe(&PE_COLL);
    sys_mutex_destroy(&sx->msg_lock);
    memset(sx, 0, sizeof *sx);
}
