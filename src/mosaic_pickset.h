/* mosaic_pickset.h - the picks of the sets file:
 *
 *     [pool] {A♥, A♦, ..., 2♠}                          the pool: a set like the others, its elements are the objects (a repeated element = a copy)
 *     [hand] pick 10 from pool [with replacement]       the set takes its elements from a pick of 10 objects of the pool
 *         sep SET                                        the separators between the objects (a list {"", "-"}: each one is tried)
 *         sep SET at CONDITION                           another separator at the points where the condition holds (pos = objects before the point, n = objects in all);
 *                                                        several of them are alternative layouts (the same rule under a cross: sep_take, sep_layouts)
 *         where CONDITION [per COLUMN]                   on the objects, wherever it is written, or on the string (docs/LANGUAGE.md)
 *
 * The picks are noted while the file is read (pk_register); at the end of the file (pk_finish), when every set is complete, each one becomes a pool and a pick of
 * mosaic_pickengine.h (pe_pool_*, pe_pick_*), with the line numbers of the file for the messages. */

/* the source 'pick SIZE from POOL [with replacement]' of a header (p: taken): the set becomes a pick-set */
static void pk_register(MosaicCtx *sx, PkSet p) {
    if (sx->npks >= sx->pkcap) { sx->pkcap = sx->pkcap ? sx->pkcap * 2 : 4; sx->pks = (PkSet *)xrealloc(sx->pks, sizeof(PkSet) * (size_t)sx->pkcap); }
    sx->pks[sx->npks++] = p;
}
static void pk_free(MosaicCtx *sx) {
    for (int i = 0; i < sx->npks; i++) { sep_lines_free(sx->pks[i].sl, sx->pks[i].nsl); free(sx->pks[i].from); }
    free(sx->pks); sx->pks = NULL; sx->npks = sx->pkcap = 0;
}

/* ---- the translation ------------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void pk_put(Sb *o, const char *s, size_t n) {
    if (o->n + n + 1 > o->cap) { size_t nc = o->cap ? o->cap : 256; while (nc < o->n + n + 1) nc *= 2; o->s = (char *)xrealloc(o->s, nc); o->cap = nc; }
    memcpy(o->s + o->n, s, n); o->n += n; o->s[o->n] = 0;
}
static void pk_puts(Sb *o, const char *s) { pk_put(o, s, strlen(s)); }
/* the name of the pick / pool: the name of the set when it is a plain word (up to 24 characters), otherwise the prefix and a number */
static void pk_name(MosaicCtx *sx, int set, const char *prefix, char *out, size_t n) {
    const char *nm = SETNAME[set]; int word = *nm && !isdigit((unsigned char)*nm) && strlen(nm) <= 24;      /* a word, as the lines of the sections read it (pool = NAME) */
    for (const char *c = nm; *c && word; c++) if (!(isalnum((unsigned char)*c) || *c == '_')) word = 0;
    if (word) snprintf(out, n, "%s", nm); else snprintf(out, n, "%s%d", prefix, set + 1);
}
/* a name no pool or pick has yet (the pools and the picks share the names: a set that is both gets a number for its pick) */
static void pk_unique(MosaicCtx *sx, char *nm, size_t cap) {
    char base[40]; snprintf(base, sizeof base, "%.30s", nm);
    for (int u = 2; pe_pool_find(sx, nm) >= 0 || pe_find_pick(sx, nm) >= 0; u++) snprintf(nm, cap, "%.30s_%d", base, u);
}
/* the columns of a pool made with a cross: the name and the values of a component, its place in the cross and the where that the cross moved onto it (comb_pushdown; NULL: none) */
typedef struct { char *name; char **val; int nv, item; const StepFns *w; } PkAttr;
static void pk_attrs_free(PkAttr *a, int n) { for (int i = 0; i < n; i++) { free(a[i].name); hc_items_free(a[i].val, a[i].nv); } free(a); }

/* the variants of the elements of set j (set_variants), each with the copies of the element it comes from (cps[]) */
static int pk_variants(MosaicCtx *sx, int j, char *const *el, int ne, const int *cps, char ***vo, int **co) {
    int n = set_variants(sx, j, el, ne, INT_MAX - 1, vo, co); for (int x = 0; x < n; x++) (*co)[x] = cps[(*co)[x]]; return n;
}
/* one object of a union pool: an object already there gets more copies (an object in two parts is two copies) */
static void pk_uni_add(const CombSpec *cs, const char *el, int c, char ***nm, int **cp, int *nn, PkHash *h) {
    int q = pkh_get(h, el); if (q >= 0) { if (!cs->nodup) (*cp)[q] += c; return; }
    *nm = (char **)xrealloc(*nm, sizeof(char *) * (size_t)(*nn + 1)); *cp = (int *)xrealloc(*cp, sizeof(int) * (size_t)(*nn + 1));
    (*nm)[*nn] = xstrdup(el); (*cp)[*nn] = c; pkh_put(h, (*nm)[*nn], *nn); (*nn)++;
}
/* h: the index of the names collected so far (nm[0 .. nn)) */
static int pk_uni_collect(MosaicCtx *sx, int u, char ***nm, int **cp, int *nn, int line, int depth, int skip, PkHash *h) {
    const CombSpec *cs = COMPOSITE[u];
    if (depth > 50) return hc_err(sx, line, "'pick ... from %s': the union contains itself", set_lbl(sx, u));
    int nn0 = *nn;
    for (int k = 0; k < cs->nit; k++) {
        const CItem *it = &cs->it[k];
        const char *one[1]; const char *const *el = NULL; int ne = 0; const int *mul = NULL; int nmul = 0;
        if (it->lit) { one[0] = it->lit; el = one; ne = 1; }
        else if (it->inl) { el = (const char *const *)it->inl; ne = it->ninl; }
        else {
            int j = set_find(sx, it->tok), comp = j >= 0 && COMPOSITE[j] && !COMPOSITE[j]->uni; char use[160]; snprintf(use, sizeof use, "the pool %s", set_lbl(sx, u));
            if (j == skip && j >= 0) continue;                                         /* the cross part: its objects come from the attributes */
            if (set_values(sx, u, j, it->tok, line, use, comp)) return -2;            /* (a cross or a permute: its strings, built now) */
            OFF[j] = 1;
            if (COMPOSITE[j] && COMPOSITE[j]->uni) {                                       /* a union nested in this one: its objects (after its functions) */
                if (pk_uni_collect(sx, j, nm, cp, nn, line, depth + 1, -1, h)) return -2;
                continue;
            }
            if (!comp && has_transform(sx, j)) {
                int *c0 = (int *)xmalloc(sizeof(int) * (size_t)(NEL[j] ? NEL[j] : 1)); for (int e = 0; e < NEL[j]; e++) c0[e] = 1 + (COPIES[j] && e < NCOPIES[j] ? COPIES[j][e] : 0);
                char **v; int *c; int n = pk_variants(sx, j, SET[j], NEL[j], c0, &v, &c); free(c0);
                for (int e = 0; e < n; e++) { pk_uni_add(cs, v[e], cs->nodup ? 1 : c[e], nm, cp, nn, h); free(v[e]); }
                free(v); free(c); continue;
            }
            el = (const char *const *)SET[j]; ne = NEL[j]; mul = COPIES[j]; nmul = NCOPIES[j];
        }
        for (int e = 0; e < ne; e++) pk_uni_add(cs, el[e], cs->nodup ? 1 : 1 + (mul && e < nmul ? mul[e] : 0), nm, cp, nn, h);
    }
    if (depth && has_transform(sx, u) && *nn > nn0) {                                    /* a union in parentheses with functions: its objects after them */
        char **v; int *c; int n = pk_variants(sx, u, *nm + nn0, *nn - nn0, *cp + nn0, &v, &c);
        pkh_free(h); for (int q = 0; q < nn0; q++) pkh_put(h, (*nm)[q], q);                 /* the index loses the names freed here */
        for (int q = nn0; q < *nn; q++) free((*nm)[q]);
        *nn = nn0; for (int e = 0; e < n; e++) { pk_uni_add(cs, v[e], c[e], nm, cp, nn, h); free(v[e]); }
        free(v); free(c);
    }
    if (cs->nodup) for (int q = nn0; q < *nn; q++) (*cp)[q] = 1;                       /* distinct(...): one copy of each object */
    return 0;
}
/* the values of a column that is a union or a set written in parentheses: its elements after its functions and its where (nm[], to free; cp[]: the copies, not used). 0 or -2 */
static int pk_col_values(MosaicCtx *sx, int sj, int line, char ***nm, int **cp, int *nn) {
    *nm = NULL; *cp = NULL; *nn = 0;
    if (COMPOSITE[sj]) {
        PkHash h = { NULL, NULL, 0, 0 }; int rc = pk_uni_collect(sx, sj, nm, cp, nn, line, 1, -1, &h); pkh_free(&h);
        if (rc) { for (int e = 0; e < *nn; e++) free((*nm)[e]); free(*nm); *nm = NULL; free(*cp); *cp = NULL; *nn = 0; }
        return rc;
    }
    int *c0 = (int *)xmalloc(sizeof(int) * (size_t)(NEL[sj] ? NEL[sj] : 1)); for (int e = 0; e < NEL[sj]; e++) c0[e] = 1;
    *nn = pk_variants(sx, sj, SET[sj], NEL[sj], c0, nm, cp); free(c0);
    return 0;
}
/* the declared sets cited inside a set written in parentheses (through its unions): *only = the one, -1 none, -2 more than one */
static void pk_col_name(MosaicCtx *sx, int j, int *only, int depth) {
    const CombSpec *cs = COMPOSITE[j]; if (!cs || !cs->uni || depth > 50) return;
    for (int k = 0; k < cs->nit; k++) {
        int q = cs->it[k].tok ? set_find(sx, cs->it[k].tok) : -1; if (q < 0) continue;
        if (SETNAME[q][0] == '<') { pk_col_name(sx, q, only, depth + 1); continue; }
        if (*only == -1) *only = q; else if (*only != q) *only = -2;
    }
}
/* the string of the objects ix[] of the columns, from the template ({value}{suit}) */
static void pk_tpl_name(Sb *o, const char *tpl, const PkAttr *at, int nat, const int *ix) {
    o->n = 0; if (o->s) o->s[0] = 0;
    for (const char *p = tpl; *p; ) {
        if (*p == '{') { const char *e = strchr(p, '}'); size_t l = (size_t)(e - p - 1);
                         for (int a = 0; a < nat; a++) if (strlen(at[a].name) == l && !strncmp(at[a].name, p + 1, l)) { pk_puts(o, at[a].val[ix[a]]); break; }
                         p = e + 1; continue; }
        pk_put(o, p, 1); p++;
    }
}
static int pk_next(const PkAttr *at, int nat, int *ix) { int a = nat - 1; while (a >= 0 && ++ix[a] == at[a].nv) ix[a--] = 0; return a >= 0; }     /* the next product, the last column the fastest; 0 after the last one */
/* THE COLUMNS of the pool cross(value, suit), the set pj: one for each component that is not a fixed text, named after its set, with the elements of that set (after its functions), and
 * the template of the names. 0; 1 when the cross has no columns, and its strings are the objects (why: the reason, for a condition that names one); -2 after an error */
static int pk_cross(MosaicCtx *sx, int pj, PkAttr **atp, int *nat, Sb *tpl, int line, const char **why) {
    const CombSpec *cs = COMPOSITE[pj]; PkAttr *at = NULL; int na = 0, rc = 0; double tot = 1; PePool *none = (PePool *)xcalloc(1, sizeof *none);
    *why = cs->sepexact || cs->ncut || cs->tailexact || cs->dir ? "its cross has sep, tail or directions" : steps_wcol(STEPS[pj]) ? "a condition after its functions reads a column and the text" : NULL;
    for (int i = 0; i < cs->nit && !*why && !rc; i++) {
        const CItem *it = &cs->it[i]; const char *lit = it->lit ? it->lit : it->ninl == 1 ? it->inl[0] : NULL;
        if (it->fl || it->lo != it->hi) { *why = "a component is floating or optional"; break; }
        if (it->hi != 1) { *why = "a component is written more than once"; break; }
        if (lit) { if (strpbrk(lit, "{}")) *why = "a fixed text of the cross has a brace"; else pk_puts(tpl, lit); continue; }
        PkAttr a = { NULL, NULL, 0, i, NULL }; char un[32]; const char *nm = NULL;
        if (!it->tok) { a.nv = it->ninl; a.val = (char **)xmalloc(sizeof(char *) * (size_t)(a.nv + 1)); for (int e = 0; e < a.nv; e++) a.val[e] = xstrdup(it->inl[e]); }
        else {
            const char *tok = it->tok; int sj = set_find(sx, tok); char use[160]; snprintf(use, sizeof use, "the pool %s", set_lbl(sx, pj));
            if (sj >= 0 && COMPOSITE[sj] && COMPOSITE[sj]->uni && COMPOSITE[sj]->wstep) { OFF[sj] = 1; a.w = COMPOSITE[sj]->wstep; fx_srefs_where(sx, a.w, sj); tok = COMPOSITE[sj]->it[0].tok; sj = set_find(sx, tok); }
            int comp = sj >= 0 && COMPOSITE[sj] && !COMPOSITE[sj]->uni; if (sj >= 0 && (COMPOSITE[sj] || tok[0] == '<')) OFF[sj] = 1;
            if (set_values(sx, pj, sj, tok, line, use, comp)) { rc = -2; break; }
            if (comp) { a.nv = NEL[sj]; a.val = (char **)xmalloc(sizeof(char *) * (size_t)(a.nv + 1)); for (int e = 0; e < a.nv; e++) a.val[e] = xstrdup(SET[sj][e]); }
            else { int *cp; rc = pk_col_values(sx, sj, line, &a.val, &cp, &a.nv); free(cp); if (rc) break; }
            if (tok[0] != '<') nm = SETNAME[sj]; else { int only = -1; pk_col_name(sx, sj, &only, 0); if (only >= 0) nm = SETNAME[only]; }      /* (a set in parentheses: the only one named in it) */
        }
        if (!nm) { snprintf(un, sizeof un, "%s%d", PE_UNNAMED, i + 1); nm = un; }
        a.name = xstrdup(nm); at = (PkAttr *)xrealloc(at, sizeof(PkAttr) * (size_t)(na + 1)); at[na++] = a; tot *= a.nv;
        for (int q = 0; q < na - 1; q++) if (name_eq(at[q].name, nm)) *why = "two components of the cross have the same name";
        if (na > PE_MAXA) *why = "its cross has more than 16 sets"; else if (a.nv > PE_MAXV) *why = "a component of the cross has more than 256 elements"; else if (pe_name_err(none, nm)) *why = "a component of the cross has the name of a position";
        pk_puts(tpl, "{"); pk_puts(tpl, nm); pk_puts(tpl, "}");
    }
    if (!rc && !*why && !na) *why = "its cross has no set";
    if (!rc && !*why && tot > PE_MAXT) *why = "its cross has more than 65536 strings";
    if (!rc && !*why && tot > 0) {                                                             /* two products with the same string would make the conditions ambiguous */
        int *ix = (int *)xcalloc((size_t)na, sizeof(int)); char **v = NULL; int n = 0; PkHash h = { NULL, NULL, 0, 0 }; Sb nm = { NULL, 0, 0 }; v = (char **)xmalloc(sizeof(char *) * (size_t)tot);
        do { pk_tpl_name(&nm, tpl->s, at, na, ix); if (pkh_get(&h, nm.s ? nm.s : "") >= 0) *why = "its cross gives the same string twice"; else { v[n] = xstrdup(nm.s ? nm.s : ""); pkh_put(&h, v[n], n); n++; } } while (!*why && pk_next(at, na, ix));
        pkh_free(&h); hc_items_free(v, n); free(nm.s); free(ix);
    }
    free(none); if (rc || *why || tot == 0) { pk_attrs_free(at, na); return rc ? rc : 1; }
    *atp = at; *nat = na; return 0;
}
static int pk_text_ok(MosaicCtx *sx, int set, const char *s) {
    for (const StepFns *x = (const StepFns *)sx->pkw[set]; x; x = x->wnext) if (!fx_where_ok(sx, x, s)) return 0;
    return 1;
}
/* the columns of the pool D: those of the cross pj (the first one the slowest), its template, and the strings that its where leaves out. 1 when an object stays, 0 when none does, or -2 */
static int pk_pool_cross(MosaicCtx *sx, PePool *D, int pj, const PkAttr *at, int nat, const char *tpl) {
    const CombSpec *cs = COMPOSITE[pj]; int *ix = (int *)xcalloc((size_t)nat, sizeof(int)); const char **cols = (const char **)xcalloc((size_t)cs->nit + 3, sizeof(char *)); Sb nm = { NULL, 0, 0 }; long kept = 0;
    for (int a = nat - 1; a >= 0; a--) if (pe_pool_attr(sx, D, at[a].name, at[a].val, at[a].nv, HEADER_LINE[pj])) { free(ix); free((void *)cols); return -2; }
    pe_pool_tpl(D, tpl); fx_srefs_where(sx, cs->wstep, pj); fx_srefs_where(sx, cs->wcols, pj);
    for (int k = 0; k < cs->nit; k++) cols[k] = cs->it[k].lit ? cs->it[k].lit : cs->it[k].ninl == 1 ? cs->it[k].inl[0] : NULL;
    do {
        pk_tpl_name(&nm, tpl, at, nat, ix); const char *s = nm.s ? nm.s : ""; int ok = comb_nok(sx, (const XN *)cs->wn, cs->nit);
        for (int a = 0; a < nat; a++) { cols[at[a].item] = at[a].val[ix[a]]; ok = ok && (!at[a].w || fx_where_ok(sx, at[a].w, cols[at[a].item])); }
        if (ok && (!cs->wstep || fx_where_cols(sx, cs->wstep, s, cols, cs->nit)) && (!cs->wcols || fx_where_cols(sx, cs->wcols, s, cols, cs->nit))) kept++; else pe_pool_exclude(D, s);
    } while (pk_next(at, nat, ix));
    free(ix); free((void *)cols); free(nm.s);
    return kept > 0;
}
/* the separators of the sep line s (or the tails of a tail line: word) of the set owner, now that every set is known: the elements of the set it names (sep NAME, sep a union b:
 * its elements after its functions, a list of values), else what it wrote (moved to *v, *n). 0 or -2 */
static int sep_values(MosaicCtx *sx, int owner, const char *word, SepLine *s, char ***v, int *n) {
    int j = set_find(sx, s->name); char use[160];
    if (!s->name) { *v = s->v; *n = s->n; s->v = NULL; s->n = 0; return 0; }
    snprintf(use, sizeof use, "%s %s under '%s'", word, j >= 0 ? set_lbl(sx, j) : s->name, set_lbl(sx, owner));
    if (set_values(sx, owner, j, s->name, s->line, use, 2)) return -2;
    *v = (char **)xmalloc(sizeof(char *) * (size_t)NEL[j]); *n = NEL[j]; for (int e = 0; e < NEL[j]; e++) (*v)[e] = xstrdup(SET[j][e]);
    return 0;
}
/* a union of picks without functions of their own ([x] two union three): one set that takes its elements from all the picks (the engine reads the families one after the
 * other, also on the fly); the picks become ingredients */
static void pk_union_of_picks(MosaicCtx *sx) {
    for (int u = 0; u < NSETS; u++) {
        CombSpec *cs = COMPOSITE[u]; if (!cs || !cs->uni || cs->nodup || PICK_NAME[u] || cs->nit < 2 || (STEPS[u] && STEPS[u]->fns->widx)) continue;
        int ok = 1; for (int k = 0; k < cs->nit && ok; k++) {
            int j = set_find(sx, cs->it[k].tok);
            ok = j >= 0 && j != u && PICK_NAME[j] && !has_transform(sx, j) && !COMPOSITE[j];
        }
        if (!ok) continue;
        Sb nm = { NULL, 0, 0 };
        for (int k = 0; k < cs->nit; k++) { int j = set_find(sx, cs->it[k].tok); sb_add(&nm, "%s%s", k ? "\x1f" : "", PICK_NAME[j]); OFF[j] = 1; }
        PICK_NAME[u] = nm.s;
        for (int k = 0; k < cs->nit; k++) { free(cs->it[k].lit); free(cs->it[k].tok); free(cs->it[k].txt); hc_items_free(cs->it[k].inl, cs->it[k].ninl); }
        free(cs->it); free(cs); COMPOSITE[u] = NULL;
    }
}
/* the pool of the set pj, for its first pick: a list, the products of a cross with their columns (a cross without columns: its strings), or a union: the objects of a and then those of b (an
 * object in both is two copies); a part that is a cross has its columns there too, the objects of the others have none (two such parts: none). 0 or -2 */
static int pk_iscross(MosaicCtx *sx, int j) { return j >= 0 && COMPOSITE[j] && !COMPOSITE[j]->uni && !COMPOSITE[j]->perm; }
static int pk_pool(MosaicCtx *sx, int owner, int pj, PePool *D, int line, const char *use) {
    PkAttr *at = NULL; int rc = 0, some = 0, nat = 0, uni = COMPOSITE[pj] && COMPOSITE[pj]->uni, cj = uni ? -1 : pj, two = 0; Sb tpl = { NULL, 0, 0 };
    for (int q = 0; uni && q < COMPOSITE[pj]->nit; q++) { int j = set_find(sx, COMPOSITE[pj]->it[q].tok); if (pk_iscross(sx, j) && !STEPS[j]) { two = cj >= 0; cj = j; } }     /* (a part with functions: its strings) */
    if (two) { D->why = "two parts of the union are crosses"; cj = -1; }
    if (!pk_iscross(sx, cj)) cj = -1;
    else if ((rc = pk_cross(sx, cj, &at, &nat, &tpl, line, &D->why)) > 0) { cj = -1; rc = 0; }
    if (cj < 0 && !uni && COMPOSITE[pj]) { if (!rc) rc = set_values(sx, owner, pj, SETNAME[pj], line, use, 1); D->pset = -1; }        /* the strings of a cross or a permute, built now with its functions */
    if (!rc && cj >= 0) { if (uni) OFF[cj] = 1; some = pk_pool_cross(sx, D, cj, at, nat, tpl.s); if (some < 0) rc = -2; }
    if (!rc && uni) {
        char **nm = NULL; int *cp = NULL, nn = 0; PkHash h = { NULL, NULL, 0, 0 }; rc = pk_uni_collect(sx, pj, &nm, &cp, &nn, line, 0, cj, &h); pkh_free(&h);
        for (int e = 0; e < nn && !rc; e++) rc = pe_pool_item(sx, D, nm[e], cp[e], HEADER_LINE[pj]);
        some |= nn > 0;
        hc_items_free(nm, nn); free(cp);
    } else if (!rc && cj < 0) {                                                                      /* a list (the functions of the pool are the spellings of its objects) */
        for (int e = 0; e < NEL[pj] && !rc; e++) rc = pe_pool_item(sx, D, SET[pj][e], 1 + (COPIES[pj] && e < NCOPIES[pj] ? COPIES[pj][e] : 0), HEADER_LINE[pj]);
        some = NEL[pj] > 0;
    }
    if (!rc && !some) rc = hc_err(sx, line, "%s: '%s' has no elements", use, set_lbl(sx, pj));
    pk_attrs_free(at, nat); free(tpl.s); return rc;
}
/* ONE SEP LINE of a pick, a cross (or the candidate) now that every set is known (one rule): its separators (*v, *n, to free), and the rule of the 'sep ... at' lines, which
 * are alternative layouts of the joints with the same separators (*at: those of the first one, at line *atl). e[t]: the first line of the sep (t = 0) or tail (1) lines and
 * whether they are all the empty set, none with 'at'. 0 or -2 */
static int sep_take(MosaicCtx *sx, int owner, const char *word, SepLine *s, char ***v, int *n, char ***at, int *nat, int *atl, int e[2][2]) {
    if (sep_values(sx, owner, word, s, v, n)) return -2;
    int *f = e[*word == 't']; if (!f[0]) { f[0] = s->line; f[1] = 1; } f[1] &= !*n && !s->cond.n;
    if (!s->cond.n) return 0;
    int same = *n == *nat; for (int q = 0; same && q < *n; q++) same = !strcmp((*v)[q], (*at)[q]);
    if (!*atl) { *atl = s->line; *at = (char **)xmalloc(sizeof(char *) * (size_t)(*n + 1)); for (int q = 0; q < *n; q++) (*at)[q] = xstrdup((*v)[q]); *nat = *n; }
    else if (!same) { hc_items_free(*v, *n); *v = NULL; *n = 0; return hc_err(sx, s->line, "the 'sep ... at' lines have different texts (line %d has another one)", *atl); }
    return 0;
}
/* the separators (the tails) are the empty set when all their lines are: no joint (no tail) */
static void sep_empty(MosaicCtx *sx, int e[2][2]) {
    for (int t = 0; t < 2; t++) if (e[t][1]) mosaic_msg(sx, "WARNING: line %d: '%s' is the empty set: %s\n", e[t][0], t ? "tail" : "sep", t ? "there is nothing to try" : "nothing of two pieces or more is tried");
}
/* the separators and the where of the pick E. The where steps before the functions of the set go away (the engine checks them); of those after a function only what is about the string
 * stays in its step. 0 = ok, -2 = error (printed) */
static int pk_clauses(MosaicCtx *sx, const PkSet *k, PePick *E) {
    int rc = 0, nat = 0, atl = 0, e[2][2] = { { 0, 0 }, { 0, 0 } }, before = 1; char **at = NULL;
    for (int c = 0; c < k->nsl && !rc; c++) {
        char **v = NULL; int n = 0; const AstUnit *u = &k->sl[c].cond;
        if (!(rc = sep_take(sx, k->set, "sep", &k->sl[c], &v, &n, &at, &nat, &atl, e))) {               /* sep: the separators; sep ... at: those of the segments and a layout of the cuts */
            pe_pick_seps(E, v, n, u->n != NULL);
            XN *x = u->n ? bd_cut_line(sx, E, u) : NULL;                                          /* sep {/} at pos in {3, 7}: the joints after those pieces */
            if (u->n) rc = x ? pe_pick_cut(sx, E, x, k->sl[c].line) : -2;
        }
        hc_items_free(v, n);
    }
    if (!rc) sep_empty(sx, e);
    hc_items_free(at, nat);
    for (Step **p = &STEPS[k->set], *s; !rc && (s = *p); ) {
        StepFns *x = (StepFns *)s->fns; int only = fns_only_where(x) && !s->rl && !s->npops; if (!only) before = 0;
        for (int q = 0; only && q < x->nwu && !rc; q++) rc = bd_pick_where(sx, k->set, E, &x->wu[q], before ? NULL : x);
        if (only && !x->wx) { *p = (Step *)s->next; s->next = NULL; steps_free(s); } else p = (Step **)&s->next;
    }
    return rc || fx_where_compile_chain(sx, k->set) ? -2 : 0;
}
/* 0 = ok; -2 = error (printed). Every pick-set becomes a pool (once per set picked from) and a pick of the engine */
static int pk_finish(MosaicCtx *sx) {
    int rc = 0;
    if (sx->npks) {
        for (int ki = 0; ki < sx->npks; ki++) set_find(sx, sx->pks[ki].from);                   /* every pool first: a predefined set that one names is made now, before the table */
        int *pool = (int *)xmalloc(sizeof(int) * (size_t)(NSETS > 0 ? NSETS : 1)); for (int i = 0; i < NSETS; i++) pool[i] = -1;      /* the pool made for each set */
        for (int ki = 0; ki < sx->npks && !rc; ki++) {
            PkSet *k = &sx->pks[ki]; if (USER_OFF[k->set]) continue;                          /* a pick switched off (!) or not used is not made: its pool stays a set like the others */
            int pj = set_find(sx, k->from); char use[160];                                    /* pick N from (a union b): a set in parentheses has its internal name */
            snprintf(use, sizeof use, "pick ... from %s in '%s'", pj >= 0 ? set_lbl(sx, pj) : k->from, set_lbl(sx, k->set));
            if ((rc = set_values(sx, k->set, pj, k->from, k->line, use, 0))) break;
            if (pool[pj] < 0) {
                char poolname[48]; pk_name(sx, pj, "pool", poolname, sizeof poolname); pk_unique(sx, poolname, sizeof poolname);
                if ((pool[pj] = pe_pool_new(sx, poolname, pj, k->line)) < 0) { rc = -2; break; }
                snprintf(PE_POOLS[pool[pj]].label, sizeof PE_POOLS[0].label, "%s", set_lbl(sx, pj));       /* the messages name the set as written, not the internal identifier of the pool */
                if ((rc = pk_pool(sx, k->set, pj, &PE_POOLS[pool[pj]], k->line, use))) break;
            }
            OFF[pj] = 1;                                                                      /* a pool does not enter the candidates on its own */
            char pn[48]; snprintf(pn, sizeof pn, "%s", PICK_NAME[k->set]); pk_unique(sx, pn, sizeof pn);        /* taken by another pick (or a pool): this one gets a number */
            if (strcmp(pn, PICK_NAME[k->set])) { free(PICK_NAME[k->set]); PICK_NAME[k->set] = xstrdup(pn); }
            int e = pe_pick_new(sx, pn, set_lbl(sx, k->set), pool[pj], k->mask, k->repl, k->line);
            rc = e < 0 ? -2 : pk_clauses(sx, k, &PE_PICKS[e]);
            if (!rc && k->set < sx->npkw && sx->pkw[k->set]) PE_PICKS[e].tset = k->set;          /* its conditions on the whole string: checked on every string it gives (also in a union of picks) */
        }
        free(pool);
    }
    if (!rc) pk_union_of_picks(sx);
    pk_free(sx);
    return rc ? -2 : 0;
}

/* a separator or a tail s (taken: freed when it is already there) after those of a, each text once (h: the index of those already there; put: s goes into it too) */
static void sc_push(const char ***a, int *n, int *cap, char *s, PkHash *h, int put) {
    if (h && pkh_get(h, s) >= 0) { free(s); return; }
    if (*n >= *cap) { *cap = *cap ? *cap * 2 : 64; *a = (const char **)xrealloc((void *)*a, sizeof(char *) * (size_t)*cap); }
    (*a)[(*n)++] = s; if (put) pkh_put(h, s, *n - 1);
}
/* the condition of a 'sep ... at' line of the cross cs (name), compiled: it is an error when it holds beyond the 63 joints that a cross has for it. NULL after the message */
static void *comb_at(MosaicCtx *sx, const CombSpec *cs, const char *name, const AstUnit *at) {
    XN *x = bd_cut_line(sx, NULL, at); int lo = 0, hi = 0; for (int k = 0; k < cs->nit; k++) { lo += cs->it[k].lo; hi += cs->it[k].hi; }
    for (int n = lo > 65 ? lo : 65; x && n <= hi; n++) for (int k = 64; k < n; k++) {
        SlotCtx gc; memset(&gc, 0, sizeof gc); gc.pos = k; gc.rpos = n - k; gc.n = n; XEnv e = { FXW_D, 0, 0, 0, &gc, &gc, &gc, NULL, NULL };
        if (pe_xobj(x, &e)) { hc_err(sx, ut_line(at), "'%s': 'sep ... at' holds at the joint after piece %d of %d: a cross puts the separator of 'at' only in its first 63 joints", name, k, n); return NULL; }
    }
    return x;
}
/* THE SEPARATORS AND THE TAILS of the candidate, now that every set is known: the texts of its sep and tail lines, each once in the order of the lines (exactly those: "" is no
 * separator, no tail), and the separators and the conditions of its 'sep ... at' lines (alternative layouts of the joints, the rule of a pick and of a cross). 0 or -2 */
static int asm_seps(MosaicCtx *sx) {
    int atl = 0, rc = 0, e[2][2] = { { 0, 0 }, { 0, 0 } }; PkHash hs = { NULL, NULL, 0, 0 }, ht = { NULL, NULL, 0, 0 }; CombSpec *cs = sx->lw_cs;       /* (the lines of the candidate written as a cross) */
    for (int i = 0; cs && i < cs->nsl + cs->ntl && !rc; i++) {
        int tl = i >= cs->nsl; SepLine *s = tl ? &cs->tl[i - cs->nsl] : &cs->sl[i]; char **v = NULL; int n = 0;
        if ((rc = sep_take(sx, -1, tl ? "tail" : "sep", s, &v, &n, &sx->aat, &sx->naat, &atl, e))) break;
        if (s->cond.n) { sx->acut = (void **)xrealloc(sx->acut, sizeof(void *) * (size_t)(sx->nacut + 1)); if (!(sx->acut[sx->nacut++] = comb_at(sx, cs, sx->lw_name, &s->cond))) rc = -2; }
        else {                                                                                  /* a set has each text once: only the texts of the lines before are indexed */
            const char ***a = tl ? &TAILS : &SEPS; int *na = tl ? &NTAILS : &NSEPS, *ca = tl ? &TAILCAP : &SEPCAP; PkHash *h = tl ? &ht : &hs;
            for (int q = h->n; q < *na; q++) pkh_put(h, (*a)[q], q);
            for (int k = 0; k < n; k++) { sc_push(a, na, ca, v[k], h, !s->name); v[k] = NULL; }
        }
        hc_items_free(v, n);
    }
    if (!rc) sep_empty(sx, e);
    pkh_free(&hs); pkh_free(&ht); return rc;
}
