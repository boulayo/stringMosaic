/* mosaic_composite.h - the COMPOSITE sets (cross, permute, union): the concatenations of the elements of other sets, built in memory (with the where lines
 * checked on every prefix) or generated on the fly from an index when they do not fit; a union read part after part; the ingredients of a composite. */

/* ---- COMPOSITE SETS (cross, permute, union) ----------------------------------------------------------------------------------------------------------------------------------------------
 * The elements of a composite set (cross/permute) are the concatenations of one element of each component (already expanded with its functions), with a separator: none, or
 * one of sep(...), THE SAME between all the joints of the concatenation (for different separators joint by joint, interleave optional components: cross(a, s?, b, s?, c)); the functions
 * of the header are then applied to the whole concatenations (separators too). A component can be optional (NAME?), written again (NAME, NAME?: from one to two times), a set in braces
 * or floating. The components cited by name are ingredients: they leave the main combinations (as if they were 'off') and are used only inside the composite. */
/* ---- THE SHAPES AND THE TEMPLATES of a cross, in memory and on the fly. A shape is the number of copies of each component (from its minimum to its maximum, the first component
 * varies slowest), a template one arrangement of the pieces of a shape: their order, the separator of each joint, the tail. In memory every template gives its concatenations (comb_rec);
 * a composite generated ON THE FLY (too big for the memory cap) is not materialized: its k-th element is rebuilt from k, a mixed-radix number of the shape, the template and the
 * element of each piece (lz_seed). It works like a streamed set: the functions of the header are applied element by element.
 * THE SEPARATORS OF A LAYOUT of the 'sep ... at' lines on n pieces (the rule of the picks): how many plain ones (*ns: the 'sep' lines, the same between all the joints without
 * 'at'; 0 for none when no joint takes one), and the arrangements: each plain separator (or none) with each separator of 'at'; none when the 'sep' lines give none */
static uint64_t comb_seps(const CombSpec *cs, int n, unsigned __int128 lay, int *ns) {
    int at = n < 2 || (n < 128 && lay == ((unsigned __int128)1 << n) - 2);       /* every joint takes the separator of 'at' (or there is none) */
    *ns = !cs->sepexact || !cs->nsep || at ? 0 : cs->nsep;
    return cs->sepexact && !cs->nsep && !at ? 0 : (uint64_t)(*ns ? *ns : 1) * (lay ? (uint64_t)cs->natsep : 1);         /* (sep {} gives no joint) */
}
/* the shapes of the cross, the layouts of its 'sep ... at' lines for every number of pieces n (64 each) and the arrangements of the separators of n pieces (of all its layouts) */
static void comb_ix_init(MosaicCtx *sx, CombIx *ix, const CombSpec *cs) {
    memset(ix, 0, sizeof *ix); ix->cs = cs; ix->nsh = 1;
    for (int k = 0; k < cs->nit; k++) { ix->mp += cs->it[k].hi; ix->nsh *= cs->it[k].hi - cs->it[k].lo + 1; }
    ix->lay = (unsigned __int128 *)xmalloc(sizeof(unsigned __int128) * 64 * ((size_t)ix->mp + 1));
    ix->narr = (uint64_t *)xcalloc((size_t)ix->mp + 1, sizeof(uint64_t)); ix->cum = (uint64_t *)xcalloc((size_t)ix->nsh + 1, sizeof(uint64_t));
    for (int n = 0; n <= ix->mp; n++) {
        unsigned __int128 *lay = ix->lay + (size_t)n * 64;
        for (int l = 0, nl = sep_layouts((XN *const *)cs->atx, cs->ncut, FXW_D, n, lay, 64), ns; l < nl; l++) ix->narr[n] += comb_seps(cs, n, lay[l], &ns);
    }
}
static void comb_ix_free(CombIx *ix) { free(ix->lay); free(ix->narr); free(ix->cum); }
static void comb_gen_init(CombGen *g, const CombIx *ix) {                                         /* the work arrays of a shape and of a template */
    memset(g, 0, sizeof *g); g->ix = ix; g->cs = ix->cs; size_t n = (size_t)ix->mp + (size_t)ix->cs->nit + 1;
    g->cp = (int *)xcalloc(n, sizeof(int)); g->bs = (int *)xcalloc(n, sizeof(int)); g->ps = (int *)xcalloc(n, sizeof(int)); g->bfl = (unsigned char *)xcalloc(n, 2); g->used = g->bfl + n;
    g->bl = (const char **)xcalloc(n, sizeof(char *)); g->pl = (const char **)xcalloc(n, sizeof(char *));
}
static void comb_gen_free(CombGen *g) { free(g->cp); free(g->bs); free(g->ps); free(g->bfl); free((void *)g->bl); free((void *)g->pl); }
/* the shape sh: the copies of each component (cp), its pieces in the written order (bs, bl, bfl: npc pieces, nf of them floating), the concatenations of each of its templates (pe:
 * the product of the sizes of the sets) and the number of its templates (none when its where on n fails; a shape without pieces is the empty concatenation, with its tails, as in the
 * candidate) */
static long double comb_shape(MosaicCtx *sx, CombGen *g, long sh) {
    const CombSpec *cs = g->cs; g->npc = g->nf = 0; g->pe = 1;
    for (int k = cs->nit - 1; k >= 0; k--) { long r = cs->it[k].hi - cs->it[k].lo + 1; g->cp[k] = cs->it[k].lo + (int)(sh % r); sh /= r; }
    for (int k = 0; k < cs->nit; k++) for (int c = 0; c < g->cp[k]; c++) {
        const CItem *it = &cs->it[k]; g->bs[g->npc] = it->set; g->bl[g->npc] = it->lit; g->bfl[g->npc++] = it->fl != 0; g->nf += it->fl != 0; g->pe *= it->set >= 0 ? NEL[it->set] : 1;
    }
    long double t = comb_nok(sx, (const XN *)cs->wn, g->npc) ? (long double)(cs->dir == 2 && g->npc - g->nf > 1 ? 2 : 1) * g->ix->narr[g->npc] * (cs->ntail ? cs->ntail : !cs->tailexact) : 0;    /* the directions, the separators, the tails */
    for (int k = 1; k <= g->nf; k++) t *= g->npc - g->nf + k;                                     /* the orders: (n+f)!/n! with n fixed pieces and f floating */
    return t;
}
/* the template tp of the shape, tp = ((direction x orders + order) x arrangements + arrangement) x tails + tail: the pieces in their order (ps, pl), the separators (sidx: the plain one, -1
 * none; amask: the joints that take asep, the separator of 'at'), the tail. The fixed pieces go in the written order (with directions both, then in the reverse one), the floating ones
 * in every position and every order among themselves: at each position the next fixed piece first, then each floating one still to place */
static void comb_tpl(CombGen *g, uint64_t tp) {
    const CombSpec *cs = g->cs; int n = g->npc, rf = n - g->nf, rv = g->nf, nt = cs->ntail ? cs->ntail : 1;
    g->tail = cs->ntail ? cs->tail[tp % (uint64_t)nt] : NULL; tp /= (uint64_t)nt;
    uint64_t a = tp % g->ix->narr[n]; tp /= g->ix->narr[n];
    for (const unsigned __int128 *lay = g->ix->lay + (size_t)n * 64; ; lay++) {                    /* the arrangement: a layout, a plain separator, a separator of 'at' */
        int ns; uint64_t c = comb_seps(cs, n, *lay, &ns), na = c / (uint64_t)(ns ? ns : 1);
        if (a < c) { g->amask = (uint64_t)*lay; g->sidx = ns ? (int)(a / na) : -1; g->asep = *lay ? cs->atsep[a % na] : NULL; break; }
        a -= c;
    }
    uint64_t no = 1, o; for (int k = 1; k <= rv; k++) no *= (uint64_t)(rf + k);                  /* no: the orders of the pieces still to place, (rf+rv)!/rf! */
    o = tp % no; int rev = tp >= no, f = rev ? n - 1 : 0;
    memset(g->used, 0, (size_t)n);
    for (int pos = 0; pos < n; pos++) {
        uint64_t c = no / (uint64_t)(rf + rv); int q = 0;                                          /* the orders after a floating piece (rf times as many after the fixed one) */
        if (!rv || o < c * (uint64_t)rf) { while (g->bfl[f]) f += rev ? -1 : 1; q = f; f += rev ? -1 : 1; no = c * (uint64_t)rf; rf--; }   /* the next fixed piece */
        else { o -= c * (uint64_t)rf; uint64_t j = o / c; o -= j * c; while (!g->bfl[q] || g->used[q] || j-- > 0) q++; g->used[q] = 1; no = c; rv--; }   /* the j-th floating piece still to place */
        g->ps[pos] = g->bs[q]; g->pl[pos] = g->bl[q];
    }
}
/* every template of the cross, shape after shape: fn(g, u) for each (a shape without concatenations is skipped) */
static void comb_each(MosaicCtx *sx, CombGen *g, void (*fn)(CombGen *, void *), void *u) {
    for (long sh = 0; sh < g->ix->nsh; sh++) { long double nt = comb_shape(sx, g, sh); for (uint64_t t = 0; g->pe && t < nt; t++) { comb_tpl(g, t); fn(g, u); } }
}
/* the k-th element of the on-the-fly composite, in a buffer of the caller: the shape that holds it (cum), its template, then a digit in base NEL for each piece (the last one varies
 * fastest). The shape and the template stay in z for the next elements (k0 .. k1 - 1: the stream reads them one after the other) */
static const char *lz_seed(MosaicCtx *sx, const StreamSrc *S, uint64_t k, LzCtx *z) {
    if (S->gen == SRC_TEXT) return tx_elem(S->txi, k, z);                                          /* text(...): see mosaic_text.h */
    CombGen *g = &z->g;
    if (!g->ix) comb_gen_init(g, &LZ);
    if (k < z->k0 || k >= z->k1) {
        long lo = 0, hi = LZ.nsh - 1;
        while (lo < hi) { long mid = lo + (hi - lo + 1) / 2; if (LZ.cum[mid] <= k) lo = mid; else hi = mid - 1; }
        if (!z->k1 || lo != z->sh) comb_shape(sx, g, z->sh = lo);                                 /* (another shape) */
        uint64_t pe = (uint64_t)g->pe, t = (k - LZ.cum[lo]) / pe;
        comb_tpl(g, t); z->k0 = LZ.cum[lo] + t * pe; z->k1 = z->k0 + pe;
    }
    int n = g->npc; uint64_t r = k - z->k0;
    if (n + 1 > z->icap) { z->icap = n * 2 + 16; z->idx = (int *)xrealloc(z->idx, sizeof(int) * (size_t)z->icap); }
    for (int q = n - 1; q >= 0; q--) { int j = g->ps[q]; if (j >= 0) { uint64_t m = (uint64_t)NEL[j]; z->idx[q] = (int)(r % m); r /= m; } else z->idx[q] = 0; }
    const char *sep = g->sidx >= 0 ? g->cs->sep[g->sidx] : NULL; size_t m = 0;
    for (int q = 0; q <= n; q++) {                                                                 /* the pieces with the separator of each joint, then the tail (without a separator) */
        int j = q < n ? g->ps[q] : -1; const char *pc = j >= 0 ? SET[j][z->idx[q]] : q < n ? g->pl[q] : g->tail ? g->tail : ""; size_t pl = strlen(pc);
        const char *js = q == n || !q ? NULL : q < 64 && ((g->amask >> q) & 1u) ? g->asep : sep; size_t sl = js ? strlen(js) : 0;
        if (m + sl + pl + 1 > z->cap) { z->cap = (m + sl + pl + 1) * 2 + 64; z->buf = (char *)xrealloc(z->buf, z->cap); }
        if (js) { memcpy(z->buf + m, js, sl); m += sl; }
        memcpy(z->buf + m, pc, pl); m += pl;
    }
    z->buf[m] = 0;
    if (g->cs->wcols) {                                                                            /* a condition on columns (those of a walk: filt_colspec): NULL = this concatenation does not pass */
        if (!z->cv) z->cv = (const char **)xcalloc((size_t)NSETS + 2, sizeof(char *));
        for (int c = 0; c < g->cs->nit; c++) if (g->cs->it[c].set >= 0) z->cv[2 + g->cs->it[c].set] = "";     /* (an optional component that is absent) */
        for (int q = 0; q < n; q++) { int j = g->ps[q]; if (j >= 0) z->cv[2 + j] = SET[j][z->idx[q]]; }
        z->cv[0] = n > 1 && sep ? sep : ""; z->cv[1] = g->tail ? g->tail : "";
        if (!fx_where_cols(sx, g->cs->wcols, z->buf, z->cv)) return NULL;
    }
    return z->buf;
}
/* the seed k of the source S: from its list, or rebuilt from the index (composite, text) */
static inline const char *src_seed(MosaicCtx *sx, const StreamSrc *S, long long k, LzCtx *z) { return S->gen ? lz_seed(sx, S, (uint64_t)k, z) : S->seeds[k]; }
static void lz_ctx_free(LzCtx *z) { free(z->buf); free(z->idx); free(z->tc); free(z->cv); comb_gen_free(&z->g); memset(z, 0, sizeof *z); }
/* ---- A CROSS IN MEMORY is composed as the candidate is (mosaic_compose.h: one engine). While it is built the plan of the candidate in the context is the cross's (cm_state_swap),
 * and its concatenations go into the set (an element that comes again is kept once). The columns of its conditions are those of a walk (filt_colspec) ---- */
#define CM_STATE(X) X(int *, backbone) X(int, mbk) X(int *, floating) X(int, nfloating) X(const char **, seps) X(int, nseps) X(const char **, tails) X(int, ntails) \
    X(char **, aat) X(int, naat) X(void **, acut) X(int, nacut) X(int, nosep) X(int, lmin) X(int, lmax) X(void *, filt_x) X(void *, filt_n) X(int, filt_gen) \
    X(FiltPc *, fpc) X(int, nfpc) X(int, streamset) X(int, cfn) X(CombSpec *, lw_cs) X(int *, required) X(MosaicCompPlan, cplan)
#define CM_FIELD(t, f) t f;
typedef struct { CM_STATE(CM_FIELD) } CmState;
#undef CM_FIELD
static void cm_state_swap(MosaicCtx *sx, CmState *s) {
#define CM_SWAP(t, f) { t v = sx->f; sx->f = s->f; s->f = v; }
    CM_STATE(CM_SWAP)
#undef CM_SWAP
}
/* the columns of the conditions of the cross, from its components (k) to those of a walk (2 + the set of k; 0 and 1: sep and tail), once its sets are known. Each node once */
static void comb_walkcols(XN *n, const CombSpec *cs, XN ***seen, int *ns, int *cap) {
    if (!n) return;
    for (int i = 0; i < *ns; i++) if ((*seen)[i] == n) return;
    if (*ns == *cap) { *cap = *cap ? 2 * *cap : 64; *seen = (XN **)xrealloc(*seen, sizeof(XN *) * (size_t)*cap); }
    (*seen)[(*ns)++] = n;
    if (n->who >= PE_COLW) { int k = n->who - PE_COLW; n->who = PE_COLW + (cs->colsep && k >= cs->colsep - 1 ? k - cs->colsep + 1 : 2 + cs->it[k].set); }
    comb_walkcols(n->a, cs, seen, ns, cap); comb_walkcols(n->b, cs, seen, ns, cap); comb_walkcols(n->c, cs, seen, ns, cap);
}
/* a hidden set with the n elements el (off: only the cross being built uses it) */
static int comb_hidden(MosaicCtx *sx, char *const *el, int n) {
    int h = new_set_slot(sx, "<inline>"); OFF[h] = 1; SetIdx ix; si_init(sx, &ix, h);
    for (int e = 0; e < n; e++) si_add(sx, &ix, h, el[e], 0);
    si_free(&ix); return h;
}
typedef struct { ExpCtx *ctx; MosaicComposer *k; double cap, work, maxbytes; int over; } CombRun;     /* a build; cap > 0: a try that stops after cap steps or beyond maxbytes */
static void comb_work(CombRun *r) { if (r->cap && (++r->work > r->cap || (double)r->ctx->bytes > r->maxbytes)) { r->over = 1; mosaic_composer_stop(r->k); } }
static void comb_add(void *u, const char *s, int len) { CombRun *r = (CombRun *)u; exp_add_pf(r->ctx, s, (size_t)len); comb_work(r); }
static void comb_skip(void *u, uint64_t n) { (void)n; comb_work((CombRun *)u); }
/* the concatenations of the cross x into ctx: its components are the pieces (x?: optional, floating(x) and permute: floating; a set required in one piece and optional in another:
 * a hidden copy for the optional one; a text: a hidden set), its lines those of the candidate (sep, tail, directions, sep ... at, where). With a where line that reads a column and
 * the text after the functions (wmix) its functions are applied here, to each concatenation, as those of the candidate: the elements are then final. 1 = the try stopped */
static int comb_compose(MosaicCtx *sx, int x, const CombSpec *cs, ExpCtx *ctx, double cap) {
    int np = 0; for (int k = 0; k < cs->nit; k++) np += cs->it[k].hi;
    int *slot = (int *)xmalloc(sizeof(int) * (size_t)(3 * np + 2)), *orig = slot + np + 1, *hid = orig + np + 1, nh = 0, n = 0; unsigned char *req = (unsigned char *)xmalloc((size_t)(2 * np + 2)), *fl = req + np + 1;
    for (int k = 0; k < cs->nit; k++) for (int r = 0; r < cs->it[k].hi; r++, n++) {
        const CItem *it = &cs->it[k]; int j = it->set;
        if (j < 0) { char *one[1] = { it->lit }; j = hid[nh++] = comb_hidden(sx, one, 1); }      /* (comb_resolve: a set in braces with more elements already is one) */
        orig[n] = slot[n] = j; req[n] = r < it->lo; fl[n] = it->fl || cs->perm;
        for (int b = 0; b < n; b++) if (orig[b] == j && req[b] != req[n]) {                          /* required in one piece, optional in another: a copy for this one */
            int c = -1; for (int q = 0; q < n && c < 0; q++) if (orig[q] == j && req[q] == req[n] && slot[q] != j) c = slot[q];
            slot[n] = c >= 0 ? c : (hid[nh++] = comb_hidden(sx, SET[j], NEL[j])); break;
        }
    }
    CmState p; memset(&p, 0, sizeof p); const char *none[1] = { "" };
    p.backbone = (int *)xmalloc(sizeof(int) * (size_t)(np + 1)); p.floating = (int *)xmalloc(sizeof(int) * (size_t)(np + 1));
    p.required = (int *)xmalloc(sizeof(int) * (size_t)NSETS); memcpy(p.required, REQUIRED, sizeof(int) * (size_t)NSETS);
    for (int q = 0; q < n; q++) { if (fl[q]) p.floating[p.nfloating++] = slot[q]; else p.backbone[p.mbk++] = slot[q]; p.required[slot[q]] = req[q]; }
    p.seps = cs->nsep ? (const char **)cs->sep : none; p.nseps = cs->nsep ? cs->nsep : 1; p.nosep = cs->sepexact && !cs->nsep;
    p.tails = cs->ntail ? (const char **)cs->tail : none; p.ntails = cs->ntail ? cs->ntail : !cs->tailexact;
    p.aat = cs->atsep; p.naat = cs->natsep; p.acut = cs->atx; p.nacut = cs->ncut; p.filt_n = cs->wn; p.streamset = -1; p.lw_cs = (CombSpec *)cs;
    const Step *f0 = STEPS[x]; const StepFns *front = f0 && f0->fns && f0->fns->wx && fns_only_where(f0->fns) && !f0->rl && !f0->npops ? f0->fns : NULL;   /* where(...) right after the cross: it cuts the prefixes too */
    Step s0; memset(&s0, 0, sizeof s0); s0.fns = cs->wstep; s0.next = STEPS[x];
    if (cs->wmix) { p.cfn = x + 1; if (cs->wstep) STEPS[x] = &s0; }                                   /* the functions here, after the where lines on the concatenation */
    else { p.filt_x = (void *)(cs->wstep ? cs->wstep : front); p.filt_gen = p.filt_x != NULL; }
    for (int m = 0; m < 2; m++) if (m ? cs->wmix != NULL : cs->wcols != NULL) {                       /* the conditions on the columns: as those of the candidate on its pieces */
        XN **c = NULL; int nc = 0, cc = 0, w = NSETS + 2; comb_conj((XN *)(m ? cs->wmix : cs->wcols)->wx, &c, &nc, &cc); p.fpc = (FiltPc *)xrealloc(p.fpc, sizeof(FiltPc) * (size_t)(p.nfpc + nc + 1));
        unsigned char *u = (unsigned char *)xmalloc((size_t)w);
        for (int q = 0; q < nc; q++) {
            FiltPc *f = &p.fpc[p.nfpc++]; memset(f, 0, sizeof *f); f->x = c[q]; f->sets = (int *)xmalloc(sizeof(int) * (size_t)w); memset(u, 0, (size_t)w); comb_cols(c[q], u, &f->whole);
            for (int i = 0; i < w; i++) if (u[i]) f->sets[f->nsets++] = i;
        }
        free(u); free(c);
    }
    cm_state_swap(sx, &p); cm_plan(sx, 1);
    CombRun r = { ctx, NULL, cap, 0, RAM_BUDGET ? (double)ram_room(sx) / 2.0 : 4e9, 0 };
    r.k = mosaic_composer_new(sx, comb_add, cap ? comb_skip : NULL, &r, 0);
    cm_all_cells(r.k);                                                                               /* (the units of work are for the threads of the candidate: here one walk, cut from its first piece) */
    mosaic_composer_free(r.k); cm_plan_free(&sx->cplan); cm_state_swap(sx, &p); STEPS[x] = (Step *)s0.next;
    for (int q = 0; q < p.nfpc; q++) free(p.fpc[q].sets);
    free(p.fpc); free(p.backbone); free(p.floating); free(p.required);
    for (int q = 0; q < nh; q++) set_clear(sx, hid[q]);                                               /* (their elements are in the concatenations now) */
    free(slot); free(req); return r.over;
}
/* a union whose parts do not fit in the memory limit can be read part after part, each part generated on the fly from its elements, as a 'file' set. It must be a piece
 * of the candidates (not an ingredient, not floating), without 'distinct' and idx, the only streamed set; its parts are plain sets that no other set uses (set_user), or
 * unions written in parentheses made the same way. tree[]: the unions, leaf[]: the plain parts (each once). 1 = it can. */
static int union_tree(MosaicCtx *sx, int u, int *tree, int *nt, int *leaf, int *nl, int cap, int depth) {
    const CombSpec *cs = COMPOSITE[u];
    if (cs->nodup || (cs->wstep && cs->wstep->widx) || depth > 6 || *nt >= cap) return 0;
    tree[(*nt)++] = u;
    for (int k = 0; k < cs->nit; k++) {
        int j = cs->it[k].set; if (j < 0) continue;
        if (UNION_GROUP[j] >= 0 || EXPDONE[j]) return 0;
        if (COMPOSITE[j] && COMPOSITE[j]->uni && SETNAME[j][0] == '<') { if (!union_tree(sx, j, tree, nt, leaf, nl, cap, depth + 1)) return 0; continue; }
        if (COMPOSITE[j] || IS_STREAMSPEC(j) || PICK_NAME[j]) return 0;
        if (!int_in(leaf, *nl, j)) { if (*nl >= cap) return 0; leaf[(*nl)++] = j; }
    }
    return 1;
}
static int union_lazy_ok(MosaicCtx *sx, int x, int *leaf, int *nl, int *tree, int *ntp, int cap) {
    *nl = 0; int nt = 0; *ntp = 0;
    if (!RAM_BUDGET || PLAN_FORCE == PLAN_ALL_RAM || STREAM_ACTIVE || ISFLOATING[x] || PARENT_COMPOSITE[x] || OFF[x]) return 0;
    if (!union_tree(sx, x, tree, &nt, leaf, nl, cap, 0)) return 0;
    *ntp = nt;
    for (int k = 0; k < *nl; k++) if (set_user(sx, leaf[k], tree, nt)) return 0;                    /* the parts belong to this union only */
    return 1;
}
/* builds the parts of the union in memory as usual, but an overflow does not end the program: 1 = something does not fit (everything is put back: the plain parts get their
 * elements as written, the unions inside are emptied), 0 = built (the union itself is then joined by comb_finish), -2 = error */
static int union_trial(MosaicCtx *sx, int x, const int *leaf, int nl, const int *tree, int nt) {
    char ***keep = (char ***)xcalloc((size_t)nl + 1, sizeof(char **)); int *kn = (int *)xcalloc((size_t)nl + 1, sizeof(int));
    uint64_t used0 = RAM_USED; int rc = 0;
    for (int k = 0; k < nl; k++) { int j = leaf[k]; kn[k] = NEL[j]; keep[k] = (char **)xmalloc(sizeof(char *) * (size_t)(NEL[j] + 1)); for (int e = 0; e < NEL[j]; e++) keep[k][e] = xstrdup(SET[j][e]); }
    sx->lazy_try = 1; sx->lazy_over = 0;
    const CombSpec *cs = COMPOSITE[x];
    for (int k = 0; k < cs->nit && !rc && !sx->lazy_over; k++) {
        int j = cs->it[k].set; if (j < 0) continue;
        if (COMPOSITE[j]) { if (CBSTATE[j] == BUILD_TODO) rc = comb_finish(sx, j); } else expand_warn(sx, j);
    }
    sx->lazy_try = 0;
    int over = sx->lazy_over || (!rc && RAM_USED - used0 > ram_room(sx));                          /* the parts fit, the union (a second copy of them) does not */
    for (int k = 0; k < nl; k++) {
        int j = leaf[k];
        if (over) {                                                                                  /* back to the elements as written */
            set_clear(sx, j); set_reserve(sx, j, kn[k]); for (int e = 0; e < kn[k]; e++) set_push(sx, j, keep[k][e]);
            EXPDONE[j] = BUILD_TODO;
        } else for (int e = 0; e < kn[k]; e++) free(keep[k][e]);
        free(keep[k]);
    }
    if (over) {
        for (int q = 1; q < nt; q++) { int j = tree[q]; set_clear(sx, j); EXPDONE[j] = BUILD_TODO; CBSTATE[j] = BUILD_TODO; }
        RAM_USED = used0;
    }
    free(keep); free(kn);
    return rc ? rc : over;
}
static int set_unused(MosaicCtx *sx, int x) { for (int g = 0; g < 64 && x >= 0; g++) { if (!OFF[x]) return 0; if (!PARENT_COMPOSITE[x]) return 1; x = PARENT_COMPOSITE[x] - 1; } return 0; }   /* off, and so is every set that uses it */
/* THE COMPONENTS of the composite i, once: their names become sets (a set in braces with more elements is a hidden slot, off), which do not enter the candidates on their own.
 * comb_prepare resolves all of them; a composite built before (cited by a condition or by a pool) resolves its own. 0 or -2 after the message */
static int comb_resolve(MosaicCtx *sx, int i) {
    CombSpec *cs = COMPOSITE[i];
    for (int k = 0; k < cs->nit; k++) {
        CItem *it = &cs->it[k]; if (it->lit || it->set >= 0) continue;
        if (it->inl) {
            int hs = new_set_slot(sx, "<inline>"); OFF[hs] = 1;
            { SetIdx ix; si_init(sx, &ix, hs); for (int e = 0; e < it->ninl; e++) si_add(sx, &ix, hs, it->inl[e], 0); si_free(&ix); }
            it->set = hs; continue;
        }
        int j = set_find(sx, it->tok);                                                              /* (a set called a? is written [a?]: a? is a, optional) */
        if (j < 0) {
            mosaic_msg(sx, "sets: line %d: '%s': there is no set named \"%s\"\n", cs->lineno, set_lbl(sx, i), it->tok); return -2;
        }
        if (file_use(sx, j)) return -2;
        if (IS_STREAMED(j)) { mosaic_msg(sx, "sets: line %d: '%s': '%s' %s and cannot be a component\n", cs->lineno, set_lbl(sx, i), set_lbl(sx, j), streamed_why(sx, j)); return -2; }
        it->set = j; if (j != i) { OFF[j] = 1; if (!PARENT_COMPOSITE[j]) PARENT_COMPOSITE[j] = i + 1; }
    }
    return 0;
}
/* the concatenations of g (in its arena) are the elements of the composite x: the set takes the arena as it is (one copy, lying together in memory); then the functions of
 * the header are applied to them */
static int comb_built(MosaicCtx *sx, int x, ExpCtx *c, CombIx *ix, const char *what) {
    exp_flush(c); RAM_USED += c->bytes + 49ull * (uint64_t)c->n; set_take_arena(sx, x, c);
    exp_ctx_free(c); comb_ix_free(ix);
    if (NEL[x] == 0 && !REQUIRED[x]) mosaic_msg(sx, "WARNING: '%s' (cross/permute) produced no concatenation%s\n"
                                                    "  it is as if the set were not there\n", set_lbl(sx, x), what);
    expand_warn(sx, x); CBSTATE[x] = BUILD_DONE; return 0;
}
static int comb_finish(MosaicCtx *sx, int x) {                                                       /* CBSTATE[x] in progress: met again = a cycle */
    CBSTATE[x] = BUILD_IN_PROGRESS; CombSpec *cs = COMPOSITE[x];
    if (comb_resolve(sx, x)) return -2;
    fx_srefs_where(sx, cs->wstep, x); fx_srefs_where(sx, cs->wcols, x);
    int leaf[64], nl = 0, tree[64], nt = 0, tr = 0;                                               /* (union_tree stops at 64 of each) */
    if (cs->uni && union_lazy_ok(sx, x, leaf, &nl, tree, &nt, 64) && ((PLAN_FORCE == PLAN_LAZY_SET && PLAN_FORCE_SET == x) || (tr = union_trial(sx, x, leaf, nl, tree, nt)) != 0)) {
        if (tr < 0) return -2;
        if (!PLAN_FORCE) { char b[32]; mosaic_msg(sx, "note: '%s' (union): its parts do not fit in the memory limit of %s:\n"
                                                       "  read part after part, each one generated on the fly\n", set_lbl(sx, x), mb_str(RAM_BUDGET, b)); }
        for (int q = 0; q < nt; q++) fx_resolve_change(sx, tree[q]);                                   /* change/insert(K, NAME) on a union written in parentheses (the stream applies them too) */
        for (int k = 0; k < nl; k++) { fx_resolve_change(sx, leaf[k]); expand_idx_filter(sx, leaf[k]); EXPDONE[leaf[k]] = BUILD_RAW_PART; }   /* the elements as written (a where with idx is on them: the stream applies the functions) */
        if (union_to_group(sx, x, cs)) return -2;
        STREAM_GROUP = x; EXPDONE[x] = BUILD_TODO; CBSTATE[x] = BUILD_DONE; return 0;
    }
    for (int k = 0; k < cs->nit; k++) {
        int j = cs->it[k].set; if (j < 0) continue;
        if (COMPOSITE[j]) {
            if (CBSTATE[j] == BUILD_IN_PROGRESS) { mosaic_msg(sx, "sets: line %d: " MSG_SELF "\n", cs->lineno, set_lbl(sx, x)); return -2; }
            if (CBSTATE[j] == BUILD_TODO && comb_finish(sx, j)) return -2;
        } else expand_warn(sx, j);                                                                   /* the component is expanded with its functions BEFORE being concatenated */
    }
    if (cs->uni) {                                                                                   /* a union b: the variants of a, then those of b; an element that comes again is a copy (it counts for the pools) */
        NEL[x] = 0; SetIdx ix; si_init(sx, &ix, x);
        for (int k = 0; k < cs->nit; k++) {
            const CItem *it = &cs->it[k];
            if (it->fl || it->lo != 1 || it->hi != 1) { si_free(&ix); mosaic_msg(sx, "sets: line %d: '%s': the sets of a union are written once each, without floating, '?' or repetitions\n", cs->lineno, set_lbl(sx, x)); return -2; }
            int j = it->set; int n = j >= 0 ? NEL[j] : (it->lit ? 1 : 0);
            for (int e = 0; e < n; e++) {
                const char *v = j >= 0 ? SET[j][e] : it->lit; int copies = cs->nodup ? 1 : 1 + (j >= 0 && COPIES[j] && e < NCOPIES[j] ? COPIES[j][e] : 0);
                if (cs->wstep && !fx_where_ok(sx, cs->wstep, v)) continue;                         /* the 'where' lines under the union */
                if (si_add(sx, &ix, x, v, 0)) { sx->si_dup = NEL[x]; copies--; }
                for (int c = 0; c < copies; c++) set_dup(sx, x);
                RAM_USED += strlen(v) + 49;
            }
        }
        si_free(&ix);
        for (int k = 0; k < cs->nit; k++) {                                                          /* the parts written in parentheses are used only here: their copy is no longer needed */
            int j = cs->it[k].set, refs = 0; if (j < 0 || SETNAME[j][0] != '<' || PARENT_COMPOSITE[j] != x + 1 || IS_STREAMED(j) || !SET[j]) continue;
            for (int i = 0; i < NSETS; i++) if (COMPOSITE[i]) for (int q = 0; q < COMPOSITE[i]->nit; q++) refs += COMPOSITE[i]->it[q].set == j;
            if (refs != 1) continue;
            uint64_t by = 0; for (int e = 0; e < NEL[j]; e++) by += strlen(SET[j][e]) + 49;
            set_clear(sx, j); RAM_USED -= by < RAM_USED ? by : RAM_USED;
        }
        expand_warn(sx, x); CBSTATE[x] = BUILD_DONE; return 0;
    }
    double shapes = 1;
    for (int k = 0; k < cs->nit; k++) shapes *= (double)(cs->it[k].hi - cs->it[k].lo + 1);
    if (shapes > 1e6) { mosaic_msg(sx, "sets: line %d: '%s': too many different shapes (%.3g combinations of repetitions)\n", cs->lineno, set_lbl(sx, x), shapes); return -2; }
    CombIx ix; comb_ix_init(sx, &ix, cs);
    CombGen g; comb_gen_init(&g, &ix);
    double *ml = (double *)xcalloc((size_t)NSETS + 1, sizeof(double)), tot = 0, bytes = 0, models = 0, ntpl = 0; int ovf = 0;      /* ml[j] = the mean length of the elements of set j */
    for (int k = 0; k < cs->nit; k++) { int j = cs->it[k].set; if (j >= 0 && !ml[j] && NEL[j] > 0) { double s = 0; for (int e = 0; e < NEL[j]; e++) s += (double)strlen(SET[j][e]); ml[j] = s / NEL[j]; } }
    for (long sh = 0; sh < ix.nsh; sh++) {                                                           /* the estimate (the concatenations of each shape, their memory, the templates) and the elements before each shape */
        long double t = comb_shape(sx, &g, sh), c = t * g.pe; double sl = 0;
        for (int q = 0; q < g.npc; q++) sl += g.bs[q] < 0 ? (double)strlen(g.bl[q]) : ml[g.bs[q]];
        tot += (double)c; bytes += (double)c * (sl + 49.0); models += (double)t; ntpl += g.pe ? (double)t : 0;
        ovf |= c > (long double)(INT64_MAX - ix.cum[sh]); ix.cum[sh + 1] = ovf ? ix.cum[sh] : ix.cum[sh] + (uint64_t)c;
    }
    free(ml); comb_gen_free(&g);
    XN **seen = NULL; int nsn = 0, cap = 0;                                                         /* the columns of a walk (its sets are known now) */
    if (cs->wcols) comb_walkcols((XN *)cs->wcols->wx, cs, &seen, &nsn, &cap);
    if (cs->wmix) { comb_walkcols((XN *)cs->wmix->wx, cs, &seen, &nsn, &cap); fx_resolve_change(sx, x); }    /* (its functions are applied while it is composed) */
    free(seen);
    size_t arena = bytes < 65536.0 ? 65536 : bytes > (double)EXP_LINE_ARENA ? EXP_LINE_ARENA : (size_t)bytes;   /* the set keeps the arena: sized on the estimate (a small composite does not hold 16 MB) */
    int too_big = (RAM_BUDGET && !PLAN_FORCE && bytes > (double)ram_room(sx)) || tot > 2e9, forced = PLAN_FORCE == PLAN_LAZY_SET && PLAN_FORCE_SET == x;
    const StepFns *wh = cs->wstep ? cs->wstep : STEPS[x] && STEPS[x]->fns && fns_only_where(STEPS[x]->fns) ? STEPS[x]->fns : NULL; CombPrune tb;
    int cut = wh && comb_prune_bounds(&tb, (const XN *)wh->wx, 1, NULL);                             /* its where cuts the prefixes: the estimate says little about the set */
    if (too_big && !forced && cut) {                                                                 /* too big as a whole, but its where cuts the prefixes: a try, which stops when it would not fit */
        ExpCtx *c = exp_ctx_new_arena(arena); if (!c) oom();
        exp_reset(c); if (!comb_compose(sx, x, cs, c, 5e7)) { if (cs->wmix) EXPDONE[x] = BUILD_DONE; return comb_built(sx, x, c, &ix, " that passes its where(...)"); }
        exp_ctx_free(c);
    }
    int lazy_ok = !STREAM_ACTIVE && !ISFLOATING[x] && !OFF[x] && UNION_GROUP[x] < 0 && !PARENT_COMPOSITE[x] && !PICK_NAME[x] && (PLAN_FORCE != PLAN_LAZY_SET || PLAN_FORCE_SET == x)
                  && !cs->wmix;       /* as for the other on-the-fly sets: in the backbone, not an ingredient, only one; not with its functions applied while it is composed */
    if (forced && lazy_ok) too_big = 1;                                                                                   /* the saved state said: this set on the fly */
    if (too_big && lazy_ok && !(PLAN_FORCE == PLAN_ALL_RAM)) {
        if (models > 2e7) { mosaic_msg(sx, "sets: line %d: '%s' (cross/permute): too many different shapes (%.3g among orders, repetitions and separators)\n"
                                           "  even to generate them on the fly\n", cs->lineno, set_lbl(sx, x), models); comb_ix_free(&ix); return -2; }
        if (ovf) { mosaic_msg(sx, "sets: line %d: '%s' (cross/permute): too many concatenations even to generate them on the fly (over 9e18)\n", cs->lineno, set_lbl(sx, x)); comb_ix_free(&ix); return -2; }
        if (!ix.cum[ix.nsh]) {
            comb_ix_free(&ix);
            mosaic_msg(sx, "WARNING: '%s' (cross/permute) produced no concatenation\n"
                            "  it is as if the set were not there\n", set_lbl(sx, x));
            CBSTATE[x] = BUILD_DONE; return 0;
        }
        LZ = ix;                                                                                     /* the shapes and the elements before each one: the index of the elements */
        if (!PLAN_FORCE) { char a[32], b[32]; mosaic_msg(sx, "note: '%s' (cross/permute): about %.3g concatenations (~%s in memory against a limit of %s):\n"
                                                              "  not built, generated on the fly (templates: %.0f)\n", set_lbl(sx, x), tot, mb_str((uint64_t)bytes, a), mb_str(RAM_BUDGET, b), ntpl); }
        { StreamSrc *S = stream_single(sx, x, SRC_COMPOSITE, 1); S->nseeds = (long long)LZ.cum[LZ.nsh]; }
        fx_resolve_change(sx, x);
        CBSTATE[x] = BUILD_DONE; return 0;
    }
    if (too_big) {
        mosaic_msg_tag(sx, MOSAIC_LEVEL_ERROR, MOSAIC_MSG_MEMORY_LIMIT);
        if (tot > 2e9 || !(RAM_BUDGET && !PLAN_FORCE && bytes > (double)ram_room(sx))) { mosaic_msg(sx, "sets: line %d: '%s' (cross/permute) would give about %.3g concatenations: too many to fit in memory", cs->lineno, set_lbl(sx, x), tot); }
        else { char a[32], b[32], d[32]; mosaic_msg(sx, "sets: line %d: '%s' (cross/permute) would give about %.3g concatenations\n"
                                                         "  (~%s in memory) but the memory limit is %s (%s already used)", cs->lineno, set_lbl(sx, x), tot, mb_str((uint64_t)bytes, a), mb_str(RAM_BUDGET, b), mb_str(RAM_USED, d)); }
        mosaic_msg(sx, ";\n"
                        "  it cannot be generated on the fly (%s).\n",
                PLAN_FORCE == PLAN_ALL_RAM ? "the saved memory plan says 'all in RAM'" : (STREAM_ACTIVE ? "another set is already streamed or generated on the fly" : (PARENT_COMPOSITE[x] ? "it is an ingredient of another set" : (ISFLOATING[x] ? "it is floating" : (UNION_GROUP[x] >= 0 ? "it is a part of a union read part after part" : "it is off or it is a pick")))));
        comb_ix_free(&ix); return -2;
    }
    if (tot > 5e7) mosaic_msg(sx, "WARNING: '%s' (cross/permute) generates about %.3g concatenations\n"
                                   "  (the header functions then multiply them): it may take a lot of memory and time\n", set_lbl(sx, x), tot);
    ExpCtx *c = exp_ctx_new_arena(arena); if (!c) oom();
    exp_reset(c); if (!cut) exp_reserve(c, tot < 3e7 ? (long)tot : 30000000L);                    /* (the first exp_reset starts the generation of the hash); tables sized once (tot is an estimate: beyond 30 M they grow as usual) */
    comb_compose(sx, x, cs, c, 0); if (cs->wmix) EXPDONE[x] = BUILD_DONE;                           /* (its elements are final) */
    return comb_built(sx, x, c, &ix, wh || cs->wcols || cs->wmix ? " that passes its where(...)" : "");
}
static int comb_prepare(MosaicCtx *sx) {
    int any = 0; for (int i = 0; i < NSETS; i++) if (COMPOSITE[i]) any = 1;
    if (!any) return 0;
    for (int i = 0, n = NSETS; i < n; i++) if (COMPOSITE[i] && !USER_OFF[i] && comb_resolve(sx, i)) return -2;   /* (a switched-off composite is as if it were not there: its components stay normal sets) */
    if (check_ingredients(sx)) return -2;                                                            /* before building anything: the roles on the ingredients can already be seen */
    for (int pass = 0; pass < 2; pass++)                                                             /* the sets that are not ingredients first (a union decides for its parts); one nobody uses is not built */
        for (int i = 0; i < NSETS; i++) if (COMPOSITE[i] && CBSTATE[i] == BUILD_TODO && (pass || !PARENT_COMPOSITE[i]) && !set_unused(sx, i) && comb_finish(sx, i)) return -2;
    return 0;
}
/* expands all the referenced sets (backbone + floating). 0 or -2. */
