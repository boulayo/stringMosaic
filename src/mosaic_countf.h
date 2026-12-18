/* mosaic_countf.h - how many candidates come OUT of the length window and the conditions of the candidate: exactly (the candidates are composed, in parallel, and the ones that pass are counted) or,
 * when there are too many to compose, by a sample of units of work.
 *
 * mosaic_count_candidates counts what the sets compose BEFORE the window and the filters (a closed form, no enumeration). This file answers the question "how many of them will the host
 * really try": the number a person wants to know. Both ways walk the units of work exactly as a host does (mosaic_compose_unit; the chunks of a streamed set; the unit without
 * the stream if it is optional), with the module's own composer, so the window, the conditions on the whole string and the conditions on pieces are applied by the same code.
 * The estimate takes a sample of the units, spread over all of them by a fixed seed (one unit at a random place of each stratum, the strata visited in a random order), composes each unit
 * (only the beginning of it, when it is long; of a set generated on the fly, seeds spread over all of the unit) and keeps what the composer decided: the candidates it handed out (they
 * passed) and those it counted as left out (skip). The fraction that passed, times the count before the filters, is the estimate (with functions of the candidate: the variants that
 * passed per candidate, which counts once however many variants it gave); its error comes from how much that fraction changes from unit to unit; when none passed, the answer is an
 * upper bound. When the sample covers every unit entirely the answer is exact. Included by stringmosaic.c, after mosaic_compose.h. */

typedef struct { CmRun run; uint64_t pass, skip, work, cap, *gwork; long *next, n; int *over; } CfRun;    /* one thread (the composer's callbacks get it: run comes first); gwork, over: a count with a budget */
static void cf_cap(CfRun *r) { if (r->cap && r->work >= r->cap) mosaic_composer_stop(r->run.k); }   /* the sample of a unit is full (the stream ends it too) */
static void cf_cand(void *u, const char *s, int len) { (void)s; (void)len; CfRun *r = (CfRun *)u; r->pass++; r->work++; cf_cap(r); }
static void cf_skip(void *u, uint64_t n) { CfRun *r = (CfRun *)u; r->skip += n; r->work++; cf_cap(r); }
static void *cf_worker(void *a) {
    CfRun r = *(CfRun *)a; MosaicCtx *sx = r.run.sx; MOSAIC_CUR(sx);     /* the counters on the stack of the thread, not side by side with the other workers' */
    if (!cm_run_open(sx, &r.run, cf_cand, cf_skip)) return NULL;
    for (long u; !STOP && !__atomic_load_n(r.over, __ATOMIC_RELAXED) && (u = __atomic_fetch_add(r.next, 1, __ATOMIC_RELAXED)) < r.n; ) {
        uint64_t w0 = r.work; cm_run_unit(&r.run, u);
        if (r.cap && (r.work >= r.cap || __atomic_add_fetch(r.gwork, r.work - w0, __ATOMIC_RELAXED) >= r.cap)) __atomic_store_n(r.over, 1, __ATOMIC_RELAXED);   /* the budget is spent */
    }
    cm_run_close(&r.run); ((CfRun *)a)->pass = r.pass; ((CfRun *)a)->skip = r.skip;
    return NULL;
}
/* every unit, in parallel: the candidates that pass. With a budget (the decisions of the composer: a candidate, or a part left out whole) the count stops when it is spent, and
 * *over says so */
static long double cf_exact(MosaicCtx *sx, uint64_t *skipped, uint64_t budget, int *over) {
    long n = sx->cplan.nunits, next = 0; int nth = cm_threads(THREADS, n), ov = 0; uint64_t gw = 0; CfRun W[64]; memset(W, 0, sizeof W);
    for (int t = 0; t < nth; t++) { W[t].run.sx = sx; W[t].next = &next; W[t].n = n; W[t].cap = budget; W[t].gwork = &gw; W[t].over = &ov; }
    cm_par_run(sx, nth, cf_worker, W, sizeof *W);
    uint64_t pass = 0, skip = 0; for (int t = 0; t < nth; t++) { pass += W[t].pass; skip += W[t].skip; }
    if (skipped) *skipped = skip;
    if (over) *over = ov;
    return (long double)pass;
}
void mosaic_count_options_init(MosaicCountOptions *o) {
    memset(o, 0, sizeof *o); o->size = sizeof *o; o->exact_limit = 1e8L; o->sample = 1000000; o->seed = 0x5EEDC0DEULL;
}
/* the estimate: see the top of the file. Returns 1 if the sample turned out to cover every unit entirely (then r->after is exact); *pruned: the parts left out whole decided
 * a hundred times more candidates than were composed (then the exact count can be cheap) */
static int cf_sample(MosaicCtx *sx, const MosaicCountOptions *o, MosaicCountResult *r, int *pruned) {
    long n = sx->cplan.nunits; long S = n < 4096 ? n : 4096;                     /* strata of units: when there are few units each is its own stratum */
    long *ord = (long *)xcalloc((size_t)S, sizeof(long)); for (long i = 0; i < S; i++) ord[i] = i;
    uint64_t rs = o->seed; for (long i = S - 1; i > 0; i--) { rs = mix64(rs); long j = (long)(rs % (uint64_t)(i + 1)); long t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
    double *y = (double *)xcalloc((size_t)S, sizeof(double)), *m = (double *)xcalloc((size_t)S, sizeof(double));
    CfRun run; memset(&run, 0, sizeof run); int exact = 0;
    if (!cm_run_open(sx, &run.run, cf_cand, cf_skip)) { free(ord); free(y); free(m); return 0; }
    uint64_t target = o->sample ? o->sample : 1000000; long cuts = S < 32 || run.run.st ? S : 32; uint64_t cap = target / (uint64_t)cuts; if (cap < 1000) cap = 1000;   /* a streamed set: a little of every unit */
    if (run.run.st) { long double per = STREAM_LINES > 0 ? r->before / (long double)STREAM_LINES : 1; run.run.st->samp = per > 1 ? (long long)(cap / per) + 1 : (long long)cap; }   /* the seeds of a unit on the fly that fill cap, over all of it */
    uint64_t work = 0, cut = 0, cutpass = 0; long used = 0; double sv = 0;      /* sv: what was decided with each variant of the functions of the candidate counted */
    for (long i = 0; i < S && work < target && !STOP; i++) {
        long u = (long)strat_at(ord[i], n, S, o->seed);
        run.pass = run.skip = run.work = 0; run.cap = cap; run.run.k->vgain = 0; cm_run_unit(&run.run, u);
        if (run.work >= cap || (run.run.st && run.run.st->part)) { cut++; cutpass += run.pass; }   /* this unit was cut (only its beginning counts) or sampled */
        y[used] = (double)run.pass; m[used] = (double)(run.pass + run.skip) - (double)run.run.k->vgain;   /* m: the candidates decided, each once however many variants it gave */
        work += run.work; sv += (double)(run.pass + run.skip); used++;
    }
    cm_run_close(&run.run);
    double sy = 0, sm = 0; for (long i = 0; i < used; i++) { sy += y[i]; sm += m[i]; }
    r->sample = sm < 1.8e19 ? (uint64_t)sm : UINT64_MAX; r->sample_units = used;       /* (beyond 2^64: the largest) */
    *pruned = sm > 100.0 * (double)work;
    if (used == n && cut == 0) { r->after = (long double)sy; exact = 1; }        /* every unit was composed entirely: this is the count, not an estimate */
    else if (sy > 0) {                                                           /* what passed per candidate, and its relative error from how much it changes from unit to unit */
        double p = sy / sm, var = 0, mbar = sm / (double)used;
        if (used > 1) { for (long i = 0; i < used; i++) { double d = y[i] - p * m[i]; var += d * d; } var = var / ((double)used * (double)(used - 1)) / (mbar * mbar) / (p * p); }
        double bin = p < 1 ? (1 - p) / (p * sm) : 0;                            /* at least the binomial error of the candidates seen (p is above 1 when they give several variants) */
        if (var < bin) var = bin;
        r->after = roundl(r->before * (long double)p); r->relerr = sqrt(var);
        if (cutpass * 2 > sy && sm > 0.5 * (double)r->before) r->relerr = 1e9;     /* the parts left out whole decided most of the candidates, and what passes is mostly in units
                                                                                    composed only at their start, which is no sample of the rest: an error that cannot be measured */
    } else if (used > 0) {                                                       /* none passed: in at most 3 units out of 'used' some pass (95 %), with as many variants per candidate as the sample */
        r->after = roundl(r->before * 3.0L / (long double)used * (sm > 0 ? sv / sm : 1)); r->relerr = 1.0; r->bound = 1;
    }
    free(ord); free(y); free(m);
    return exact;
}
int mosaic_count_after_filters(MosaicCtx *sx, const MosaicCountOptions *o, MosaicCountResult *r) { MOSAIC_CUR(sx);
    MosaicCountOptions d; if (!o) { mosaic_count_options_init(&d); o = &d; } else if (o->size != sizeof *o) return -1;
    memset(r, 0, sizeof *r); r->before = mosaic_count_candidates(sx); r->after = r->before;
    const MosaicView *v = mosaic_view(sx); r->before_estimated = v->ncand_estimated || v->stream_varest; r->before_relerr = v->ncand_relerr;
    r->filtered = sx->cplan.lfilt || sx->filt_gen || sx->nfpc > 0 || sx->cfn || sx->filt_n;      /* (the functions of the candidate: its variants are counted as they are tried) */
    r->functions = sx->cfn != 0;
    r->counted = !r->filtered && o->force_exact && r->before_estimated;         /* --count-exact counts also a number before them that is an estimate */
    if ((!r->filtered && !r->counted) || sx->cplan.nunits <= 0) return 0;       /* no window and no conditions: nothing is left out */
    if (r->counted) { r->filtered = 1; r->after = cf_exact(sx, NULL, 0, NULL); r->stopped = STOP ? 1 : 0; return 0; }
    if (o->force_exact || r->before <= o->exact_limit) {
        uint64_t skip = 0; r->after = cf_exact(sx, &skip, 0, NULL); r->stopped = STOP ? 1 : 0; return 0;
    }
    int pruned = 0, exact = cf_sample(sx, o, r, &pruned), over = 0;
    if (!exact && !STOP && pruned && (r->bound || r->relerr > 0.05)) {                /* a rough estimate, and the conditions leave out whole parts: the exact count, with the work of */
        long double x = cf_exact(sx, NULL, 16 * (o->sample ? o->sample : 1000000), &over);   /* 16 samples, is often cheap however many candidates come before them */
        if (!over && !STOP) { r->after = x; r->relerr = 0; r->bound = 0; r->sample = 0; r->sample_units = 0; return 0; }
    }
    r->stopped = STOP ? 1 : 0;
    if (!exact) { r->estimated = 1; if (r->before_estimated) r->relerr = sqrt(r->relerr * r->relerr + r->before_relerr * r->before_relerr); }
    return 0;
}
/* a number as a person reads it: whole when it is small or exact, otherwise a few significant digits (1.2e9) */
void mosaic_format_count(long double x, int digits, int whole, char *out, size_t cap) {
    if ((whole && x < 0x1p64L) || x < 1e6L) { snprintf(out, cap, "%.0Lf", x); return; }     /* beyond 2^64 the digits of a long double are not all true */
    char t[64]; snprintf(t, sizeof t, "%.*Lg", digits, x);
    char *e = strchr(t, 'e'); if (!e) { snprintf(out, cap, "%s", t); return; }
    int ex = atoi(e + 1); *e = 0; snprintf(out, cap, "%se%d", t, ex);
}
int mosaic_read_number(const char *opt, const char *v, int kind, long double lo, long double hi, long double *value, char *msg, size_t cap) {
    const char *d = v + (*v == '-' && lo < 0); char *e = NULL; long double x = 0; int whole = kind == MOSAIC_NUM_WHOLE; errno = 0;     /* (the minus where lo allows it) */
    if ((*d >= '0' && *d <= '9') || (!whole && *d == '.')) x = whole ? (long double)strtoll(v, &e, 10) : strtold(v, &e);
    if (e && e > d + strspn(d, "0123456789.eE+-")) e = NULL;                             /* digits, a point and an exponent only: not 0x10, inf, nan */
    if (kind == MOSAIC_NUM_MB && e && *e && !e[1] && strchr("kKmMgG", *e)) { int u = *e++ | 32; x *= u == 'k' ? 1.0L / 1024 : u == 'g' ? 1024 : 1; }     /* 512k, 2g: in MB */
    if (e && !*e && errno != ERANGE && x >= lo && x <= hi && (kind != MOSAIC_NUM_MB || x > 0)) { *value = x; return 0; }
    char h[48]; int p = 0; do snprintf(h, sizeof h, "%.*Lg", ++p, hi); while (strtold(h, NULL) != hi && p < 21);      /* the highest value in its shortest form */
    char *t = strchr(h, 'e'); if (t) snprintf(t, sizeof h - (size_t)(t - h), "e%d", atoi(t + 1));                 /* 1e18, not 1e+18 */
    if (kind == MOSAIC_NUM_MB) snprintf(msg, cap, "%s expects a positive number of MB up to %s, also 0.5, 512k or 2g (found \"%s\")", opt, h, v);
    else snprintf(msg, cap, "%s expects a %snumber from %.15Lg to %s (found \"%s\")", opt, whole ? "whole " : "", lo, h, v);
    return -1;
}
void mosaic_count_describe(const MosaicCountResult *r, char *num, size_t ncap, char *rest, size_t rcap) {
    char a[64], b[64], c[64]; const char *after = r->functions ? "after the functions and the conditions" : "after the conditions";
    if (!r->filtered) { mosaic_format_count(r->after, 3, 1, num, ncap); snprintf(rest, rcap, "%s", ""); return; }
    int dg = r->relerr < 0.005 ? 3 : 2;
    mosaic_format_count(r->before, 3, !r->before_estimated, b, sizeof b);
    if (!r->estimated) { mosaic_format_count(r->after, 3, 1, num, ncap); snprintf(rest, rcap, "%s; %s%s before", r->counted ? "composed one by one" : after, r->before_estimated ? "about " : "", b); return; }
    mosaic_format_count(r->after, dg, 0, a, sizeof a); snprintf(num, ncap, "%s %s", r->bound ? "fewer than" : "about", a);
    mosaic_format_count((long double)r->sample, 2, 0, c, sizeof c);
    double pc = 100.0 * r->relerr; if (pc < 1.0) pc = 1.0;
    if (r->bound) snprintf(rest, rcap, "%s: none passed in a sample of %s candidates in %ld units of work (%s%s before)", after, c, r->sample_units, r->before_estimated ? "about " : "", b);
    else if (r->relerr >= 1e8) snprintf(rest, rcap, "%s, estimated on a sample of %s candidates (%s%s before); the error cannot be measured: what passes is in parts composed only at their start", after, c, r->before_estimated ? "about " : "", b);
    else snprintf(rest, rcap, "%s, estimated on a sample of %s candidates (%s%s before), error about %.0f%%", after, c, r->before_estimated ? "about " : "", b, pc);
}
