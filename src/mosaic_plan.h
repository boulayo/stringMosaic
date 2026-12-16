/* mosaic_plan.h - the MEMORY PLAN: the variants stay in RAM while they fit in the budget, otherwise a set is generated on the fly (expand_one, mosaic_build.h); the plan
 * that the host saved (mosaic_plan_save) is honoured on a resume; the index of a text. */

/* ---- MEMORY PLAN. The variants of the sets stay in RAM as long as they fit in a CAP (by default 80% of the free RAM at startup; MosaicOptions.ram_budget to choose it, and a fixed
 * value when several machines must take the same choices, because the plan decides how the units are divided). If the variants of a set do not fit, the set is NOT expanded in RAM: its
 * elements stay and the variants are generated on the fly, one element at a time, as for a 'file' set (it is the outermost level of the loop: the generation, 0.1 us per variant, is
 * amortized over the combinations of the other sets). The plan is given to the host as text (mosaic_plan_save) and, given back (MosaicOptions.saved_plan), it is honoured even if the
 * free RAM has changed in the meantime. */
/* fingerprint of the sets file (the text as it is): a saved plan is valid only for the same file (the true signature of the configuration is known only after the expansion) */
static unsigned long long plan_src_hash(MosaicCtx *sx) {
    unsigned long long h = 1469598103934665603ULL;
    if (sx->sets_text) { for (const unsigned char *q = (const unsigned char *)sx->sets_text; *q; q++) { h ^= *q; h *= 1099511628211ULL; } return h ? h : 1; }   /* the sets as a text */
    FILE *f = USED_SETS_FILE[0] ? sys_fopen(USED_SETS_FILE, "rb") : NULL; if (!f) return 0;
    unsigned char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) for (size_t i = 0; i < n; i++) { h ^= buf[i]; h *= 1099511628211ULL; }
    fclose(f); return h ? h : 1;
}
/* the saved plan (MosaicOptions.saved_plan): lines "PLAN RAM hash", "PLAN LAZY set hash", "TEXT n mode"; other lines are ignored, so the host may give the lines of its state as they are */
static void plan_read_saved(MosaicCtx *sx) {
    const char *p = sx->saved_plan; if (!p || !*p) return;
    int k, tm = 0, other = 0; unsigned long long hs = 0, hcur = plan_src_hash(sx);
    unsigned char *tf = NULL; int ntf = 0;
    while (*p) {
        const char *e = strchr(p, '\n'); size_t n = e ? (size_t)(e - p) : strlen(p);
        char line[512]; if (n >= sizeof line) n = sizeof line - 1; memcpy(line, p, n); line[n] = 0;
        p = e ? e + 1 : p + strlen(p);
        if (!strncmp(line, "PLAN RAM", 8)) { if (sscanf(line + 8, " %llx", &hs) == 1) { if (hs == hcur) PLAN_FORCE = PLAN_ALL_RAM; else other = 1; } break; }       /* a plan from another sets file is not valid */
        if (sscanf(line, "PLAN LAZY %d %llx", &k, &hs) == 2) { if (hs == hcur) { PLAN_FORCE = PLAN_LAZY_SET; PLAN_FORCE_SET = k; } else other = 1; continue; }
        int ord = 0;                                                                         /* the mode of the index of a text ("TEXT mode" or "TEXT n mode" for the n-th text): a resume keeps it even if the RAM has changed */
        if ((sscanf(line, "TEXT %d %d", &ord, &tm) == 2 || (ord = 0, sscanf(line, "TEXT %d", &tm) == 1)) && (tm == 1 || tm == 2) && ord >= 0 && ord < 4096) {
            if (ord >= ntf) { tf = (unsigned char *)xrealloc(tf, (size_t)ord + 1); memset(tf + ntf, 0, (size_t)(ord + 1 - ntf)); ntf = ord + 1; }
            tf[ord] = (unsigned char)tm;
        }
    }
    if (PLAN_FORCE == PLAN_LAZY_SET) { sx->txf = tf; sx->ntxf = ntf; } else free(tf);
    if (other && !PLAN_FORCE) { mosaic_msg_tag(sx, MOSAIC_LEVEL_NOTE, MOSAIC_MSG_SAVED_PLAN); mosaic_msg(sx, "note: the saved memory plan belongs to another sets file: a new plan is chosen\n"); }
}
static void plan_init(MosaicCtx *sx) {
    uint64_t fr = sys_free_ram();
    if (RAM_OPT) RAM_BUDGET = RAM_OPT;
    else if (fr) RAM_BUDGET = fr / 10 * 8;
    plan_read_saved(sx);
    if (PLAN_FORCE == PLAN_ALL_RAM && !RAM_OPT && fr) RAM_BUDGET = fr / 100 * 95;   /* the saved plan says 'everything in RAM': it is tried also with less margin, so as not to lose the resume */
}
static uint64_t ram_room(MosaicCtx *sx) { if (!RAM_BUDGET) return 0; return RAM_BUDGET > RAM_USED ? RAM_BUDGET - RAM_USED : 1; }
/* a set can be generated on the fly if it is in the backbone, has no group, is not a component or a pick, and no other set is already streamed or generated on the fly */
static int lazy_eligible(MosaicCtx *sx, int i) {
    return !STREAM_ACTIVE && i >= 0 && !ISFLOATING[i] && !OFF[i] && UNION_GROUP[i] < 0 && !PARENT_COMPOSITE[i] && !PICK_NAME[i] && NEL[i] > 0 && SET[i];
}
/* adds a source to the streamed set (see StreamSrc) */
static StreamSrc *src_add(MosaicCtx *sx, int set, int gen, int mem) {
    SRC = (StreamSrc *)xrealloc(SRC, sizeof *SRC * (size_t)(NSRC + 1));
    StreamSrc *S = &SRC[NSRC++]; memset(S, 0, sizeof *S); S->set = set; S->gen = gen; S->mem = mem; S->varmean = 1.0L;
    return S;
}
/* the streamed set is the single set 'i', generated on the fly: its source, the sentinel of one piece, optional if written with '?' */
static StreamSrc *stream_single(MosaicCtx *sx, int i, int gen, int mem) {
    StreamSrc *S = src_add(sx, i, gen, mem);
    NEL[i] = 1; STREAM_OPT = !REQUIRED[i]; REQUIRED[i] = 1; STREAMSET = i; EXPDONE[i] = BUILD_DONE;
    return S;
}
static void make_lazy(MosaicCtx *sx, int i) {
    StreamSrc *S = src_add(sx, i, SRC_LINES, 1); S->seeds = SET[i]; S->nseeds = NEL[i]; S->owned = 1;
    SET[i] = NULL; SET_CAP[i] = 0; NEL[i] = 1; STREAM_OPT = !REQUIRED[i]; REQUIRED[i] = 1; STREAMSET = i;   /* like a 'file' set: a sentinel of one piece, the lines come from the stream */
    EXPDONE[i] = BUILD_DONE;
}
/* text(...): builds the index of every text that is read as a stream. It is called after expand_sets (the variants of the other sets have already taken their RAM): the sorted index
 * is used if it fits in the limit (or if the saved state says so), otherwise the positional mode (the elements in the order of the text, with the repeated ones). 0 or -2. */
static uint64_t tx_signature(MosaicCtx *sx, int set) { return TEXT_INDEX[set] ? TEXT_INDEX[set]->sig : 0; }
static int tx_prepare(MosaicCtx *sx) {
    int ord = 0;
    for (int i = 0; i < NSETS; i++) {
        if (!TEXT_SPEC[i] || OFF[i]) continue;
        const TxSpec *sp = TEXT_SPEC[i]; int force = PLAN_FORCE == PLAN_LAZY_SET ? (ord < sx->ntxf ? sx->txf[ord] : 0) : sx->tx_force; ord++;
        char err[300], a[32], b[32]; uint64_t room = RAM_BUDGET ? ram_room(sx) : 0;
        TxIdx *ix = tx_build(sx, sp, force, room, err, sizeof err);
        if (!ix) { mosaic_msg(sx, "sets: line %d: %s\n", sp->lineno, err); return -2; }
        if (ix->total == 0) { mosaic_msg(sx, "sets: line %d: '%s': the text produces no substring\n", sp->lineno, set_lbl(sx, i)); tx_free(ix); return -2; }
        if (ix->total > (uint64_t)LLONG_MAX) { mosaic_msg(sx, "sets: line %d: '%s': the text produces too many substrings (%llu)\n", sp->lineno, set_lbl(sx, i), (unsigned long long)ix->total); tx_free(ix); return -2; }
        TEXT_INDEX[i] = ix; RAM_USED += ix->bytes; TEXT_POSITIONAL[i] = !ix->dedup;
        mosaic_msg_tag(sx, MOSAIC_LEVEL_INFO, 0); mosaic_msg(sx, "text '%s': %d view%s of %d file%s, %s, %llu %ssubstrings of %d..%d characters%s (index %s)\n", set_lbl(sx, i), ix->nviews / (sp->npath ? sp->npath : 1), ix->nviews / (sp->npath ? sp->npath : 1) == 1 ? "" : "s",
                sp->npath, sp->npath == 1 ? "" : "s", tx_sz(ix->N, a), (unsigned long long)ix->total, ix->dedup ? "distinct " : "", sp->minc, sp->maxc, sp->words ? " (whole words)" : "", tx_sz(ix->bytes, b));
        if (!ix->dedup) mosaic_msg(sx, "WARNING: '%s': %s\n  the substrings are tried in the order of the text and the repeated ones more than once (%llu is a maximum)\n", set_lbl(sx, i),
                                force == 2 ? "the saved state uses the plain text order" : "not enough memory for the sorted index of the substrings", (unsigned long long)ix->total);
    }
    return 0;
}
static void ram_fail(MosaicCtx *sx, int i, uint64_t need_hint) {
    char a[32], b[32];
    mosaic_msg_tag(sx, MOSAIC_LEVEL_ERROR, MOSAIC_MSG_MEMORY_LIMIT);
    mosaic_msg(sx, "sets: the variants of '%s' do not fit in the memory limit (%s", set_lbl(sx, i), mb_str(RAM_BUDGET, a));
    if (RAM_USED) mosaic_msg(sx, ", of which %s already used by the other sets", mb_str(RAM_USED, b));
    (void)need_hint;
    mosaic_msg(sx, "),\n  and this set cannot be generated on the fly (%s).\n", STREAM_ACTIVE ? "another set is already streamed or generated on the fly" : (ISFLOATING[i] ? "it is floating" : (PARENT_COMPOSITE[i] ? "it is an ingredient of another set" : (UNION_GROUP[i] >= 0 ? "it is a part of a union read part after part" : "it is off or it is a pick"))));
    if (PLAN_FORCE) { mosaic_msg_tag(sx, MOSAIC_LEVEL_NOTE, MOSAIC_MSG_SAVED_PLAN); mosaic_msg(sx, "note: the saved memory plan says '%s' and it is kept (without it a new plan is chosen)\n", PLAN_FORCE == PLAN_ALL_RAM ? "all in RAM" : "on-the-fly generation"); }
    ERR = 1;
}
