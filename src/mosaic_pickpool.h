/* mosaic_pickpool.h - pools and picks: the lists in braces, the pool of objects (attributes, items, exclusions, spellings), the picks (sizes, separators, cuts, rules).
 * Part of the engine of the picks: stringmosaic.c includes it before mosaic_pickengine.h (see there), and it is not a header of its own. */

/* ---------------------------------------------------------------------------------------------------- text helpers */
static void pe_expand_tpl(MosaicCtx *sx, const PePool *D, const char *tpl, const int16_t *av, char *out, size_t on) {      /* {attribute} -> value */
    size_t m = 0; sx->pe_tpl_trunc = 0;
    for (const char *p = tpl; *p && m + 1 < on; ) {
        if (*p == '{') {
            const char *e = strchr(p, '}');
            if (e) {
                char nm[PE_NAMEMAX]; size_t l = (size_t)(e - p - 1); if (l >= sizeof nm) l = sizeof nm - 1; memcpy(nm, p + 1, l); nm[l] = 0;
                int a = pe_find_attr(D, nm);                                                /* (always found: the template is written from the attributes) */
                if (a >= 0 && av[a] >= 0) { const char *v = D->at[a].val[av[a]]; while (*v && m + 1 < on) out[m++] = *v++; if (*v) sx->pe_tpl_trunc = 1; }
                p = e + 1; continue;
            }
        }
        out[m++] = *p++;
    }
    if (*tpl && m + 1 >= on) sx->pe_tpl_trunc = 1;
    out[m] = 0;
}
/* the name of an object from the template, of any length (the buffer grows until the whole name fits) */
static char *pe_name_dyn(MosaicCtx *sx, const PePool *D, const char *tpl, const int16_t *av) {
    size_t cap = 256;
    for (;;) { char *b = (char *)xmalloc(cap); pe_expand_tpl(sx, D, tpl, av, b, cap); if (!sx->pe_tpl_trunc) return (char *)xrealloc(b, strlen(b) + 1); free(b); cap *= 4; }
}
/* builds the objects of the pool: the product of the attributes (the FIRST one varies fastest), named by the template, without the excluded names; then the items written one by
 * one (a list, or the parts of a union around a cross). An item written again is a COPY of the same object (the urn {B, B, R}: the first one stays, the others only count), and so is
 * an item that names an object of the cross (an object in two parts of a union is two copies). The spellings of the header come after (pe_finish_pool). */
static int pe_build_pool(MosaicCtx *sx, PePool *D, int lineno) {
    if (D->built) return 0;
    double total = D->na > 0 ? 1 : 0; for (int a = 0; a < D->na; a++) total *= D->at[a].nv;
    if (total + D->next > PE_MAXT) PE_ERR("pool '%s': too many items (%.0f, max %d)", D->label, total + D->next, PE_MAXT);
    memset(D->emul, 1, sizeof D->emul); D->hasmul = 0;
    for (long idx = 0; idx < (long)total; idx++) {
        long x = idx; int t = D->nt++; for (int a = 0; a < D->na; a++) { D->av[t][a] = (int16_t)(x % D->at[a].nv); x /= D->at[a].nv; }
        for (int a = D->na; a < PE_MAXA; a++) D->av[t][a] = -1;
        D->name0[t] = pe_name_dyn(sx, D, D->tpl, D->av[t]);                                   /* (the pool owns every name0) */
    }
    PkHash h = { NULL, NULL, 0, 0 };                                                           /* name -> object */
    if (D->ntog) {                                                                             /* exclude: the objects of the cross with those names (the where lines of the cross) */
        for (int g = 0; g < D->ntog; g++) pkh_put(&h, D->tog[g], 1);
        int w = 0;
        for (int t = 0; t < D->nt; t++) {
            if (pkh_get(&h, D->name0[t]) >= 0) { free(D->name0[t]); continue; }
            if (w != t) { memcpy(D->av[w], D->av[t], sizeof D->av[0]); D->name0[w] = D->name0[t]; }
            w++;
        }
        D->nt = w; pkh_free(&h);
    }
    for (int t = 0; t < D->nt; t++) {                                                          /* two objects with the same name would make the conditions ambiguous */
        if (pkh_get(&h, D->name0[t]) >= 0) { char dup[64]; snprintf(dup, sizeof dup, "%.60s", D->name0[t]); pkh_free(&h); PE_ERR("pool '%s': the cross gives two objects with the same name '%s'", D->label, dup); }
        pkh_put(&h, D->name0[t], t);
    }
    for (int e = 0; e < D->next; e++) {
        int t = pkh_get(&h, D->ext[e].name), c = D->ext[e].mul;
        if (t < 0) { t = D->nt++; for (int a = 0; a < PE_MAXA; a++) D->av[t][a] = -1; D->name0[t] = D->ext[e].name; pkh_put(&h, D->name0[t], t); }
        else { c += D->emul[t]; free(D->ext[e].name); }                                        /* a copy of an object already there */
        D->ext[e].name = NULL; D->emul[t] = (unsigned char)(c > 127 ? 127 : c); if (c > 1) D->hasmul = 1;
    }
    pkh_free(&h); D->next = 0;
    memset(&D->all, 0, sizeof D->all); for (int t = 0; t < D->nt; t++) ts_add(&D->all, t);
    if (D->nt == 0) PE_ERR("pool '%s' has no objects (its where lines leave none)", D->label);
    D->built = 1; return 0;
}
/* THE VARIANTS of the elements el[0..ne) of set j, after its functions (and its where), in the order of the set (each function on all the elements, then the next one), each once,
 * with the element it comes from (*from: the first one that gives it). Their number (*vo and *from to free), or -1 beyond max (then nothing to free) */
static int set_variants(MosaicCtx *sx, int j, char *const *el, int ne, int max, char ***vo, int **from) {
    fx_resolve_change(sx, j);                                                        /* as for the set itself (expand_one): change(K, NAME), the sets of in NAME, then the where with idx */
    const Step *prof = STEPS[j]; const StepFns *x0 = prof ? prof->fns : NULL;
    char **src = NULL, **kept = (char **)xmalloc(sizeof(char *) * (size_t)(ne ? ne : 1)); int *sf = NULL, ns = 0, nk = 0, cap = 0, n = -1; PkHash h = { NULL, NULL, 0, 0 };   /* each variant and the first element that gives it */
    for (int e = 0; e < ne && ns <= max; e++) {
        if (x0 && x0->widx && !fx_where_idx(sx, x0, el[e], e)) continue;            /* idx: the place of the element as it is listed */
        kept[nk++] = el[e]; exp_pipeline_p(sx, &GEXP, prof, &el[e], 1);
        for (int x = 0; x < GEXP.n; x++) {
            if (pkh_get(&h, GEXP.v[x]) >= 0 || ns > max) { free(GEXP.v[x]); continue; }
            if (ns == cap) { cap = cap ? cap * 2 : 16; src = (char **)xrealloc(src, sizeof(char *) * (size_t)cap); sf = (int *)xrealloc(sf, sizeof(int) * (size_t)cap); }
            src[ns] = GEXP.v[x]; sf[ns] = e; pkh_put(&h, src[ns], ns); ns++;
        }
    }
    *vo = NULL; *from = NULL;
    if (ns <= max) {
        exp_pipeline_p(sx, &GEXP, prof, kept, nk);                                 /* the order of the set */
        *vo = (char **)xmalloc(sizeof(char *) * (size_t)(ns ? ns : 1)); *from = (int *)xmalloc(sizeof(int) * (size_t)(ns ? ns : 1)); n = 0;
        for (int x = 0; x < GEXP.n; x++) { int f = pkh_get(&h, GEXP.v[x]); if (f >= 0 && src[f]) { (*vo)[n] = src[f]; (*from)[n++] = sf[f]; src[f] = NULL; } free(GEXP.v[x]); }
    }
    pkh_free(&h);                                                                    /* (before the frees: its keys are the strings of src) */
    for (int q = 0; q < ns; q++) free(src[q]);
    free(src); free(sf); free(kept); return n;
}
/* the functions of the pool's set (the same pipeline as the sets), applied when the pool is complete: each string they give is an object; then how many objects can come out */
static int pe_prof_active(const Step *p) { return p && (step_active(p) || p->next); }
static int pe_finish_pool(MosaicCtx *sx, PePool *D, int lineno) {
    if (D->fin) return 0;
    if (!D->built && pe_build_pool(sx, D, lineno)) return -2;
    D->fin = 1;
    if (pe_prof_active(D->pset >= 0 ? STEPS[D->pset] : NULL)) {                                       /* the pool is a set like the others: its elements after the functions (and where), in the order of the set, are the objects */
        char **nn; int *from, n = set_variants(sx, D->pset, D->name0, D->nt, PE_MAXT, &nn, &from);      /* each with the columns and the copies of the object it comes from */
        if (n < 0) PE_ERR("pool '%s': its functions give too many objects (max %d)", D->label, PE_MAXT);
        int16_t (*nav)[PE_MAXA] = xmalloc(sizeof(int16_t) * PE_MAXA * (size_t)(n > 0 ? n : 1)); unsigned char *nem = (unsigned char *)xcalloc((size_t)(n > 0 ? n : 1), 1);
        for (int t = 0; t < n; t++) { memcpy(nav[t], D->av[from[t]], sizeof D->av[0]); nem[t] = D->emul[from[t]]; }
        for (int t = 0; t < D->nt; t++) { free(D->name0[t]); D->name0[t] = NULL; }
        for (int t = 0; t < n; t++) { D->name0[t] = nn[t]; memcpy(D->av[t], nav[t], sizeof D->av[0]); D->emul[t] = nem[t]; }
        D->nt = n; memset(&D->all, 0, sizeof D->all); for (int t = 0; t < n; t++) ts_add(&D->all, t);
        free(nn); free(from); free(nav); free(nem);
    }
    D->nalive = 0; for (int t = 0; t < D->nt; t++) if (ts_has(&D->all, t)) D->nalive++;
    if (D->nalive == 0) PE_ERR("pool '%s' has no objects left (its where or its functions removed all of them)", D->label);
    if (D->hasmul) {                                                       /* items written more than once: how many items can come out in all */
        long cap = 0; for (int t = 0; t < D->nt; t++) if (ts_has(&D->all, t)) cap += D->emul[t];
        D->capacity = cap;
    } else D->capacity = D->nalive;
    return 0;
}
static int pe_pool_find(MosaicCtx *sx, const char *n) { for (int i = 0; i < PE_NPOOLS; i++) if (!strcmp(PE_POOLS[i].name, n)) return i; return -1; }
static int pe_find_pick(MosaicCtx *sx, const char *n) { for (int e = 0; e < PE_NPICKS; e++) if (!strcmp(PE_PICKS[e].name, n)) return e; return -1; }
/* new name for attribute/rank/group/class/definition: NULL if it is allowed and free, otherwise the reason */
static const char *pe_name_err(const PePool *D, const char *n) {
    if (!*n) return "empty name";
    if (strlen(n) >= PE_NAMEMAX) return "too long (max 1023 characters)";
    if (isdigit((unsigned char)n[0])) return "cannot start with a digit";
    if (pe_find_ctx(n) >= 0) return "it is a reserved word";                          /* a position: pos, n, ... (RL9: any other word can be a column, [like] where it is reserved) */
    if (pe_find_attr(D, n) >= 0) return "it is already used as an attribute";
    if (pe_item_find(D, n) >= 0) return "it is already the name of an item of the pool";
    return NULL;
}
/* ---------------------------------------------------------------------------------------------------- pools and picks
 * Built by mosaic_pickset.h, in this order: a pool (pe_pool_new, then its attributes and the template of the names when it is a cross, its objects, the names to
 * exclude), then the picks that take from it (pe_pick_new finishes the pool: the objects after the functions of its set; then the separators, the cuts, the rules).
 * Every message carries the line of the sets file the piece comes from. 0 = ok, -2 = error (reported). */
static int pe_pool_new(MosaicCtx *sx, const char *name, int pset, int lineno) {     /* -> the index of the new pool. pset: the set written as the pool (its functions are the spellings of the objects) */
    if (PE_NPOOLS >= PE_MAXPOOLS) PE_ERR("too many pools (max %d)", PE_MAXPOOLS);
    if (!PE_POOLS) PE_POOLS = (PePool *)xcalloc(PE_MAXPOOLS, sizeof(PePool));
    PePool *D = &PE_POOLS[PE_NPOOLS]; snprintf(D->name, sizeof D->name, "%.31s", name); snprintf(D->label, sizeof D->label, "%s", D->name); D->pset = pset;
    return PE_NPOOLS++;
}
static int pe_pool_attr(MosaicCtx *sx, PePool *D, const char *name, char *const *vals, int nv, int lineno) {   /* an attribute (a component of a cross) with its values, in order (copied) */
    if (D->na >= PE_MAXA) PE_ERR("pool '%s': too many attributes (max %d)", D->label, PE_MAXA);
    const char *why = pe_name_err(D, name); if (why) PE_ERR("pool '%s': invalid attribute name '%s': %s", D->label, name, why);
    if (nv < 1 || nv > PE_MAXV) PE_ERR("pool '%s': the attribute '%s' takes from 1 to %d values (it has %d)", D->label, name, PE_MAXV, nv);
    PeAttr *A = &D->at[D->na]; memset(A, 0, sizeof *A); snprintf(A->name, sizeof A->name, "%s", name);
    for (int i = 0; i < nv; i++) { if (pe_find_val(A, vals[i]) >= 0) PE_ERR("pool '%s': duplicate value '%s' in %s", D->label, vals[i], name); A->val[A->nv++] = xstrdup(vals[i]); }
    D->na++; return 0;
}
static void pe_pool_tpl(PePool *D, const char *tpl) { free(D->tpl); D->tpl = xstrdup(tpl); }   /* the template of the names of the objects of a cross ("{value}{suit}") */
static void pe_pool_exclude(PePool *D, const char *name) {                       /* an object to leave out (by name; the pool is built without it) */
    if (D->ntog == D->captog) { D->captog = D->captog ? D->captog * 2 : 64; D->tog = (char **)xrealloc(D->tog, sizeof(char *) * (size_t)D->captog); }
    D->tog[D->ntog++] = xstrdup(name);
}
static int pe_pool_item(MosaicCtx *sx, PePool *D, const char *name, int copies, int lineno) {   /* an object written in the pool (copies: how many times; more than 127 can never all come out) */
    if (D->next >= PE_MAXT) PE_ERR("pool '%s': too many objects (max %d)", D->label, PE_MAXT);
    if (copies > 127) copies = 127;
    int ci = D->next++; D->ext[ci].name = xstrdup(name); D->ext[ci].mul = copies > 0 ? copies : 1;
    return 0;
}
static int pe_pick_new(MosaicCtx *sx, const char *name, const char *label, int pool, unsigned __int128 mask, int repl, int lineno) {   /* -> the index of the new pick. label: the set as written (the messages); size: as written (3, range(3, 6), {2, 4, 8}); mask: its sizes */
    if (PE_NPICKS >= PE_MAXPICKS) PE_ERR("too many picks (max %d)", PE_MAXPICKS);
    if (pe_finish_pool(sx, &PE_POOLS[pool], lineno)) return -2;
    PePick *E = &PE_PICKS[PE_NPICKS++]; memset(E, 0, sizeof *E); snprintf(E->name, sizeof E->name, "%.31s", name); snprintf(E->label, sizeof E->label, "%s", label); E->pool = pool; E->repl = repl;
    E->ssimple = (char **)xcalloc(1, sizeof(char *)); E->ssimple[0] = xstrdup(""); E->nsimple = 1; E->tset = -1;        /* without 'sep' lines: no separator */
    E->mmask = mask;
    long cap = repl ? 1000 : PE_POOLS[pool].capacity;                                                            /* the sizes the pool can give */
    unsigned __int128 ok = 0, bad = 0; for (int m = 1; m <= PE_MAXM; m++) if ((E->mmask >> m) & 1u) { if (m <= cap) ok |= (unsigned __int128)1 << m; else bad |= (unsigned __int128)1 << m; }
    if (!ok) { mosaic_msg(sx, "sets: '%s': the pool has only %ld objects but the pick asks for more\n", E->label, cap); return -2; }
    if (bad) mosaic_msg(sx, "sets: '%s': without replacement more than %ld objects cannot be picked: those sizes are skipped\n", E->label, cap);
    E->mmask = ok; return PE_NPICKS - 1;
}
/* the separators v[0..n) of a sep line of a pick (they stay the caller's): the first line of a kind replaces the default, the next ones add to it; a text given again is one */
static void pe_pick_seps(PePick *E, char *const *v, int n, int segment) {
    char ***dst = segment ? &E->sat : &E->ssimple; int *nd = segment ? &E->nat : &E->nsimple; unsigned seen = segment ? 16u : 8u;
    if (!(E->seen & seen)) { for (int k = 0; k < *nd; k++) free((*dst)[k]); *nd = 0; E->seen |= seen; }
    *dst = (char **)xrealloc(*dst, sizeof(char *) * (size_t)(*nd + n));
    for (int i = 0; i < n; i++) { int dup = 0; for (int j = 0; j < *nd; j++) if (!strcmp((*dst)[j], v[i])) dup = 1; if (!dup) (*dst)[(*nd)++] = xstrdup(v[i]); }
}
/* the condition x of a 'sep SET at COND' line (the joints with the segment separator) and a rule x of the pick (a where line with its functions), as the reader of the
 * conditions has built them */
static int pe_pick_cut(MosaicCtx *sx, PePick *E, XN *x, int lineno) {
    if (E->ncut >= PE_MAXLINES) PE_ERR("too many 'sep ... at' lines");
    E->cut[E->ncut++] = x; return 0;
}
static int pe_pick_rule(MosaicCtx *sx, PePick *E, XN *x, int lineno) {
    if (E->nrule >= PE_MAXLINES) PE_ERR("too many rules (max %d)", PE_MAXLINES);
    E->rule[E->nrule++] = x; return 0;
}
static int pe_match_try(int slot, const unsigned char (*adj)[PE_MAXM], int d, int *matchc, int *seen) {      /* Kuhn: augmenting path from the slot */
    for (int c = 0; c < d; c++) if (adj[slot][c] && !seen[c]) {
        seen[c] = 1;
        if (matchc[c] < 0 || pe_match_try(matchc[c], adj, d, matchc, seen)) { matchc[c] = slot; return 1; }
    }
    return 0;
}
#define PE_GACC(S, g, d) ((d) ? (S)->gacc[g][d] : 0)                            /* the current total of the first d objects (at d == 0 there is no object, and gacc is not written yet) */
/* Interval [lo,hi] of the values that the function can take in ALL the completions of the partial pick S (d objects placed). At the limit: S->d == m, it is exact. */
static Iv pe_agg_iv(const PeAgg *ag, const PeSt *S) {
    const PePlan *P = S->P; int d = S->d, m = P->m, r = m - d, g = ag->id;
    switch (ag->kind) {
    case AG_COUNT: case AG_SUM: {
        long long placed = PE_GACC(S, g, d);
        long long lo = placed + ag->Slo[d], hi = placed + ag->Shi[d];
        if (ag->objonly && ag->kind != AG_SUM && ag->satmass < hi) { hi = ag->satmass; if (hi < lo) hi = lo; }   /* in total no more physical objects can count than there are */
        return iv(lo, hi);
    }
    case AG_PAIR: { long long placed = PE_GACC(S, g, d); return iv(placed, placed + ag->Shi[d]); }
    case AG_PATTERN: { int st = d ? (int)S->gv[g][d - 1] : ag->sstart; if (d == m) return ag->sacc[st] ? iv(1, 1) : iv(0, 0); return ag->sokd[d * ag->ndfa + st] ? iv(0, 1) : iv(0, 0); }
    case AG_MAX: case AG_MIN: {                                                   /* max/min of the objects that count; 0 if none counts. The minimum is the maximum of the values with the sign changed */
        int mx = ag->kind == AG_MAX; long long cur = d ? S->gacc[g][d] : LLONG_MIN; int have = cur != LLONG_MIN;          /* gacc: the best value (sign changed for min) among the objects placed that count */
        if (!have) cur = 0;
        long long vlo = mx ? ag->Vlo[d] : -ag->Vhi[d], vhi = mx ? ag->Vhi[d] : -ag->Vlo[d], lo, hi; int cl = ag->Clo[d], ch = ag->Chi[d];
        if (have) { lo = cl > 0 ? ll_max(cur, vlo) : cur; hi = ch > 0 ? ll_max(cur, vhi) : cur; }
        else if (ch == 0) { lo = hi = 0; }
        else if (cl > 0) { lo = vlo; hi = vhi; }
        else { lo = ll_min(0, vlo); hi = ll_max(0, vhi); }
        return mx ? iv(lo, hi) : iv(-hi, -lo);
    }
    case AG_GROUPS: case AG_VALUES: {
        int cv[PE_MAXV]; memset(cv, 0, sizeof(int) * (size_t)ag->nd); int placedc = 0;
        for (int i = 0; i < d; i++) if (S->gf[g][i]) cv[S->gv[g][i]]++;
        placedc = (int)PE_GACC(S, g, d);
        long long cur = 0, needs[PE_MAXV]; int nn = 0, navail = 0, small = ag->size <= 16, cn[17]; if (small) memset(cn, 0, sizeof cn);
        for (int v = 0; v < ag->nd; v++) {
            if (ag->kind == AG_GROUPS) cur += cv[v] / ag->size; else if (cv[v] >= ag->size) { cur++; continue; }
            if (!ag->availd[d * PE_MAXV + v]) continue;                                      /* no object of this value can arrive any more */
            long long need = ag->kind == AG_GROUPS ? ag->size - cv[v] % ag->size : ag->size - cv[v];
            navail++; if (small) cn[need]++; else needs[nn++] = need;
        }
        long long budget = ll_min(r, ag->Chi[d]);
        if (ag->objonly) { long long av = ag->satmass - placedc; if (av < budget) budget = av < 0 ? 0 : av; }
        long long extra = 0;
        if (small) {                                                              /* the requirements are 1..size: the smallest first, without sorting */
            for (int k = 1; k <= ag->size && k <= budget; k++) { long long take = cn[k] < budget / k ? cn[k] : budget / k; extra += take; budget -= take * k; if (take < cn[k]) break; }
        } else {
            qsort(needs, (size_t)nn, sizeof(long long), pe_cmp_ll);
            for (int i = 0; i < nn && needs[i] <= budget; i++) { extra++; budget -= needs[i]; }
        }
        if (ag->kind == AG_GROUPS && navail > 0) extra += budget / ag->size;      /* then other groups of the same value at cost 'size' each */
        return iv(cur, cur + extra);
    }
    case AG_RUN: {
        int present[PE_MAXV]; memset(present, 0, sizeof present); int placedc = 0;
        for (int i = 0; i < d; i++) if (S->gf[g][i]) present[S->gv[g][i]] = 1;
        placedc = (int)PE_GACC(S, g, d);
        long long budget = ll_min(r, ag->Chi[d]); if (ag->objonly) { long long av = ag->satmass - placedc; if (av < budget) budget = av < 0 ? 0 : av; }
        int nv = ag->nd, L = ag->size, nstart = ag->circ ? nv : nv - L + 1, feasible = 0, done = 0;
        for (int s = 0; s < nstart && !done; s++) {
            int miss = 0, ok = 1;
            for (int j = 0; j < L; j++) { int v = (s + j) % nv; if (!present[v]) { miss++; if (!ag->availd[d * PE_MAXV + v]) ok = 0; } }
            if (miss == 0) done = 1; else if (ok && miss <= budget) feasible = 1;
        }
        return done ? iv(1, 1) : (feasible ? iv(0, 1) : iv(0, 0));
    }
    case AG_DISJOINT: {
        unsigned char adj[PE_MAXREQ][PE_MAXM]; int matchc[PE_MAXM], seen[PE_MAXM], matched = 0, ns = ag->nreq;
        for (int s = 0; s < ns; s++) for (int i = 0; i < d; i++) adj[s][i] = (unsigned char)((S->gv[g][i] >> s) & 1);
        for (int i = 0; i < d; i++) matchc[i] = -1;
        for (int s = 0; s < ns; s++) { memset(seen, 0, sizeof(int) * (size_t)d); if (pe_match_try(s, (const unsigned char (*)[PE_MAXM])adj, d, matchc, seen)) matched++; }
        if (matched == ns) return iv(1, 1);
        return (ns - matched > r) ? iv(0, 0) : iv(0, 1);
    }
    }
    return iv(0, 1);
}
#define PE_INF 4000000000000000000LL                                              /* "infinity" of the intervals: a bound beyond the domain of the numbers (1e15) is never passed off as exact */
static long long pe_wide(__int128 x) { return x > PE_POS ? PE_INF : (x < PE_NEG ? -PE_INF : (long long)x); }

/* expression at pick level, evaluated on intervals */
static Iv pe_xpick(const XN *n, const PeSt *S) {
    switch (n->kind) {
    case X_NUM: return iv(n->num, n->num);
    case X_CTX: return n->num == CV_N ? iv(S->P->m, S->P->m) : (n->num == CV_NSEG ? iv(S->P->nseg, S->P->nseg) : iv(PE_NEG, PE_POS));
    case X_ADD: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); return iv(pe_wide((__int128)a.lo + b.lo), pe_wide((__int128)a.hi + b.hi)); }
    case X_SUB: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); return iv(pe_wide((__int128)a.lo - b.hi), pe_wide((__int128)a.hi - b.lo)); }
    case X_NEG: { Iv a = pe_xpick(n->a, S); return iv(-a.hi, -a.lo); }
    case X_MUL: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); __int128 c[4] = { (__int128)a.lo * b.lo, (__int128)a.lo * b.hi, (__int128)a.hi * b.lo, (__int128)a.hi * b.hi }; __int128 lo = c[0], hi = c[0];
                  for (int i = 1; i < 4; i++) { if (c[i] < lo) lo = c[i]; if (c[i] > hi) hi = c[i]; } return iv(pe_wide(lo), pe_wide(hi)); }
    case X_DIV: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); if (b.lo != b.hi) return iv(PE_NEG, PE_POS); long long d = b.lo; if (d == 0) return iv(0, 0);
                  long long x = pe_arith(X_DIV, a.lo, d), y = pe_arith(X_DIV, a.hi, d); return x <= y ? iv(x, y) : iv(y, x); }
    case X_MOD: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); if (b.lo != b.hi) return iv(PE_NEG, PE_POS); long long d = b.lo, m = d < 0 ? -d - 1 : d - 1; if (d == 0) return iv(0, 0);
                  if (a.lo == a.hi) { long long r = pe_arith(X_MOD, a.lo, d); return iv(r, r); } return iv(a.lo >= 0 ? 0 : -m, a.hi <= 0 ? 0 : m); }     /* (the sign of the dividend) */
    case X_POW: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); return a.lo == a.hi && b.lo == b.hi ? iv(pe_pow(a.lo, b.lo), pe_pow(a.lo, b.lo)) : iv(PE_NEG, PE_POS); }
    case X_ABS: { Iv a = pe_xpick(n->a, S); return a.lo >= 0 ? a : a.hi <= 0 ? iv(-a.hi, -a.lo) : iv(0, -a.lo > a.hi ? -a.lo : a.hi); }
    case X_SIGN: case X_SQRT: { Iv a = pe_xpick(n->a, S); return iv(pe_arith(n->kind, a.lo, 0), pe_arith(n->kind, a.hi, 0)); }                       /* (they never decrease) */
    case X_GREATEST: case X_LEAST: { Iv a = pe_xpick(n->a, S), b = pe_xpick(n->b, S); return iv(pe_arith(n->kind, a.lo, b.lo), pe_arith(n->kind, a.hi, b.hi)); }
    case X_CMP: {
        if ((n->op == OP_EQ || n->op == OP_NE) && ((n->a->kind == X_AGG && n->b->kind == X_NUM) || (n->b->kind == X_AGG && n->a->kind == X_NUM))) {     /* sum(...) == K: K must be a reachable sum */
            const XN *an = n->a->kind == X_AGG ? n->a : n->b; const PeAgg *ag = an->agg; long long K = n->a->kind == X_AGG ? n->b->num : n->a->num;
            if (ag->kind == AG_SUM && ag->rw) {
                long long placed = PE_GACC(S, ag->id, S->d);
                long long b = K - placed - ag->rbase;
                if (b < 0 || b >= ag->rw || !((ag->reach[S->d][b >> 6] >> (b & 63)) & 1)) return n->op == OP_EQ ? iv(0, 0) : iv(1, 1);
            }
        }
        return iv_cmp(pe_xpick(n->a, S), pe_xpick(n->b, S), n->op); }
    case X_INL: {                                                              /* the list is sorted without repetitions: the first element >= a.lo says if some value of [lo,hi] is in, and if all are (a run of hi-lo+1 consecutive numbers) */
        Iv a = pe_xpick(n->a, S); if (a.hi - a.lo >= 4096) return iv(0, 1);
        const long long *L = n->list; int lo = 0, hi = n->nlist; while (lo < hi) { int mid = (lo + hi) >> 1; if (L[mid] >= a.lo) hi = mid; else lo = mid + 1; }
        if (lo == n->nlist || L[lo] > a.hi) return iv(0, 0);
        long long w = a.hi - a.lo; return (lo + w < n->nlist && L[lo + w] == a.hi) ? iv(1, 1) : iv(0, 1); }
    case X_AND: { Iv a = pe_xpick(n->a, S); if (a.hi == 0) return iv(0, 0); Iv b = pe_xpick(n->b, S); return iv(ll_min(a.lo, b.lo), ll_min(a.hi, b.hi)); }
    case X_OR: { Iv a = pe_xpick(n->a, S); if (a.lo >= 1) return iv(1, 1); Iv b = pe_xpick(n->b, S); return iv(ll_max(a.lo, b.lo), ll_max(a.hi, b.hi)); }
    case X_NOT: { Iv a = pe_xpick(n->a, S); return iv(1 - a.hi, 1 - a.lo); }
    case X_IF: { Iv c = pe_xpick(n->a, S); if (c.lo >= 1) return pe_xpick(n->b, S); if (c.hi <= 0) return pe_xpick(n->c, S); Iv x = pe_xpick(n->b, S), y = pe_xpick(n->c, S); return iv(ll_min(x.lo, y.lo), ll_max(x.hi, y.hi)); }
    case X_AGG: return pe_agg_iv(n->agg, S);
    default: return iv(PE_NEG, PE_POS);
    }
}
/* LOOK-AHEAD for the monotone chains (ascending / descending without 'where'): after d objects, can the remaining positions of the stretch (the current segment with 'segment', otherwise all of them) still be filled
 * with monotone keys? We choose, position by position, the nearest allowed key (the smallest >= / > the previous one for the ascending ones): if for a position there is none, no completion
 * satisfies the rule. Copies are ignored (an object may repeat as often as needed): the condition is only NECESSARY, so the pruning stays correct. 1 = possible, 0 = no. */
static int pe_chain_ok(const PePlan *P, const PeSt *S, const struct PeChain *ch) {
    int d = S->d, m = P->m; if (d >= m) return 1;
    long long prev = 0; int have = 0;
    if (d > 0 && !(ch->perc && P->sc[d].seg != P->sc[d - 1].seg)) { prev = ch->key[S->seq[d - 1]]; have = 1; }
    int end = ch->perc ? d : m - 1; if (ch->perc) while (end + 1 < m && P->sc[end + 1].seg == P->sc[d].seg) end++;
    for (int p = d; p <= end; p++) {
        const long long *k = ch->ks[p]; int n = ch->nks[p]; if (n == 0) return 0;
        if (!have) { prev = ch->asc ? k[0] : k[n - 1]; have = 1; continue; }
        if (ch->asc) {                                                           /* the smallest key >= prev (> prev if strict) */
            int lo = 0, hi = n; while (lo < hi) { int mid = (lo + hi) / 2; if (ch->strict ? k[mid] > prev : k[mid] >= prev) hi = mid; else lo = mid + 1; }
            if (lo == n) { return 0; }
            prev = k[lo];
        } else {                                                                 /* the largest key <= prev (< prev if strict) */
            int lo = 0, hi = n; while (lo < hi) { int mid = (lo + hi) / 2; if (ch->strict ? k[mid] < prev : k[mid] <= prev) lo = mid + 1; else hi = mid; }
            if (lo == 0) { return 0; }
            prev = k[lo - 1];
        }
    }
    return 1;
}
/* the rules of the plan: V_F if one is false in every completion, V_T if all are true in every completion, V_U otherwise */
/* The rules are tried in an order learnt per depth: a rule that turns out false moves one place ahead, so the rules that cut the most at that depth end up first. The answer does not depend on
 * the order (one false rule decides, otherwise "all true" or "uncertain"); the order lives in the state of the thread. */
static inline int pe_eval_plan(const PePlan *P, PeSt *S) {
    int res = V_T, d = S->d, n = P->ncon; unsigned char *o = S->ord[d];
    if (S->ordn[d] != n) { for (int i = 0; i < n; i++) o[i] = (unsigned char)i; S->ordn[d] = (unsigned char)n; }
    for (int i = 0; i < n; i++) {
        Iv v = pe_xpick(P->con[o[i]], S);
        if (v.hi <= 0) { if (i) { unsigned char t = o[i]; o[i] = o[i - 1]; o[i - 1] = t; } return V_F; }
        if (v.lo <= 0) res = V_U;
    }
    if (P->njc) {                                                                 /* each count(...) needs at least (the smallest allowed value >= the objects placed) - placed more objects, and one object counts for one of them only */
        long need = 0, room = P->m - d;
        for (int j = 0; j < P->njc; j++) {
            long long placed = PE_GACC(S, P->jag[j]->id, d); unsigned __int128 al = placed < 128 ? P->jal[j] >> placed : 0;
            if (!al) return V_F;
            uint64_t lo64 = (uint64_t)al; long nj = lo64 ? __builtin_ctzll(lo64) : 64 + __builtin_ctzll((uint64_t)(al >> 64));
            if (P->jrank && nj > 0) { int r0 = d ? P->jrank[S->seq[d - 1]] + P->jstrict : 0; if (nj > P->jsuf[j][r0]) return V_F; }      /* with an ordering, only the objects after the last one can still come */
            need += nj;
            if (need > room) return V_F;
        }
    }
    for (int c = 0; c < P->nchain; c++) if (!pe_chain_ok(P, S, &P->chain[c])) return V_F;
    return res;
}
/* places object t at position d: updates the values of the functions */
static void pe_place(PeSt *S, int d, int t) {
    const PePlan *P = S->P; const PePool *D = P->D; int nt = D->nt;
    for (int g = 0; g < P->nagg; g++) {
        const PeAgg *ag = P->agg[g];
        if (ag->kind == AG_PAIR) {
            long long cnt = 0; int j0 = ag->rel ? 0 : d - 1; if (j0 < 0) j0 = 0;
            for (int j = j0; j < d; j++) {
                int a = S->seq[j];
                if (ag->pt) cnt += ag->pt[a * nt + t];
                else { XEnv e = { D, a, a, t, &P->sc[j], &P->sc[j], &P->sc[d], NULL, NULL }; cnt += pe_xobj(ag->pp, &e) != 0; }
            }
            S->gv[g][d] = cnt; S->gf[g][d] = 1;
        } else if (ag->kind == AG_PATTERN) { int st = d ? (int)S->gv[g][d - 1] : ag->sstart; S->gv[g][d] = ag->strans[st * ag->nsym + (int)ag->tv[d * nt + t]]; S->gf[g][d] = 1; }
        else { S->gv[g][d] = ag->tv[d * nt + t]; S->gf[g][d] = ag->tf[d * nt + t]; }
        switch (ag->kind) {                                                     /* the running total of the objects placed, so that pe_agg_iv does not walk them again */
        case AG_COUNT: case AG_SUM: S->gacc[g][d + 1] = (d ? S->gacc[g][d] : 0) + (S->gf[g][d] ? S->gv[g][d] : 0); break;
        case AG_PAIR: S->gacc[g][d + 1] = (d ? S->gacc[g][d] : 0) + S->gv[g][d]; break;
        case AG_MAX: case AG_MIN: { long long b = d ? S->gacc[g][d] : LLONG_MIN; if (S->gf[g][d]) { long long v = ag->kind == AG_MAX ? S->gv[g][d] : -S->gv[g][d]; if (v > b) b = v; } S->gacc[g][d + 1] = b; break; }
        case AG_GROUPS: case AG_VALUES: case AG_RUN: S->gacc[g][d + 1] = (d ? S->gacc[g][d] : 0) + S->gf[g][d]; break;
        default: break;
        }
    }
}
