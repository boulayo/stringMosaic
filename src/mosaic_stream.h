/* mosaic_stream.h - the STREAMED set: at most one slot of the backbone is not kept in memory: a lone set, or a union read part after part, whose parts are alternatives. Its elements ("seeds") come
 * from one or more SOURCES (StreamSrc), each of them
 *   - a file of any size, read in chunks                                                     (mem = 0)
 *   - a list of seeds: the elements of a set whose variants do not fit in the memory budget, rebuilt one by one, or the elements of an ordinary member of the group (mem = 1, gen = 0)
 *   - a composite (cross/permute) too big to be materialized, rebuilt from its index         (gen = 1)
 *   - the distinct substrings of a text, from the sorted index                               (gen = 2)
 *   - the picks of a pool, by the units of the plans                                         (gen = 3)
 * The host sees one thing: UNITS (chunks) of work, which it can give to threads, to a GPU, to other machines or to a resumed run, and for every unit a sequence of PIECES (the seeds after the
 * functions of the set). The units of the sources follow one another (the first source's, then the second's...): a candidate takes its piece from one member of the group only, so the
 * sources are alternatives and there is nothing to multiply (and no deduplication between them). stream_prepare() counts and cuts; mosaic_stream_open() makes the cursor of one
 * thread; mosaic_stream_run() walks a unit and calls the host for every piece; mosaic_stream_owner() says which set of the group a unit belongs to. */

typedef struct MosaicStream {
    MosaicCtx *sx;
    ExpCtx *exp;                      /* the per-seed expander (NULL if no source has functions: the pieces are the seeds) */
    char *line; size_t linecap;
    LzCtx lz;
    int stop;                         /* mosaic_stream_stop: the unit being walked ends (the piece function has had enough) */
    long long samp; int part;         /* a sample (mosaic_count_after_filters): at most samp seeds of a set generated on the fly, spread over the unit; part = 1 when it took fewer than all */
} MosaicStream;

/* expands ONE seed of the source S: the variants stay compacted in c->v[0..return).
 * With a non-arena context (xstrdup) the discarded variants are freed (the kept ones are freed by the caller). */
/* a composite rebuilt on the fly with 'where' lines under cross(...): its concatenations go through stream_expand, which filters them, even without functions */
static int stream_cmb_where(MosaicCtx *sx, const StreamSrc *S) { return S->gen == SRC_COMPOSITE && COMPOSITE[S->set] && (COMPOSITE[S->set]->wstep || COMPOSITE[S->set]->wcols); }
/* the pieces of the source are not its seeds as they are: the functions of a union above it, or (not an ordinary member) its own functions or the where lines of its cross */
static int src_xform(MosaicCtx *sx, const StreamSrc *S) { return S->nstage || (!S->ord && (has_transform(sx, S->set) || stream_cmb_where(sx, S))); }
static ExpCtx *ctx_post(ExpCtx *c) { if (!c->post) { c->post = exp_ctx_new(); if (!c->post) oom(); } return (ExpCtx *)c->post; }
static int stream_expand(MosaicCtx *sx, const StreamSrc *S, ExpCtx *c, const char *el) {
    if (S->gen == SRC_COMPOSITE && COMPOSITE[S->set] && COMPOSITE[S->set]->wstep && !fx_where_ok(sx, COMPOSITE[S->set]->wstep, el)) { exp_reset(c); return 0; }    /* a concatenation that the 'where' lines under cross(...) reject */
    char *seed[1] = { (char *)el };
    if (!S->nstage) { exp_pipeline(sx, c, S->set, seed, 1); return c->n; }
    /* a part of a union: the pieces of the part (its own functions), then for each union above it its 'where' and its functions; two work contexts take turns */
    ExpCtx *pp[2] = { ctx_post(c), ctx_post(ctx_post(c)) }; char **v = seed; int n = 1, cur = 0;
    if (!S->ord && has_transform(sx, S->set)) { exp_pipeline(sx, pp[0], S->set, seed, 1); v = pp[0]->v; n = pp[0]->n; cur = 1; }
    for (int k = 0; k < S->nstage; k++) {
        if (S->swhere[k]) { int m = 0; for (int x = 0; x < n; x++) if (fx_where_ok(sx, S->swhere[k], v[x])) v[m++] = v[x]; n = m; }
        if (k == S->nstage - 1) { exp_pipeline(sx, c, S->sset[k], v, n); break; }
        if (has_transform(sx, S->sset[k])) { ExpCtx *o = pp[cur]; exp_pipeline(sx, o, S->sset[k], v, n); v = o->v; n = o->n; cur ^= 1; }
    }
    return c->n;
}
/* the source that contains the unit u (and the unit's number inside it); units past the last one (the "without the line" unit) belong to the last source */
static const StreamSrc *src_of_unit(const MosaicCtx *sx, long u, long *lu) {
    int q = 0; while (q + 1 < NSRC && u >= SRC[q].unit0 + SRC[q].nch) q++;
    if (lu) *lu = u - SRC[q].unit0;
    return &SRC[q];
}
/* counts the candidate lines reading in blocks (fast also on files of GBs), with the rule of the reading (read_line, file_line_elem): after the BOM, a line is an element if before
 * its end it has a byte other than \r. Notes whether the file has non-ASCII bytes. -1: it is no text file (text_fopen; a NUL byte, which no element can hold) */
static long long stream_count_lines(StreamSrc *S) {
    FILE *f = text_fopen(S->path); if (!f) return -1;
    MOSAIC_FSEEK(f, 0, SEEK_END); long long sz = MOSAIC_FTELL(f); MOSAIC_FSEEK(f, 0, SEEK_SET); skip_bom(f);
    S->size = sz;
    enum { BUFSZ = 1 << 20 }; char *buf = (char *)malloc(BUFSZ); if (!buf) { fclose(f); return -1; }
    long long lines = 0; int at_start = 1; size_t n;
    while ((n = fread(buf, 1, BUFSZ, f)) > 0) {
        if (memchr(buf, 0, n)) { free(buf); fclose(f); return -1; }
        if (!S->nonascii) { uint64_t a = 0, w; size_t i = 0; for (; i + 8 <= n; i += 8) { memcpy(&w, buf + i, 8); a |= w; } for (; i < n; i++) a |= (unsigned char)buf[i]; S->nonascii = (a & 0x8080808080808080ULL) != 0; }
        for (const char *q = buf, *e = buf + n; q < e; ) {
            if (at_start) {                                                           /* a byte other than \r before the end of the line: an element */
                while (q < e && *q == '\r') q++;
                if (q == e) break;
                if (*q == '\n') { q++; continue; }
                lines++; at_start = 0;
            }
            const char *nl = (const char *)memchr(q, '\n', (size_t)(e - q)); if (!nl) break;
            q = nl + 1; at_start = 1;                                                 /* (the end of the line found by memchr) */
        }
    }
    free(buf); fclose(f);
    return lines;
}

/* a sample of the pieces of the picks (up to 'max', spread over the units) */
typedef struct { char **v; int n, max, perunit, unit_n, stop; } PickSamp;
static void pick_samp_fn(void *u, const char *s, int len) { (void)len; PickSamp *p = (PickSamp *)u; if (p->n < p->max) p->v[p->n++] = xstrdup(s); if (p->n >= p->max || ++p->unit_n >= p->perunit) p->stop = 1; }
static int pick_sample_pieces(MosaicCtx *sx, char **v, int max) {
    PickSamp p = { v, 0, max, max / 40 + 1, 0, 0 }; long step = PE_NU > 40 ? PE_NU / 40 : 1;
    for (long u = 0; u < PE_NU && p.n < max; u += step) { p.unit_n = 0; p.stop = 0; pe_run_unit(sx, pick_samp_fn, &p, &p.stop, u); }
    return p.n;
}

/* a place in the k-th of m equal strata of [0, n) (0 < m <= n), fixed by a hash of k and seed: m places spread over all of [0, n), the same at every run, that no regular stride
 * falls in step with (a fixed stride over a cross sees only some of the letters of its last component) */
static long long strat_at(long long k, long long n, long long m, uint64_t seed) {
    long long lo = (long long)((__int128)k * n / m), hi = (long long)((__int128)(k + 1) * n / m);
    return lo + (long long)(mix64(seed ^ (uint64_t)k) % (uint64_t)(hi - lo));
}
typedef void (*SeedFn)(void *user, const char *seed);
/* the elements of the lines of f that START in [lo, hi) (a line belongs to the chunk, or to the block of a sample, where it starts): fn(user, element) for each, while *stop is 0;
 * their number */
static long long file_lines(MosaicCtx *sx, FILE *f, long long lo, long long hi, char **line, size_t *cap, SeedFn fn, void *user, const int *stop) {
    long long pos = lo, n = 0; int c = '\n';
    if (lo > 0) { MOSAIC_FSEEK(f, lo - 1, SEEK_SET); c = fgetc(f); } else { MOSAIC_FSEEK(f, 0, SEEK_SET); skip_bom(f); pos = MOSAIC_FTELL(f); }
    while (c != '\n' && c != EOF && pos < hi) { c = fgetc(f); pos++; }            /* in the middle of a line: it belongs to the one before (no further than hi: no line starts there) */
    for (long long r; pos < hi && !STOP && !*stop && (r = read_line(f, line, cap)) >= 0; ) { const char *e = file_line_elem(*line); pos += r; if (e) { fn(user, e); n++; } }
    return n;
}
/* about 'max' seeds of the source S, spread over all of it: fn(user, seed) for each; the number of seeds given. A list gives one element in each of 'max' equal strata of its
 * elements, a file of more than 'max' lines, in each of 'max' equal strata of its bytes, the lines that start in a stretch as long as a line on average (so every line has the
 * same chance); a shorter list or file gives all of it */
static long long src_sample(MosaicCtx *sx, const StreamSrc *S, long long max, SeedFn fn, void *user) {
    long long n = 0;
    if (S->gen == SRC_PICKS) {
        int m = max < 1000 ? (int)max : 1000; char **v = (char **)xcalloc((size_t)m + 1, sizeof(char *)); int ns = pick_sample_pieces(sx, v, m);
        for (int k = 0; k < ns; k++) { fn(user, v[k]); free(v[k]); }
        free(v); return ns;
    }
    if (S->mem) {                                                                        /* one element in each of 'max' strata of all of them */
        LzCtx lz; memset(&lz, 0, sizeof lz); long long m = S->nseeds < max ? S->nseeds : max;
        for (; n < m; n++) fn(user, src_seed(sx, S, strat_at(n, S->nseeds, m, 0), &lz));      /* NULL: a concatenation that the columns reject */
        lz_ctx_free(&lz); return n;
    }
    FILE *f = sys_fopen(S->path, "rb"); if (!f) return 0;
    char *line = NULL; size_t cap = 0; int stop = 0; long long m = S->lines > max ? max : 1, len = S->size / S->lines + 1;
    for (long long k = 0; k < m; k++) { long long lo = m > 1 ? strat_at(k, S->size, m, 0) : 0; n += file_lines(sx, f, lo, m > 1 ? lo + len : LLONG_MAX, &line, &cap, fn, user, &stop); }
    fclose(f); free(line); return n;
}
/* the candidates that one line of the streamed set gives, at most (without the variants of its functions): the elements of the other pieces, multiplied */
static long double line_cands(MosaicCtx *sx) {
    long double k = NSEPS > 1 ? NSEPS : 1; if (NTAILS > 1) k *= NTAILS;
    for (int t = 0; t < MBK; t++) if (BACKBONE[t] != STREAMSET) k *= NEL[BACKBONE[t]] + !REQUIRED[BACKBONE[t]];
    for (int j = 0; j < NFLOATING; j++) k *= NEL[FLOATING[j]] + !REQUIRED[FLOATING[j]];
    return k > 1 ? k : 1;
}
typedef struct { MosaicCtx *sx; const StreamSrc *S; ExpCtx *ec; long double tot, tot2; } VarCount;
static void var_count_fn(void *u, const char *seed) {                                 /* the variants of a seed */
    VarCount *c = (VarCount *)u; if (!seed) return;
    int n = stream_expand(c->sx, c->S, c->ec, seed); c->tot += n; c->tot2 += (long double)n * n;
}
/* counts, cuts into chunks (the units of work) and estimates the mean number of variants of ONE source. 0 or -2 (message printed). */
static int src_prepare(MosaicCtx *sx, StreamSrc *S, int quiet) {
    S->xform = src_xform(sx, S);
    if (S->gen == SRC_PICKS) { S->lines = PE_STREAM_EST > 4e18L ? 4000000000000000000LL : (long long)PE_STREAM_EST; S->size = PE_NU; }   /* picks: the "lines" are the estimated candidates, the "bytes" the units of the plans */
    else if (S->mem) { S->lines = S->nseeds; S->size = S->nseeds; }          /* generated on the fly from memory: the "lines" are the elements and the "bytes" their indices */
    else {
        S->lines = stream_count_lines(S);
        if (S->lines < 0) { mosaic_msg(sx, MSG_NOTEXT, path_shown(sx, S->path)); return -2; }   /* (an empty file is a set without elements: stream_prepare) */
    }
    if ((S->ord || S->mem) && S->seeds) for (long long k = 0; k < S->nseeds && !S->nonascii; k++) if (S->seeds[k] && !ascii_only(S->seeds[k])) S->nonascii = 1;   /* the elements generated on the fly come from these */
    if (S->gen == SRC_COMPOSITE) for (int j = 0; j < NSETS && !S->nonascii; j++) for (int e = 0; SET[j] && e < NEL[j] && !S->nonascii; e++) if (SET[j][e] && !ascii_only(SET[j][e])) S->nonascii = 1;   /* a composite: its components are in memory */
    if (S->gen == SRC_PICKS) S->nonascii = 1;                                                /* picks: the objects are not looked at here (the length window counts the characters) */
    long long target_chunks = 2048;                       /* the number and size of the chunks (the units of work, a resumed run, what several machines share) do NOT depend on the threads: a run resumed with another number of threads would otherwise start from scratch */
    /* at least one element; of a file, about the candidates of 1 MB of lines alone (a small file times a big set is shared too), or 1/256 of the file, never more than 1 MB */
    long long least = 1; if (!S->mem) { least = (long long)((1 << 20) / line_cands(sx)); if (least < S->size / 256) least = S->size / 256; if (least > 1 << 20) least = 1 << 20; if (least < 1) least = 1; }
    S->chunk = S->size / target_chunks; if (S->chunk < least) S->chunk = least;
    if (S->gen == SRC_PICKS) S->chunk = 1;                                          /* the units of the plans have the right size already */
    S->nch = (long)((S->size + S->chunk - 1) / S->chunk);
    if (S->nch < 1) S->nch = 1;
    S->varmean = 1.0L;
    if (S->xform) {                                       /* the mean variants per seed from a sample (for the total and the ETA), with the same arena expander as the run */
        VarCount c = { sx, S, exp_ctx_new(), 0, 0 }; if (!c.ec) oom();
        long long lim = S->gen == SRC_PICKS ? 1000 : 4000, ns = src_sample(sx, S, lim, var_count_fn, &c);
        if (ns > 0) { S->varmean = c.tot / ns; if (S->varmean < 1e-6L) S->varmean = 1e-6L; S->vest = S->gen == SRC_PICKS || S->lines > lim; }
        long double v = c.tot > 0 ? c.tot2 / (c.tot * c.tot) - 1.0L / ns : 1;           /* the relative variance of the mean (none of the sample passed: 100 %); the picks' error is the engine's */
        S->vrel = S->vest && S->gen != SRC_PICKS && v > 0 ? (double)sqrtl(v) : 0;
        exp_ctx_free(c.ec);
    }
    if (!quiet) {
        const char *nm = set_lbl(sx, S->set); mosaic_msg_tag(sx, MOSAIC_LEVEL_INFO, 0);      /* a report, not an error */
        if (S->gen == SRC_PICKS) { char a[40]; if (PE_STREAM_EST >= 1e15L) snprintf(a, sizeof a, "%.3Lg", PE_STREAM_EST); else snprintf(a, sizeof a, "%lld", S->lines);
            mosaic_msg(sx, "on-the-fly generation: the picks of '%s' = about %s strings, ~%.2Lf variants/string, %ld units\n", nm, a, S->varmean, S->nch); }
        else if (S->ord) mosaic_msg(sx, "streaming: the elements of '%s' = %lld, %ld chunks\n", nm, S->lines, S->nch);
        else if (S->mem) mosaic_msg(sx, "on-the-fly generation: '%s' = %lld elements, ~%.2Lf variants/element, %ld chunks\n", nm, S->lines, S->varmean, S->nch);
        else if (S->varmean != 1.0L) mosaic_msg(sx, "streaming: %s = %lld bytes, %lld lines (~%.2Lf variants/line with the functions), %ld chunks\n", path_shown(sx, S->path), S->size, S->lines, S->varmean, S->nch);
        else mosaic_msg(sx, "streaming: %s = %lld bytes, %lld lines, %ld chunks\n", path_shown(sx, S->path), S->size, S->lines, S->nch);
    }
    return 0;
}

/* prepares the stream (mosaic_prepare): size, line count, cut into chunks (the units of work), mean number of variants per seed. 0 or -2 (message printed). */
static int stream_prepare(MosaicCtx *sx, int quiet) {
    long unit0 = 0; long long lines = 0; long double var = 0, err = 0; STREAM_NONASCII = 0; STREAM_VAREST = 0;
    for (int q = 0; q < NSRC; q++) {
        StreamSrc *S = &SRC[q];
        if (src_prepare(sx, S, quiet) || ERR) return -2;
        S->unit0 = unit0; unit0 += S->nch;
        lines += S->lines; var += (long double)S->lines * S->varmean; err += powl((long double)S->lines * S->varmean * S->vrel, 2);
        if (S->nonascii) STREAM_NONASCII = 1;
        if (S->vest || (S->gen == SRC_PICKS && PE_WHERE_EST)) STREAM_VAREST = 1;                    /* a mean measured on a sample is an estimate, also a mean of 1 */
    }
    if (!lines && STREAMSET >= 0) empty_warn(sx, STREAMSET, 0);                     /* empty files: as {} */
    STREAM_NCH = unit0; STREAM_LINES = lines > 4000000000000000000LL ? 4000000000000000000LL : lines;
    STREAM_VARMEAN = lines > 0 ? var / (long double)lines : 1.0L;      /* lines * varmean = the candidate pieces of all the sources */
    if (STREAM_VARMEAN < 1e-6L) STREAM_VARMEAN = 1e-6L;
    STREAM_RELERR = var > 0 ? (double)(sqrtl(err) / var) : 0;
    mosaic_view_fill(sx);
    return 0;
}

/* the cursor of ONE thread. expand = 1: the pieces are the variants after the functions of the set; 0: the seeds as they are. NULL if out of memory. */
MosaicStream *mosaic_stream_open(MosaicCtx *sx, int expand) { MOSAIC_CUR(sx);
    MosaicStream *st = (MosaicStream *)calloc(1, sizeof *st); if (!st) return NULL;
    st->sx = sx;
    int any = 0; for (int q = 0; q < NSRC; q++) if (src_xform(sx, &SRC[q])) any = 1;
    if (expand && any) { st->exp = exp_ctx_new(); if (!st->exp) { free(st); return NULL; } st->exp->trace = sx->trace != 0; }
    return st;
}
void mosaic_stream_close(MosaicStream *st) {
    if (!st) return;
    lz_ctx_free(&st->lz); exp_ctx_free(st->exp); free(st->line); free(st);
}
/* which set of the group the unit belongs to (the set whose functions apply to its pieces) */
int mosaic_stream_owner(const MosaicCtx *sx, long unit) {
    if (NSRC <= 0) return -1;
    const StreamSrc *S = src_of_unit(sx, unit, NULL); return S->nstage ? STREAM_GROUP : S->set;     /* after the functions of a union the pieces are the union's */
}
/* one seed -> its pieces */
static void st_pieces(MosaicStream *st, const StreamSrc *S, const char *seed, MosaicPieceFn fn, void *user) {
    MosaicCtx *sx = st->sx;
    if (!st->exp || !S->xform) { fn(user, seed); return; }
    int kept = stream_expand(sx, S, st->exp, seed);
    for (int x = 0; x < kept && !STOP && !st->stop; x++) fn(user, st->exp->v[x]);
}
typedef struct { MosaicStream *st; const StreamSrc *S; MosaicPieceFn fn; void *user; } StPick;
static void st_seed_fn(void *u, const char *s) { StPick *c = (StPick *)u; st_pieces(c->st, c->S, s, c->fn, c->user); }
static void st_pick_fn(void *u, const char *s, int len) { (void)len; st_seed_fn(u, s); }     /* (the where lines of the pick on the whole string are checked by the engine) */
void mosaic_stream_stop(MosaicStream *st) { if (st) st->stop = 1; }
/* walks the unit u (0 <= u < STREAM_NCH): calls fn(user, piece) for every piece. Stops early if the context's stop flag becomes 1, or mosaic_stream_stop is called. */
void mosaic_stream_run(MosaicStream *st, long u, MosaicPieceFn fn, void *user) { MOSAIC_CUR(st->sx);
    MosaicCtx *sx = st->sx; long lu; const StreamSrc *S = src_of_unit(sx, u, &lu); st->stop = 0;
    if (S->gen == SRC_PICKS) { StPick c = { st, S, fn, user }; pe_run_unit(sx, st_pick_fn, &c, &st->stop, lu); return; }
    if (S->mem) {
        long long lo = lu * S->chunk, hi = lo + S->chunk, m; if (hi > S->nseeds) hi = S->nseeds;
        st->part = st->samp > 0 && st->samp < hi - lo; m = st->part ? st->samp : hi - lo;
        for (long long i = 0; i < m && !STOP && !st->stop; i++) { const char *sd = src_seed(sx, S, lo + (st->part ? strat_at(i, hi - lo, m, (uint64_t)lu) : i), &st->lz); if (sd) st_pieces(st, S, sd, fn, user); }
        return;
    }
    FILE *f = sys_fopen(S->path, "rb"); if (!f) return;
    setvbuf(f, NULL, _IOFBF, S->chunk < 8 << 20 ? (size_t)S->chunk + 4096 : (size_t)8 << 20);     /* a big read buffer (the unit, up to 8 MB per thread): fewer reads from the disk */
    sys_advise_sequential(fileno(f));                      /* the file is read in sequence: aggressive readahead (Linux; no-op elsewhere) */
    StPick c = { st, S, fn, user }; file_lines(sx, f, (long long)lu * S->chunk, ((long long)lu + 1) * S->chunk, &st->line, &st->linecap, st_seed_fn, &c, &st->stop);
    fclose(f);
}

/* a sample of the stream, after the functions of the set (up to 'max' pieces, malloc'd strings in out[0..return)): for the tests and the measures of the GPU. Every source gets its share. */
typedef struct { MosaicCtx *sx; const StreamSrc *S; ExpCtx *ec; char **out; int n, lim; } PieceTake;
static void piece_take_fn(void *u, const char *seed) {
    PieceTake *t = (PieceTake *)u; if (!seed) return;
    int k = t->S->xform ? stream_expand(t->sx, t->S, t->ec, seed) : (exp_reset(t->ec), exp_add(t->ec, seed), t->ec->n);
    for (int x = 0; x < k && t->n < t->lim; x++) t->out[t->n++] = xstrdup(t->ec->v[x]);
}
int mosaic_stream_sample(MosaicCtx *sx, char **out, int max) { MOSAIC_CUR(sx);
    PieceTake t = { sx, NULL, exp_ctx_new(), out, 0, 0 }; if (!t.ec) return 0;
    for (int q = 0; q < NSRC; q++) {                      /* every source gets its share */
        t.S = &SRC[q]; t.lim = q == NSRC - 1 ? max : t.n + (max - t.n) / (NSRC - q); if (t.lim > max) t.lim = max;
        src_sample(sx, t.S, t.S->gen == SRC_PICKS ? (t.lim - t.n < 400 ? t.lim - t.n : 400) : 200, piece_take_fn, &t);
    }
    exp_ctx_free(t.ec);
    return t.n;
}
