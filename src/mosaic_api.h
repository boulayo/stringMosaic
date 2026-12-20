/* mosaic_api.h - the high-level functions of the module: the steps that a host calls in sequence. */

/* Reads the sets file (MosaicOptions.sets_path, or the text sets_text) and prepares everything needed to enumerate the candidates: checks, memory plan (RAM or on the
 * fly), picks, composites, functions, merging of the groups. The host sees the result through the view (mosaic_view_fill).
 * 0 = ok; different from 0 = error already printed (the suggested exit code is 2). */
static int build_all(MosaicCtx *sx) {
    int r = load_sets_default(sx);
    if (r == 0 && sx->pd_out) pd_stage(sx, sx->pd_out, "read");   /* mosaic_parse_dump: what the readers built, before anything else changes it */
    if (r == 0) r = check_sets(sx);
    if (r == 0) r = pe_fill_sets(sx);            /* the sets with 'pick N from POOL' take their elements from the pick */
    if (r == 0) r = comb_prepare(sx);                 /* the composite sets ('cross', 'permute') are born from the concatenations of the components */
    if (r == 0) r = expand_sets(sx);                  /* the functions of the header (remove, swap, replace, ...) on the elements of the file */
    if (r == 0) r = tx_prepare(sx);                 /* text(...): the index of the substrings of the text */
    if (r == 0) r = check_ingredients(sx);            /* the ingredients have no assembly roles */
    if (r == 0) r = merge_groups(sx);                 /* the sources of the streamed set; rebuilds backbone/floating */
    if (r == 0) r = filt_bind(sx);                    /* the candidate: the sets named in the conditions on pieces must be pieces of the candidates */
    if (r == 0 && !ERR) r = check_ring(sx);           /* every set used by another one: a ring (not after an error: it may be the reason) */
    if (r == 0) note_ingredients(sx);                 /* one line for each set that uses other sets as ingredients (they do not enter on their own) */
    if (r == 0 && ERR) r = -2;                        /* an error reported deep inside (an ingredient, a file, the memory limit): the message is already out */
    return r;
}

/* the text of a candidate as every program should print it (stringmosaic --list and --dump print it so): u8_line, so a candidate stays on one line. len < 0: up to the NUL */
void mosaic_print_text(FILE *f, const char *s, int len) {
    size_t n = len < 0 ? strlen(s) : (size_t)len, i = 0; char b[1024], *t;
    while (i < n && (unsigned char)s[i] >= 32 && (unsigned char)s[i] < 127 && s[i] != '\\') i++;
    if (i == n) { fwrite(s, 1, n, f); return; }                            /* (the usual case: nothing to write as an escape) */
    t = 4 * n <= sizeof b ? b : (char *)xmalloc(4 * n);
    fwrite(t, 1, u8_line(t, s, n), f);
    if (t != b) free(t);
}
/* Writes to 'out' the content of the sets as the module sees it: for each set name, role, how many elements, and (if dump != 0) the elements, one per line
 * (mosaic_print_text). Used by the command-line tool (stringmosaic --dump) and by diagnostics. */
void mosaic_dump(MosaicCtx *sx, FILE *out, int dump) { MOSAIC_CUR(sx);
    for (int i = 0; i < NSETS; i++) {
        const StreamSrc *S = NULL; for (int q = 0; q < NSRC; q++) if (SRC[q].set == i) S = &SRC[q];       /* the source this set feeds, if any */
        int listed = S && S->mem;                                      /* its elements are rebuilt from a list or an index (an ordinary member that moved there too) */
        const char *how = !S || S->ord ? "" : S->gen == SRC_TEXT ? (S->tx_dups ? "  (from text, streamed, with repeated ones)" : "  (from text, streamed)") : S->mem ? "  (generated on the fly)" : "  (from file, streamed)";
        fprintf(out, "[%s]%s%s  elements: %lld%s\n", SETNAME[i], OFF[i] ? " [off]" : "", MERGED_INTO[i] >= 0 ? " [merged into a group]" : "",
                listed && (!S->ord || S->owned) ? S->nseeds : (long long)NEL[i], how);
        if (listed && (!S->ord || S->owned) && dump) {            /* a set generated on the fly (text, big composite): the elements are rebuilt from the index */
            LzCtx z; memset(&z, 0, sizeof z);
            for (long long k = 0; k < S->nseeds; k++) { const char *sd = src_seed(sx, S, k, &z); if (sd) { mosaic_print_text(out, sd, -1); fputc('\n', out); } }
            lz_ctx_free(&z); continue;
        }
        if (!dump || (S && !S->ord) || !SET[i]) continue;      /* a 'file' set is not in memory: it is read as a stream */
        for (int k = 0; k < NEL[i]; k++) { mosaic_print_text(out, SET[i][k], -1); fputc('\n', out); }
    }
}

static const volatile int mosaic_no_stop = 0;                                                    /* the stop flag of a host that gives none (read only) */
/* Prepares a context: everything zero, then the starting values that are not zero. */
static void mosaic_init(MosaicCtx *sx) {
    memset(sx, 0, sizeof *sx);
    sys_mutex_init(&sx->msg_lock); sx->stop_host = &mosaic_no_stop;
    STREAMSET = -1; STREAM_GROUP = -1; STREAM_VARMEAN = 1.0L;
    PLAN_FORCE_SET = -1; PE_WANT_ALL = 1;
}

/* ================================================================== the public interface (stringmosaic.h) ================================================================== */
/* out of memory: the message goes through the context in use (its message callback, else stderr), its on_oom is called, then the process ends (exit code 1) */
static void mosaic_oom_report(const char *what) {
    MosaicCtx *sx = mosaic_tls_cur;
    if (sx && sx->msg_fn) { MosaicMessage m = { MOSAIC_LEVEL_ERROR, MOSAIC_MSG_OUT_OF_MEMORY, 0, 1, what }; sx->msg_fn(sx->msg_user, &m); } else fprintf(stderr, "%s\n", what);
    if (sx && sx->on_oom) sx->on_oom(sx->on_oom_user);
    exit(1);
}
const char *mosaic_version(void) { return STRINGMOSAIC_VERSION; }
void mosaic_options_init(MosaicOptions *o) { if (!o) return; memset(o, 0, sizeof *o); o->size = sizeof *o; }
static char *opt_dup(const char *s) { if (!s) return NULL; size_t n = strlen(s) + 1; char *d = (char *)xmalloc(n); memcpy(d, s, n); return d; }
MosaicCtx *mosaic_new(const MosaicOptions *o) {
    if (o && o->size != sizeof *o) {                   /* a host built with another header (or that did not call mosaic_options_init): its structure is not this one */
        char m[200]; snprintf(m, sizeof m, "stringmosaic %s: the options were not prepared by mosaic_options_init of this version (size %zu, expected %zu)", STRINGMOSAIC_VERSION, o->size, sizeof *o);
        fprintf(stderr, "%s\n", m);                                                   /* the structure is not this one: its fields cannot be trusted */
        return NULL;
    }
    MosaicCtx *sx = (MosaicCtx *)malloc(sizeof *sx); if (!sx) return NULL;
    mosaic_init(sx); MOSAIC_CUR(sx); sx->hash = mh_cpu(o && o->cpu_portable);
    if (o) {
        SETS_PATH = o->sets_path; RAM_OPT = o->ram_budget;
        sx->saved_plan = opt_dup(o->saved_plan); sx->sets_text = opt_dup(o->sets_text); sx->only_set = opt_dup(o->only_set); sx->trace = o->trace; GEXP.trace = o->trace != 0; sx->opt_renders = opt_dup(o->renders); sx->opt_default_renders = opt_dup(o->default_renders); BASE_DIR = (o->base_dir && *o->base_dir) ? opt_dup(o->base_dir) : NULL;
        size_t nd = o->sets_path && !o->sets_text ? strlen(o->sets_path) : 0; while (nd && o->sets_path[nd - 1] != '/' && o->sets_path[nd - 1] != '\\') nd--;
        if (!BASE_DIR && nd) BASE_DIR = hc_dup(o->sets_path, nd);                    /* by default the relative paths start next to the sets file (as #include "x.h" in C) */
        if (o->stop) sx->stop_host = o->stop;
        sx->msg_fn = o->message; sx->msg_user = o->message_user; THREADS = o->threads > 0 ? o->threads : 0;
        sx->on_oom = o->on_oom; sx->on_oom_user = o->on_oom_user;
    }
    mosaic_view_fill(sx);
    return sx;
}
void mosaic_set_test_options(MosaicCtx *sx, const MosaicTestOptions *t) {
    if (!sx || !t) return;
    sx->tx_force = t->text_index_mode;
    sx->pe_budget_opt = t->pick_budget; sx->pe_unitsize_opt = (long double)t->pick_unit_size; sx->pe_seed_opt = t->pick_seed; PE_STATS = t->pick_stats; PE_STRICT = t->pick_strict; PE_NOPRUNE = t->pick_no_prune; PE_NOABSORB = t->pick_no_absorb;
    free(sx->pd_dir); sx->pd_dir = opt_dup(t->dump_corpus);
}
void mosaic_free(MosaicCtx *sx) { if (!sx) return; mosaic_release(sx); if (mosaic_tls_cur == sx) mosaic_tls_cur = NULL; free(sx); }
/* build_all, then the separators and the tails (also after a failed build, so that a host that goes on with explicit candidates finds the defaults). */
int mosaic_build(MosaicCtx *sx) { MOSAIC_CUR(sx);
    int r = build_all(sx);
    finalize_seps_tails(sx);
    mosaic_view_fill(sx);
    return r;
}
