/* mosaic_pickengine.h - the engine of the picks (pick N from POOL, docs/LANGUAGE.md § 6). Included by stringmosaic.c, the module.
 *
 * mosaic_pickset.h builds the POOLS and the PICKS of the sets file with the functions of § "pools and picks" below: a POOL is a list of objects (with the columns of a
 * cross, when it is one), a PICK takes n objects of a pool (arrangements, with or without replacement), glues them with the separators (sep, sep ... at: the segments)
 * and hands every string to a sink. The conditions are written in one expression language:
 *   - object level (inside the functions): columns, objects and declared sets, case, the position (pos, n, seg, spos, sn, idx), the text (len, like, matches...);
 *   - pick level (the where lines): count, sum, max/min, groups/values, run, disjoint, first/last, adjacent, ascending/descending, pattern, count(a, b, C) of the pairs, with
 *     arithmetic, comparisons, and / or / not, if..then..else, case.
 * Enumeration: depth-first, object by object. After each object the expressions are evaluated on INTERVALS (every value lies between the minimum and the maximum over ALL
 * the completions); a branch is cut only when it is proved that no completion can satisfy them, so no valid pick is lost (tests/t_picks_random.py, t_pick_words.py). */

/* ---------------------------------------------------------------------------------------------------- enumeration */
/* explores from depth S->d: at each object not provably false it descends; at depth stopdepth it calls leaf. budget: if not NULL, maximum nodes (then it exits with *budget < 0).
 * sure: the rules are already true in every completion of the prefix (V_T above): below it they are neither updated nor evaluated, every arrangement of the allowed objects is valid.
 * Returns 1 if the exploration was interrupted (Ctrl-C, budget exhausted, leaf asked to stop). */
static int pe_dfs_from(MosaicCtx *sx, PeSt *S, PeLeaf leaf, void *u, long long *budget, int stopdepth, int sure) {
    const PePlan *P = S->P; int d = S->d;
    if (d == stopdepth) { S->sure = sure; return leaf(S, u); }
    for (int i = 0; i < P->nallow[d]; i++) {
        if (STOP | STOP_INT) return 1;
        int t = P->allow[d][i];
        if (S->used[t] >= pe_ecop(P, t)) continue;
        S->seq[d] = t; S->used[t]++; S->d = d + 1;
        if (budget && --(*budget) < 0) { S->d = d; S->used[t]--; return 1; }
        int v = V_T;
        if (!sure) {
            pe_place(S, d, t); v = pe_eval_plan(P, S);
            if (PE_NOPRUNE && S->d < P->m) v = V_U;
            if (v == V_U && S->d == P->m && !PE_PICKS[P->ext].whole) {          /* at a leaf the values are exact: 'uncertain' cannot happen (but for the whole string: pe_leaf_emit) */
                if (PE_STRICT) { mosaic_msg(sx, "sets: uncertain value at a leaf (bug)\n"); ERR = 1; STOP_INT = 1; return 1; }
                v = V_T;                                                         /* when in doubt the candidate is tried (never a false negative) */
            }
        }
        int stop = v != V_F ? pe_dfs_from(sx, S, leaf, u, budget, stopdepth, sure || v == V_T) : 0;
        S->d = d; S->used[t]--;
        if (stop) return 1;
    }
    return 0;
}
static int pe_dfs(MosaicCtx *sx, PeSt *S, PeLeaf leaf, void *u, long long *budget, int stopdepth) { return pe_dfs_from(sx, S, leaf, u, budget, stopdepth, 0); }
static void pe_st_init(MosaicCtx *sx, PeSt *S, const PePlan *P) { S->sx = sx; S->P = P; S->d = 0; S->text = NULL; S->sure = 0; memset(S->seq, 0, sizeof S->seq); memset(S->used, 0, (size_t)P->D->nt); memset(S->ordn, 0, sizeof S->ordn); }   /* gv/gf are written before being read (pe_place) */

     /* walks the arrangements of the plan and hands each candidate to PE_LISTFN (below, "the picks handed out") */
/* how many combinations of spellings a complete arrangement has */
static int pe_leaf_count(PeSt *S, void *u) { (void)S; *(long double *)u += 1; return 0; }
static int pe_leaf_prefix(PeSt *S, void *u) {
    PePre *R = (PePre *)u;
    if (R->n >= R->cap_total) { R->over = 1; return 1; }
    if (R->n == R->cap) { R->cap = R->cap ? R->cap * 2 : 1024; R->v = (PeUnit *)xrealloc(R->v, (size_t)R->cap * sizeof(PeUnit)); }
    PeUnit *U = &R->v[R->n++]; U->plan = R->plan; U->dp = R->dp; memset(U->pre, 0, sizeof U->pre); for (int i = 0; i < R->dp; i++) U->pre[i] = (uint16_t)S->seq[i];
    return 0;
}

static int pe_children(const PePlan *P, PeSt *S, int d, int *cand) {               /* the children of the state at depth d that are not provably false, in cand: their number */
    int nc = 0;
    for (int k = 0; k < P->nallow[d]; k++) {
        int t = P->allow[d][k]; if (S->used[t] >= pe_ecop(P, t)) continue;
        S->seq[d] = t; S->used[t]++; pe_place(S, d, t); S->d = d + 1; int v = pe_eval_plan(P, S); S->used[t]--; S->d = d;
        if (v == V_U && d + 1 == P->m) v = V_T;
        if (v != V_F) cand[nc++] = t;
    }
    return nc;
}
/* estimate of the (weighted) number of leaves of the LONG picks (more than PE_SMC_MAXM items), by STRATIFIED Knuth: the prefixes of objects of the first levels are all listed (exact), under each one a few random probes are launched (each probe descends choosing at random
 * among the unpruned children and weighs the product of the children); the mean is correct, and the variance is much lower than that of the probes from the root, which were wrong by as much as 50% with the rules that prune late.
 * *succ = how many probes reached the bottom (if few, the estimate is unreliable); *relerr = the relative standard error of the estimate, from the variance of the probes inside each prefix
 * (the prefixes are exhaustive, so their means add up and so do their variances), or 1e9 when the weights of the probes have a tail too heavy for a variance to describe their error
 * (pe_tail_index: the rules that cut only at the end make the paths that weigh most the rarest ones). The prefixes are probed in parallel (MosaicOptions.threads), each with its
 * generator, fixed by (seed, prefix), and added up in their order: the estimate is the same with any number of threads. */
#ifndef PE_EST_TARGET
#define PE_EST_TARGET 20000
#endif
typedef struct { MosaicCtx *sx; const PePlan *P; const PePre *T; int dp, per; uint64_t seed; long nu, next; long double *mean, *var; long *succ; double *w; } PeProbes;
static void *pe_probe_worker(void *a) {                                          /* the probes of the prefixes, taken one at a time by every thread */
    PeProbes *X = (PeProbes *)a; MosaicCtx *sx = X->sx; MOSAIC_CUR(sx); const PePlan *P = X->P; int dp = X->dp, per = X->per; PeSt S;
    int *cand = (int *)xmalloc(sizeof(int) * (size_t)PE_MAXT);          /* the unpruned children of a level (256 KB: not on the stack) */
    for (long u; (u = __atomic_fetch_add(&X->next, 1, __ATOMIC_RELAXED)) < X->nu; ) {
        uint64_t rs = mix64(X->seed + (uint64_t)u); long nsucc = 0;
        pe_st_init(sx, &S, P);
        if (dp) { for (int i = 0; i < dp; i++) { S.seq[i] = X->T->v[u].pre[i]; S.used[X->T->v[u].pre[i]]++; pe_place(&S, i, X->T->v[u].pre[i]); } S.d = dp; }
        long double usum = 0, usq = 0;
        for (int pr = 0; pr < per; pr++) {
            long double wgt = 1; int dead = 0, d;
            for (d = dp; d < P->m && !dead; d++) {
                int nc = pe_children(P, &S, d, cand);
                if (nc == 0) { dead = 1; break; }
                rs = rs * 6364136223846793005ULL + 1442695040888963407ULL; int pick = (int)((rs >> 33) % (uint64_t)nc);
                int t = cand[pick]; S.seq[d] = t; S.used[t]++; pe_place(&S, d, t); S.d = d + 1; wgt *= nc;
            }
            if (!dead) { usum += wgt; usq += wgt * wgt; nsucc++; }
            X->w[(size_t)u * (size_t)per + (size_t)pr] = dead ? 0 : (double)(wgt / per);      /* what the probe adds to the estimate */
            for (int i = dp; i < d && i < P->m; i++) S.used[S.seq[i]]--;          /* back to the prefix */
            S.d = dp;
        }
        long double mean = usum / per, sv = (usq / per - mean * mean) * per / (per - 1);      /* the sample variance of the probes of this prefix */
        X->mean[u] = mean; X->var[u] = sv > 0 ? sv / per : 0; X->succ[u] = nsucc;
    }
    free(cand); return NULL;
}
static int pe_desc(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x < y) - (x > y); }
/* Hill's estimate of the tail index of the largest of the n values of w (sorted here, from the largest): below 2 their variance is not finite, and the variance of a sample of them
 * does not describe its error (the probes of a pick of 40 objects whose rule cuts only at the end: 0.4 to 0.9; of the picks that the probes estimate well: no tail, the largest
 * weights are many and equal) */
static double pe_tail_index(double *w, long n) {
    qsort(w, (size_t)n, sizeof *w, pe_desc);
    long M = (long)(3 * sqrt((double)n)); if (M > n / 5) M = n / 5;
    double h = 0; for (long i = 0; i < M && w[M] > 0; i++) h += log(w[i] / w[M]);
    return h > 0 ? (double)M / h : 1e9;
}
static long double pe_estimate_probes(MosaicCtx *sx, const PePlan *P, int probes, uint64_t seed, long *succ, double *relerr) {
    PeSt S; long double sum = 0, var = 0; long nsucc = 0;
    int dp = 0; PePre T; memset(&T, 0, sizeof T); T.plan = 0;
    long target = probes < PE_EST_TARGET ? probes : PE_EST_TARGET;              /* ~one prefix per probe: the cost remains that of the probes */
    for (int d = 1; d <= (P->m < 6 ? P->m : 6); d++) {                          /* depth of the prefixes: the first one with at least 'target' prefixes (but no more than 3 times as many) */
        PePre U; memset(&U, 0, sizeof U); U.plan = 0; U.dp = d; U.cap_total = 3 * target; pe_st_init(sx, &S, P);
        pe_dfs(sx, &S, pe_leaf_prefix, &U, NULL, d);
        if (U.over) { free(U.v); break; }
        free(T.v); T = U; dp = d; if (U.n >= target) break;
    }
    *relerr = 1e9; if (succ) *succ = 0;
    if (dp && T.n == 0) { free(T.v); *relerr = 0; return 0; }                    /* no prefix survives the first levels: the plan has no leaves (an exact zero) */
    long nu = dp ? T.n : 1; int per = (int)((probes + nu - 1) / nu); if (per < 2) per = 2;
    PeProbes X = { sx, P, &T, dp, per, mix64(seed), nu, 0, (long double *)xmalloc(sizeof(long double) * (size_t)nu), (long double *)xmalloc(sizeof(long double) * (size_t)nu), (long *)xmalloc(sizeof(long) * (size_t)nu), (double *)xmalloc(sizeof(double) * (size_t)nu * (size_t)per) };
    int nth = THREADS > 0 ? THREADS : sys_ncpu(); if (nth > 64) nth = 64; if (nth > nu) nth = (int)nu;
    SysThread th[64]; int nt = 0;
    for (int t = 0; t < nth - 1; t++) if (!sys_thread_create(&th[nt], pe_probe_worker, &X)) nt++;
    pe_probe_worker(&X); for (int t = 0; t < nt; t++) sys_thread_join(&th[t]);
    for (long u = 0; u < nu; u++) { sum += X.mean[u]; var += X.var[u]; nsucc += X.succ[u]; }      /* in the order of the prefixes */
    if (succ) *succ = nsucc;
    if (sum > 0) *relerr = pe_tail_index(X.w, nu * per) < 2 ? 1e9 : (double)(sqrtl(var) / sum);
    free(X.mean); free(X.var); free(X.succ); free(X.w); free(T.v);
    return sum;
}
/* Estimate of the (weighted) number of leaves: SEQUENTIAL MONTE CARLO for the first levels and the EXACT count of the last K levels (Knuth's estimate, with resampling and a Rao-Blackwell tail).
 * A replica is a population of N partial arrangements ("particles"). At every level of the head each particle chooses at random one of its children that are not provably false and takes the weight
 * nc (the number of those children); a particle without children dies; then the population is resampled in proportion to the weights, so it is made again of N live particles. At the end of the
 * head the number of completions of each particle is counted exactly by the search (pe_dfs, with a node budget; if a tail is too big a random probe stands in for it): the rules that cut only at
 * the last levels, and that made every random probe from the root die, are then evaluated, not guessed. The estimate is unbiased; R independent replicas give the mean and its error. */
#define PE_SMC_MAXM 32                                                           /* the state of a particle is rebuilt at each level (O(m^2) per particle): only for the picks up to this length */
#define PE_TAIL_NODES 2500                                                       /* nodes of the exact tail of a particle, on average */
typedef struct { MosaicCtx *sx; const PePlan *P; int N, L, nt; const double *Q; } PeSmc;      /* what the replicas of a round share, only read; Q: the proposal, per level and type (NULL = uniform) */
typedef struct { const PeSmc *Z; uint64_t rs; int *cand, *A, *B, *fin; long double *wt, e; } PeRep;   /* ONE replica: its generator and its buffers; after it, e = its estimate, fin = its particles
                                                                                     and wt[i] = what particle i weighs in the sum (the paths that teach the proposal) */
static uint64_t pe_rnd(uint64_t *rs) { *rs = *rs * 6364136223846793005ULL + 1442695040888963407ULL; return *rs >> 11; }       /* 53 random bits */
static void pe_smc_load(const PeSmc *Z, PeSt *S, const int *q, int d) {            /* the state after the first d items of q */
    pe_st_init(Z->sx, S, Z->P);
    for (int j = 0; j < d; j++) { S->seq[j] = q[j]; S->used[q[j]]++; pe_place(S, j, q[j]); }
    S->d = d;
}
/* from the state at depth d to the leaves: the number of (weighted) leaves below it, exactly if the search stays within 'nodes', otherwise by one random probe (unbiased). *used = nodes spent */
static long double pe_smc_tail(PeRep *R, PeSt *S, int d, long long nodes, long long *used) {
    MosaicCtx *sx = R->Z->sx; const PePlan *P = R->Z->P; long double T = 0; long long bud = nodes;
    if (!pe_dfs(sx, S, pe_leaf_count, &T, &bud, P->m)) { *used = nodes - bud; return T; }
    if (STOP | STOP_INT) return 0;
    *used = nodes; long double w = 1; int dd;
    for (dd = d; dd < P->m; dd++) {                                               /* the search ran out of nodes: one probe from here */
        int nc = pe_children(P, S, dd, R->cand); if (nc == 0) { w = 0; break; }
        int t = R->cand[(int)(pe_rnd(&R->rs) % (uint64_t)nc)]; S->seq[dd] = t; S->used[t]++; pe_place(S, dd, t); S->d = dd + 1; w *= nc;
    }
    for (int j = d; j < dd && j < P->m; j++) S->used[S->seq[j]]--;
    S->d = d; return w;
}
static void pe_smc_replica(PeRep *R) {
    const PeSmc *Z = R->Z; const PePlan *P = Z->P; int m = P->m, N = Z->N, L = Z->L; PeSt S; long double wbar = 1; int *A = R->A, *B = R->B; long double *wt = R->wt;
    memset(A, 0, sizeof(int) * (size_t)N * (size_t)m); R->fin = A; R->e = 0;
    for (int d = 0; d < L; d++) {
        long double total = 0;
        for (int i = 0; i < N; i++) {
            int *q = A + (size_t)i * m; pe_smc_load(Z, &S, q, d);
            int nc = pe_children(P, &S, d, R->cand);
            if (nc == 0) { wt[i] = 0; continue; }
            if (Z->Q) {                                                          /* the proposal: the children in proportion to Q[d][type]; the weight is 1/probability */
                const double *Qd = Z->Q + (size_t)d * Z->nt; double sc = 0; for (int k = 0; k < nc; k++) sc += Qd[R->cand[k]];
                double r = sc * ((double)pe_rnd(&R->rs) / 9007199254740992.0), acc = 0; int k = 0;
                for (; k < nc - 1; k++) { acc += Qd[R->cand[k]]; if (r < acc) break; }
                q[d] = R->cand[k]; wt[i] = sc / Qd[q[d]];
            } else { q[d] = R->cand[(int)(pe_rnd(&R->rs) % (uint64_t)nc)]; wt[i] = nc; }
            total += wt[i];
        }
        if (total <= 0) { R->fin = A; return; }                                  /* the whole population died */
        if (d + 1 == L) break;
        wbar *= total / N;
        long double u = ((long double)pe_rnd(&R->rs) + 1.0L) / 9007199254740993.0L, step = total / N, pos = u * step, acc = wt[0]; int src = 0;      /* systematic resampling */
        for (int i = 0; i < N; i++, pos += step) {
            while (acc < pos && src < N - 1) { src++; acc += wt[src]; }
            memcpy(B + (size_t)i * m, A + (size_t)src * m, sizeof(int) * (size_t)(d + 1));
        }
        int *t2 = A; A = B; B = t2;
        for (int i = 0; i < N; i++) wt[i] = 1;
    }
    long double sum = 0;
    for (int i = 0; i < N; i++) {                                                /* the exact tails */
        if (wt[i] <= 0) continue;
        pe_smc_load(Z, &S, A + (size_t)i * m, L); long long used = 0;
        wt[i] *= pe_smc_tail(R, &S, L, 8LL * PE_TAIL_NODES, &used); sum += wt[i];
    }
    R->fin = A; R->e = wbar * sum / N;
}
typedef struct { PeRep *rep; int n, next; } PeRound;
static void *pe_round_worker(void *a) {                                          /* the replicas of a round, taken one at a time by every thread */
    PeRound *X = (PeRound *)a; MOSAIC_CUR(X->rep[0].Z->sx);
    for (int r; (r = __atomic_fetch_add(&X->next, 1, __ATOMIC_RELAXED)) < X->n; ) pe_smc_replica(&X->rep[r]);
    return NULL;
}
static double pe_now(void) { return sys_now(); }
/* the length K of the exact tail: the longest whose search costs about PE_TAIL_NODES nodes from random live prefixes. *cost = nodes of that tail (on average) */
static int pe_smc_pick_tail(PeRep *R, double *cost) {
    const PeSmc *Z = R->Z; const PePlan *P = Z->P; int m = P->m, best = 1; PeSt S; *cost = 1;
    for (int K = 1; K < m && K <= 16; K++) {
        int depth = m - K, got = 0; long double nodes = 0;
        for (int att = 0; att < 60 && got < 6; att++) {
            pe_st_init(Z->sx, &S, P); int alive = 1;
            for (int d = 0; d < depth; d++) {
                int nc = pe_children(P, &S, d, R->cand); if (!nc) { alive = 0; break; }
                int t = R->cand[(int)(pe_rnd(&R->rs) % (uint64_t)nc)]; S.seq[d] = t; S.used[t]++; pe_place(&S, d, t); S.d = d + 1;
            }
            if (!alive) continue;
            long long used = 0; pe_smc_tail(R, &S, depth, 20LL * PE_TAIL_NODES, &used); nodes += used; got++;
        }
        if (got < 3) break;                                                      /* too few live prefixes at this depth: a longer tail would not be calibrated */
        if (nodes / got > PE_TAIL_NODES) break;
        best = K; *cost = (double)(nodes / got); if (*cost < 1) *cost = 1;
    }
    return best;
}
/* the proposal of the next round: the types in proportion to what the paths that weigh in the sum chose at that level (cross-entropy method), mixed with the uniform choice so that no child is ever excluded */
static void pe_smc_adapt(const PeSmc *Z, double *Q, double *Acc) {
    const PePlan *P = Z->P;
    for (int d = 0; d < Z->L; d++) {
        double tot = 0; double *Qd = Q + (size_t)d * Z->nt, *Ad = Acc + (size_t)d * Z->nt; int na = P->nallow[d];
        for (int k = 0; k < na; k++) tot += Ad[P->allow[d][k]];
        for (int k = 0; k < na; k++) { int t = P->allow[d][k]; Qd[t] = tot > 0 ? 0.75 * Ad[t] / tot + 0.25 / na : 1.0 / na; }
        for (int k = 0; k < na; k++) Ad[P->allow[d][k]] = 0;
    }
}
/* *relerr = the relative standard error of the returned estimate (1e9 if it could not be estimated). work = about this many evaluations of the rules in the first round; wmax = the
 * evaluations of all the rounds, *used those of the rounds made (the rounds stop on a count of work and on the values, never on the clock, so the same file always gives the
 * same number). The rounds stop at an error of 2 %, or, when fit > 0, as soon as the plan is clearly below fit leaves (the set will be collected in memory, where it is counted
 * exactly: the estimate only chooses memory or on the fly, and the size of the units): from the second round (the first with an adapted proposal: the first round can miss the
 * rare big paths), with an error of at most PE_EST_COARSE and the estimate plus three times its error below fit. The 8 replicas of a round run in parallel (MosaicOptions.threads),
 * each with its generator, fixed by (seed, round, replica): the estimate is the same with any number of threads. The error describes the estimate (tests/t_estimate_seeds.py) */
#define PE_EST_COARSE 0.10
static long double pe_estimate(MosaicCtx *sx, const PePlan *P, long work, uint64_t seed, double *relerr, double wmax, double *used, long double fit) {
    int m = P->m; *relerr = 1e9; long double best_mean = 0; *used = (double)work;
    if (m > PE_SMC_MAXM) {
        long na = 0; for (int i = 0; i < m; i++) na += P->nallow[i]; long probes = work / (na > 0 ? na : 1); if (probes > 30000) probes = 30000; if (probes < 2000) probes = 2000;
        long succ = 0; double re; long double e = pe_estimate_probes(sx, P, (int)probes, seed, &succ, &re); *relerr = e <= 0 ? re : (succ < 300 ? 1e9 : re); return e;
    }
    enum { R = 8 };
    PeSmc Z; memset(&Z, 0, sizeof Z); Z.sx = sx; Z.P = P; Z.nt = P->D->nt;
    PeRep rep[R]; memset(rep, 0, sizeof rep); double *Q = NULL, *Acc = NULL;
    for (int r = 0; r < R; r++) { rep[r].Z = &Z; rep[r].cand = (int *)xmalloc(sizeof(int) * (size_t)PE_MAXT); }
    rep[0].rs = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    double tcost; int K = pe_smc_pick_tail(&rep[0], &tcost); Z.L = m - K; if (Z.L < 1) Z.L = 1;
    if ((double)Z.L * Z.nt <= 8e6) {                                             /* the adaptive proposal (16 MB at most) */
        Q = (double *)xmalloc(sizeof(double) * (size_t)Z.L * (size_t)Z.nt); Acc = (double *)xcalloc((size_t)Z.L * (size_t)Z.nt, sizeof(double));
        for (int d = 0; d < Z.L; d++) for (int t = 0; t < Z.nt; t++) Q[(size_t)d * Z.nt + t] = 1.0;
        Z.Q = Q;
    }
    long na = 0; for (int i = 0; i < Z.L; i++) na += P->nallow[i];
    int nth = THREADS > 0 ? THREADS : sys_ncpu(); if (nth > R) nth = R;
    long double rmean[6]; double rvar[6], rw[6]; int rdead[6]; int nr = 0; int mult[6] = { 1, 1, 2, 4, 8, 16 }; *used = 0;
    for (int round = 0; round < 6; round++) {
        long N = (long)((double)work * mult[round] / (R * ((double)na + tcost))); if (N < 32) N = 32; if ((long long)N * m > 20000000LL / R) N = 20000000L / R / m;   /* (the R replicas side by side: 160 MB at most) */
        Z.N = (int)N;
        for (int r = 0; r < R; r++) {
            rep[r].rs = mix64(seed ^ ((uint64_t)(round * R + r) << 32));   /* the generator of the replica: fixed by (seed, round, replica) */
            rep[r].A = (int *)xmalloc(sizeof(int) * (size_t)N * (size_t)m); rep[r].B = (int *)xmalloc(sizeof(int) * (size_t)N * (size_t)m); rep[r].wt = (long double *)xmalloc(sizeof(long double) * (size_t)N);
        }
        double t1 = pe_now(); PeRound X = { rep, R, 0 }; SysThread th[R]; int nt = 0;
        for (int t = 0; t < nth - 1; t++) if (!sys_thread_create(&th[nt], pe_round_worker, &X)) nt++;
        pe_round_worker(&X); for (int t = 0; t < nt; t++) sys_thread_join(&th[t]);
        long double e[R], sum = 0; int dead = 0;
        for (int r = 0; r < R; r++) {                                            /* in the order of the replicas: the sums are the same with any number of threads */
            e[r] = rep[r].e; sum += e[r]; dead += e[r] <= 0;
            for (int i = 0; Acc && e[r] > 0 && i < N; i++) if (rep[r].wt[i] > 0) {   /* the paths that weigh in the sum teach the proposal */
                const int *q = rep[r].fin + (size_t)i * m; for (int j = 0; j < Z.L; j++) Acc[(size_t)j * Z.nt + q[j]] += (double)rep[r].wt[i];
            }
            free(rep[r].A); free(rep[r].B); free(rep[r].wt);
        }
        /* the variance of a replica. Its estimate is a product over the levels, so its logarithm is close to normal (the central limit theorem of the particle estimates is
         * lognormal): measured on the logarithms, which one rare big replica does not swing, it is e^(their variance) - 1 relative, when that is more than the variance of the replicas */
        long double mean = sum / R; double v = 0, lm = 0, lv = 0;
        for (int r = 0; r < R; r++) { v += (double)((e[r] - mean) * (e[r] - mean)) / (R - 1); if (!dead) lm += log((double)e[r]) / R; }
        for (int r = 0; r < R && !dead; r++) lv += (log((double)e[r]) - lm) * (log((double)e[r]) - lm) / (R - 1);
        if (!dead && (double)(mean * mean) * expm1(lv) > v) v = (double)(mean * mean) * expm1(lv);
        rmean[nr] = mean; rvar[nr] = v / R; rw[nr] = (double)N; rdead[nr] = dead; nr++;
        if (PE_STATS) { mosaic_msg_tag(sx, MOSAIC_LEVEL_INFO, 0); mosaic_msg(sx, "[est] round %d: L=%d K=%d N=%ld tail~%.0f nodes, %.2fs, replicas:", round, Z.L, m - Z.L, N, tcost, pe_now() - t1); for (int r = 0; r < R; r++) mosaic_msg(sx, " %.9Lg", e[r]); mosaic_msg(sx, "\n"); }
        /* the estimate so far: the rounds that used an adapted proposal (all of them if there is only the first), weighted by their particles. Not by their variances: a round that missed the rare big
         * paths has a small variance and a small mean, and would be favoured. The rounds (the first too) are independent estimates of the same number: when their means differ more
         * than their errors say, the error grows by that much (Birge's ratio) */
        int first = nr > 1 ? 1 : 0; double sw = 0, sm = 0, sv = 0, chi = 0; int ndead = 0;
        for (int k = first; k < nr; k++) { sw += rw[k]; sm += rw[k] * (double)rmean[k]; sv += rw[k] * rw[k] * rvar[k]; ndead += rdead[k]; }
        double pm = sm / sw, vp = sv / (sw * sw);
        for (int k = 0; k < nr; k++) { double d = (double)rmean[k] - pm; if (d != 0 && rvar[k] + vp > 0) chi += d * d / (rvar[k] + vp); }
        if (nr > 1 && chi > nr - 1) vp *= chi / (nr - 1);
        double pre = pm > 0 ? sqrt(vp) / pm : 1e9;
        if (pm > 0 && ndead * 4 >= (nr - first) * R) pre = pre > 0.5 ? pre : 0.5;       /* a quarter of the replicas found nothing: the mean rests on a few rare paths */
        *relerr = pre; best_mean = (long double)pm;
        *used += (double)work * mult[round];
        int small = fit > 0 && nr > 1 && pre <= PE_EST_COARSE && pm * (1 + 3 * pre) < fit;      /* clearly collected in memory: no need of more precision */
        if (pre <= 0.02 || small || (STOP | STOP_INT) || round == 5 || *used + (double)work * mult[round + 1] > wmax) break;
        if (Q) pe_smc_adapt(&Z, Q, Acc);
    }
    for (int r = 0; r < R; r++) free(rep[r].cand);
    free(Q); free(Acc); return best_mean;
}
/* the total of the candidates of the plans PE_PLANS[0..PE_NP) from what pe_count found for each, and how reliable it is (PE_NCAND_EST, PE_NCAND_RELERR): asked for the picks
 * generated on the fly only, because the picks collected in memory are counted */
static long double pe_count_summary(MosaicCtx *sx) {
    long double tot = 0, evar = 0; int est = 0;
    for (int p = 0; p < PE_NP; p++) {
        const PePlan *P = PE_PLANS[p]; tot += P->est; if (P->est_kind > est) est = P->est_kind;
        if (P->est_kind) { long double ev = P->relerr * P->est; evar += ev * ev; }
    }
    PE_NCAND_EST = est; PE_NCAND_RELERR = est ? (tot > 0 ? (double)(sqrtl(evar) / tot) : 1.0) : 0.0;
    return tot;
}
/* the candidates of every plan, P->est (exact if the count fits in the node budget, otherwise estimated). The exact counts share a budget of nodes, the estimates a budget of work: a plan takes its share
 * of what is left (between PE_EST_MIN and PE_EST_MAX seconds of a typical PC), and its work per round shrinks with a small share. A pick of range(1, 120) objects has 120 plans: without a budget each
 * one was estimated with the full work, about a second each, and the total exceeded two minutes. */
#define PE_EST_WORK 6000000L                                                      /* evaluations of the rules per round of an estimate (about 1e7 with the tails) */
#define PE_EST_SEC 1e7                                                            /* the evaluations of a second of estimate on a typical PC; the seconds below are counted in work */
#define PE_EST_TIME 30.0                                                          /* seconds for the estimates of all the plans */
#define PE_EST_MIN 0.25
#define PE_EST_MAX 12.0
static long double pe_ram_limit(MosaicCtx *sx) { return RAM_BUDGET ? (long double)(RAM_BUDGET > RAM_USED ? RAM_BUDGET - RAM_USED : 0) / 160.0L : 3e7L; }   /* the strings a set of picks may keep in memory (~160 bytes each: two copies during the collection) */
/* the strings of a plan, at most: its objects in every order, as if no rule cut any */
static long double pe_most(const PePlan *P) {
    long double k = P->combos; for (int d = 0; d < P->m; d++) { int left = P->emul || P->ecop > 1 ? P->D->nt : P->D->nt - d; k *= P->nallow[d] < left ? P->nallow[d] : left > 0 ? left : 0; }
    return k;
}
static void pe_count(MosaicCtx *sx) {
    long double most = 0; for (int p = 0; p < PE_NP; p++) most += pe_most(PE_PLANS[p]);
    if (PLAN_FORCE != PLAN_LAZY_SET && !PE_STATS && most <= pe_ram_limit(sx)) {      /* they fit in memory whatever the rules cut: collected, and counted then */
        for (int p = 0; p < PE_NP; p++) { PePlan *P = (PePlan *)PE_PLANS[p]; P->est = pe_most(P); P->est_bad = P->est_kind = 0; P->relerr = 0; }
        return;
    }
    long long budget_total = 4000000LL;                                          /* nodes explored for an exact count (about 1-2 s); beyond that, estimate */
    if (sx->pe_budget_opt > 0) budget_total = sx->pe_budget_opt;
    double spent = 0;                                                            /* seconds (of work) spent on the estimates so far */
    long double fit = PLAN_FORCE == PLAN_LAZY_SET ? 0 : pe_ram_limit(sx) / PE_NP;  /* below it a plan is clearly collected, whatever set takes it (the plans of a set add up to less than the limit) */
    for (int p = 0; p < PE_NP; p++) {
        PePlan *P = (PePlan *)PE_PLANS[p]; PeSt S; pe_st_init(sx, &S, P); long double leaves = 0;
        long long budget = budget_total > 0 ? budget_total : 0, b0 = budget;
        if (budget > 0) pe_dfs(sx, &S, pe_leaf_count, &leaves, &budget, P->m);
        P->est_bad = 0; P->est_kind = 0; P->relerr = 0;
        if (budget_total > 0 && budget >= 0) {
            if (PE_STATS) { mosaic_msg_tag(sx, MOSAIC_LEVEL_INFO, 0); mosaic_msg(sx, "plan %d (pick %s, %d items, segments %d): %.0Lf weighted leaves, %lld nodes explored\n", p, PE_PICKS[P->ext].name, P->m, P->nseg, leaves, b0 - budget); }
            budget_total = budget;
        }
        else {
            double cap = (PE_EST_TIME - spent) / (PE_NP - p); if (cap < PE_EST_MIN) cap = PE_EST_MIN; if (cap > PE_EST_MAX) cap = PE_EST_MAX;
            long work = cap < 2.0 ? (long)(PE_EST_WORK * cap / 2.0) : PE_EST_WORK; double used = 0;
            double re = 0; leaves = pe_estimate(sx, P, work, (uint64_t)p + 1 + sx->pe_seed_opt * 0x9E3779B97F4A7C15ULL, &re, cap * PE_EST_SEC, &used, P->combos > 0 ? fit / P->combos : 0); budget_total = 0; spent += used / PE_EST_SEC;
            P->est_kind = 1; P->relerr = re > 1e8 ? 1.0 : re;
            if (leaves <= 0 && re == 0) { P->est_kind = 0; P->relerr = 0; }        /* the plan has no leaves: an exact zero */
            else if (leaves <= 0 || re > 0.30) { P->est_kind = 2; P->est_bad = 1; }      /* nothing found, or an error beyond 30 %: unreliable estimate */
            if (PE_STATS) { mosaic_msg_tag(sx, MOSAIC_LEVEL_INFO, 0); mosaic_msg(sx, "plan %d (pick %s, %d items, segments %d): ESTIMATE %.0Lf weighted leaves, error %.4f%%\n", p, PE_PICKS[P->ext].name, P->m, P->nseg, leaves, 100.0 * P->relerr); }
        }
        P->est = leaves * P->combos;
    }
}
/* work units: for each plan the valid prefixes of depth dp (dp chosen so as to have a few thousand units) */
#define PE_UNIT_TARGET 2048                                                      /* at least this many units per plan (if the prefixes suffice) */
#define PE_UNIT_CAP 250000
#define PE_UNIT_SIZE 2.0e7L                                                      /* for big picks: units of ~20 million candidates (less loss at resume, less waiting in the queue) */
static long pe_build_units(MosaicCtx *sx) {
    PePre R; memset(&R, 0, sizeof R);
    long double usz = sx->pe_unitsize_opt > 0 ? sx->pe_unitsize_opt : PE_UNIT_SIZE;   /* (only for the tests: small units even on small picks) */
    for (int p = 0; p < PE_NP; p++) {
        const PePlan *P = PE_PLANS[p]; PeSt S; pe_st_init(sx, &S, P);
        long double want = P->est / usz; PePre T2; memset(&T2, 0, sizeof T2);     /* T2: the prefixes of the deepest level that fits (kept, not walked again): at least depth 1 (at most 65536 prefixes, under the cap) */
        long target = want < PE_UNIT_TARGET ? PE_UNIT_TARGET : (want > 100000.0L ? 100000 : (long)want);
        for (int dp = 1; dp <= (P->m < 6 ? P->m : 6); dp++) {
            PePre T; memset(&T, 0, sizeof T); T.plan = p; T.dp = dp; T.cap_total = PE_UNIT_CAP; pe_st_init(sx, &S, P);
            pe_dfs(sx, &S, pe_leaf_prefix, &T, NULL, dp);
            if (T.over) { free(T.v); break; }
            free(T2.v); T2 = T;
            if (T.n >= target) break;
        }
        if (R.n + T2.n > R.cap) { R.cap = R.n + T2.n + 1024; R.v = (PeUnit *)xrealloc(R.v, (size_t)R.cap * sizeof(PeUnit)); }
        if (T2.n) memcpy(R.v + R.n, T2.v, (size_t)T2.n * sizeof(PeUnit));
        R.n += T2.n; free(T2.v);
    }
    PE_UNITS = R.v; PE_NU = R.n; return PE_NU;
}
/* --explain: for each plan (pick, number of objects, arrangement of the category separators) says what was derived from the rules */
static void pe_explain(MosaicCtx *sx) {
    mosaic_msg_tag(sx, MOSAIC_LEVEL_INFO, 0); mosaic_msg(sx, "pick plans:\n");
    for (int p = 0; p < PE_NP; p++) {
        const PePlan *P = PE_PLANS[p]; const PePick *E = &PE_PICKS[P->ext];
        mosaic_msg(sx, "  plan %d [%s]: %d items", p + 1, E->label, P->m);
        if (P->nseg > 1) { mosaic_msg(sx, ", %d segments (cut after items", P->nseg); for (int g = 1; g < P->m; g++) if ((P->mask >> g) & 1u) mosaic_msg(sx, " %d", g); mosaic_msg(sx, ")"); }
        mosaic_msg(sx, ", replacement %s\n", E->repl ? "on" : "off");
        mosaic_msg(sx, "     items allowed per position (out of %d):", P->D->nalive); for (int i = 0; i < P->m; i++) mosaic_msg(sx, " %d", P->nallow[i]);
        mosaic_msg(sx, "\n     conditions checked: %d (functions: %d); separators: %d simple", P->ncon, P->nagg, P->uses_simple ? E->nsimple : 0);
        if (P->uses_at) mosaic_msg(sx, ", %d segment", E->nat);
        mosaic_msg(sx, " (%.0Lf combinations per pick)\n", P->combos);
    }
}
static void pe_summary(MosaicCtx *sx) {
    for (int e = 0; e < PE_NPICKS; e++) {
        const PePick *X = &PE_PICKS[e]; const PePool *D = &PE_POOLS[X->pool]; int np = 0; for (int p = 0; p < PE_NP; p++) if (PE_PLANS[p]->ext == e) np++;
        if (!np) continue;
        char ms[160]; int n = 0; ms[0] = 0;
        for (int m = 1; m <= PE_MAXM; m++) if ((X->mmask >> m) & 1u) { int m2 = m; while (m2 + 1 <= PE_MAXM && ((X->mmask >> (m2 + 1)) & 1u)) m2++; n += snprintf(ms + n, sizeof ms - (size_t)n, "%s%d", n ? " " : "", m); if (m2 > m) n += snprintf(ms + n, sizeof ms - (size_t)n, "..%d", m2); m = m2; if (n > 120) break; }
        mosaic_msg(sx, "  pick %-12s pool %s (%d item%s), size %s, replacement %s,\n"
                        "    %d rule%s, %d cut%s, separators %d+%d, %d plan%s\n",
                X->label, D->label, D->nalive, D->nalive == 1 ? "" : "s", ms, X->repl ? "on" : "off", X->nrule, X->nrule == 1 ? "" : "s", X->ncut, X->ncut == 1 ? "" : "s", X->nsimple, X->nat, np, np == 1 ? "" : "s");
    }
}
/* ---------------------------------------------------------------------------------------------------- the picks handed out
 * Every bare candidate (the picked items glued with the separators) goes to a "sink": the bridge with the sets, the stream of a big set (mosaic_stream_*), --list, the sample for
 * a device. The sink is a function of the host (PeFn); the buffer of the candidate belongs to the walk. */
typedef struct { PeFn fn; void *u; const int *stopp; char *buf; size_t bufcap; } PeEmit;       /* stopp: if not NULL and *stopp != 0 the enumeration stops (samples) */
/* the conditions of the pick on the whole string s: its own, and the rules that read it too */
static int pe_text_ok(MosaicCtx *sx, PeSt *S, const PePick *E, const char *s) {
    if (E->tset >= 0 && !pk_text_ok(sx, E->tset, s)) return 0;
    if (!E->whole || S->sure) return 1;
    S->text = s; int v = pe_eval_plan(S->P, S); S->text = NULL; return v != V_F;
}
/* the candidates of an arrangement: one pass for each simple and category separator; the conditions of the pick on the whole string (like, len) are checked here, so that every
 * sink (the set, a union of picks, the stream, a sample) sees only the strings that pass them (pe_notext: all, with the length -1 when they do not) */
static int pe_leaf_emit(PeSt *S, void *u) {
    MosaicCtx *sx = S->sx; const PeEmit *em = (const PeEmit *)u; const PePlan *P = S->P;
    const PePick *E = &PE_PICKS[P->ext]; const PePool *D = P->D; int m = P->m;
    int nsimple = P->uses_simple ? E->nsimple : 1, nat = P->uses_at ? E->nat : 1;
    char *buf = exp_buf(&((PeEmit *)em)->buf, &((PeEmit *)em)->bufcap, (size_t)P->maxlen + 8);
    for (int a = 0; a < nsimple; a++) for (int b = 0; b < nat; b++) {
        const char *ss = P->uses_simple ? E->ssimple[a] : "", *cs = P->uses_at ? E->sat[b] : ss;      /* category without separators of its own: use the simple one */
        int cl = 0;
        for (int i = 0; i < m; i++) {
            if (i > 0) { const char *sp = ((P->mask >> i) & 1u) ? cs : ss; int l = (int)strlen(sp); memcpy(buf + cl, sp, (size_t)l); cl += l; }
            int t = S->seq[i]; const char *tx = D->name0[t]; int l = (int)strlen(tx);
            memcpy(buf + cl, tx, (size_t)l); cl += l;
        }
        buf[cl] = 0;                                                            /* (the empty text too, a pick of empty objects) */
        int ok = pe_text_ok(sx, S, E, buf); if (!ok && !sx->pe_notext) continue;
        em->fn(em->u, buf, ok ? cl : -1);
        if (em->stopp && *em->stopp) return 1;
    }
    return 0;
}
/* unit u of the plans (a prefix of objects of a plan): enumerates all its candidates */
static void pe_run_unit(MosaicCtx *sx, PeFn fn, void *fu, const int *stopp, long u) {
    const PeUnit *U = &PE_UNITS[u]; const PePlan *P = PE_PLANS[U->plan]; PeSt S; pe_st_init(sx, &S, P); PeEmit em = { fn, fu, stopp, NULL, 0 };
    for (int i = 0; i < U->dp; i++) { S.seq[i] = U->pre[i]; S.used[U->pre[i]]++; pe_place(&S, i, U->pre[i]); }
    S.d = U->dp;
    pe_dfs(sx, &S, pe_leaf_emit, &em, NULL, P->m);
    free(em.buf);
}
/* bridge for pe_fill_sets: every bare candidate goes to PE_LISTFN */
static void pe_bridge_fn(void *u, const char *s, int len) { MosaicCtx *sx = (MosaicCtx *)u; PE_LISTFN(sx, s, len); }
static void pe_emit_plan(MosaicCtx *sx, const PePlan *P) {
    PeSt S; pe_st_init(sx, &S, P); PeEmit em = { pe_bridge_fn, sx, NULL, NULL, 0 };
    pe_dfs(sx, &S, pe_leaf_emit, &em, NULL, P->m);
    free(em.buf);
}
/* ---------------------------------------------------------------------------------------------------- bridge with the sets
 * A set written as  'pick N from POOL'  takes its elements from a pick: all the strings (without tails) that the pick produces, with its pools,
 * rules, separators and spellings. After that it is a set like the others (floating, optional, leet, ...; the functions of its header apply to its elements) and the
 * separators, the tails, the renders and a device treat it as always: the rules exist to build the piece, the rest is done as for any set. No cap on the elements. */
static void pe_collect(MosaicCtx *sx, const char *s, int len) { (void)len; if (!PE_COLL_OVF && exp_add(&PE_COLL, s) == -1) { PE_COLL_OVF = 1; STOP_INT = 1; } }
/* ---- the picks of a set kept in memory, collected on all the cores: the plans are cut into units (prefixes of items, as for the stream); the threads enumerate the units into private buffers
 * and the calling thread adds them to PE_COLL strictly in unit order, so the set comes out exactly as from one serial walk (same elements, same order) whatever the number of threads. */
typedef struct { char **v; unsigned *h; long n, cap; volatile int done; } PeUBuf;
typedef struct { MosaicCtx *sx; PeUBuf *ub; long nu, window; volatile long next, merged; volatile int stop; } PePar;
static void pe_ubuf_fn(void *u, const char *s, int len) {                         /* the worker allocates the string: the merge only hands the pointer over */
    PeUBuf *b = (PeUBuf *)u;
    if (b->n == b->cap) {
        long nc = b->cap ? b->cap * 2 : 256; char **nv = (char **)xrealloc(b->v, sizeof(char *) * (size_t)nc); unsigned *nh = nv ? (unsigned *)xrealloc(b->h, sizeof(unsigned) * (size_t)nc) : NULL;
        if (!nv || !nh) oom();
        b->v = nv; b->h = nh; b->cap = nc;
    }
    char *c = (char *)xmalloc((size_t)len + 1);
    memcpy(c, s, (size_t)len + 1); b->v[b->n] = c; b->h[b->n++] = exp_hash(s);
}
static int pe_par_one(PePar *X) {                                                  /* runs the next unit not yet taken: 0 = there was none */
    long u = __atomic_fetch_add(&X->next, 1, __ATOMIC_RELAXED);
    if (u >= X->nu) return 0;
    if (!X->stop) pe_run_unit(X->sx, pe_ubuf_fn, &X->ub[u], (const int *)&X->stop, u);
    __atomic_store_n(&X->ub[u].done, 1, __ATOMIC_RELEASE);
    return 1;
}
static void *pe_par_worker(void *a) {                                              /* at most 'window' units ahead of the merge: the finished buffers do not pile up in memory */
    PePar *X = (PePar *)a; MOSAIC_CUR(X->sx);                                       /* it ends when every unit is taken: 'next' goes on past the end (the merging thread asks for units while it waits) */
    for (long n; (n = __atomic_load_n(&X->next, __ATOMIC_RELAXED)) < X->nu; )
        if (X->stop || n - __atomic_load_n(&X->merged, __ATOMIC_ACQUIRE) <= X->window) pe_par_one(X); else sys_sleep_ms(1);
    return NULL;
}
static void pe_collect_plans(MosaicCtx *sx, PePlan **sub, int ns, long double est) {
    int nth = THREADS > 0 ? THREADS : sys_ncpu(); if (nth > 64) nth = 64;
    if (nth < 2 || est < 2e5L || ns == 0) { for (int p = 0; p < ns && !PE_COLL_OVF; p++) pe_emit_plan(sx, sub[p]); return; }      /* small: one walk */
    PePlan **sp = PE_PLANS; int snp = PE_NP; PeUnit *su = PE_UNITS; long snu = PE_NU;
    PE_PLANS = sub; PE_NP = ns; pe_build_units(sx);
    PePar X; memset(&X, 0, sizeof X); X.sx = sx; X.nu = PE_NU; X.window = 4L * nth + 8; X.ub = (PeUBuf *)xcalloc((size_t)X.nu + 1, sizeof(PeUBuf));

    SysThread th[64]; int nt = 0;
    for (int t = 0; t < nth - 1; t++) if (!sys_thread_create(&th[nt], pe_par_worker, &X)) nt++;
    for (long m = 0; m < X.nu; ) {                                                  /* merge unit m as soon as it is ready; meanwhile this thread works on units too */
        if (!__atomic_load_n(&X.ub[m].done, __ATOMIC_ACQUIRE)) { if (!pe_par_one(&X)) sys_sleep_ms(1); continue; }
        PeUBuf *b = &X.ub[m];
        for (long k = 0; k < b->n; k++) {
            int r = PE_COLL_OVF ? 0 : exp_add_x(&PE_COLL, b->v[k], b->h[k], PE_COLL.arena ? NULL : b->v[k]);
            if (r == -1) { PE_COLL_OVF = 1; X.stop = 1; }
            if (r != 1 || PE_COLL.arena) free(b->v[k]);                             /* a duplicate (or past the limit): not kept */
        }
        if (STOP | STOP_INT) X.stop = 1;
        free(b->v); free(b->h); b->v = NULL; b->h = NULL; m++;
        __atomic_store_n(&X.merged, m, __ATOMIC_RELEASE);
    }
    for (int t = 0; t < nt; t++) sys_thread_join(&th[t]);
    free(X.ub); free(PE_UNITS);
    PE_PLANS = sp; PE_NP = snp; PE_UNITS = su; PE_NU = snu;
}
/* the picks a set takes its elements from (PICK_NAME[i]: one name, or the names of several picks joined by \x1f for a union of picks): their indexes in pk[0..n), or -2 (message) */
static int pe_set_picks(MosaicCtx *sx, int i, int *pk) {
    int n = 0;
    for (const char *p = PICK_NAME[i]; p; ) {
        const char *nx = strchr(p, '\x1f'); size_t l = nx ? (size_t)(nx - p) : strlen(p); int e = -1;
        for (int k = 0; k < PE_NPICKS && e < 0; k++) if (strlen(PE_PICKS[k].name) == l && !memcmp(PE_PICKS[k].name, p, l)) e = k;
        if (e < 0) { mosaic_msg(sx, "sets: '%s': pick '%.*s' not found\n", SETNAME[i], (int)l, p); return -2; }
        if (n < PE_MAXPICKS) pk[n++] = e;
        p = nx ? nx + 1 : NULL;
    }
    return n;
}
/* the plans of the picks of set i, in the order of its picks (each plan once): their number; *est = their candidates, *guess = 1 if one of them is only a guess */
static int pe_set_plans(MosaicCtx *sx, int i, PePlan **sub, long double *est, int *guess) {
    int pk[PE_MAXPICKS], np = pe_set_picks(sx, i, pk), ns = 0; *est = 0; *guess = 0;
    for (int k = 0; k < np; k++) for (int p = 0; p < PE_NP; p++) if (PE_PLANS[p]->ext == pk[k]) {
        int dup = 0; for (int q = 0; q < ns; q++) if (sub[q] == PE_PLANS[p]) dup = 1;
        if (dup) continue;
        sub[ns++] = PE_PLANS[p]; *est += PE_PLANS[p]->est; if (PE_PLANS[p]->est_bad) *guess = 1;
    }
    return ns;
}
/* the fraction of the strings (a sample spread over the units, taken before the where lines on the whole string) that pass those lines; 1 if no pick of the plans has any */
typedef struct { int n, pass, unit_n, stop; } PeWhereSamp;
static void pe_where_samp_fn(void *u, const char *s, int len) { (void)s; PeWhereSamp *w = (PeWhereSamp *)u; w->n++; w->pass += len >= 0; if (++w->unit_n >= 25) w->stop = 1; }
static int pe_unit_text(MosaicCtx *sx, long u) { const PePick *E = &PE_PICKS[PE_PLANS[PE_UNITS[u].plan]->ext]; return E->tset >= 0 || E->whole; }
static double pe_where_fraction(MosaicCtx *sx) {
    int any = 0; for (long u = 0; u < PE_NU && !any; u++) any = pe_unit_text(sx, u);
    if (!any) return 1.0;
    long step = PE_NU > 40 ? PE_NU / 40 : 1; int n = 0, pass = 0; sx->pe_notext = 1;
    for (long u = 0; u < PE_NU && n < 1000; u += step) {
        if (!pe_unit_text(sx, u)) { n += 25; pass += 25; continue; }                       /* (units of a pick without those conditions: all pass) */
        PeWhereSamp w = { 0, 0, 0, 0 }; pe_run_unit(sx, pe_where_samp_fn, &w, &w.stop, u); n += w.n; pass += w.pass;
    }
    sx->pe_notext = 0;
    if (n <= 0 || pass >= n) return 1.0;
    return ((double)pass + 0.5) / ((double)n + 1.0);                  /* never exactly 0: a sample that finds none says "rare", not "none" */
}
static int pe_fill_sets(MosaicCtx *sx) {                                      /* (the sets that take their elements from a pick and are pieces or named in a condition) */
    int any = 0; PE_MADE = 1; for (int i = 0; i < NSETS; i++) if (PICK_NAME[i] && (!OFF[i] || cite_by(sx, i, NULL, 0))) any = 1;
    if (!any) return 0;
    memset(PE_WANT, 0, sizeof PE_WANT); PE_WANT_ALL = 0;
    for (int i = 0; i < NSETS; i++) if (PICK_NAME[i] && (!OFF[i] || cite_by(sx, i, NULL, 0))) {
        int pk[PE_MAXPICKS], np = pe_set_picks(sx, i, pk); if (np < 0) return -2;
        for (int k = 0; k < np; k++) PE_WANT[pk[k]] = 1;
    }
    if (pe_build_plans(sx) != 0) return -2;
    /* how many candidates each pick-set produces: if they do not fit in memory (or the saved state says so) the set is NOT materialized: the units of its plans are the pieces of the stream */
    pe_count(sx);                                                                          /* fills P->est of each plan (exact if small, otherwise estimated) */
    PePlan **sub = (PePlan **)xmalloc(sizeof(PePlan *) * (size_t)(PE_NP + 1));
    int stream_i = -1;
    for (int i = 0; i < NSETS; i++) if (PICK_NAME[i] && (!OFF[i] || cite_by(sx, i, NULL, 0))) {
        long double cnt; int guess; pe_set_plans(sx, i, sub, &cnt, &guess);
        long double limit = pe_ram_limit(sx);
        int want = PLAN_FORCE == PLAN_LAZY_SET ? PLAN_FORCE_SET == i : (PLAN_FORCE == PLAN_ALL_RAM ? 0 : (cnt > limit || guess));      /* a count that is only a guess is no reason to collect: the walk could be endless */
        int elig = !STREAM_ACTIVE && stream_i < 0 && !OFF[i] && !ISFLOATING[i] && UNION_GROUP[i] < 0 && !COMPOSITE[i] && NEL[i] == 0;
        if (want && elig) { stream_i = i; continue; }
        if (want && (cnt > 1e7L || guess)) {
            char how[64]; if (guess) snprintf(how, sizeof how, "a number of strings that could not be estimated"); else snprintf(how, sizeof how, "about %.3g strings", (double)cnt);
            mosaic_msg(sx, "WARNING: the picks of set '%s' produce %s and the set cannot be generated on the fly (%s):\n  they are kept in memory\n", set_lbl(sx, i), how,
                    STREAM_ACTIVE || stream_i >= 0 ? "another set is already streamed" : (ISFLOATING[i] ? "it is floating" : (UNION_GROUP[i] >= 0 ? "it is a part of a union read part after part" : (COMPOSITE[i] ? "it is a composite" : "it has elements listed in the file"))));
        }
    }
    for (int i = 0; i < NSETS; i++) if (PICK_NAME[i] && (!OFF[i] || cite_by(sx, i, NULL, 0)) && i != stream_i) {
        memset(&PE_COLL, 0, sizeof PE_COLL); exp_reset(&PE_COLL);  /* the tables start small and grow: no cap on the elements */
        for (int k = 0; k < NEL[i]; k++) exp_add(&PE_COLL, SET[i][k]);           /* the elements written by hand in the set stay (union) */
        PE_COLL_OVF = 0; PE_LISTFN = pe_collect;
        { long double est; int guess; int ns = pe_set_plans(sx, i, sub, &est, &guess); pe_collect_plans(sx, sub, ns, est); }
        PE_LISTFN = NULL; int ovf = PE_COLL_OVF; PE_COLL_OVF = 0; if (ovf) STOP_INT = 0;
        set_clear(sx, i); set_reserve(sx, i, PE_COLL.n);
        for (int x = 0; x < PE_COLL.n; x++) set_push(sx, i, PE_COLL.v[x]);
        free(PE_COLL.v); free(PE_COLL.hs); memset(&PE_COLL, 0, sizeof PE_COLL);       /* the strings belong to the set now; the tables are gone (mosaic_release must not free them again) */
        if (NEL[i] == 0) mosaic_msg(sx, "WARNING: the picks of set '%s' produce no strings: the set stays empty\n", set_lbl(sx, i));
        PE_BRIDGED = 1;
    }
    if (stream_i >= 0) {                                                                  /* the streaming set: the units of the plans of its picks (in the order of the plans) */
        int pk[PE_MAXPICKS], np = pe_set_picks(sx, stream_i, pk), k = 0;
        for (int p = 0; p < PE_NP; p++) { int keep = 0; for (int q = 0; q < np; q++) if (PE_PLANS[p]->ext == pk[q]) keep = 1; if (keep) PE_PLANS[k++] = PE_PLANS[p]; }
        PE_NP = k; int i = stream_i;
        long double cnt = pe_count_summary(sx); pe_build_units(sx);
        { double fr = pe_where_fraction(sx); PE_WHERE_EST = 0; if (fr < 1.0) { cnt *= fr; PE_WHERE_EST = 1; } }       /* the where lines on the whole string are not in the count: scale it by the fraction of a sample that passes them */
        if (cnt < 1) cnt = 1;
        stream_single(sx, i, SRC_PICKS, 1); PE_STREAM_EST = cnt;
        fx_resolve_change(sx, i);
    }
    free(sub); PE_WANT_ALL = 1;
    return 0;
}
