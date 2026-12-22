/* mosaic_sig.h - what the module can say about itself to the host: the signature of the configuration (how many sets, what functions, how the stream is cut), the signature of the
 * CONTENT (the elements themselves, or a sample of the streamed file), the memory plan as text, and the one-line-per-set summary.
 * The host mixes these with its own settings: it never looks inside the sets to compute them. */

/* The view: the numbers the host needs, copied from the context (refreshed by mosaic_build and mosaic_prepare); sets_file points into the context. */
static void mosaic_view_fill(MosaicCtx *sx) {
    MosaicView *v = &sx->view;
    memset(v, 0, sizeof *v);
    v->nsets = NSETS; v->has_filter = sx->filt_gen || sx->nfpc > 0 || sx->cfn || sx->filt_n; v->has_window = sx->cplan.lfilt; v->has_functions = sx->cfn != 0; v->nunits = sx->cplan.nunits;
    v->streaming = STREAMSET >= 0; v->stream_gen = STREAM_GEN; v->stream_opt = STREAM_OPT;
    v->stream_nch = STREAM_NCH; v->stream_lines = STREAM_LINES; v->stream_total = STREAM_GEN == SRC_PICKS ? PE_STREAM_EST : (long double)STREAM_LINES; v->stream_varmean = STREAM_VARMEAN; v->stream_varest = STREAM_VAREST;
    v->ncand_estimated = PE_NCAND_EST; v->ncand_relerr = sqrt(PE_NCAND_RELERR * PE_NCAND_RELERR + STREAM_RELERR * STREAM_RELERR); v->sets_file = USED_SETS_FILE;
}
const MosaicView *mosaic_view(const MosaicCtx *sx) { return &sx->view; }
#define SG(x) do { h ^= (uint64_t)(x); h *= 1099511628211ULL; } while (0)
#define SGS(p0) do { const char *p_ = (p0); if (p_) h = sg_hash(h, p_, strlen(p_)); } while (0)

/* THE CANONICAL FORM OF THE FILE: what the parser read, as ast_print_node writes it (without the spaces, the comments and the parentheses that change nothing, the words of the language in
 * lower case), where the candidates do not depend on how the file is arranged: the declarations in their order (the name of the candidate is not in it; where steps one after the other in
 * alphabetical order: all of them must hold), then [@renders] wherever it is written and the renders of the host. The elements are not in it (mosaic_content_signature) */
static void sg_steps(Sb *o, const AstNode *x) {
    while (x) {
        char **v = NULL; int n = 0, w;
        do { Sb c = { NULL, 0, 0 }; ast_print_node(&c, x, 1); v = (char **)xrealloc(v, sizeof *v * (size_t)(n + 1)); v[n++] = c.s; w = x->kind == AK_WHERE; x = x->next; } while (w && x && x->kind == AK_WHERE);
        if (n > 1) qsort(v, (size_t)n, sizeof *v, pe_strcmp_q);
        for (int k = 0; k < n; k++) sb_add(o, " %s", v[k]);
        hc_items_free(v, n);
    }
}
static void sg_canon(MosaicCtx *sx, Sb *o) {
    const AstTree *h = sx->trees->root->kind == AK_RENDERS ? sx->trees : NULL, *f = h ? h->next : sx->trees;        /* the renders of the host, the file (rn_setup) */
    for (const AstNode *d = f->root->kid; d; d = d->next) if (d->kind == AK_DECL) {
        const char *w; int n = ast_qtrim(d, &w); sb_add(o, "["); if (d->bv == sx->lw_set) sb_add(o, "<candidate>"); else ast_fold(o, w, n);
        sb_add(o, "]%s", USER_OFF[d->bv] == 1 && d->bv != sx->lw_set ? "!" : ""); sg_steps(o, d->kid->kid); sb_add(o, "\n");
    }
    for (const AstNode *d = f->root->kid; d; d = d->next) if (d->kind == AK_RENDERS) { ast_print_node(o, d, 1); sb_add(o, "\n"); }
    if (h) { ast_print_node(o, h->root, 1); sb_add(o, "\n"); }
}
/* THE SIGNATURE OF THE CONFIGURATION: the canonical form of the file and the version of what a file means; and what the file does not write but decides which candidates
 * exist and how the work is cut: the elements each set has and the roles the checks gave it, the streamed sources (a resume is tied to the file and to its cut), the
 * separators and the tails. Not the elements themselves (see mosaic_content_signature) */
#define SG_MODEL "stringmosaic 11"          /* the meaning of a written file: another text here when the same file gives other candidates (1: left(2) gives the element too; 2: the spaces of a candidate are no longer cleaned; 3: the same candidates in units numbered otherwise: the last set of a prefix varies first; 4: a where line under a list holds after the functions of its header; 5: a number in a union or in a set after its functions; / and % truncate toward zero; the empty text is a candidate; 6: a function can give the empty text; 7: the where lines under a cross hold after its functions; a repeat computed to 0 times gives the empty text; 8: the sets that the functions of the candidate name have their elements; 9: a cross whose components are all missing gives the empty concatenation also when another set uses it, a component of the candidate cited by its lines stays a piece, and a set switched off uses no set; 10: a cross used by another set is composed as the candidate is: the order of its elements, and sep, tail, a floating component and a where line on a column and the text after its functions as in the candidate; 11: the language of 0.18.0; a candidate with no backbone in more units) */
uint64_t mosaic_signature(MosaicCtx *sx) { MOSAIC_CUR(sx);
    uint64_t h = 1469598103934665603ULL; Sb c = { NULL, 0, 0 }; sg_canon(sx, &c);
    SGS(SG_MODEL); SGS(c.s); free(c.s);
    SG(NSETS); SG(NSEPS); SG(NTAILS); SG(NFLOATING); SG(MBK); SG(LMIN); SG(LMAX); SG(STREAMSET); SG(STREAM_OPT);
    for (int q = 0; q < NSRC; q++) {                      /* every source: what it is, how big it is and how it is cut */
        const StreamSrc *S = &SRC[q];
        SG(S->set); SG(S->gen); SG(S->ord); SG(S->mem); SG(S->size); SG(S->lines); SG(S->chunk); if (S->gen == SRC_PICKS) SG(PE_NU);
        const char *p = S->path; size_t nb = p && BASE_DIR ? strlen(BASE_DIR) : 0;   /* the path as written: the folder of the sets file is not signed */
        if (nb && !strncmp(p, BASE_DIR, nb)) { p += nb; if (*p == '/') p++; }
        SGS(p);
    }
    for (int i = 0; i < NSETS; i++) { SG(NEL[i]); SG(REQUIRED[i]); SG(OFF[i]); SG(UNION_GROUP[i]); SG(MERGED_INTO[i]); }
    for (int s = 0; s < NSEPS; s++) { SGS(SEPS[s]); SG(0x100u); }
    for (int c = 0; c < NTAILS; c++) { SGS(TAILS[c]); SG(0x101u); }
    SG(PE_BRIDGED);                                       /* sets produced by a pick (its pools and its rules are in the canonical form, their objects in the content) */
    return sg_end(h);
}
#undef SGS

/* the signature of the CONTENT: the elements of every set (or the source of the streamed set: a sample of the file, the seeds, the model of the composite, the text and its mode) */
static void sg_file_sample(uint64_t *hp, const char *path) {      /* a streamed file can be GBs long: the first and the last MB and 64 samples of 16 KB in between */
    FILE *f = sys_fopen(path, "rb"); if (!f) return;
    enum { BUFSZ = 1 << 20 }; unsigned char *buf = (unsigned char *)malloc(BUFSZ); if (!buf) { fclose(f); return; }       /* no static buffer: the module keeps its state in the context */
    MOSAIC_FSEEK(f, 0, SEEK_END); long long sz = MOSAIC_FTELL(f); MOSAIC_FSEEK(f, 0, SEEK_SET);
    size_t n = fread(buf, 1, BUFSZ, f); *hp = sg_hash(*hp, buf, n);
    if (sz > (long long)BUFSZ) {
        long long lo = sz > (long long)(2 * BUFSZ) ? sz - (long long)BUFSZ : (long long)BUFSZ;
        MOSAIC_FSEEK(f, lo, SEEK_SET); n = fread(buf, 1, BUFSZ, f); *hp = sg_hash(*hp, buf, n);
        for (int k = 1; k <= 64; k++) { long long off = (sz / 65) * k; MOSAIC_FSEEK(f, off, SEEK_SET); n = fread(buf, 1, 16384, f); *hp = sg_hash(*hp, buf, n); }
    }
    free(buf); fclose(f);
}
uint64_t mosaic_content_signature(MosaicCtx *sx) { MOSAIC_CUR(sx);
    uint64_t h = 1469598103934665603ULL;
    for (int i = 0; i < NSETS; i++) {
        if (SET[i]) for (int e = 0; e < NEL[i]; e++) h = sg_hash(h, SET[i][e], strlen(SET[i][e]));
        for (int e = 0; COPIES[i] && e < NCOPIES[i]; e++) SG(COPIES[i][e]);                 /* the copies of an element written again (the objects of a pool) */
        SG(0xFFu);
    }
    for (int q = 0; q < NSRC; q++) {
        const StreamSrc *S = &SRC[q];
        if (S->mem && S->gen == SRC_PICKS) { SG(0x70u); uint64_t ps = (uint64_t)PE_NU; h = sg_hash(h, &ps, sizeof ps); }     /* picks: the number of units (the pools and their objects are sets) */
        else if (S->mem && S->gen == SRC_TEXT) { SG(0x74u); uint64_t ts = tx_signature(sx, S->set); h = sg_hash(h, &ts, sizeof ts); }                                    /* text(...): the texts, the parameters and the mode */
        else if (S->mem && S->gen) { SG(0x6Cu); h = sg_hash(h, LZ.cum, sizeof *LZ.cum * (size_t)(LZ.nsh + 1)); }     /* a composite on the fly: how many each shape gives (its components are sets, its form is in the signature) */
        else if (S->mem) { if (S->ord) SG(0x6Fu); for (long long k = 0; k < S->nseeds; k++) h = sg_hash(h, S->seeds[k], strlen(S->seeds[k])); }
        else sg_file_sample(&h, S->path);
    }
    return sg_end(h);
}
#undef SG

/* the memory plan as text: the host keeps it where it wants and gives it back in MosaicOptions.saved_plan; plan_read_saved reads it */
char *mosaic_plan_save(MosaicCtx *sx) { MOSAIC_CUR(sx);
    int ntext = 0; for (int i = 0; i < NSETS; i++) if (TEXT_INDEX[i]) ntext++;
    size_t cap = 64 + (size_t)ntext * 32, n = 0; char *buf = (char *)malloc(cap); if (!buf) return NULL;
    if (STREAM_MEM) n += (size_t)snprintf(buf + n, cap - n, "PLAN LAZY %d %llx\n", STREAMSET, plan_src_hash(sx)); else n += (size_t)snprintf(buf + n, cap - n, "PLAN RAM %llx\n", plan_src_hash(sx));
    int ord = 0;                                                                                  /* the mode of the index of each text (sorted / positional), numbered as tx_prepare reads them back: in the order of the sets */
    for (int i = 0; i < NSETS; i++) if (TEXT_INDEX[i]) { n += (size_t)snprintf(buf + n, cap - n, "TEXT %d %d\n", ord, TEXT_POSITIONAL[i] ? 2 : 1); ord++; }
    return buf;
}

/* the number of elements of the streamed set as the summary shows it (an estimate for picks) */
static long double sg_stream_count(MosaicCtx *sx) {
    long double n = 0;
    for (int q = 0; q < NSRC; q++) {
        const StreamSrc *S = &SRC[q];
        if (!S->mem && S->lines == 0) return NEL[STREAMSET];                       /* a file not counted yet (before mosaic_prepare) */
        n += S->gen == SRC_PICKS ? PE_STREAM_EST : (long double)(S->mem ? S->nseeds : S->lines);
    }
    return n;
}
/* one line per set: name, number of elements and roles */
void mosaic_print_sets(MosaicCtx *sx, FILE *out) { MOSAIC_CUR(sx);
    for (int i = 0; i < NSETS; i++) {
        if (MERGED_INTO[i] >= 0 || SETNAME[i][0] == '<') continue;   /* a part of a union read part after part, or a hidden slot (clauses, pools) */
        Sb nb = { NULL, 0, 0 };
#define FLAG(...) do { sb_add(&nb, "%s", nb.s ? ", " : ""); sb_add(&nb, __VA_ARGS__); } while (0)
        if (i == STREAMSET && NSRC > 1) {                                  /* a union with several sources */
            int nf = 0, nt = 0, ns = 0; for (int q = 0; q < NSRC; q++) { if (SRC[q].gen == SRC_TEXT) nt++; else if (SRC[q].mem) ns++; else nf++; }
            FLAG("streamed: %d source%s (%d file%s, %d text%s, %d set%s)", NSRC, NSRC == 1 ? "" : "s", nf, nf == 1 ? "" : "s", nt, nt == 1 ? "" : "s", ns, ns == 1 ? "" : "s");
        }
        else if (i == STREAMSET) FLAG(STREAM_GEN == SRC_PICKS ? "picks, generated on the fly" : STREAM_GEN == SRC_TEXT ? (SRC[0].tx_dups ? "text, with repeated substrings" : "text, distinct substrings") : STREAM_MEM ? "generated on the fly" : "streamed from a file");
        if (PARENT_COMPOSITE[i])      FLAG("ingredient of %s", owner_name(sx, i));
        else if (OFF[i])    FLAG(USER_OFF[i] == 2 ? "not used" : "off");
        if (!PARENT_COMPOSITE[i] && (!REQUIRED[i] || (i == STREAMSET && STREAM_OPT))) FLAG("optional");
        if (ISFLOATING[i])     FLAG("floating");
        if (COMPOSITE[i])         FLAG(COMPOSITE[i]->uni ? (COMPOSITE[i]->nodup ? "distinct union" : "union") : COMPOSITE[i]->perm ? "permute" : "cross");
        if (PICK_NAME[i])  { int pk[PE_MAXPICKS], np = pe_set_picks(sx, i, pk); Sb pn = { NULL, 0, 0 }; for (int k = 0; k < np; k++) sb_add(&pn, "%s%s", k ? ", " : "", PE_PICKS[pk[k]].label); FLAG("pick(%s)", pn.s ? pn.s : ""); free(pn.s); }
#undef FLAG
        char nm[32]; mosaic_format_count(i == STREAMSET ? sg_stream_count(sx) : NEL[i], 3, 1, nm, sizeof nm);
        fprintf(out, "  %-16s %7s%s%s\n", SETNAME[i], nm, nb.s ? "  " : "", nb.s ? nb.s : "");
        free(nb.s);
    }
}
/* --explain: the memory plan (budget, variants in RAM, size of every set) */
void mosaic_print_memory(MosaicCtx *sx, FILE *out) { MOSAIC_CUR(sx);
    char a[32], b[32];
    fprintf(out, "memory budget %s, variants in RAM %s%s\n", mb_str(RAM_BUDGET, a), sz_str(RAM_USED, b),
            STREAMSET >= 0 && NSRC > 1 ? "; a set is streamed from several sources" : STREAMSET >= 0 ? (STREAM_MEM ? (STREAM_GEN == SRC_PICKS ? "; the picks of a set are generated on the fly" : STREAM_GEN == SRC_TEXT ? "; the substrings of a text are generated on the fly" : STREAM_GEN ? "; a composite is generated on the fly (over the budget)" : "; a set is generated on the fly (its variants are over the budget)") : "; a set is streamed from a file") : "");
    for (int i = 0; i < NSETS; i++) {
        if (MERGED_INTO[i] >= 0 || SETNAME[i][0] == '<') continue;
        uint64_t by = 0; if (SET[i]) for (int e = 0; e < NEL[i]; e++) by += strlen(SET[i][e]) + 49;
        fprintf(out, "  %-16s %s", SETNAME[i], i == STREAMSET ? "on the fly / streamed" : sz_str(by, a));
        if (has_transform(sx, i) && i != STREAMSET) fprintf(out, " (%d variants after the functions)", NEL[i]);
        fputc('\n', out);
    }
}
/* --explain: what the picks do (nothing is printed if the file has none). The summaries are written as messages: while they run, the messages go to out */
static void msg_to_file(void *user, const MosaicMessage *m) { FILE *f = (FILE *)user; fputs(m->text, f); fputc('\n', f); }
static void mosaic_print_plans(MosaicCtx *sx, FILE *out) { MOSAIC_CUR(sx);
    MosaicMessageFn fn = sx->msg_fn; void *user = sx->msg_user; sx->msg_fn = msg_to_file; sx->msg_user = out;
    if (PE_NP) { pe_summary(sx); pe_explain(sx); }
    sx->msg_fn = fn; sx->msg_user = user;
}
