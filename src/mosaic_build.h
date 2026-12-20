/* mosaic_build.h - THE BUILD OF THE SETS: one set on demand (a set cited by another one, in a condition, by change(K, NAME): its elements after its functions, also while
 * the file is read) and the expansion of one set within the memory plan; after the file is read, the expansion in dependency order, the ingredients (the sets used only inside
 * others), the groups of a union read part after part, and the streamed set that comes out of them. */


/* a set cited by name by cross/permute/floating/sep/change, or a pool, is an INGREDIENT (PARENT_COMPOSITE, the owner): it does not enter the candidates on its own, so
 * '?' makes no sense, and an ingredient 'off' is an error. To have the same list also as an autonomous piece, write a copy:
 * [copy] NAME. 0, or -2 after the message */
static int ingr_roles(MosaicCtx *sx, int j, const char *owner) {
    const char *why = UNION_GROUP[j] >= 0 ? "a union read part after part" : !REQUIRED[j] ? "?" : NULL;
    if (SETNAME[j][0] == '<' || (!why && !USER_OFF[j])) return 0;
    if (!why) { mosaic_msg(sx, "sets: line %d: '%s' is switched off (!) but '%s' uses it as an ingredient\n", HEADER_LINE[j], SETNAME[j], owner); return -2; }
    mosaic_msg(sx, "sets: line %d: '%s' is an ingredient of '%s': '%s' is not allowed on it\n", HEADER_LINE[j], SETNAME[j], owner, why);
    return -2;
}
static int check_ingredients(MosaicCtx *sx) { for (int j = 0; j < NSETS; j++) if (PARENT_COMPOSITE[j] && ingr_roles(sx, j, owner_name(sx, j))) return -2; return 0; }
static void expand_warn(MosaicCtx *sx, int i);                                  /* (a set built on demand builds the sets it cites: set_build ... expand_warn ... set_values) */
/* A SET CITED BY ANOTHER (in NAME, change(K, NAME)) gets its variants, now if they are not built yet: a composite is concatenated first (once: CBSTATE), then its functions; a
 * composite that is being concatenated is cited by one of its own components */
static void set_build(MosaicCtx *sx, int j) {
    if (COMPOSITE[j] && CBSTATE[j] == BUILD_IN_PROGRESS) { mosaic_msg(sx, "sets: line %d: " MSG_SELF "\n", HEADER_LINE[j], set_lbl(sx, j)); ERR = 1; }
    else if (COMPOSITE[j] && !EXPDONE[j]) { if (CBSTATE[j] == BUILD_TODO && comb_finish(sx, j)) ERR = 1; } else expand_warn(sx, j);
}
static const char *streamed_why(MosaicCtx *sx, int j) { return TEXT_SPEC[j] ? "reads from a text (streamed)" : SPATH[j] ? "reads from a file (streamed)" : "is generated on the fly (it does not fit in the memory limit)"; }   /* a streamed set, in the messages */
/* A SET USED AS A LIST OF VALUES (the pool of a pick, a part or a component of it, sep NAME, change / insert(K, NAME)): one check and one message for all of them. j (named w,
 * -1 when no set has this name), used by the set owner (use: where, for the message), must exist, not be owner nor use it in turn (a cycle), be in memory (a 'file' set is
 * read into memory now; not a text, not generated on the fly) and made (a pick is made after the file is read), with the roles of an ingredient. built: its elements after
 * its functions are built now (sep, change: an ingredient of owner, off; 2: sep and tail, which may have none); otherwise the pool makes its objects from them. 0, or -2 after the message */
static int set_values(MosaicCtx *sx, int owner, int j, const char *w, int line, const char *use, int built) {
    if (j != owner && file_use(sx, j)) return -2;
    int away = j >= 0 && j != owner && (IS_STREAMSPEC(j) || j == STREAMSET || UNION_GROUP[j] >= 0 || (PICK_NAME[j] && !PE_MADE));          /* not in memory (yet) */
    if (j < 0 ? sx->lw_name && name_eq(w, sx->lw_name) : j == owner || EXPDONE[j] == BUILD_IN_PROGRESS || CBSTATE[j] == BUILD_IN_PROGRESS) {   /* itself (also the candidate), or a set that uses it */
        mosaic_msg(sx, "sets: line %d: " MSG_SELF "\n", line, owner >= 0 ? set_lbl(sx, owner) : w); return -2; }
    const char *why = j < 0 ? "is not the name of a set" : !away ? NULL : UNION_GROUP[j] >= 0 ? "is a part of a union read part after part" : PICK_NAME[j] ? "takes its elements from a pick, made after the file is read" : streamed_why(sx, j);
    if (why) { mosaic_msg(sx, "sets: line %d: %s: '%s' %s\n", line, use, j >= 0 ? set_lbl(sx, j) : w, why); return -2; }
    if (ingr_roles(sx, j, set_lbl(sx, owner))) return -2;
    cite_add(sx, j, owner); if (!built) return 0;
    OFF[j] = 1; if (!PARENT_COMPOSITE[j]) PARENT_COMPOSITE[j] = owner + 1;
    if (set_ready(sx, j)) return -2;
    unsigned char was = owner >= 0 ? EXPDONE[owner] : 0; if (owner >= 0) EXPDONE[owner] = BUILD_IN_PROGRESS;         /* owner is in progress while j is built (a cycle if j uses it) */
    set_build(sx, j); if (owner >= 0) EXPDONE[owner] = was;
    if (ERR || IS_STREAMED(j)) { if (!ERR) mosaic_msg(sx, "sets: line %d: %s: '%s' %s\n", line, use, set_lbl(sx, j), streamed_why(sx, j)); return -2; }
    if (NEL[j] == 0 && built < 2) { mosaic_msg(sx, "sets: line %d: %s: '%s' has no elements\n", line, use, set_lbl(sx, j)); return -2; }
    return 0;
}
/* change(K, NAME): the characters are the elements of the set NAME (one per character), already expanded with its functions; NAME is an ingredient: it does not enter the candidates on its own */
static char *fx_change_chars(MosaicCtx *sx, int i, const StepFns *x) {                       /* the characters of change(K, NAME) in set i: NAME is expanded with its functions and becomes an ingredient */
    const char *fn = x->chins ? "insert" : "change"; StepFns *xw = (StepFns *)x; int j = set_find(sx, x->chref); char use[160];
    snprintf(use, sizeof use, "%s(%d, %s) in '%s'", fn, x->chK, j >= 0 ? set_lbl(sx, j) : x->chref, set_lbl(sx, i)); xw->chdone = 1;
    if (set_values(sx, i, j, x->chref, HEADER_LINE[i], use, 1)) { ERR = 1; return xstrdup(""); }
    size_t cap = 1; for (int e = 0; e < NEL[j]; e++) cap += strlen(SET[j][e]);
    char *cs = (char *)xmalloc(cap); int nc = 0;
    for (int e = 0; e < NEL[j]; e++) {
        int l = (int)strlen(SET[j][e]);
        if (l == 0 || u8_clen((const unsigned char *)SET[j][e], l) != l) { mosaic_msg(sx, "sets: line %d: %s: every element of '%s' must be ONE character (found \"%s\")\n", HEADER_LINE[i], use, set_lbl(sx, j), SET[j][e]); ERR = 1; cs[0] = 0; return cs; }
        int dup = 0; for (int q = 0; q < nc && !dup; ) { int ql = u8_clen((const unsigned char *)cs + q, nc - q); if (ql == l && !memcmp(cs + q, SET[j][e], (size_t)l)) dup = 1; q += ql; }
        if (!dup) { memcpy(cs + nc, SET[j][e], (size_t)l); nc += l; }
    }
    cs[nc] = 0; return cs;
}
/* A SET NAMED IN A CONDITION (in NAME, count(in NAME), classes, the conditions of a pick) is worth its elements after its functions, as everywhere: it is built when the set
 * whose condition it is (owner, -1: none) is built, in progress meanwhile (a cycle if j uses it); a 'file' set is read into memory. NULL, or what is wrong with j ("": the
 * message is out already) */
static const char *set_cited(MosaicCtx *sx, int j, int owner) {
    if (owner >= 0 && EXPDONE[j] == BUILD_IN_PROGRESS) return "contains itself";            /* (MSG_SELF: j uses the set of this condition, which uses j) */
    if (SPATH[j] && !USER_OFF[j] && file_to_list(sx, j)) return "";                /* (a set switched off opens no file: the error is that it is used) */
    unsigned char was = owner >= 0 ? EXPDONE[owner] : 0; if (owner >= 0) EXPDONE[owner] = BUILD_IN_PROGRESS;
    set_build(sx, j);
    if (owner >= 0) EXPDONE[owner] = was;
    return ERR ? "" : IS_STREAMED(j) ? "is generated on the fly (it does not fit in the memory limit): a condition cannot name it" : NULL;
}
/* THE SETS NAMED IN THE CONDITIONS OF THE SET owner (-1: the candidate) get their elements when it is built (set_cited): in NAME, also among the pieces (count(in NAME), a
 * class in NAME: then the tables of count(...) are made again) */
static const char *sref_elems(MosaicCtx *sx, int *sref, int owner) {          /* the set of a reference, built (and the reference marked as done): NULL, or what is wrong */
    int j = *sref - 1; *sref = -*sref; const char *why = set_cited(sx, j, owner);
    if (why && !strcmp(why, "contains itself")) mosaic_msg(sx, "sets: line %d: " MSG_SELF "\n", HEADER_LINE[j], set_lbl(sx, j));
    else if (why && *why) mosaic_msg(sx, "sets: '%s' names '%s' in a condition: '%s' %s\n", set_lbl(sx, owner), set_lbl(sx, j), set_lbl(sx, j), why);
    if (why) ERR = 1;
    return why;
}
/* the condition n (pc: on a piece, where an element of a set cannot be empty): 0, or -1 after the message */
static int fx_srefs(MosaicCtx *sx, XN *n, int owner, int pc) {
    if (!n) return 0;
    if (n->kind == X_STRIN && n->sref > 0) {
        if (sref_elems(sx, &n->sref, owner)) return -1;
        int j = -n->sref - 1;
        for (int k = 0; pc && k < NEL[j]; k++) if (!SET[j][k][0]) { mosaic_msg(sx, "sets: '%s' names '%s' among the pieces: an element of a set cannot be empty\n", set_lbl(sx, owner), set_lbl(sx, j)); ERR = 1; return -1; }
        pe_strin_fill(n, SET[j], NEL[j]);
    }
    if (n->kind == X_INL && n->sref > 0) {                                     /* a number in a set: its elements as numbers */
        if (sref_elems(sx, &n->sref, owner)) return -1;
        int j = -n->sref - 1; n->list = (long long *)xrealloc(n->list, sizeof(long long) * (size_t)(NEL[j] + 1)); n->nlist = 0;
        for (int k = 0; k < NEL[j]; k++) if (!bd_intext(SET[j][k], &n->list[n->nlist++])) { mosaic_msg(sx, "sets: '%s' names '%s' in a condition: '%s' (an element of it) is not a number\n", set_lbl(sx, owner), set_lbl(sx, j), SET[j][k]); ERR = 1; return -1; }
        BList L = { BLM_CODES, n->nlist, 0, NULL, n->list }; bd_sort(&L, 1); n->nlist = L.n;
    }
    if (n->kind == X_TCOUNT && !fx_srefs(sx, (XN *)n->tsx, owner, 1)) pe_tcount_fill(n);
    return fx_srefs(sx, n->a, owner, pc) | fx_srefs(sx, n->b, owner, pc) | fx_srefs(sx, n->c, owner, pc);
}
static void fx_srefs_where(MosaicCtx *sx, const StepFns *w, int owner) { for (; w; w = w->wnext) fx_srefs(sx, (XN *)w->wx, owner, 0); }   /* the same for a chain of where */
static void fx_srefs_steps(MosaicCtx *sx, int i) {
    if (PART_DEF[i]) { for (int c = 0; c < PART_DEF[i]->ncls; c++) fx_srefs(sx, PART_DEF[i]->cx[c], i, 1); pd_tokens(PART_DEF[i]); }       /* the classes first: count(...) reads their pieces */
    for (const Step *s = STEPS[i]; s; s = s->next) fx_srefs_where(sx, s->fns, i);
    for (const Step *s = STEPS[i]; s; s = s->next) if (s->fns) for (int k = 0; k < LX_N; k++) if (s->fns->lxn[k]) fx_srefs(sx, s->fns->lxn[k]->n, i, 0);      /* count(in NAME) in the numeric arguments */
}
static void fx_resolve_change(MosaicCtx *sx, int i) {
    fx_srefs_steps(sx, i);
    for (const Step *s = STEPS[i]; s; s = s->next) {                                      /* change(K, NAME) / insert(K, NAME): the characters come from the set NAME */
        StepFns *x = (StepFns *)s->fns; if (!x || !x->chref || x->chdone) continue;
        char *cs = fx_change_chars(sx, i, x);
        if (x->chins) { x->insset = cs; x->insK = x->chK; } else { x->change = x->chK; free(x->chset); x->chset = cs; }
    }
}
/* where(... idx ...) as the first step of set i: applied to the elements as they are listed (idx = their place, from 1), before any function; the other steps leave it alone (fx_keep) */
static void expand_idx_filter(MosaicCtx *sx, int i) {
    const StepFns *x0 = STEPS[i] ? STEPS[i]->fns : NULL;
    if (!x0 || !x0->widx || !SET[i]) return;
    int k2 = 0;
    for (int k = 0; k < NEL[i]; k++) { if (fx_where_idx(sx, x0, SET[i][k], k)) SET[i][k2++] = SET[i][k]; else if (!NARENAS[i]) free(SET[i][k]); }
    NEL[i] = k2;
}
/* expands set i according to its options, replacing it with the variants (filtering min/max). If they do not fit in the memory cap the set is generated on the fly (see above). */
static int expand_one(MosaicCtx *sx, int i) {
    if (PICK_NAME[i] && !PE_MADE) { mosaic_msg(sx, "sets: line %d: '%s' takes its elements from a pick, made after the conditions of the picks: they cannot name it\n", HEADER_LINE[i], set_lbl(sx, i)); ERR = 1; return -2; }
    EXPDONE[i] = BUILD_DONE;                                     /* the functions are applied only once (a component of a composite set is expanded before the composite) */
    fx_resolve_change(sx, i);
    expand_idx_filter(sx, i);
    if (!has_transform(sx, i)) return 0;
    if (PLAN_FORCE == PLAN_LAZY_SET && PLAN_FORCE_SET == i && lazy_eligible(sx, i)) { make_lazy(sx, i); return 0; }   /* the saved state said: this set on the fly */
    uint64_t room = PLAN_FORCE == PLAN_ALL_RAM && !RAM_OPT ? 0 : ram_room(sx);
    GEXP.blimit = room;
    exp_pipeline(sx, &GEXP, i, SET[i], NEL[i]);
    GEXP.blimit = 0;
    if (GEXP.ovf) {                                     /* the variants do not fit in the cap: everything is thrown away and the set is generated on the fly */
        for (int x = 0; x < GEXP.n; x++) free(GEXP.v[x]);
        exp_trace_clear(&GEXP, GEXP.n); GEXP.n = 0; GEXP.ovf = 0;
        if (sx->lazy_try) { sx->lazy_over = 1; return -3; }   /* a part of a union that may be read part after part: the caller decides (the elements are untouched) */
        if (!PLAN_FORCE && lazy_eligible(sx, i)) { make_lazy(sx, i); return 0; }
        ram_fail(sx, i, GEXP.bytes); return -2;
    }
    { uint64_t seedb = 0; if (COMPOSITE[i]) for (int k = 0; k < NEL[i]; k++) seedb += strlen(SET[i][k]) + 49;   /* the concatenations of a composite had been counted: now they are freed */
      RAM_USED -= seedb < RAM_USED ? seedb : RAM_USED; }
    set_clear(sx, i);                                  /* away with the original elements: GEXP has new copies (never aliases) */
    set_reserve(sx, i, GEXP.n);
    for (int x = 0; x < GEXP.n; x++) { set_push(sx, i, GEXP.v[x]); RAM_USED += (uint64_t)strlen(GEXP.v[x]) + 49; }   /* transfers the xstrdup pointer */
    set_take_trace(sx, i, &GEXP, GEXP.n);
    return 0;
}
/* THE WARNING of a set without elements (emptied: by its functions and conditions; otherwise written {} or an empty file): a required piece leaves no candidate, an
 * optional one is as if it were not there, an ingredient says nothing (the set that uses it warns) */
static void empty_warn(MosaicCtx *sx, int i, int emptied) {
    int cand = SETNAME[i][0] == '<' && int_in(sx->lw_ord, sx->nlw, i); const char *what = emptied ? "has no element left after its functions and conditions" : "has no elements";
    if (PARENT_COMPOSITE[i] || OFF[i]) { if (emptied) mosaic_msg(sx, "WARNING: set '%s' %s\n", SETNAME[i], what); return; }
    int req = REQUIRED[i] && !(i == STREAMSET && STREAM_OPT);                        /* (the streamed set: its '?' is STREAM_OPT) */
    mosaic_msg(sx, "WARNING: set '%s' %s: %s\n", cand ? sx->lw_name : SETNAME[i], what, req ? "there is no candidate to try" : "it is as if the set were not there");
}
/* like expand_one, but warns if the set is left WITHOUT elements: an empty required set leaves no candidate (before: just "0 candidates"), a set emptied by min/max, exclude,
 * only... is almost always a writing mistake in the condition */
static void expand_warn(MosaicCtx *sx, int i) {
    if (EXPDONE[i]) return;
    int before = NEL[i]; expand_one(sx, i);
    if (NEL[i] > 0) return;
    int cand = SETNAME[i][0] == '<' && int_in(sx->lw_ord, sx->nlw, i);               /* a piece of the candidate written as a cross ({} in it): the candidate warns */
    if ((UNION_GROUP[i] >= 0 && before == 0) || (SETNAME[i][0] == '<' && !cand)) return;    /* a union read part after part (its parts bring the elements), a set in parentheses or a list in braces: the set that uses it warns */
    empty_warn(sx, i, before > 0);
}
static int expand_sets(MosaicCtx *sx) {
    /* the sets that read a file or a text (and the set generated on the fly) are NOT expanded here: they have no elements in RAM, their functions apply line by line while streaming
     * (see mosaic_stream.h). Only the sets in RAM are expanded here. */
    for (int i = 0; i < NSETS; i++) if (IS_STREAMED(i) || UNION_GROUP[i] >= 0) fx_resolve_change(sx, i);   /* change(K, NAME) also on a streamed set and on every union of a group read part after part */
    /* (the pieces of the candidate: the fixed ones, then the floating ones; the sets switched off, the pools and the ingredients are expanded by who uses them, and get no warning of their own) */
    for (int fl = 0; fl < 2; fl++) for (int q = 0; q < sx->nlw; q++) { int i = sx->lw_ord[q]; if (ISFLOATING[i] == fl && !IS_STREAMED(i) && !OFF[i]) expand_warn(sx, i); }   /* no limit to the variants: expand_one no longer fails */
    return 0;
}
/* a set cited by another (cross, permute, union, floating, change, insert, a condition) becomes an ingredient and no longer enters the candidates on its own: one note
 * per set that uses them, so that it is not a surprise (a predefined set never enters them). The text wraps at words before column 126 (the indent is 6 spaces). */
static void note_wrap(MosaicCtx *sx, const char *t) {
    int col = 0; const char *p = t;
    while (*p) {
        const char *e = p; while (*e && *e != ' ') e++;
        int wl = (int)(e - p);
        if (col > 6 && col + 1 + wl > 126) { mosaic_msg(sx, "\n      "); col = 6; }
        else if (col) { mosaic_msg(sx, " "); col++; }
        mosaic_msg(sx, "%.*s", wl, p); col += wl; p = *e ? e + 1 : e;
    }
    mosaic_msg(sx, "\n");
}
/* the named set that uses j: its parent, skipping the sets without a name (written in parentheses, or made by a condition on a column); -1 = none */
static int named_parent(MosaicCtx *sx, int j) { int o = PARENT_COMPOSITE[j] - 1, g = 0; while (o >= 0 && SETNAME[o][0] == '<' && g++ < 1000) o = PARENT_COMPOSITE[o] - 1; return o; }
/* NO PIECE of the candidates although some sets are switched on: then every one of them is used by another one, so they use each other in a ring (where in, a component,
 * a pool...), which no other check meets because none of them is built. Followed from a set, its users lead into the ring. 0, or -2 after the message */
static int check_ring(MosaicCtx *sx) {
    int j = -1; for (int k = 0; k < sx->nlw; k++) { if (!OFF[sx->lw_ord[k]]) return 0; if (j < 0) j = sx->lw_ord[k]; }
    for (int n = 0; j >= 0 && n < NSETS; n++) j = named_parent(sx, j);                /* (a set that only [@renders] reads has no user: no ring) */
    if (j < 0) return 0;
    mosaic_msg(sx, "sets: line %d: " MSG_SELF "\n", HEADER_LINE[j], set_lbl(sx, j)); return -2;
}
static void note_ingredients(MosaicCtx *sx) {
    int *nx = (int *)xmalloc(sizeof(int) * (size_t)(2 * NSETS + 1)), *hd = nx + NSETS;          /* hd[i]: the first ingredient of i, nx[j]: the next one, in the order of the file */
    for (int i = 0; i < NSETS; i++) hd[i] = -1;
    for (int j = NSETS - 1; j >= 0; j--) { int p = SETNAME[j][0] != '<' && HEADER_LINE[j] ? named_parent(sx, j) : -1; if (p >= 0 && p != j) { nx[j] = hd[p]; hd[p] = j; } }   /* (a predefined set has no line) */
    for (int i = 0; i < NSETS; i++) {
        if (SETNAME[i][0] == '<' || USER_OFF[i] || hd[i] < 0) continue;
        Sb m = { NULL, 0, 0 }; int n = 0;
        sb_add(&m, "note: '%s' uses ", SETNAME[i]);
        for (int j = hd[i]; j >= 0; j = nx[j]) sb_add(&m, "%s%s", n++ ? ", " : "", SETNAME[j]);
        sb_add(&m, " as ingredient%s: %s not enter the candidates on %s own", n > 1 ? "s" : "", n > 1 ? "they do" : "it does", n > 1 ? "their" : "its");
        note_wrap(sx, m.s); free(m.s);
    }
    free(nx);
}
static StreamSrc *src_of_set(MosaicCtx *sx, int i) {         /* the source that reads set i: a file, a text, or its elements in memory (variants, or elements expanded on the fly) */
    if (SPATH[i]) { StreamSrc *S = src_add(sx, i, SRC_LINES, 0); S->path = SPATH[i]; return S; }
    if (TEXT_SPEC[i]) { StreamSrc *S = src_add(sx, i, SRC_TEXT, 1); S->txi = TEXT_INDEX[i]; S->tx_dups = TEXT_POSITIONAL[i]; S->nseeds = (long long)TEXT_INDEX[i]->total; return S; }
    if (NEL[i] > 0 && SET[i]) { StreamSrc *S = src_add(sx, i, SRC_LINES, 1); S->ord = EXPDONE[i] != BUILD_RAW_PART; S->seeds = SET[i]; S->nseeds = NEL[i]; return S; }
    return NULL;
}
static int merge_groups(MosaicCtx *sx) {
    if (NSRC == 0 && STREAM_GROUP >= 0) {                  /* a union read part after part: one source per part, in the order written; the unions above a part act on its pieces */
        int g = STREAM_GROUP, allreq = 1;
        for (int q = 0; q < sx->ngocc; q++) {
            const GOcc *o = &sx->gocc[q]; int i = o->set; if (OFF[i]) continue;
            if (!REQUIRED[i]) allreq = 0;
            StreamSrc *S = src_of_set(sx, i); if (!S) continue;
            for (int k = 0; k < o->nstage; k++) { int p = o->sset[k]; if (UNION_WHERE[p] || has_transform(sx, p)) { S->sset[S->nstage] = p; S->swhere[S->nstage++] = UNION_WHERE[p]; } }
        }
        for (int i = 0; i < NSETS; i++) if (UNION_GROUP[i] == g && i != g) MERGED_INTO[i] = g;
        STREAMSET = g; NEL[g] = 1; STREAM_OPT = !allreq; REQUIRED[g] = 1; EXPDONE[g] = BUILD_DONE;
    } else if (NSRC == 0 && STREAMSET >= 0) src_of_set(sx, STREAMSET);    /* a lone file/text set */
    MBK = 0; NFLOATING = 0;                                    /* the backbone and the floating pieces: the pieces of the candidate but the parts of the union and the 'off' ones */
    for (int q = 0; q < sx->nlw; q++) {
        int i = sx->lw_ord[q];
        if (MERGED_INTO[i] >= 0 || (OFF[i] && !sx->only1)) continue;                    /* (one set alone: that one, also if it is an ingredient) */
        if (ISFLOATING[i]) FLOATING[NFLOATING++] = i; else BACKBONE[MBK++] = i;
    }
    return 0;
}
/* after the sets are built: the sets that the conditions of the candidate name get their elements (its columns are its pieces: mosaic_combread.h), and so do those that
 * its functions name (in NAME, count(in NAME), change(K, NAME): they are the functions of a set that is never built) */
static int filt_bind(MosaicCtx *sx) {
    if (sx->cfn) fx_resolve_change(sx, sx->cfn - 1);
    for (int c = 0; c < sx->nfpc; c++) fx_srefs(sx, (XN *)sx->fpc[c].x, -1, 0);
    fx_srefs_where(sx, (const StepFns *)sx->filt_x, -1);
    return 0;
}
