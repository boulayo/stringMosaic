/* mosaic_pickplan.h - the plans of a pick: expressions specialised for a plan, aggregates, layouts, the pattern automaton, the order of the objects.
 * Part of the engine of the picks: stringmosaic.c includes it before mosaic_pickengine.h (see there), and it is not a header of its own. */

/* ---------------------------------------------------------------------------------------------------- plans */
static XN *pe_clone(MosaicCtx *sx, const XN *n) { XN *c = (XN *)pe_reg(xmalloc(sizeof *c), &sx->xn_all, &sx->xn_n, &sx->xn_cap); *c = *n; return c; }
/* specializes an expression for a plan: n and nseg become numbers and the constants are folded (same semantics as pe_xobj) */
#define PE_MAXSPEC 200000                                                        /* nodes of a rule after its specialisation for a plan (n and nseg folded, the constants reduced) */
static XN *pe_spec(MosaicCtx *sx, const XN *n, const PePlan *P) {
    if (++sx->pe_spec_nodes > PE_MAXSPEC) return pe_num_node(sx, 0);
    switch (n->kind) {
    case X_NUM: return pe_clone(sx, n);
    case X_CTX: if (n->who == 0 && n->num == CV_N) return pe_num_node(sx, P->m); if (n->who == 0 && n->num == CV_NSEG) return pe_num_node(sx, P->nseg); return pe_clone(sx, n);
    case X_ADD: case X_SUB: case X_MUL: case X_DIV: case X_MOD: case X_POW: case X_ABS: case X_SIGN: case X_SQRT: case X_GREATEST: case X_LEAST: {
        XN *a = pe_spec(sx, n->a, P), *b = n->b ? pe_spec(sx, n->b, P) : NULL;
        if (a->kind == X_NUM && (!b || b->kind == X_NUM)) return pe_num_node(sx, pe_arith(n->kind, a->num, b ? b->num : 0));
        XN *c = pe_clone(sx, n); c->a = a; c->b = b; return c;
    }
    case X_NEG: { XN *a = pe_spec(sx, n->a, P); if (a->kind == X_NUM) return pe_num_node(sx, -a->num); XN *c = pe_clone(sx, n); c->a = a; return c; }
    case X_CMP: {
        XN *a = pe_spec(sx, n->a, P), *b = pe_spec(sx, n->b, P);
        if (a->kind == X_NUM && b->kind == X_NUM) { long long x = a->num, y = b->num; int r; switch (n->op) { case OP_GE: r = x >= y; break; case OP_GT: r = x > y; break; case OP_LE: r = x <= y; break; case OP_LT: r = x < y; break; case OP_EQ: r = x == y; break; default: r = x != y; } return pe_num_node(sx, r); }
        XN *c = pe_clone(sx, n); c->a = a; c->b = b; return c;
    }
    case X_INL: {
        XN *a = pe_spec(sx, n->a, P);
        if (a->kind == X_NUM) { int in = 0; for (int i = 0; i < n->nlist; i++) if (n->list[i] == a->num) in = 1; return pe_num_node(sx, in); }
        XN *c = pe_clone(sx, n); c->a = a; return c;
    }
    case X_AND: { XN *a = pe_spec(sx, n->a, P); if (a->kind == X_NUM) return a->num ? pe_spec(sx, n->b, P) : pe_num_node(sx, 0);
                  XN *b = pe_spec(sx, n->b, P); if (b->kind == X_NUM) return b->num ? a : pe_num_node(sx, 0); XN *c = pe_clone(sx, n); c->a = a; c->b = b; return c; }
    case X_OR: { XN *a = pe_spec(sx, n->a, P); if (a->kind == X_NUM) return a->num ? pe_num_node(sx, 1) : pe_spec(sx, n->b, P);
                 XN *b = pe_spec(sx, n->b, P); if (b->kind == X_NUM) return b->num ? pe_num_node(sx, 1) : a; XN *c = pe_clone(sx, n); c->a = a; c->b = b; return c; }
    case X_NOT: { XN *a = pe_spec(sx, n->a, P); if (a->kind == X_NUM) return pe_num_node(sx, !a->num); XN *c = pe_clone(sx, n); c->a = a; return c; }
    case X_IF: { XN *a = pe_spec(sx, n->a, P); if (a->kind == X_NUM) return a->num ? pe_spec(sx, n->b, P) : pe_spec(sx, n->c, P);
                 XN *c = pe_clone(sx, n); c->a = a; c->b = pe_spec(sx, n->b, P); c->c = pe_spec(sx, n->c, P); return c; }
    default: return pe_clone(sx, n);                                                  /* X_AGG: the function is copied later, when it enters the plan (pe_register) */
    }
}
#define PE_MAXFLAT 4096                                                          /* simple conditions (the parts joined by 'and' at the top) per plan, including those absorbed into the allowed types */
static int pe_flatten_and(XN *n, XN **out, int *no) { if (n->kind == X_AND) return pe_flatten_and(n->a, out, no) || pe_flatten_and(n->b, out, no); if (*no >= PE_MAXFLAT) return -1; out[(*no)++] = n; return 0; }
static int pe_inv_op(int op) { switch (op) { case OP_GE: return OP_LT; case OP_GT: return OP_LE; case OP_LE: return OP_GT; case OP_LT: return OP_GE; case OP_EQ: return OP_NE; default: return OP_EQ; } }
/* A top-level condition that says ONLY "these objects cannot be here" (count(P) == 0, count(P) < 1, not count(P) >= 1) need not be evaluated at every step:
 * those objects are removed from the allowed types in the positions concerned. Returns 1 if the condition has been absorbed. */
static int pe_absorb(const PePlan *P, const XN *c, TSet *allow) {
    const PeAgg *ag = NULL;
    const XN *cc = c; int inv = 0; while (cc->kind == X_NOT) { cc = cc->a; inv ^= 1; }
    if (cc->kind == X_CMP && cc->a->kind == X_AGG && cc->a->agg->kind == AG_COUNT && cc->b->kind == X_NUM) {
        int op = inv ? pe_inv_op(cc->op) : cc->op; long long k = cc->b->num;
        if ((op == OP_EQ && k == 0) || (op == OP_LE && k == 0) || (op == OP_LT && k == 1)) ag = cc->a->agg;
    }
    if (!ag) return 0;
    for (int s = 0; s < P->m; s++) for (int t = 0; t < P->D->nt; t++) {
        XEnv e = { P->D, t, t, t, &P->sc[s], &P->sc[s], &P->sc[s], NULL, NULL };
        if (pe_xobj(ag->flt, &e)) allow[s].w[t >> 6] &= ~(1ull << (t & 63));
    }
    return 1;
}
/* ---- pattern(...): finite-state automaton. NFA states: (element k, repetitions c) plus the initial state; the deterministic automaton is built on the SYMBOLS = sets of elements that an object satisfies at a position. */
static void sc_step(const PeAgg *ag, const int *base, const int *cap, const ScSet *in, int sig, ScSet *out) {
    memset(out, 0, sizeof *out);
    #define SC_SET(ix) (out->w[(ix) >> 6] |= 1ull << ((ix) & 63))
    #define SC_HAS(ix) ((in->w[(ix) >> 6] >> ((ix) & 63)) & 1u)
    if (SC_HAS(0)) for (int j = 0; j < ag->nit; j++) { if ((sig >> j) & 1) SC_SET(base[j]); if (ag->slo[j] > 0) break; }
    for (int k = 0; k < ag->nit; k++) for (int c = 1; c <= cap[k]; c++) if (SC_HAS(base[k] + c - 1)) {
        if (c < cap[k] && ((sig >> k) & 1)) SC_SET(base[k] + c);
        if (c >= ag->slo[k]) for (int j = k + 1; j < ag->nit; j++) { if ((sig >> j) & 1) SC_SET(base[j]); if (ag->slo[j] > 0) break; }
    }
    #undef SC_SET
    #undef SC_HAS
}
static int sc_accepting(const PeAgg *ag, const int *base, const int *cap, const ScSet *st) {
    for (int k = 0; k < ag->nit; k++) { int tail_ok = 1; for (int j = k + 1; j < ag->nit; j++) if (ag->slo[j] > 0) tail_ok = 0;
        if (tail_ok) for (int c = (ag->slo[k] > 1 ? ag->slo[k] : 1); c <= cap[k]; c++) if ((st->w[(base[k] + c - 1) >> 6] >> ((base[k] + c - 1) & 63)) & 1u) return 1; }
    return 0;
}
#define PE_MAXDFA 3000
static int pe_pattern_build(const PePlan *P, PeAgg *ag) {                      /* 0 = ok, -2 = error (already printed) */
    int m = P->m, nt = P->D->nt, base[SC_MAXIT + 1], cap[SC_MAXIT];
    base[0] = 1; for (int k = 0; k < ag->nit; k++) { cap[k] = ag->shi[k] < m ? ag->shi[k] : m; if (cap[k] < 1) cap[k] = 1; base[k + 1] = base[k] + cap[k]; }
    /* symbols present */
    int symof[256]; for (int i = 0; i < 256; i++) symof[i] = -1; int symlist[256], nsym = 0;
    for (int d = 0; d < m; d++) for (int i = 0; i < P->nallow[d]; i++) { int sg = (int)ag->tv[d * nt + P->allow[d][i]]; if (symof[sg] < 0) { symof[sg] = nsym; symlist[nsym++] = sg; } }
    if (nsym == 0) { symof[0] = 0; symlist[0] = 0; nsym = 1; }
    ScSet *ds = (ScSet *)xmalloc(sizeof(ScSet) * PE_MAXDFA); int *tr = (int *)xmalloc(sizeof(int) * (size_t)PE_MAXDFA * (size_t)nsym); int nds = 0;
    memset(&ds[0], 0, sizeof ds[0]); ds[0].w[0] = 1; nds = 1;
    for (int qi = 0; qi < nds; qi++) for (int si = 0; si < nsym; si++) {
        ScSet nx; sc_step(ag, base, cap, &ds[qi], symlist[si], &nx);
        int f = -1; for (int j = 0; j < nds; j++) if (!memcmp(&ds[j], &nx, sizeof nx)) { f = j; break; }
        if (f < 0) { if (nds >= PE_MAXDFA) { free(ds); free(tr); return -2; } ds[nds] = nx; f = nds++; }
        tr[qi * nsym + si] = f;
    }
    ag->ndfa = nds; ag->nsym = nsym; ag->sstart = 0; ag->strans = tr;
    /* in the transitions the column is the index of the symbol: tv becomes a symbol index */
    for (int d = 0; d < m; d++) for (int t = 0; t < nt; t++) { int sg = (int)ag->tv[d * nt + t]; ag->tv[d * nt + t] = symof[sg] >= 0 ? symof[sg] : 0; }
    ag->sacc = (unsigned char *)xcalloc((size_t)nds, 1); for (int j = 0; j < nds; j++) ag->sacc[j] = (unsigned char)sc_accepting(ag, base, cap, &ds[j]);
    ag->sokd = (unsigned char *)xcalloc((size_t)(m + 1) * (size_t)nds, 1);
    for (int j = 0; j < nds; j++) ag->sokd[m * nds + j] = ag->sacc[j];
    for (int d = m - 1; d >= 0; d--) {
        unsigned char avail[256]; memset(avail, 0, sizeof avail);
        for (int i = 0; i < P->nallow[d]; i++) avail[(int)ag->tv[d * nt + P->allow[d][i]]] = 1;
        for (int j = 0; j < nds; j++) { int ok = 0; for (int si = 0; si < nsym && !ok; si++) if (avail[si] && ag->sokd[(d + 1) * nds + tr[j * nsym + si]]) ok = 1; ag->sokd[d * nds + j] = (unsigned char)ok; }
    }
    free(ds);
    return 0;
}
/* tables and bounds of a function for this plan (after the allowed types are known) */
static int pe_agg_statics(const PePlan *P, PeAgg *ag) {
    const PePool *D = P->D; int nt = D->nt, m = P->m; unsigned char *inU = (unsigned char *)xcalloc(PE_MAXT, 1);
    for (int s = 0; s < m; s++) for (int i = 0; i < P->nallow[s]; i++) inU[P->allow[s][i]] = 1;
    ag->tv = NULL; ag->tf = NULL; ag->pt = NULL; ag->objonly = 0; ag->satmass = 0; ag->anypair = 1;
    for (int d = 0; d <= m + 1 && d < PE_MAXM + 2; d++) { ag->Slo[d] = ag->Shi[d] = 0; ag->Clo[d] = ag->Chi[d] = 0; ag->Vlo[d] = PE_POS; ag->Vhi[d] = PE_NEG; }
    ag->availd = NULL;
    if (ag->kind == AG_PAIR) {
        if (!pe_ctxdep(ag->pp) && (long)nt * nt <= 262144L) {                    /* the predicate does not look at the position: type x type table (only if small: nt*nt bytes per function and plan) */
            ag->pt = (unsigned char *)xcalloc((size_t)nt * (size_t)nt, 1); ag->anypair = 0;
            for (int a = 0; a < nt; a++) if (inU[a]) for (int b = 0; b < nt; b++) if (inU[b]) {
                XEnv e = { D, a, a, b, &P->sc[0], &P->sc[0], &P->sc[0], NULL, NULL }; unsigned char v = pe_xobj(ag->pp, &e) != 0; ag->pt[a * nt + b] = v; if (v) ag->anypair = 1;
            }
        }
        for (int d = 0; d <= m; d++) { long long sh = 0; if (ag->anypair) for (int i = d > 1 ? d : 1; i <= m - 1; i++) sh += ag->rel ? i : 1; ag->Shi[d] = sh; }
        free(inU);
        return 0;
    }
    ag->tv = (long long *)xcalloc((size_t)m * (size_t)nt, sizeof(long long)); ag->tf = (unsigned char *)xcalloc((size_t)m * (size_t)nt, 1);
    ag->availd = (unsigned char *)xcalloc((size_t)(m + 2) * PE_MAXV, 1);
    for (int s = 0; s < m; s++) for (int t = 0; t < nt; t++) {
        XEnv e = { D, t, t, t, &P->sc[s], &P->sc[s], &P->sc[s], NULL, NULL }; long long val = 1; int fl = 1;
        switch (ag->kind) {
        case AG_COUNT: fl = pe_xobj(ag->flt, &e) != 0; break;
        case AG_SUM: case AG_MAX: case AG_MIN: fl = ag->flt ? pe_xobj(ag->flt, &e) != 0 : 1; val = pe_xobj(ag->val, &e); break;
        case AG_VALUES: case AG_GROUPS: case AG_RUN: fl = (ag->flt ? pe_xobj(ag->flt, &e) != 0 : 1) && ag->dixT[t] >= 0; val = ag->dixT[t]; break;
        case AG_DISJOINT: val = 0; for (int r = 0; r < ag->nreq; r++) if (pe_xobj(ag->req[r], &e)) val |= 1ll << r; break;
        case AG_PATTERN: val = 0; for (int r = 0; r < ag->nit; r++) if (pe_xobj(ag->sc[r], &e)) val |= 1ll << r; break;
        default: break;
        }
        ag->tv[s * nt + t] = val; ag->tf[s * nt + t] = (unsigned char)fl;
    }
    if (ag->kind == AG_PATTERN) { free(inU); return pe_pattern_build(P, ag); }
    for (int d = m - 1; d >= 0; d--) {
        ag->Slo[d] = ag->Slo[d + 1]; ag->Shi[d] = ag->Shi[d + 1]; ag->Clo[d] = ag->Clo[d + 1]; ag->Chi[d] = ag->Chi[d + 1]; ag->Vlo[d] = ag->Vlo[d + 1]; ag->Vhi[d] = ag->Vhi[d + 1];
        memcpy(ag->availd + d * PE_MAXV, ag->availd + (d + 1) * PE_MAXV, PE_MAXV);
        long long cmin = LLONG_MAX, cmax = LLONG_MIN, vmin = PE_POS, vmax = PE_NEG; int fmin = 1, fmax = 0;
        for (int i = 0; i < P->nallow[d]; i++) {
            int t = P->allow[d][i], fl = ag->tf[d * nt + t]; long long val = ag->tv[d * nt + t], c = fl ? val : 0;
            if (c < cmin) cmin = c;
            if (c > cmax) cmax = c;
            if (fl < fmin) fmin = fl;
            if (fl > fmax) fmax = fl;
            if (fl) { if (val < vmin) vmin = val; if (val > vmax) vmax = val; if ((ag->kind == AG_VALUES || ag->kind == AG_GROUPS || ag->kind == AG_RUN) && val >= 0 && val < PE_MAXV) ag->availd[d * PE_MAXV + val] = 1; }
        }
        if (P->nallow[d] == 0) { cmin = cmax = 0; fmin = fmax = 0; }
        ag->Slo[d] += cmin; ag->Shi[d] += cmax; ag->Clo[d] += fmin; ag->Chi[d] += fmax;
        if (vmin < ag->Vlo[d]) ag->Vlo[d] = vmin;
        if (vmax > ag->Vhi[d]) ag->Vhi[d] = vmax;
    }
    if (ag->kind == AG_SUM) {                                                    /* which total sums are really reachable (copies are ignored: necessary condition, so the pruning stays correct) */
        long long lo = LLONG_MAX, hi = LLONG_MIN; for (int d = 0; d <= m; d++) { if (ag->Slo[d] < lo) lo = ag->Slo[d]; if (ag->Shi[d] > hi) hi = ag->Shi[d]; }
        if (hi - lo < 20000 && hi - lo >= 0) {
            int rw = (int)(hi - lo) + 1, words = (rw + 63) / 64; ag->rbase = lo; ag->rw = rw;
            for (int d = 0; d <= m; d++) ag->reach[d] = (uint64_t *)xcalloc((size_t)words, sizeof(uint64_t));
            ag->reach[m][(0 - lo) >> 6] |= 1ull << ((0 - lo) & 63);
            long long *cv = (long long *)xmalloc(sizeof(long long) * (size_t)PE_MAXT);
            for (int d = m - 1; d >= 0; d--) {
                int ncv = 0;
                for (int i = 0; i < P->nallow[d]; i++) { int t = P->allow[d][i]; long long c = ag->tf[d * nt + t] ? ag->tv[d * nt + t] : 0; int dup = 0; for (int j = 0; j < ncv; j++) if (cv[j] == c) { dup = 1; break; } if (!dup) cv[ncv++] = c; }
                for (int w = 0; w < words; w++) { uint64_t x = ag->reach[d + 1][w]; while (x) { int b = __builtin_ctzll(x); x &= x - 1; long long sum = lo + (long long)w * 64 + b;
                    for (int j = 0; j < ncv; j++) { long long ns = sum + cv[j]; if (ns >= lo && ns < lo + rw) ag->reach[d][(ns - lo) >> 6] |= 1ull << ((ns - lo) & 63); } } }
            }
            free(cv);
        }
    }
    if (ag->kind == AG_COUNT || ag->kind == AG_VALUES || ag->kind == AG_GROUPS || ag->kind == AG_RUN) {
        int same = 1; for (int s = 1; s < m && same; s++) for (int t = 0; t < nt; t++) if (ag->tf[s * nt + t] != ag->tf[t] || (ag->tf[t] && ag->tv[s * nt + t] != ag->tv[t])) { same = 0; break; }
        if (same) { ag->objonly = 1; long long mass = 0; for (int t = 0; t < nt; t++) if (inU[t] && ag->tf[t]) mass += pe_ecop(P, t); ag->satmass = mass; }
    }
    free(inU);
    return 0;
}
static int pe_register(MosaicCtx *sx, PePlan *P, XN *n) {                                        /* each function of the plan has its own copy (with the tables of this plan) */
    if (!n) return 0;
    if (n->kind == X_AGG) {
        if (P->nagg >= PE_MAXAGG) return -1;
        PeAgg *ag = (PeAgg *)pe_reg(xmalloc(sizeof *ag), &sx->ag_all, &sx->ag_n, &sx->ag_cap); *ag = *n->agg; ag->id = P->nagg; P->agg[P->nagg++] = ag; n->agg = ag;
        return pe_agg_statics(P, ag);
    }
    int r;
    if ((r = pe_register(sx, P, n->a))) return r;
    if ((r = pe_register(sx, P, n->b))) return r;
    return pe_register(sx, P, n->c);
}
/* THE LAYOUTS of the 'sep ... at' lines (conditions cut[0..ncut)) for m pieces, of a pick or a cross (S15: one rule): the masks of the joints where the separator of 'at' goes
 * (bit g = after piece g), each line one alternative, a mask once; a line that holds at no joint gives none. No line that holds: only mask 0. */
static int sep_layouts(XN *const *cut, int ncut, const PePool *D, int m, unsigned __int128 *out, int max) {
    int n = 0;
    for (int c = 0; c < ncut; c++) {
        unsigned __int128 mk = 0;
        for (int g = 1; g <= m - 1 && g < 128; g++) { SlotCtx gc; memset(&gc, 0, sizeof gc); gc.pos = g; gc.rpos = m - g; gc.n = m; XEnv e = { D, 0, 0, 0, &gc, &gc, &gc, NULL, NULL }; if (pe_xobj(cut[c], &e)) mk |= (unsigned __int128)1 << g; }
        if (!mk) continue;
        int dup = 0; for (int i = 0; i < n; i++) if (out[i] == mk) dup = 1;
        if (!dup && n < max) out[n++] = mk;
    }
    if (n == 0) out[n++] = 0;
    return n;
}
/* a plan that will not be enumerated (proved impossible, or left half-built by an error) is kept in the context, so that mosaic_release frees it with the others */
static void pe_plan_drop(MosaicCtx *sx, PePlan *P) { sx->pe_dropped = (PePlan **)xrealloc(sx->pe_dropped, sizeof(PePlan *) * (size_t)(sx->pe_ndropped + 1)); sx->pe_dropped[sx->pe_ndropped++] = P; }
/* the plan for (pick, m objects, arrangement of the category separators). Returns NULL if there is nothing to enumerate; *err = error (message already printed) */
static PePlan *pe_make_plan(MosaicCtx *sx, int e, int m, unsigned __int128 mask, int *err) {
    const PePick *E = &PE_PICKS[e]; const PePool *D = &PE_POOLS[E->pool];
    PePlan *P = (PePlan *)xcalloc(1, sizeof *P); P->ext = e; P->m = m; P->mask = mask; P->D = D; P->ecop = E->repl ? m : 1; P->emul = (!E->repl && D->hasmul) ? D->emul : NULL; *err = 0;
    P->nseg = 1; for (int g = 1; g <= m - 1; g++) if ((mask >> g) & 1u) P->nseg++;
    { int cat = 1, cstart = 0;
      for (int i = 0; i < m; i++) { if (i > 0 && ((mask >> i) & 1u)) { cat++; cstart = i; } P->sc[i].pos = i + 1; P->sc[i].rpos = m - i; P->sc[i].n = m; P->sc[i].seg = cat; P->sc[i].spos = i - cstart + 1; P->sc[i].nseg = P->nseg; }
      for (int i = 0; i < m; i++) { int cs = i, ce = i; while (cs > 0 && P->sc[cs - 1].seg == P->sc[i].seg) cs--; while (ce + 1 < m && P->sc[ce + 1].seg == P->sc[i].seg) ce++; P->sc[i].sn = ce - cs + 1; } }
    TSet *allow = (TSet *)xmalloc(sizeof(TSet) * (size_t)m);       /* m * 8 KB: for m = 127 it would be over 1 MB of stack (the main one on Windows is 2 MB) */
    for (int i = 0; i < m; i++) allow[i] = D->all;
    XN **conj = (XN **)xmalloc(sizeof(XN *) * PE_MAXFLAT); int nconj = 0, dead = 0;
    sx->pe_spec_nodes = 0;
    for (int l = 0; l < E->nrule && !dead && !*err; l++) {
        XN *r = pe_spec(sx, E->rule[l], P);
        if (sx->pe_spec_nodes > PE_MAXSPEC) { mosaic_msg(sx, "sets: '%s': the where conditions are too complex (more than %d nodes)\n", E->label, PE_MAXSPEC); *err = 1; }
        else if (r->kind == X_NUM) { if (!r->num) dead = 1; }
        else if (pe_flatten_and(r, conj, &nconj)) { mosaic_msg(sx, "sets: '%s': too many conditions in a pick (max %d)\n", E->label, PE_MAXFLAT); *err = 1; }
    }
    for (int i = 0; i < nconj && !*err; i++) {
        if (!PE_NOABSORB && pe_absorb(P, conj[i], allow)) continue;
        if (P->ncon >= PE_MAXLINES) { mosaic_msg(sx, "sets: '%s': too many conditions to check during the search (max %d)\n", E->label, PE_MAXLINES); *err = 1; break; }
        P->con[P->ncon++] = conj[i];
    }
    for (int i = 0; i < m && !*err; i++) {
        P->allow[i] = (uint16_t *)xmalloc(sizeof(uint16_t) * (size_t)(D->nt > 0 ? D->nt : 1)); int n = 0;
        for (int t = 0; t < D->nt; t++) if (ts_has(&allow[i], t)) P->allow[i][n++] = (uint16_t)t;
        P->nallow[i] = n; if (n == 0) dead = 1;
    }
    free(conj); free(allow);
    for (int i = 0; i < P->ncon && !dead && !*err; i++) {
        int rr = pe_register(sx, P, P->con[i]);
        if (rr == -2) { mosaic_msg(sx, "sets: '%s': pattern(...) is too complex (more than %d states)\n", E->label, PE_MAXDFA); *err = 1; }
        else if (rr) { mosaic_msg(sx, "sets: '%s': too many functions in the where conditions (max %d)\n", E->label, PE_MAXAGG); *err = 1; }
    }
    if (*err) { pe_plan_drop(sx, P); return NULL; }
    if (dead) { P->dead = 1; return P; }
    for (int i = 0; i < P->ncon; i++) {                                           /* monotone chains that the rule requires (top level: the pairs out of order == 0): feasibility look-ahead */
        const XN *c = P->con[i];
        if (c->kind == X_CMP && c->op == OP_EQ && c->a->kind == X_AGG && c->a->agg->chain && c->b->kind == X_NUM && c->b->num == 0) {
            if (!P->chain) P->chain = (struct PeChain *)xcalloc(PE_MAXLINES, sizeof(struct PeChain));
            struct PeChain *ch = &P->chain[P->nchain++]; const PeAgg *a = c->a->agg;
            ch->key = a->ckey; ch->strict = a->cstrict; ch->asc = a->casc; ch->perc = a->cperc;
            for (int p = 0; p < m; p++) {
                ch->ks[p] = (long long *)xmalloc(sizeof(long long) * (size_t)(P->nallow[p] ? P->nallow[p] : 1)); int n = 0;
                for (int k = 0; k < P->nallow[p]; k++) ch->ks[p][n++] = a->ckey[P->allow[p][k]];
                qsort(ch->ks[p], (size_t)n, sizeof(long long), pe_cmp_ll);
                int u = 0; for (int k = 0; k < n; k++) if (k == 0 || ch->ks[p][k] != ch->ks[p][u - 1]) ch->ks[p][u++] = ch->ks[p][k];
                ch->nks[p] = u;
            }
        }
    }
    for (int i = 0; i < P->ncon; i++) {                                           /* joint look-ahead of the conditions on how many objects of a kind: count(A) in {0, 2, 4} and count(B) in {0, 2, 4}... (typically one per value) */
        const XN *c = P->con[i]; const PeAgg *ag = NULL; unsigned __int128 al = 0;
        if (c->kind == X_INL && c->a->kind == X_AGG) { ag = c->a->agg; for (int k = 0; k < c->nlist; k++) if (c->list[k] >= 0 && c->list[k] < 128) al |= (unsigned __int128)1 << c->list[k]; }
        else if (c->kind == X_CMP && c->a->kind == X_AGG && c->b->kind == X_NUM) {
            ag = c->a->agg; long long k = c->b->num; unsigned __int128 all = ~(unsigned __int128)0;
            switch (c->op) {
            case OP_EQ: if (k >= 0 && k < 128) al = (unsigned __int128)1 << k; break;
            case OP_NE: al = all; if (k >= 0 && k < 128) al &= ~((unsigned __int128)1 << k); break;
            case OP_GE: al = k <= 0 ? all : (k < 128 ? all << k : 0); break;
            case OP_GT: al = k < 0 ? all : (k < 127 ? all << (k + 1) : 0); break;
            case OP_LE: al = k < 0 ? 0 : (k < 127 ? ~(all << (k + 1)) : all); break;
            default: al = k <= 0 ? 0 : (k < 128 ? ~(all << k) : all); break;              /* OP_LT */
            }
        }
        if (!ag || ag->kind != AG_COUNT || !ag->objonly || !al || P->njc >= PE_MAXLINES) continue;
        int disjoint = 1;                                                           /* an object that counts for two of them could satisfy two needs: only conditions on disjoint sets of objects add up */
        for (int j = 0; j < P->njc && disjoint; j++) for (int t = 0; t < D->nt; t++) if (ag->tf[t] && P->jag[j]->tf[t]) { disjoint = 0; break; }
        if (!disjoint) continue;
        P->jag[P->njc] = ag; P->jal[P->njc] = al; P->njc++;
    }
    if (P->njc) for (int c = 0; c < P->nchain && !P->jrank; c++) if (!P->chain[c].perc) {          /* a global ordering (ascending(idx)): the objects that can still come are those that follow the last one */
        const struct PeChain *ch = &P->chain[c]; int nt = D->nt;
        long long *vals = (long long *)xmalloc(sizeof(long long) * (size_t)(nt > 0 ? nt : 1)); int nu = 0;
        for (int t = 0; t < nt; t++) vals[nu++] = ch->key[t];
        qsort(vals, (size_t)nu, sizeof(long long), pe_cmp_ll);
        { int u = 0; for (int k = 0; k < nu; k++) if (k == 0 || vals[k] != vals[u - 1]) vals[u++] = vals[k]; nu = u; }
        P->jrank = (int *)xmalloc(sizeof(int) * (size_t)(nt > 0 ? nt : 1)); P->jstrict = ch->strict ? 1 : 0;
        for (int t = 0; t < nt; t++) { int lo = 0, hi = nu - 1; while (lo < hi) { int mid = (lo + hi) / 2; if (vals[mid] < ch->key[t]) lo = mid + 1; else hi = mid; } P->jrank[t] = ch->asc ? lo : nu - 1 - lo; }
        for (int j = 0; j < P->njc; j++) {
            int *suf = (int *)xcalloc((size_t)nu + 2, sizeof(int));
            for (int t = 0; t < nt; t++) if (P->jag[j]->tf[t]) suf[P->jrank[t]] += pe_ecop(P, t);
            for (int r = nu - 1; r >= 0; r--) suf[r] += suf[r + 1];
            P->jsuf[j] = suf;
        }
        free(vals);
    }
    { PeSt S0; memset(&S0, 0, sizeof S0); S0.P = P;                              /* each stretch, starting from zero, must be able to be filled */
      for (int c = 0; c < P->nchain; c++) for (int d0 = 0; d0 < m; d0++) if (d0 == 0 || (P->chain[c].perc && P->sc[d0].seg != P->sc[d0 - 1].seg)) { S0.d = d0; if (!pe_chain_ok(P, &S0, &P->chain[c])) { P->dead = 1; return P; } } }
    int ng = m - 1, cg = 0; for (int g = 1; g <= m - 1; g++) if ((mask >> g) & 1u) cg++;
    P->uses_at = cg > 0 && E->nat > 0; P->uses_simple = (ng - cg > 0) || (cg > 0 && E->nat == 0);
    P->combos = (long double)(P->uses_simple ? E->nsimple : 1) * (long double)(P->uses_at ? E->nat : 1);
    return P;
}
/* length (in bytes) of the bare candidate of a plan: minimum and maximum possible (shortest / longest objects among those allowed at each position + separators) */
static void pe_plan_lengths(MosaicCtx *sx, const PePlan *P, long *mn, long *mx) {
    const PePool *D = P->D; const PePick *E = &PE_PICKS[P->ext]; long lo = 0, hi = 0;
    for (int i = 0; i < P->m; i++) {
        long a = LONG_MAX, b = 0;
        for (int k = 0; k < P->nallow[i]; k++) { int t = P->allow[i][k]; long l = (long)strlen(D->name0[t]); if (l < a) a = l; if (l > b) b = l; }
        if (a == LONG_MAX) a = 0;
        lo += a; hi += b;
    }
    long smn = LONG_MAX, smx = 0, cmn = LONG_MAX, cmx = 0;
    for (int i = 0; i < E->nsimple; i++) { long l = (long)strlen(E->ssimple[i]); if (l < smn) smn = l; if (l > smx) smx = l; }
    for (int i = 0; i < E->nat; i++) { long l = (long)strlen(E->sat[i]); if (l < cmn) cmn = l; if (l > cmx) cmx = l; }
    if (smn == LONG_MAX) smn = 0;
    if (cmn == LONG_MAX || !P->uses_at) { cmn = smn; cmx = smx; }
    int cg = 0; for (int g = 1; g <= P->m - 1; g++) if ((P->mask >> g) & 1u) cg++;
    lo += (long)(P->m - 1 - cg) * smn + (long)cg * cmn; hi += (long)(P->m - 1 - cg) * smx + (long)cg * cmx;
    *mn = lo; *mx = hi;
    { long sm = smx > cmx ? smx : cmx, hh = (long)P->m * 64 + (long)(P->m - 1) * sm; ((PePlan *)P)->maxlen = hi > hh ? hi : hh; }
}
static int pe_build_plans(MosaicCtx *sx) {
                                    /* checks: an uncertain value at a leaf is an error */
    size_t cap = (size_t)PE_NPICKS * (size_t)(PE_MAXM + 1) * (size_t)PE_MAXLINES;                   /* at most PE_MAXLINES layouts per size */
    PE_PLANS = (PePlan **)xcalloc(cap + 1, sizeof(PePlan *)); PE_NP = 0;
    unsigned __int128 *lay = (unsigned __int128 *)xmalloc(sizeof(unsigned __int128) * (size_t)PE_MAXLINES);       /* on the stack it would be over 1 MB */
    for (int e = 0; e < PE_NPICKS; e++) for (int m = 1; m <= PE_MAXM; m++) if ((PE_PICKS[e].mmask >> m) & 1u && (PE_WANT_ALL || PE_WANT[e])) {
        int nl = sep_layouts(PE_PICKS[e].cut, PE_PICKS[e].ncut, &PE_POOLS[PE_PICKS[e].pool], m, lay, PE_MAXLINES);
        for (int l = 0; l < nl; l++) {
            int err; PePlan *P = pe_make_plan(sx, e, m, lay[l], &err); if (err) { free(lay); return -2; }
            if (!P) continue;
            int drop = P->dead;
            if (!drop) { long mn, mx; pe_plan_lengths(sx, P, &mn, &mx); (void)mn; (void)mx; PeSt S; memset(&S, 0, sizeof S); S.P = P; drop = pe_eval_plan(P, &S) == V_F; }   /* V_F: the rules cannot be satisfied with m objects */
            if (drop) { pe_plan_drop(sx, P); continue; }
            PE_PLANS[PE_NP++] = P;
        }
    }
    free(lay);
    return 0;
}
