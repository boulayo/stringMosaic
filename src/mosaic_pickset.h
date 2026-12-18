/* mosaic_pickset.h - the pick phrase of a set header (the SQL-like language of the picks):
 *
 *     [pool] {A♥, A♦, ..., 2♠}                          the pool: a set like the others, its elements are the objects (a repeated element = a copy)
 *     [hand] pick 10 from pool [with replacement]       the set takes its elements from a pick of 10 objects of the pool
 *         where CONDITION                                zero or more lines: all must hold (docs/LANGUAGE.md § 6.7); 'COND per ATTRIBUTE' repeats it for every value
 *         sep SET                                        the separators between the objects (a list {"", "-"}: each one is tried)
 *         sep SET at CONDITION                           another separator at the points where the condition holds (pos = objects before the point, n = objects in all);
 *                                                        several such lines are alternative layouts (the same rule under a cross: sep_take, sep_layouts)
 *
 * The lines are collected while the file is read (pk_register, body_line); at the end of the file (pk_finish), when every set is complete, each pick-set becomes a pool and a pick
 * of mosaic_pickengine.h (pe_pool_*, pe_pick_*), with the line numbers of the file for the messages. */

static int pk_find(MosaicCtx *sx, int set) { for (int k = 0; k < sx->npks; k++) if (sx->pks[k].set == set) return k; return -1; }
/* the phrase 'pick SIZE from POOL [with replacement]' of a header (size and from: taken): the set becomes a pick-set */
static void pk_register(MosaicCtx *sx, int cur, int lineno, unsigned __int128 mask, char *from, int repl) {
    if (sx->npks >= sx->pkcap) { sx->pkcap = sx->pkcap ? sx->pkcap * 2 : 4; sx->pks = (PkSet *)xrealloc(sx->pks, sizeof(PkSet) * (size_t)sx->pkcap); }
    PkSet *k = &sx->pks[sx->npks++]; memset(k, 0, sizeof *k);
    k->set = cur; k->line = lineno; k->repl = repl; k->mask = mask; k->from = from;
}
static void sep_line_free(SepLine *s) { hc_items_free(s->v, s->n); free(s->name); memset(s, 0, sizeof *s); }
/* A 'sep' LINE under a cross or a pick (text: after the word sep), read by the parser of mosaic_ast.h into *s: a list in braces or range(...) are the separators; any
 * other set (a name, a set of its own built now: sep s union {"."}) gives its elements, known at the end of the file. The condition after 'at' is
 * kept with the text it is written with. 0, or -2 after the message */
static int sep_line(MosaicCtx *sx, int kw, int set, const char *text, int line, SepLine *s) {
    const char *word = LX_WORDTAB[kw].w; AstTree *t = rd_tree(sx, kw, set, AST_SEP, text, line); memset(s, 0, sizeof *s); s->line = line;
    int rc = t->nerr ? -2 : 0, ep = t->epos; char msg[480], pre[16]; strcpy(msg, t->nerr ? LX_SYNTAX : ""); snprintf(pre, sizeof pre, "%s ", word);
    AstNode *v = rc ? NULL : t->root->kid; const char *src = t->src;
    if (v && v->kind != AK_LIST && !(v->kind == AK_CALL && lx_kw(v->s, (size_t)v->n) == LXK_RANGE)) rc = hdr_build(sx, pre, t, v, -1, &s->name, 0);     /* (it writes its message) */
    else if (v) {
        sx->hc_cap = msg; rc = ls_items(sx, t, v, word, &s->v, &s->n, &ep);
        sx->hc_cap = NULL;
    }
    if (rc && msg[0]) hb_diag(sx, pre, t, 0, ep, msg);
    else if (!rc && (t->root->fl & AF_AT)) { const char *c = hc_ws(hc_ws(ast_end(src, v)) + 2), *e = src + strlen(src); while (e > c && lx_space(e[-1])) e--; s->cond = (AstUnit){ t, v->next, (int)(c - src), (int)(e - src) }; }
    if (rc) sep_line_free(s);
    return rc ? -2 : 0;
}
static void pk_free(MosaicCtx *sx) {
    for (int i = 0; i < sx->npks; i++) { PkSet *k = &sx->pks[i]; for (int c = 0; c < k->ncl; c++) sep_line_free(&k->cl[c].sep); free(k->cl); free(k->from); }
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
/* the attributes of a pool (to repeat a condition 'per ATTRIBUTE'): the name and the values */
typedef struct { char *name; char **val; int nv; int item; } PkAttr;     /* item: the place of the component in the cross (the name of a column can differ from the text written there) */
static void pk_attrs_free(PkAttr *a, int n) { for (int i = 0; i < n; i++) { free(a[i].name); for (int v = 0; v < a[i].nv; v++) free(a[i].val[v]); free(a[i].val); } free(a); }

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
/* cross(value, suit): the pool of the products. Fills the attributes (in the order of the components) and the template of the names. 0 = ok, -2 = error (printed) */
static int pk_cross(MosaicCtx *sx, int pj, PkAttr **atp, int *nat, Sb *tpl, int line) {
    const CombSpec *cs = COMPOSITE[pj]; PkAttr *at = NULL; int na = 0;
    if (cs->perm || cs->nsep || cs->ncut) return hc_err(sx, line, "'pick ... from %s': a pool made with cross(...) cannot have permute or 'sep' lines", set_lbl(sx, pj));
    for (int i = 0; i < cs->nit; i++) {
        const CItem *it = &cs->it[i];
        if (it->fl || it->lo != 1 || it->hi != 1) { pk_attrs_free(at, na); return hc_err(sx, line, "'pick ... from %s': the components of the cross must be written once, without floating or '?'", set_lbl(sx, pj)); }
        const char *lit = it->lit ? it->lit : (it->ninl == 1 ? it->inl[0] : NULL);
        if (lit) {
            if (strpbrk(lit, "{}")) { pk_attrs_free(at, na); return hc_err(sx, line, "'pick ... from %s': a fixed text of the cross cannot contain braces", set_lbl(sx, pj)); }
            pk_puts(tpl, lit); continue;
        }
        if (it->ninl > 1 || !it->tok) { pk_attrs_free(at, na); return hc_err(sx, line, "'pick ... from %s': a component of the cross is not the name of a set or a fixed text", set_lbl(sx, pj)); }
        int sj = set_find(sx, it->tok); char **cv = NULL, use[96], un[32]; int ncv = 0, *cp = NULL; const char *cname = sj >= 0 ? SETNAME[sj] : NULL;       /* the values: its elements after its functions */
        snprintf(use, sizeof use, "the pool %s", set_lbl(sx, pj)); if (sj >= 0 && (COMPOSITE[sj] || it->tok[0] == '<')) OFF[sj] = 1;
        if (set_values(sx, pj, sj, it->tok, line, use, 0)) { pk_attrs_free(at, na); return -2; }
        if (COMPOSITE[sj] && !COMPOSITE[sj]->uni) { pk_attrs_free(at, na); return hc_err(sx, line, "'pick ... from %s': the component '%s' is a cross or a permute", set_lbl(sx, pj), set_lbl(sx, sj)); }
        int rc = pk_col_values(sx, sj, line, &cv, &cp, &ncv); free(cp);
        if (rc) { pk_attrs_free(at, na); return rc; }
        if (ncv == 0) { pk_attrs_free(at, na); free(cv); return hc_err(sx, line, "'pick ... from %s': the component '%s' has no elements", set_lbl(sx, pj), set_lbl(sx, sj)); }
        if (it->tok[0] == '<') {                                                       /* the column is named after the only declared set cited inside the parentheses */
            int only = -1; pk_col_name(sx, sj, &only, 0);
            if (only >= 0) cname = SETNAME[only]; else { snprintf(un, sizeof un, "%s%d", PE_UNNAMED, i + 1); cname = un; }
        }
        for (int a = 0; a < na; a++) if (name_eq(at[a].name, cname)) {
            int same = set_find(sx, cs->it[at[a].item].tok) == sj;
            pk_attrs_free(at, na); for (int v = 0; v < ncv; v++) free(cv[v]); free(cv);
            if (same) return hc_err(sx, line, "'pick ... from %s': the set '%s' appears twice in the cross", set_lbl(sx, pj), set_lbl(sx, sj));
            return hc_err(sx, line, "'pick ... from %s': two components of the cross have the name '%s'", set_lbl(sx, pj), cname);
        }
        at = (PkAttr *)xrealloc(at, sizeof(PkAttr) * (size_t)(na + 1));
        at[na].name = xstrdup(cname); at[na].item = i; at[na].nv = ncv; at[na].val = cv; na++;
        pk_puts(tpl, "{"); pk_puts(tpl, cname); pk_puts(tpl, "}");
    }
    if (na == 0) { pk_attrs_free(at, na); return hc_err(sx, line, "'pick ... from %s': the cross has no set to pick from", set_lbl(sx, pj)); }
    *atp = at; *nat = na; return 0;
}
static int pk_text_ok(MosaicCtx *sx, int set, const char *s) {
    for (const StepFns *x = (const StepFns *)sx->pkw[set]; x; x = x->wnext) if (!fx_where_ok(sx, x, s)) return 0;
    return 1;
}
/* the objects of a pool written as a union of plain lists (or lists in braces, or other such unions): names and copies, in the written order */
/* the 'where' lines of a cross pool look at the NAME of each object (the whole text, as for any composite): the objects that fail them go to 'exclude = {...}' */
static void pk_tpl_name(Sb *o, const char *tpl, const PkAttr *at, int nat, const int *ix) {
    o->n = 0; if (o->s) o->s[0] = 0;
    for (const char *p = tpl; *p; ) {
        if (*p == '{') { const char *e = strchr(p, '}'); size_t l = (size_t)(e - p - 1);
                         for (int a = 0; a < nat; a++) if (strlen(at[a].name) == l && !strncmp(at[a].name, p + 1, l)) { pk_puts(o, at[a].val[ix[a]]); break; }
                         p = e + 1; continue; }
        pk_put(o, p, 1); p++;
    }
}
static int pk_cross_exclude(MosaicCtx *sx, int pj, const PkAttr *at, int nat, const char *tpl, PePool *D, const StepFns *also) {
    int *ix = (int *)xcalloc((size_t)nat, sizeof(int)); const CombSpec *cs = COMPOSITE[pj]; fx_srefs_where(sx, cs->wstep, pj);
    const char **cols = (const char **)xcalloc((size_t)cs->nit + 1, sizeof(char *)); int *ka = (int *)xcalloc((size_t)cs->nit + 1, sizeof(int));
    for (int k = 0; k < cs->nit; k++) { ka[k] = -1; for (int a = 0; a < nat; a++) if (at[a].item == k) ka[k] = a; if (ka[k] < 0) cols[k] = cs->it[k].lit; }
    Sb nm = { NULL, 0, 0 }; long kept = 0;
    for (;;) {
        pk_tpl_name(&nm, tpl, at, nat, ix);
        for (int k = 0; k < cs->nit; k++) if (ka[k] >= 0) cols[k] = at[ka[k]].val[ix[ka[k]]];                  /* the value of each attribute: the columns of the object */
        if ((!cs->wstep || fx_where_cols(sx, cs->wstep, nm.s ? nm.s : "", cols)) && (!also || fx_where_ok(sx, also, nm.s ? nm.s : ""))) kept++;
        else pe_pool_exclude(D, nm.s ? nm.s : "");
        int a = nat - 1; while (a >= 0 && ++ix[a] == at[a].nv) { ix[a] = 0; a--; }
        if (a < 0) break;
    }
    int rc = 0;
    if (!kept) rc = hc_err(sx, COMPOSITE[pj]->wstep ? COMPOSITE[pj]->wline : HEADER_LINE[pj], "the 'where' lines of '%s' leave no object in the pool", set_lbl(sx, pj));
    free(ix); free(cols); free(ka); free(nm.s); return rc;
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
        CombSpec *cs = COMPOSITE[u]; if (!cs || !cs->uni || cs->nodup || cs->nwu || PICK_NAME[u] || cs->nit < 2) continue;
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
/* the columns of a cross pool: its components as attributes (the first one the slowest) and the template of the names */
static int pk_pool_cross(MosaicCtx *sx, PePool *D, int line, const PkAttr *at, int nat, const char *tpl) {
    for (int a = nat - 1; a >= 0; a--) if (pe_pool_attr(sx, D, at[a].name, at[a].val, at[a].nv, line)) return -2;
    pe_pool_tpl(D, tpl ? tpl : ""); return 0;
}
/* the columns of a pool are those of a cross written after 'from' (or in parentheses after it, a part of a union there): a set of its own <N>; any other set is a list of
 * values (a cross or a permute with a name: its strings) */
static int pk_cols(MosaicCtx *sx, int j) { return j >= 0 && COMPOSITE[j] && !COMPOSITE[j]->uni && !COMPOSITE[j]->perm && SETNAME[j][0] == '<'; }
/* the pool of the set pj (its first pick builds it): a list (also the strings of a cross or a permute), a cross written in the pick, or a union of lists (with at most one cross
 * written in the pick among the parts). at/nat: the columns, for the picks */
static int pk_pool(MosaicCtx *sx, int pj, int fresh, PePool *D, PkAttr **at, int *nat, int line) {
    int rc = 0;
    if (COMPOSITE[pj] && COMPOSITE[pj]->uni) {                                                           /* a union b: the objects of a and then those of b (an object in both is two copies) */
        char **nm = NULL; int *cp = NULL; int nn = 0; int cj = -1;
        for (int q = 0; q < COMPOSITE[pj]->nit && !rc; q++) {                                     /* a cross among the parts: its objects have the attributes, the others none (pool union jokers) */
            int j = set_find(sx, COMPOSITE[pj]->it[q].tok);
            if (SETNAME[pj][0] == '<' && pk_cols(sx, j)) { if (cj >= 0) rc = hc_err(sx, line, "'pick ... from %s': only one part of the union can be a cross", set_lbl(sx, pj)); cj = j; }
        }
        Sb tpl = { NULL, 0, 0 };
        if (!rc && cj >= 0) { char use[160]; snprintf(use, sizeof use, "the pool %s", set_lbl(sx, pj)); rc = set_values(sx, pj, cj, SETNAME[cj], line, use, 0); if (!rc) rc = pk_cross(sx, cj, at, nat, &tpl, line); OFF[cj] = 1; }
        if (!rc) { PkHash h = { NULL, NULL, 0, 0 }; rc = pk_uni_collect(sx, pj, &nm, &cp, &nn, line, 0, cj, &h); pkh_free(&h); }
        if (!rc && fresh && cj >= 0) {
            rc = pk_pool_cross(sx, D, HEADER_LINE[pj], *at, *nat, tpl.s);
            if (!rc && (COMPOSITE[cj]->wstep || COMPOSITE[pj]->wstep)) rc = pk_cross_exclude(sx, cj, *at, *nat, tpl.s ? tpl.s : "", D, COMPOSITE[pj]->wstep);
        }
        if (!rc && fresh) for (int e = 0; e < nn && !rc; e++) rc = pe_pool_item(sx, D, nm[e], cp[e], HEADER_LINE[pj]);
        for (int e = 0; e < nn; e++) free(nm[e]);
        free(nm); free(cp); free(tpl.s);
    } else if (pk_cols(sx, pj)) {                                                                  /* cross(value, suit): the components are the attributes, the first one the slowest */
        Sb tpl = { NULL, 0, 0 }; rc = pk_cross(sx, pj, at, nat, &tpl, line);
        if (!rc && fresh) {
            rc = pk_pool_cross(sx, D, HEADER_LINE[pj], *at, *nat, tpl.s);
            if (!rc && COMPOSITE[pj]->wstep) rc = pk_cross_exclude(sx, pj, *at, *nat, tpl.s ? tpl.s : "", D, NULL);
        }
        free(tpl.s);
    } else {                                                                                       /* a list (the functions of the pool are the spellings of its objects; a composite is built with them) */
        if (!NEL[pj]) return hc_err(sx, line, "'pick ... from %s': the pool has no elements", set_lbl(sx, pj));
        if (COMPOSITE[pj]) D->pset = -1;
        if (fresh) for (int e = 0; e < NEL[pj] && !rc; e++) rc = pe_pool_item(sx, D, SET[pj][e], 1 + (COPIES[pj] && e < NCOPIES[pj] ? COPIES[pj][e] : 0), HEADER_LINE[pj]);
    }
    return rc;
}
/* ONE SEP LINE of a pick, a cross (or the candidate) now that every set is known (one rule): its separators (*v, *n, to free), and the rule of the 'sep ... at' lines, which
 * are alternative layouts of the joints with the same separators (*at: those of the first one, at line *atl). e[t]: the first line of the sep (t = 0) or tail (1) lines and
 * whether they all gave nothing so far. 0 or -2 */
static int sep_take(MosaicCtx *sx, int owner, const char *word, SepLine *s, char ***v, int *n, char ***at, int *nat, int *atl, int e[2][2]) {
    if (sep_values(sx, owner, word, s, v, n)) return -2;
    int *f = e[*word == 't']; if (!f[0]) { f[0] = s->line; f[1] = 1; } f[1] &= !*n;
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
/* the lines under 'pick N from POOL' (where / sep), on the pick E. 0 = ok, -2 = error (printed) */
static int pk_clauses(MosaicCtx *sx, const PkSet *k, PePick *E) {
    int rc = 0, nat = 0, atl = 0, e[2][2] = { { 0, 0 }, { 0, 0 } }; char **at = NULL;
    for (int c = 0; c < k->ncl && !rc; c++) {
        PkClause *cl = &k->cl[c]; char **v = NULL; int n = 0;
        if (cl->kind == PKC_WHERE) rc = bd_pick_line(sx, k->set, E, &cl->u);                     /* the reader of the conditions (mosaic_bind.h) */
        else if (!(rc = sep_take(sx, k->set, "sep", &cl->sep, &v, &n, &at, &nat, &atl, e))) {               /* sep: the separators; sep ... at: those of the segments and a layout of the cuts */
            const AstUnit *u = &cl->sep.cond; pe_pick_seps(E, v, n, u->n != NULL);
            XN *x = u->n ? bd_cut_line(sx, E, u) : NULL;                                          /* sep {/} at pos in {3, 7}: the joints after those pieces */
            if (u->n) rc = x ? pe_pick_cut(sx, E, x, cl->sep.line) : -2;
        }
        hc_items_free(v, n);
    }
    if (!rc) sep_empty(sx, e);
    hc_items_free(at, nat); return rc;
}
/* 0 = ok; -2 = error (printed). Every pick-set becomes a pool (once per set picked from) and a pick of the engine */
static int pk_finish(MosaicCtx *sx) {
    int rc = 0;
    if (sx->npks) {
        for (int ki = 0; ki < sx->npks; ki++) set_find(sx, sx->pks[ki].from);                   /* every pool first: a predefined set that one names is made now, before the table */
        int *pool = (int *)xmalloc(sizeof(int) * (size_t)(NSETS > 0 ? NSETS : 1)); for (int i = 0; i < NSETS; i++) pool[i] = -1;      /* the pool made for each set */
        for (int ki = 0; ki < sx->npks && !rc; ki++) {
            PkSet *k = &sx->pks[ki]; PkAttr *at = NULL; int nat = 0;
            if (USER_OFF[k->set]) continue;                                                   /* a pick switched off (!) is not made: its pool stays a set like the others */
            int pj = set_find(sx, k->from); char use[160];                                    /* pick N from (a union b): a set in parentheses has its internal name */
            snprintf(use, sizeof use, "pick ... from %s in '%s'", pj >= 0 ? set_lbl(sx, pj) : k->from, set_lbl(sx, k->set));
            if ((rc = set_values(sx, k->set, pj, k->from, k->line, use, pj >= 0 && COMPOSITE[pj] && !COMPOSITE[pj]->uni && !pk_cols(sx, pj)))) break;     /* (a cross or a permute with a name: its strings, built now) */
            int fresh = pool[pj] < 0;
            if (fresh) {
                char poolname[48]; pk_name(sx, pj, "pool", poolname, sizeof poolname); pk_unique(sx, poolname, sizeof poolname);
                if ((pool[pj] = pe_pool_new(sx, poolname, pj, k->line)) < 0) { rc = -2; break; }
                snprintf(PE_POOLS[pool[pj]].label, sizeof PE_POOLS[0].label, "%s", set_lbl(sx, pj));       /* the messages name the set as written, not the internal identifier of the pool */
            }
            PePool *D = &PE_POOLS[pool[pj]];
            rc = pk_pool(sx, pj, fresh, D, &at, &nat, k->line); OFF[pj] = 1;                 /* a pool does not enter the candidates on its own */
            if (!rc) {
                char pn[48]; snprintf(pn, sizeof pn, "%s", PICK_NAME[k->set]); pk_unique(sx, pn, sizeof pn);        /* taken by another pick (or a pool): this one gets a number */
                if (strcmp(pn, PICK_NAME[k->set])) { free(PICK_NAME[k->set]); PICK_NAME[k->set] = xstrdup(pn); }
                int e = pe_pick_new(sx, pn, set_lbl(sx, k->set), pool[pj], k->mask, k->repl, k->line);
                rc = e < 0 ? -2 : pk_clauses(sx, k, &PE_PICKS[e]);
                if (!rc && k->set < sx->npkw && sx->pkw[k->set]) PE_PICKS[e].tset = k->set;      /* its where lines on the whole string: checked on every string it gives (also in a union of picks) */
            }
            pk_attrs_free(at, nat);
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
/* THE SEPARATORS AND THE TAILS of the candidate, now that every set is known: the texts of its sep and tail lines, each once in the order of the lines (exactly those: "" is no
 * separator, no tail), and the separators and the conditions of its 'sep ... at' lines (alternative layouts of the joints, the rule of a pick and of a cross). 0 or -2 */
static int asm_seps(MosaicCtx *sx) {
    int atl = 0, rc = 0, e[2][2] = { { 0, 0 }, { 0, 0 } }; PkHash hs = { NULL, NULL, 0, 0 }, ht = { NULL, NULL, 0, 0 }; CombSpec *cs = sx->lw_cs;       /* (the lines of the candidate written as a cross) */
    for (int i = 0; cs && i < cs->nsl + cs->ntl && !rc; i++) {
        int tl = i >= cs->nsl; SepLine *s = tl ? &cs->tl[i - cs->nsl] : &cs->sl[i]; char **v = NULL; int n = 0;
        if ((rc = sep_take(sx, -1, tl ? "tail" : "sep", s, &v, &n, &sx->aat, &sx->naat, &atl, e))) break;
        if (s->cond.n) { sx->acut = (void **)xrealloc(sx->acut, sizeof(void *) * (size_t)(sx->nacut + 1)); if (!(sx->acut[sx->nacut++] = bd_cut_line(sx, NULL, &s->cond))) rc = -2; }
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
