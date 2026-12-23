/* mosaic_reader.h - reads the sets file: the sets, the candidate, the sections and the options that come with them; then the checks and the streamed set (check_sets).
 * Nothing about the sets is in the code: names, order, roles (optional, off), functions and sources all come from the file (their state: mosaic_sets.h).
 * The file is read once by the parser of mosaic_ast.h and each set is built by mosaic_header.h into a source and a chain of steps (mosaic_steps.h); the rest of the language is described where it is applied: the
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
        op->kind = b->kind; op->def = (PartDef *)xcalloc(1, sizeof *d);
        if (d) { for (int c = 0; c < d->ncls; c++) pd_add(op->def, d->name[c], d->cx[c]); if (d->sep) { op->def->sep = xstrdup(d->sep); op->def->seplen = d->seplen; } }
        if (bd_counts_line(sx, cur, op, &b->u)) { partop_free(op); return -2; }
        Step *s = STEPS[cur]; for (int q = 0; q < b->stage; q++) s = (Step *)s->next;              /* (the step of extract / drop: the header made it) */
        const PartOp **na = (const PartOp **)xrealloc((void *)s->pops, sizeof(PartOp *) * (size_t)(s->npops + 1));
        na[s->npops++] = op; s->pops = na;
    }
    return 0;
}
/* the where that follows cross(...) in the set j, before any function: it is on the concatenations (its columns, the pushdown); in the candidate too */
static void comb_front(MosaicCtx *sx, int j, CombSpec *cs) {
    Step *h = STEPS[j]; if (cs->uni || !h || !h->fns || h->rl || h->npops || !fns_only_where(h->fns)) return;
    cs->wstep = (StepFns *)h->fns; h->fns = NULL; STEPS[j] = (Step *)h->next; h->next = NULL; steps_free(h);
}
/* SET j READY TO BE BUILT, once: its classes, the where and the parts of a cross, the where of its functions (of the candidate's: filt_chain), then the numeric arguments (the
 * where of a pick: pk_clauses). At the end of the file in the order of the sets, or before, when a condition names the set (it is built then). 0 or -2 */
static int set_ready(MosaicCtx *sx, int j) {
    if (READY[j]) return 0;
    READY[j] = 1;
    if (NPART_LISTS[j] && part_resolve(sx, j)) return -2;
    if (COMPOSITE[j]) comb_front(sx, j, COMPOSITE[j]);
    return (COMPOSITE[j] && comb_clauses(sx, j)) || (j == sx->cfn - 1 && filt_chain(sx)) || (!PICK_NAME[j] && fx_where_compile_chain(sx, j)) ? -2 : 0;
}

/* a header built (H, its text as HEADER_TEXT) becomes the state of the set cur: its steps, partitions (resolved at the end of the file: part_resolve), composite, source
 * and elements (hidden: a set written in parentheses, which is never a piece of the candidates) */
static void hdr_install(MosaicCtx *sx, HdrCanon *H, int cur, int lineno, char *text, int hidden) {
    free(PART_LISTS[cur]); PART_LISTS[cur] = H->pbr; NPART_LISTS[cur] = H->npbr; H->pbr = NULL; H->npbr = 0;
    if (H->cmb) { COMPOSITE[cur] = H->cmb; COMPOSITE[cur]->lineno = lineno; H->cmb = NULL; }                           /* cross / permute / union: the composite passes to the slot */
    steps_free(STEPS[cur]); STEPS[cur] = H->steps; H->steps = H->last = NULL;                                     /* the steps of the functions */
    if (hidden) REQUIRED[cur] = 0;
    if (H->file) { SPATH[cur] = H->file; H->file = NULL; }                                                 /* the source of the elements (one per set) */
    if (H->tx) { TEXT_SPEC[cur] = H->tx; H->tx = NULL; }
    if (H->pk_from) { char pn[40]; pk_name(sx, cur, "pick", pn, sizeof pn); PICK_NAME[cur] = xstrdup(pn); }   /* 'pick SIZE from POOL': the pick is named like the set */
    hc_gen_apply(sx, cur, H->gen, H->ngen);                                                            /* range / dates: the elements are born here */
    HEADER_TEXT[cur] = text;
    SetIdx ix; si_init(sx, &ix, cur);                                                                 /* [pool] {A, B, B}: the elements written in the header (a repeated one is a copy) */
    for (int k = 0; k < H->ninl; k++) if (!si_add(sx, &ix, cur, H->inl[k], 1)) set_dup(sx, cur);
    H->ninl = 0;                                                                                       /* (the elements are the set's now) */
    si_free(&ix);
    if (H->pk_from) { pk_register(sx, (PkSet){ cur, lineno, H->pk_repl, H->pk_from, H->pk_mask, H->sl, H->nsl }); H->pk_from = NULL; H->sl = NULL; H->nsl = 0; }
    hc_free(H);
}
/* THE SET cur read from its node x, or a set written where a set goes (cur < 0: x is any operand, its name in *paren, hc_setname: in (a uppercase)), built by mosaic_header.h; the
 * sets written in it become hidden sets <N> (in parentheses, the pool of a pick, ...), then the set itself. 0, or -2 after the message */
static int hdr_build(MosaicCtx *sx, AstTree *t, AstNode *x, int cur, char **paren) {
    char msg[480] = ""; HB H; memset(&H, 0, sizeof H); H.sx = sx; H.t = t; H.line = ast_line(t, x->pos); H.n0 = sx->nanon; HdrCanon o; sx->hc_cap = msg;
    int rc = cur >= 0 ? bh_items(&H, x->kid, NULL, &o) : (*paren = hc_setname(&H, x)) ? 0 : -2; sx->hc_cap = NULL;
    if (rc) ast_msg(sx, "sets: ", t, H.epos, "%s", msg);
    for (int k = 0; k < H.nhid; k++) {                                                                /* the hidden sets, in the order of their numbers */
        BHid *h = &H.hid[k]; if (rc) { hc_free(&h->h); free(h->text); continue; }
        int c = new_set_slot(sx, h->name); HEADER_LINE[c] = ast_line(t, h->pos); sx->nanon++; hdr_install(sx, &h->h, c, HEADER_LINE[c], h->text, 1);
    }
    if (!rc && cur >= 0) hdr_install(sx, &o, cur, HEADER_LINE[cur], bh_text(&H, x->tb, x->te), 0);
    free(H.hid); return rc;
}
/* j is used by a set outside in[0, nin) (the sets that read it part after part) or by the candidate, as the sets cite it, not as their text: a component of a cross, a
 * permute or a union, or change / insert(K, j), of a set that is not switched off; named in a condition or used as a list of values (a pool, sep: the citations) */
static int set_user(MosaicCtx *sx, int j, const int *in, int nin) {
    if (cite_by(sx, j, in, nin)) return 1;
    for (int i = 0; i < NSETS; i++) {
        if (USER_OFF[i] || int_in(in, nin, i)) continue;
        for (int k = 0; COMPOSITE[i] && k < COMPOSITE[i]->nit; k++) if (COMPOSITE[i]->it[k].tok && name_eq(COMPOSITE[i]->it[k].tok, SETNAME[j])) return 1;
        for (const Step *s = STEPS[i]; s; s = s->next) if (s->fns->cref && name_eq(s->fns->cref, SETNAME[j])) return 1;
    }
    return 0;
}
/* THE SETS THAT THE CANDIDATE USES, found in the text before anything is built. seen[j]: the set j is cited, as a set, by a set that is used (or by a render); use[j]: and not only
 * as a component of the candidate itself; q: the sets seen, in their order; at[j]: the declaration of j (NULL: a predefined set) */
typedef struct { unsigned char *seen, *use; int *q, nq; const AstNode **at; } LwUse;
/* the citations in the node n. as: what a name is there: 0 a word or a column, 1 a set, 2 a component of the candidate, 3 (n is the cross of the candidate) */
static void lw_uses(MosaicCtx *sx, LwUse *W, const AstNode *n, int as) {
    if (n->kind == AK_NAME || n->kind == AK_QNAME) {
        if (!as) return;
        const char *x = n->s; int k = n->n; if (n->kind == AK_QNAME) k = ast_qtrim(n, &x);
        char *w = hc_dup(x, (size_t)k); int j = hc_find_set(sx, w); free(w); if (j < 0) return;       /* (no set: an error when it is read) */
        if (as == 1) W->use[j] = 1;
        if (!W->seen[j]) { W->seen[j] = 1; W->q[W->nq++] = j; }
        return;
    }
    int kw = n->kind == AK_CALL ? lx_kw(n->s, (size_t)n->n) : 0, crs = kw == LXK_CROSS || kw == LXK_PERMUTE, src = 1;
    for (const AstNode *k = n->kid; k; src = n->kind == AK_HEADER && k->kind == AK_UNION, k = k->next) {
        int in = 0;
        switch (n->kind) {
        case AK_HEADER: in = src ? as : 0; break;                                                      /* its source, not the names of its functions */
        case AK_CALL: in = crs ? (as == 3 ? 2 : 1) : kw == LXK_FLOATING ? as : kw == LXK_DISTINCT || kw == LXK_CHANGE || kw == LXK_INSERT; break;
        case AK_OPTQ: in = as; break;
        case AK_GROUP: in = 1; break;
        case AK_PICK: in = k != n->kid; break;
        case AK_SEP: case AK_TAIL: in = k == n->kid; break;
        case AK_IN: in = !k->next; break;
        }
        lw_uses(sx, W, k, in);
    }
}
/* a component of the candidate that is not a set of its own (written more than once, named elsewhere, a text, a list in braces): a copy, a hidden union of it */
static int lw_copy(MosaicCtx *sx, const CItem *it, int line) {
    char nm[32]; snprintf(nm, sizeof nm, "<%d>", ++sx->nanon); int j = new_set_slot(sx, nm); HEADER_LINE[j] = line; HEADER_TEXT[j] = xstrdup(it->tok ? it->tok : it->txt ? it->txt : "");
    CombSpec *u = (CombSpec *)xcalloc(1, sizeof *u); u->uni = 1; u->lineno = line; u->nit = 1; u->it = (CItem *)xcalloc(1, sizeof(CItem)); COMPOSITE[j] = u;
    CItem *c = u->it; c->set = -1; c->lo = c->hi = 1; c->tok = it->tok ? xstrdup(it->tok) : NULL; c->lit = it->lit ? xstrdup(it->lit) : NULL; c->ninl = it->ninl;
    if (it->inl) { c->inl = (char **)xmalloc(sizeof(char *) * ((size_t)c->ninl + 1)); for (int e = 0; e < c->ninl; e++) c->inl[e] = xstrdup(it->inl[e]); }   /* (also {}: the empty set) */
    return j;
}
/* THE CANDIDATE is the set c (-1: none). The sets of the file that it does not use are switched off, with their hidden sets (USER_OFF: 1 written with '!', 2 not used). THE PIECES OF THE
 * CANDIDATE (lw_ord): when c is a cross(...) or a permute(...), it is lowered to the plan of the candidate: its components become the pieces in its order (x?: optional; floating(x)
 * and permute: floating; a component written more than once or used elsewhere, a text or a list in braces: a copy of its own, a hidden union of it), its parts those of the candidate
 * (sep, tail, directions), its last where, after the functions, that of the candidate, its functions those of the candidate, and the cross is never built. Otherwise c itself is the only piece */
static void lw_lower(MosaicCtx *sx, int c) {
    sx->lw_set = c; int n0 = NSETS, room = NSETS + (int)(sizeof SET_PREDEF / sizeof SET_PREDEF[0]); LwUse W; memset(&W, 0, sizeof W);
    W.seen = (unsigned char *)xcalloc((size_t)room, 2); W.use = W.seen + room; W.q = (int *)xmalloc(sizeof(int) * (size_t)room); W.at = (const AstNode **)xcalloc((size_t)room, sizeof *W.at);
    for (const AstTree *t = sx->trees; t; t = t->next) for (const AstNode *d = t->root->kind == AK_FILE ? t->root->kid : t->root; d; d = d->next) {
        if (d->kind == AK_DECL) W.at[d->bv] = d->kid;
        else for (const AstNode *h = d->kid; h; h = h->next) for (const AstNode *f = h->kid; f; f = f->next) lw_uses(sx, &W, f, 0);      /* a render */
    }
    if (c >= 0 && !W.seen[c]) { W.seen[c] = 1; W.q[W.nq++] = c; }
    for (int k = 0; k < W.nq; k++) if (W.at[W.q[k]]) lw_uses(sx, &W, W.at[W.q[k]], W.q[k] == c && !(W.at[c]->kid->next && W.at[c]->kid->next->kind == AK_UNION) ? 3 : 1);
    for (int i = 0, off = 0; i < n0; i++) {
        if (SETNAME[i][0] != '<') off = USER_OFF[i] ? 1 : W.seen[i] ? 0 : 2;
        if (off) { USER_OFF[i] = (unsigned char)off; OFF[i] = 1; free(PICK_NAME[i]); PICK_NAME[i] = NULL; }                                  /* (a pick is not made) */
    }
    CombSpec *cs = c >= 0 && !NPART_LISTS[c] ? COMPOSITE[c] : NULL; int ok = cs && !cs->uni && cs->nit;
    int *set = (int *)xmalloc(sizeof(int) * (size_t)(2 * (cs ? cs->nit : 0) + 1)), *cp = cs ? set + cs->nit : set, np = 0;     /* the set of each component; cp: it becomes a copy of its own */
    for (int k = 0; ok && k < cs->nit; k++) { const CItem *it = &cs->it[k]; int j = set[k] = set_find(sx, it->tok); np += it->hi; ok = !it->tok || (j >= 0 && j != c && !USER_OFF[j]); }
    for (int k = 0; ok && k < cs->nit; k++) {                                                  /* a set in more pieces, floating or optional twice, would give each candidate more times: the cross stays a set */
        int n = 0, opt = 0, fl = 0; for (int q = 0; q < cs->nit; q++) if (set[q] >= 0 && set[q] == set[k]) { n += cs->it[q].hi; opt += cs->it[q].hi - cs->it[q].lo; fl |= cs->it[q].fl || cs->perm; }
        ok = n < 2 || (opt < 2 && !fl);
    }
    for (int k = 0; ok && k < cs->nit; k++) { int j = set[k]; cp[k] = j < 0 || cs->it[k].hi > 1 || W.use[j]; for (int q = 0; q < cs->nit; q++) cp[k] |= q != k && set[q] == j; }
    free(W.seen); free(W.q); free((void *)W.at);
    sx->lw_ord = (int *)xmalloc(sizeof(int) * (size_t)(ok ? np : 1));
    if (!ok) { free(set); if (c >= 0) { sx->lw_ord[sx->nlw++] = c; OFF[c] = 0; } return; }
    Step *p = NULL, *z = STEPS[c]; while (z && z->next) { p = z; z = (Step *)z->next; }
    if (z && z->fns && !z->rl && !z->npops && fns_only_where(z->fns)) {
        sx->filt_x = (void *)z->fns; z->fns = NULL; steps_free(z); if (p) p->next = NULL; else STEPS[c] = NULL;
    }
    sx->lw_name = SETNAME[c]; sx->lw_cs = cs; COMPOSITE[c] = NULL; OFF[c] = USER_OFF[c] = 1;
    if (STEPS[c]) sx->cfn = c + 1;                                                             /* its functions are applied to each candidate as to an element of a set */
    if (c == NSETS - 1 && !sx->cfn) { NSETS--; free(HEADER_TEXT[c]); HEADER_TEXT[c] = NULL; } else SETNAME[c] = xstrdup("<candidate>");         /* (the last set: its slot is given back, the arrays per set are those of the sets alone; a set after it, or its functions: it stays, hidden and off) */
    for (int k = 0; k < cs->nit; k++) for (int r = 0; r < cs->it[k].hi; r++) {                  /* (x, x?, x?: one component from 1 to 3 times, three pieces) */
        const CItem *it = &cs->it[k]; int j = cp[k] ? lw_copy(sx, it, cs->lineno) : set[k];
        sx->lw_ord[sx->nlw++] = j; REQUIRED[j] = r < it->lo; ISFLOATING[j] = it->fl || cs->perm; OFF[j] = 0;
    }
    free(set);
}
/* reads the sets file (or the text of MosaicOptions.sets_text). 0 = ok, -1 = file missing, -2 = format error (already reported). */
static int load_sets(MosaicCtx *sx, const char *path) {
    char *own; int nul, c = -1; const char *f = lx_open(sx, path, &own, &nul); if (!f) return -1;
    if (bom16((const unsigned char *)f)) { mosaic_msg(sx, "sets (%s): the file is UTF-16\n", path); free(own); return -2; }   /* (its zeros are no NUL of a UTF-8 file) */
    if (nul) { mosaic_msg(sx, "sets: line %d: the line has a NUL byte\n", nul); free(own); return -2; }
    snprintf(USED_SETS_FILE, sizeof USED_SETS_FILE, "%s", path);
    plan_init(sx);                                                                     /* the memory cap (and the plan of a saved state): the sets built while the file is read keep to it */
    pd_corpus_save(sx, path);                                                          /* MosaicTestOptions.dump_corpus: a copy of the text for the tests of the readers (mosaic_pdump.h) */
    AstTree *t = tree_read(sx, AST_FILE, f); free(own);
    if (t->nerr) return ast_msg(sx, "sets: ", t, t->epos, LX_SYNTAX);
    for (AstNode *d = t->root->kid; d; d = d->next) if (d->kind == AK_DECL) {
        const char *w; int n = ast_qtrim(d, &w), line = ast_line(t, d->pos); char *nm = hc_dup(w, (size_t)n); int k = nm_find(sx, nm);
        if (k >= 0) mosaic_msg(sx, "sets: line %d: the set '%s' is already defined at line %d\n", line, nm, HEADER_LINE[k]);        /* [Names] and [names] are the same name */
        int cur = k < 0 ? new_set_slot(sx, nm) : -1; free(nm); if (cur < 0) return -2;
        HEADER_LINE[cur] = line; d->bv = cur; USER_OFF[cur] = (d->fl & AF_OFF) != 0; if (!USER_OFF[cur]) c = cur;
        if (hdr_build(sx, t, d->kid, cur, NULL)) return -2;
    }
    if (NSETS && c < 0) { mosaic_msg(sx, "sets: every set of the file is switched off (!)\n"); return -2; }   /* as a file without sets */
    if (sx->only_set) {                                                                /* MosaicOptions.only_set: as if that set were the last one */
        if ((c = hc_find_set(sx, sx->only_set)) < 0) { mosaic_msg(sx, "sets: there is no set named \"%s\"\n", sx->only_set); return -2; }
        USER_OFF[c] = 0;
    }
    if (rn_read(sx)) return -2;
    lw_lower(sx, c);
    for (int i = 0; i < NSETS; i++) if ((!USER_OFF[i] || i == sx->cfn - 1) && set_ready(sx, i)) return -2;   /* the names are known now: classes, where, the parts of a cross; a set switched
                                                                                       off (!) or not used is read, but as if its conditions were not there: it uses no set */
    if (asm_seps(sx) || (sx->filt_x && filt_finish(sx))) return -2;        /* the candidate: its separators and tails, its where */
    if (rn_setup(sx)) return -2;                                                       /* the renders: [@renders], or the host's */
    if (pk_finish(sx)) return -2;                                                      /* the picks: translated into pools and picks */
    return 0;
}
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
    FILE *f = text_fopen(SPATH[j]); if (!f) { mosaic_msg(sx, MSG_NOTEXT, path_shown(sx, SPATH[j])); ERR = 1; return -2; }
    char *line = NULL; size_t cap = 0; SetIdx ix; si_init(sx, &ix, j); skip_bom(f); uint64_t room = ram_room(sx), by = 0; long long n = 0;
    while ((!room || by <= room) && (n = read_line(f, &line, &cap)) >= 0) {
        const char *e = file_line_elem(line);
        if (e && si_add(sx, &ix, j, e, 0)) by += strlen(e) + 49; else if (e) set_dup(sx, j);
    }
    si_free(&ix); free(line); fclose(f);
    if (n == -2) { mosaic_msg(sx, MSG_NOTEXT, path_shown(sx, SPATH[j])); ERR = 1; return -2; }          /* a NUL byte: no text file */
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
    for (int k = 0; k < cs->nit; k++) { int j = set_find(sx, cs->it[k].tok); if (j >= 0 && set_user(sx, j, &s, 1)) return -1; }      /* a part that another set uses too: the union is made in memory */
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
