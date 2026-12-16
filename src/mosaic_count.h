/* mosaic_count.h - how many candidates the sets file gives: the count of mosaic_compose_* in closed form (no enumeration), exact for the sets in memory.
 *
 * The slots of the backbone are OPTIONAL (they admit the empty element) or REQUIRED (always one element). e_j = the elementary symmetric sums of the sizes of the OPTIONAL slots
 * only (how many selections have exactly j non-empty pieces among them). The required slots always add P pieces and a factor mprod (the product of their sizes). f(k) = the ways
 * to place the floating sets among k = P + j pieces (each one skipped, or one of its elements at every position). Candidates per (direction, separator) =
 * sum over j of mprod * e_j * f(P + j); 'empty' = the all-empty one (0 pieces).
 * DEDUPLICATION: a candidate of 0 or 1 piece is the same for every separator and every direction (no separator appears, the order does not matter), so it is tried once:
 * 'one' = the candidates of exactly one piece. Total = tails * [ directions * separators * (per_dirsep - empty - one) + one + empty ]; with one direction and one separator it
 * gives back per_dirsep. With the 'sep ... at' lines of the candidate the separators (the cells of the composer) depend on the number of pieces: the candidates of each number of
 * pieces k are counted (the floating sets placed as one more variable of the polynomials) and multiplied by the cells that give a candidate of k pieces. The empty text written in a set is an element (RL15),
 * and a candidate that is the empty text is a candidate like the others (B4b-5), also the all-empty one: it is tried once, as one of a piece.
 * A streamed set is counted as a single line, times its lines and the mean number of variants per line; an optional one adds the candidates without it. */

/* what a count looks at: the streamed set counts as an empty slot when nostream is 1 (the candidates in which the file is absent) */
#define CN_NEL(i) ((nostream && (i) == STREAMSET) ? 0 : NEL[i])
#define CN_REQ(i) ((nostream && (i) == STREAMSET) ? 0 : REQUIRED[i])
/* W[j][k] = the ways to place the floating sets from j on among k pieces: each one skipped (if optional) or one of its elements in one of the k + 1 gaps. Filled from the last
 * set back (W[NFLOATING][k] = 1); the rows are w wide, row j is asked up to k = kmax + j. The device takes its table from here too (mosaic_device_prepare) */
static long double *cn_floating_table(MosaicCtx *sx, int nostream, int kmax, int *width) {
    int nf = NFLOATING, w = kmax + nf + 2; *width = w;
    long double *W = (long double *)xcalloc((size_t)(nf + 1) * (size_t)w, sizeof(long double));
    for (int k = 0; k < w; k++) W[(size_t)nf * w + k] = 1.0L;
    for (int j = nf - 1; j >= 0; j--) {
        long double N = CN_NEL(FLOATING[j]); int req = CN_REQ(FLOATING[j]);                       /* a required one: no skip, it must always be there */
        for (int k = 0; k + 1 < w; k++) W[(size_t)j * w + k] = (req ? 0.0L : W[(size_t)(j + 1) * w + k]) + N * (k + 1) * W[(size_t)(j + 1) * w + k + 1];
    }
    return W;
}
/* the cells of the composer that give a candidate of k pieces */
static int cn_cells(MosaicCtx *sx, int k) {
    const MosaicCompPlan *P = &sx->cplan; int n = 0;
    for (int c = 0; c < P->nsep; c++) n += !P->cat || P->cmask[(size_t)c * (size_t)(P->np + 1) + (size_t)k] != CM_SKIP;
    return n;
}
static long double cn_base(MosaicCtx *sx, int nostream) {
    const MosaicCompPlan *P_ = &sx->cplan;
    long double *e = (long double *)xcalloc((size_t)MBK + 2, sizeof(long double)); e[0] = 1;
    long double mprod = 1.0L; int P = 0, top = 0;
    for (int t = 0; t < MBK; t++) {
        int si = BACKBONE[t];
        if (CN_REQ(si)) { mprod *= (long double)CN_NEL(si); P++; }                                  /* required: always one element */
        else { long double s = CN_NEL(si); top++; for (int k = top; k >= 1; k--) e[k] += e[k - 1] * s; }
    }
    long double per_dirsep = 0; int w; long double *W = cn_floating_table(sx, nostream, P + top, &w);
    for (int j = 0; j <= top; j++) per_dirsep += mprod * e[j] * W[P + j];
    free(W);
    /* the floating sets: how many are required, the sum of their sizes, the size of the only required one (if there is just one) */
    int mand_j = 0; long double sum_floating = 0, mand_floating_size = 0;
    for (int j = 0; j < NFLOATING; j++) { long double n = CN_NEL(FLOATING[j]); sum_floating += n; if (CN_REQ(FLOATING[j])) { mand_j++; mand_floating_size = n; } }
    long double all_skip = (mand_j == 0) ? 1.0L : 0.0L;                                             /* can all the floating sets be skipped? */
    long double place_one = (mand_j == 0) ? sum_floating : (mand_j == 1 ? mand_floating_size : 0.0L);   /* the ways to place exactly one floating set (on 0 pieces) */
    long double empty = (P == 0) ? all_skip : 0.0L;                                                 /* the all-empty one (0 pieces): it exists only without required slots */
    /* the candidates of EXACTLY one piece (the separator and the direction do not matter: they are tried only once) */
    long double one;
    if (P >= 2) one = 0.0L;
    else if (P == 1) one = mprod * all_skip;                                                        /* the only required one, no optional ones nor floating sets */
    else one = e[1] * all_skip + place_one;                                                         /* P == 0: (1 optional, no floating) or (no optional, 1 floating) */
    /* the candidates with two or more pieces are multiplied by the directions and the separators; those with fewer, just once */
    long double multi = P_->cat ? 0 : (per_dirsep - empty - one) * cn_cells(sx, 2);
    if (P_->cat) {                                                                                  /* the candidates of each number of pieces: V(j, k, f) = the ways to place the floating sets from j
                                                                                                       on k pieces adding f of them */
        int nf = NFLOATING, wk = P + top + nf + 2, wf = nf + 1; long double *V = (long double *)xcalloc((size_t)(nf + 1) * (size_t)wk * (size_t)wf, sizeof(long double));
#define CN_V(j, k, f) V[((size_t)(j) * (size_t)wk + (size_t)(k)) * (size_t)wf + (size_t)(f)]
        for (int k = 0; k < wk; k++) CN_V(nf, k, 0) = 1;
        for (int j = nf - 1; j >= 0; j--) for (int k = 0; k + 1 < wk; k++) for (int f = 0; f <= nf; f++)
            CN_V(j, k, f) = (CN_REQ(FLOATING[j]) ? 0 : CN_V(j + 1, k, f)) + (f ? (long double)CN_NEL(FLOATING[j]) * (k + 1) * CN_V(j + 1, k + 1, f - 1) : 0);
        for (int j = 0; j <= top; j++) for (int f = 0; f <= nf; f++) if (P + j + f >= 2 && P + j + f <= P_->np) multi += mprod * e[j] * CN_V(0, P + j, f) * cn_cells(sx, P + j + f);
#undef CN_V
        free(V);
    }
    free(e);
    return ((long double)P_->ndir * multi + one + empty) * (long double)NTAILS;
}
#undef CN_NEL
#undef CN_REQ
long double mosaic_count_candidates(MosaicCtx *sx) { MOSAIC_CUR(sx);
    long double tot = cn_base(sx, 0);
    if (STREAMSET >= 0) {
        long double lines = STREAM_GEN == SRC_PICKS ? PE_STREAM_EST : (long double)STREAM_LINES;           /* streaming: per single line x lines (x the mean variants if the set has functions) */
        tot *= lines * STREAM_VARMEAN;
        if (STREAM_OPT) tot += cn_base(sx, 1);
    }
    return tot;
}
