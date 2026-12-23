/* mosaic_compose.h - the candidates assembled from the sets: the backbone in every direction, the floating sets in every position, the separators, the tails,
 * the length window and the conditions of the candidate (its certain bounds cut the prefixes while they are composed). The host receives each final candidate (cand) or the
 * number of candidates left out by the window or the filters (skip), and tries it in its renders. Units of work: (direction, separator, prefix of the backbone, or of the
 * floating sets when there is no backbone) for the sets in memory, the chunks of the stream for a streamed set, whose pieces are walked CM_LINES at a time, as the elements of a set in memory.
 * Included by stringmosaic.c, the module. */

typedef struct { const char **p; int *l; int n; } CmParts;                 /* the pieces of a candidate (l: their lengths) */
#define CM_LINES 64                                                          /* the pieces of the streamed set walked together: with that set last, only the end of the candidate changes from one to the next */
struct MosaicComposer {
    MosaicCtx *sx; MosaicCandFn cand; MosaicSkipFn skip; MosaicPrefixFn hook; void *user; int flags;
    int first_cell, own;                                                    /* own: the set the pieces of the stream come from */
    const char *sv[CM_LINES]; int sl[CM_LINES], sn; char *sb; size_t sbn, sbcap; MosaicStream *st;   /* the pieces of the streamed set being walked (none: the candidates without it), their lengths and copies; the cursor of the stream */
    char *jb, *jb2; size_t jbcap, jb2cap;
    volatile int stop;                                                     /* mosaic_composer_stop: the walk of this composer ends */
    int rt, r0, r1;                                                        /* a unit cut into pieces: the slot rt (the backbone, then the floating sets) walks only its elements r0..r1-1 (-1: every slot all of them) */
    const char **cv; int early;                                             /* the conditions of the candidate on pieces: cv[2 + set] = the piece the set gave to the candidate being composed (NULL cv: no such condition, or no filter at all); early: the conditions are checked as soon as their pieces are chosen (otherwise on the finished candidate) */
    const CmParts *ex_parts; const char *ex_el; int ex_pos, ex_tail, ex_dir, ex_sep;   /* what the candidate being handed out is made of (mosaic_explain): the pieces, one more piece at ex_pos, the tail, the direction, the separator */
    ExpCtx *fx;                                                             /* the variants of a candidate through the functions of the candidate (sx->cfn) */
    int64_t vgain;                                                         /* the variants of the functions of the candidate minus the candidates they came from (the estimate of the count wants the candidates) */
    int pon, *po; CombArr pa; long long smv[(CM_LINES + 2) * WB_MAX];                       /* the bounds of the candidate on the prefixes (pon: on in this cell): the tables of the cell, the byte where each prefix ends (-1: not as the like starts), the measures of the streamed pieces, then their least and their most */
};

#define CM_UNIT_TARGET 3000                                                 /* no fewer than this many prefixes per direction */
#define CM_UNIT_MAXPREF 60000                                               /* but no more, to avoid inflating the units */
#define CM_UNIT_MIN 64                                                      /* fewer prefixes than this (a big set first): each unit is cut into pieces of the next slot, */
#define CM_UNIT_PIECE 2048                                                  /* of at least this many elements, so that a unit still has thousands of candidates */
/* the bounds of the where lines of the candidate that a prefix of the candidate can already break, as for a cross followed by where (CombPrune): len, bytes, count(SET), and the start
 * of a like only when the pieces come in the order of the walk (no floating set, no 'sep ... at') */
static CombPrune *cm_prune_new(MosaicCtx *sx) {
    const MosaicCompPlan *P = &sx->cplan; CombPrune *pr = (CombPrune *)xcalloc(1, sizeof *pr); int utf8 = 1, np = MBK + NFLOATING;
    for (int i = 0; i < np && P->nonascii; i++) { int si = P->dir[0][i]; for (int e = 0; e < NEL[si] && utf8 && si != STREAMSET; e++) utf8 = hc_utf8_ok(SET[si][e]); }
    for (int s = 0; s < NSEPS + sx->naat && utf8; s++) utf8 = hc_utf8_ok(s < NSEPS ? SEPS[s] : sx->aat[s - NSEPS]);
    for (int c = 0; c < NTAILS && utf8; c++) utf8 = hc_utf8_ok(TAILS[c]);
    if (comb_prune_bounds(pr, (const XN *)((const StepFns *)sx->filt_x)->wx, utf8, NULL) && (NFLOATING || P->cat)) pr->w.prelen = 0;
    if (!pr->nb && !pr->w.prelen) { free(pr); return NULL; }
    pr->nsets = NSETS; pr->mv = (long long **)xcalloc((size_t)NSETS + 1, sizeof(long long *));
    for (int i = 0; i < np; i++) { int si = P->dir[0][i]; if (si != STREAMSET) comb_prune_set(sx, pr, si); }
    for (int k = 0; k < pr->nb; k++) {                                      /* the end of every candidate: one of the tails */
        long long *lo = &pr->end[k], *hi = &pr->end[WB_MAX + k]; *lo = NTAILS ? LLONG_MAX : 0;
        for (int c = 0; c < NTAILS; c++) { long long v = comb_pr_text(pr, k, TAILS[c]); if (v < *lo) *lo = v; if (v > *hi) *hi = v; }
    }
    return pr;
}
/* the ways to place the floating sets j..k-1 around n pieces, each one absent (if optional) or an element at a position */
static long long cm_placed(MosaicCtx *sx, int j, int k, int n) {
    if (j == k) return 1;
    int si = FLOATING[j]; return (REQUIRED[si] ? 0 : cm_placed(sx, j + 1, k, n)) + (NEL[si] ? (long long)NEL[si] * (n + 1) * cm_placed(sx, j + 1, k, n + 1) : 0);
}
/* the plan of the assembly: directions, separators, lengths of the elements, tails, units; after the stream is prepared (it is idempotent). The same for a cross in memory
 * (comb_compose: the plan of the candidate is the cross's while it is built; pieces: the lengths of its pieces only, not of every set in memory) */
static void cm_plan(MosaicCtx *sx, int pieces) {
    MosaicCompPlan *P = &sx->cplan;
    P->ndir = ASM_DIR == 2 ? 2 : 1; if (MBK <= 1) P->ndir = 1;   /* one set in the backbone: the reverse order is the same */
    P->nsep = NSEPS; P->seps = (const char *const *)SEPS; P->np = MBK + NFLOATING;
    free(P->cseps); free(P->cat); free(P->cmask); P->cseps = P->cat = NULL; P->cmask = NULL;
    if (sx->nacut || sx->nosep) {                                           /* the 'sep ... at' lines of the candidate: a cell for each layout, plain separator and separator of 'at' */
        int ns = NSEPS, na = sx->naat ? sx->naat : 1, np = P->np; P->nsep = (sx->nacut ? sx->nacut : 1) * ns * na;     /* (sep {}: one layout, no joint) */
        P->cseps = (const char **)xmalloc(sizeof(char *) * (size_t)P->nsep); P->cat = (const char **)xmalloc(sizeof(char *) * (size_t)P->nsep);
        P->cmask = (uint64_t *)xmalloc(sizeof(uint64_t) * (size_t)P->nsep * (size_t)(np + 1));
        for (int n = 0; n <= np; n++) {                                     /* the joints of 'at' of each cell in a candidate of n pieces (the rule of the picks: sep_layouts), CM_SKIP: none of its candidates */
            unsigned __int128 lay[64], full = n < 128 ? ((unsigned __int128)1 << n) - 2 : 0; int nl = sep_layouts((XN *const *)sx->acut, sx->nacut, FXW_D, n, lay, 64);
            for (int c = 0, l, s, a; c < P->nsep; c++) {
                l = c / (ns * na); s = c / na % ns; a = c % na; P->cseps[c] = SEPS[s]; P->cat[c] = sx->naat ? sx->aat[a] : "";
                P->cmask[(size_t)c * (size_t)(np + 1) + (size_t)n] = l >= nl || (!lay[l] && a) || (n > 1 && lay[l] == full && s) || (sx->nosep && n > 1 && lay[l] != full) ? CM_SKIP : (uint64_t)lay[l];
            }
        }
        P->seps = P->cseps;
    }
    free(P->seplen); P->seplen = (int *)xcalloc((size_t)P->nsep + 1, sizeof(int));
    for (int s = 0; s < P->nsep; s++) P->seplen[s] = (int)strlen(P->seps[s]);
    P->lfilt = LMIN > 0 || LMAX > 0;
    for (int d = 0; d < 2; d++) { free(P->dir[d]); P->dir[d] = (int *)xcalloc((size_t)P->np + 1, sizeof(int)); }
    for (int t = 0; t < P->np; t++) { P->dir[0][t] = t < MBK ? BACKBONE[t] : FLOATING[t - MBK]; P->dir[1][t] = t < MBK ? BACKBONE[MBK - 1 - t] : FLOATING[t - MBK]; }
    if (P->elen) for (int i = 0; i < P->nelen; i++) free(P->elen[i]);
    free(P->elen); P->nelen = NSETS; P->elen = (int **)xcalloc((size_t)NSETS + 1, sizeof(int *));
    int nonascii = STREAMSET >= 0 && STREAM_NONASCII;
    for (int i = 0; i < NSETS; i++) {
        if (i == STREAMSET || !SET[i] || (pieces && !int_in(BACKBONE, MBK, i) && !int_in(FLOATING, NFLOATING, i))) continue;
        P->elen[i] = (int *)xmalloc(sizeof(int) * (size_t)(NEL[i] > 0 ? NEL[i] : 1));
        unsigned char or_all = 0;
        for (int k = 0; k < NEL[i]; k++) { const unsigned char *e = (const unsigned char *)SET[i][k], *q = e; for (; *q; q++) or_all |= *q; P->elen[i][k] = (int)(q - e); }
        if (or_all & 0x80) nonascii = 1;
    }
    for (int s = 0; s < NSEPS + sx->naat; s++) if (!ascii_only(s < NSEPS ? SEPS[s] : sx->aat[s - NSEPS])) nonascii = 1;
    free(P->taillen); P->taillen = (int *)xcalloc((size_t)NTAILS + 1, sizeof(int)); P->maxtaillen = 0;
    for (int c = 0; c < NTAILS; c++) {
        P->taillen[c] = (int)strlen(TAILS[c]); if (P->taillen[c] > P->maxtaillen) P->maxtaillen = P->taillen[c];
        if (!ascii_only(TAILS[c])) nonascii = 1;
    }
    P->nonascii = nonascii; P->lwin = P->lfilt && nonascii;               /* the window counts the characters when some text is not ASCII */
    P->nunits = 0;
    if (STREAMSET >= 0) P->nunits = STREAM_NCH + STREAM_OPT;                /* one unit per chunk of the stream, plus the one without it if it is optional */
    else for (int d = 0; d < P->ndir; d++) {                                /* a unit = (direction, separator, prefix of the first pk slots: each slot empty or one element; a piece of the next slot). Without a backbone the slots are the floating sets, */
        const int *B = P->dir[d]; int k = 0, m = MBK ? MBK : NFLOATING; long long pref = 1;   /* each element at every position (cm_placed) (64 bits, and the units stay below 2^31: long has 32 bits on Windows; the same units on every system) */
        while (k < m && pref < CM_UNIT_TARGET) {
            long long nx = MBK ? pref * (NEL[B[k]] + !REQUIRED[B[k]]) : cm_placed(sx, 0, k + 1, 0);
            if (nx > CM_UNIT_MAXPREF || nx * P->nsep * P->ndir > INT_MAX) break;
            pref = nx; k++;
        }
        long long want = k < m && pref < CM_UNIT_MIN ? CM_UNIT_TARGET / (pref * P->nsep) : 0, n = want > 1 ? NEL[B[k]] : 0, ch = n ? (n + want - 1) / want : 0;   /* few prefixes before a big slot: the units walk it in pieces */
        if (ch < CM_UNIT_PIECE) ch = CM_UNIT_PIECE;
        P->nch[d] = n > ch ? (int)((n + ch - 1) / ch) : 1; P->ch[d] = P->nch[d] > 1 ? (int)ch : 0;
        P->pk[d] = k; P->ubase[d] = P->nunits; P->nunits += (long)pref * P->nsep * P->nch[d];
    }
    free(P->fw); P->fw = NULL; P->fww = 0; P->npc = sx->nfpc;
    for (int c = 0; c < sx->nfpc; c++) {                                    /* the conditions on pieces: when each one can be checked (after which slot of the backbone in each direction, after which floating set), or only on the finished candidate (it names the separator or the tail) */
        FiltPc *f = &sx->fpc[c]; f->late = P->cat != NULL || f->whole; f->fstage = f->stage[0] = f->stage[1] = 0;
        for (int q = 0; q < f->nsets; q++) {
            int i = f->sets[q] - 2, found = 0;                              /* (a column: filt_colspec; sep and tail are no set) */
            for (int j = 0; j < NFLOATING; j++) if (FLOATING[j] == i) { found = 1; if (j + 1 > f->fstage) f->fstage = j + 1; }
            for (int d = 0; d < 2; d++) for (int t = 0; t < MBK; t++) if (P->dir[d][t] == i) { found = 1; if (t + 1 > f->stage[d]) f->stage[d] = t + 1; }
            if (!found) f->late = 1;
        }
    }
    comb_prune_done(P->pr); P->pr = sx->filt_x && !sx->cfn ? cm_prune_new(sx) : NULL;
    free(P->nok); P->nok = sx->filt_n ? (unsigned char *)xmalloc((size_t)P->np + 1) : NULL;       /* the conditions of the candidate on n, for every number of pieces */
    for (int n = 0; P->nok && n <= P->np; n++) P->nok[n] = (unsigned char)comb_nok(sx, (const XN *)sx->filt_n, n);
    if (sx->nfpc || P->pr || P->nok) P->fw = cn_floating_table(sx, 0, MBK + NFLOATING + 2, &P->fww);   /* row j: the ways to place the floating sets from j on (what an early check or a cut prefix leaves out) */
}
static void cm_plan_free(MosaicCompPlan *P) {
    free(P->dir[0]); free(P->dir[1]); free(P->seplen); free(P->taillen); free(P->fw); free(P->nok); free(P->cseps); free(P->cat); free(P->cmask); comb_prune_done(P->pr);
    if (P->elen) for (int i = 0; i < P->nelen; i++) free(P->elen[i]);
    free(P->elen); memset(P, 0, sizeof *P);
}
static int cm_prepare(MosaicCtx *sx) { cm_plan(sx, 0); mosaic_view_fill(sx); return 0; }
int mosaic_prepare(MosaicCtx *sx, int quiet) { MOSAIC_CUR(sx);
    if (STREAMSET >= 0 && stream_prepare(sx, quiet)) return -2;               /* a set that is not in memory: counted and cut into units first */
    return cm_prepare(sx);
}
static void cm_skip_none(void *user, uint64_t n) { (void)user; (void)n; }       /* the host does not count the candidates left out (skip = NULL) */
#define CM_SKIP_PRUNED(k, n) do { if ((k)->skip != cm_skip_none) (k)->skip((k)->user, (n)); } while (0)   /* (counted only for a host that counts them) */
MosaicComposer *mosaic_composer_new(MosaicCtx *sx, MosaicCandFn cand, MosaicSkipFn skip, void *user, int flags) { MOSAIC_CUR(sx);
    MosaicComposer *k = (MosaicComposer *)own_calloc(sizeof *k); k->sx = sx; k->cand = cand; k->skip = skip ? skip : cm_skip_none; k->user = user; k->flags = flags; k->own = -1; k->rt = -1;
    if (sx->nfpc && !(flags & MOSAIC_C_NOFILTER)) { k->cv = (const char **)own_calloc(((size_t)NSETS + 2) * sizeof(char *)); k->early = !(flags & MOSAIC_C_LATEPIECES) && !sx->cplan.cat; }
    else if (sx->cfn && steps_wcol(STEPS[sx->cfn - 1])) k->cv = (const char **)own_calloc(((size_t)NSETS + 2) * sizeof(char *));      /* (a where among its functions reads them) */
    if (sx->cplan.pr) k->po = (int *)own_calloc(((size_t)MBK + NFLOATING + 2) * sizeof(int));
    return k;
}
void mosaic_composer_free(MosaicComposer *k) {
    if (!k) return;
    MOSAIC_CUR(k->sx); own_free(k->jb); own_free(k->jb2); own_free(k->sb); mosaic_stream_close(k->st); own_free(k->cv); own_free(k->po); comb_arr_free(&k->pa); exp_ctx_free(k->fx); own_free(k);
}
void mosaic_composer_hook(MosaicComposer *k, MosaicPrefixFn hook) { k->hook = hook; }
void mosaic_composer_stop(MosaicComposer *k) { if (k) k->stop = 1; }

/* ---- the last steps: window and the conditions of the candidate, then the host ---- */
/* the length of a candidate in characters, as 'len' counts them everywhere else (u8_clen: a byte that is not UTF-8 is one character) */
static int cm_chars(const char *s, int len) { int n = 0; for (int i = 0; i < len; n++) i += u8_clen((const unsigned char *)s + i, len - i); return n; }
/* ---- the conditions of the candidate on pieces: the conditions that name sets (see LANGUAGE.md § 7.2). cv[set] is the piece of that set in the candidate being composed (the empty text for an optional set that is absent) ---- */
#define CM_PIECES(k) __builtin_expect((k)->cv != NULL, 0)                   /* the conditions on pieces are rare: the path without them stays as short as it was */
#define CM_CV(si, v) do { if (CM_PIECES(k)) k->cv[2 + (si)] = (v); } while (0)       /* (the columns of a walk: filt_colspec) */
static __attribute__((noinline)) int cm_peval(const MosaicComposer *k, const FiltPc *f, const char *s, int np) {     /* s, np: the finished candidate and its pieces ("" and 0 before it is) */
    MosaicCtx *sx = k->sx; SlotCtx z; memset(&z, 0, sizeof z); z.n = np; XEnv e = { FXW_D, 0, 0, 0, &z, &z, &z, s, k->cv };
    return pe_xobj((const XN *)f->x, &e) != 0;
}
/* the first two columns of the finished candidate: its separator (the plain one of its cell; none with fewer than two pieces) and its tail; returns the number of its pieces */
static __attribute__((noinline)) int cm_ends(const MosaicComposer *k) {
    const MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; int np = k->ex_parts->n + (k->ex_el != NULL);
    uint64_t am = P->cat && k->ex_sep >= 0 && np > 1 ? P->cmask[(size_t)k->ex_sep * (size_t)(P->np + 1) + (size_t)np] : 0;   /* the joints that take the separator of 'at' (all: no plain one) */
    k->cv[0] = np > 1 && k->ex_sep >= 0 && !(np < 64 && am == ((uint64_t)1 << np) - 2) ? P->seps[k->ex_sep] : ""; k->cv[1] = TAILS[k->ex_tail]; return np;
}
/* the conditions that still have to be checked on the finished candidate s: the late ones (they name the separator or the tail, or read the whole text or n too) or all of them if
 * the early check is off */
static __attribute__((noinline)) int cm_plate(const MosaicComposer *k, const char *s) {
    const MosaicCtx *sx = k->sx; int np = cm_ends(k);
    for (int c = 0; c < sx->nfpc; c++) { const FiltPc *f = &sx->fpc[c]; if ((f->late || !k->early) && !cm_peval(k, f, s, np)) return 0; }
    return 1;
}
/* what a failed check leaves out: the candidates that the walk would have composed from here (the pieces R chosen, the backbone from slot t0 and the floating sets from jo0 still
 * to choose), counted as mosaic_count_candidates counts them: with at least two pieces, or fewer if this is the first cell (separator and direction), times the tails */
static __attribute__((noinline, cold)) uint64_t cm_pruned(const MosaicComposer *k, int d, int t0, const CmParts *R, int jo0) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; const int *B = P->dir[d]; int n = R->n;
    long double e[MBK + 2], mprod = 1; int top = 0, np = 0;
    for (int i = 0; i < MBK + 2; i++) e[i] = 0;
    e[0] = 1;
    for (int t = t0; t < MBK; t++) {
        int si = B[t], lo = t == k->rt ? k->r0 : 0, hi = t == k->rt ? k->r1 : NEL[si], req = REQUIRED[si] || lo > 0;   /* a unit cut into pieces: the elements of its piece, the slot empty only with the first one */
        long double sz = hi - lo;
        if (si == STREAMSET) { if (!k->sn) continue; sz = k->sn; req = 1; }                          /* the streamed set: the pieces being walked */
        if (req) { mprod *= sz; np++; } else { top++; for (int j = top; j >= 1; j--) e[j] += e[j - 1] * sz; }
    }
    const long double *W = P->fw + (size_t)jo0 * (size_t)P->fww; long double all = 0, few = 0;     /* all the completions; few: those of fewer than two pieces, outside the first cell */
    int cut = k->rt == MBK + jo0;                                           /* a unit cut into pieces of a floating set: it is the first one still to place, with no backbone */
    for (int j = 0; j <= top; j++) all += mprod * e[j] * W[n + np + j];
    if (cut) all = (k->r0 || REQUIRED[FLOATING[jo0]] ? 0 : W[P->fww + n]) + (long double)(k->r1 - k->r0) * (n + 1) * W[P->fww + n + 1];
    if (n + np < 2 && !k->first_cell) {
        int mand = 0; long double sum = 0, msz = 0;
        for (int j = jo0; j < NFLOATING; j++) { int si = FLOATING[j], c = cut && j == jo0, sz = c ? k->r1 - k->r0 : NEL[si]; sum += sz; if (REQUIRED[si] || (c && k->r0)) { mand++; msz = sz; } }
        long double allopt = mand == 0 ? 1 : 0, one_floating = mand == 0 ? sum : (mand == 1 ? msz : 0);
        few = n + np == 0 ? allopt + one_floating + e[1] * allopt : mprod * allopt;
    }
    long double out = (all - few) * (long double)NTAILS;
    return out <= 0 ? 0 : (out >= 1.8e19L ? UINT64_MAX : (uint64_t)out);
}
/* the conditions of one phase (0: the backbone, 1: the floating sets) whose last piece is the slot / floating set number lo..hi (counted from 1): false (and the candidates below are counted
 * as left out) if one fails. t0, R, jo0: where the walk is (R: the pieces so far) */
static __attribute__((noinline)) int cm_pcheck(MosaicComposer *k, int phase, int lo, int hi, int t0, const CmParts *R, int jo0) {
    MosaicCtx *sx = k->sx; int d = k->ex_dir > 0 ? 1 : 0;
    for (int c = 0; c < sx->nfpc; c++) {
        const FiltPc *f = &sx->fpc[c]; if (f->late) continue;
        int st = phase ? f->fstage : (f->fstage ? 0 : f->stage[d]);
        if (st < lo || st > hi || st == 0) continue;
        if (!cm_peval(k, f, "", 0)) { CM_SKIP_PRUNED(k, cm_pruned(k, d, t0, R, jo0)); return 0; }
    }
    return 1;
}
/* n pieces placed, the backbone from slot t and the floating sets from jo still to place: can the number of pieces of a candidate still satisfy its conditions on n? */
#define CM_NOK(k) __builtin_expect((k)->sx->cplan.nok != NULL && !((k)->flags & MOSAIC_C_NOFILTER), 0)
static int cm_nok(const MosaicComposer *k, int t, int jo, int n) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; int lo = n, hi = n + MBK - t + NFLOATING - jo;
    for (int q = t; q < MBK; q++) lo += P->dir[k->ex_dir][q] == STREAMSET ? k->sn > 0 : REQUIRED[P->dir[k->ex_dir][q]];
    for (int j = jo; j < NFLOATING; j++) lo += REQUIRED[FLOATING[j]];
    for (int m = lo; m <= hi; m++) if (P->nok[m]) return 1;
    return 0;
}
/* ---- the bounds of the candidate on the prefixes (P->pr): a prefix that no candidate can make pass is left out with all its candidates (counted as left out) ---- */
#define CM_PRUNE(k) __builtin_expect((k)->pon, 0)
/* the tables of the cell (direction d, separator s): the slots in the order of the walk, the backbone then the floating sets, then the tails. Off for a walk that a host watches (hook)
 * and for streamed pieces that are not whole UTF-8 (len and count would not add up) */
static void cm_prune_cell(MosaicComposer *k, int d, int s) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; const CombPrune *pr = P->pr; int np = MBK + NFLOATING;
    k->pon = pr && !k->hook && !(k->flags & MOSAIC_C_NOFILTER);
    for (int e = 0; e < k->sn && k->pon && STREAM_NONASCII; e++) k->pon = hc_utf8_ok(k->sv[e]);
    if (!k->pon) return;
    int ps[np + 1]; unsigned char opt[np + 1]; long long *lo = k->smv + CM_LINES * WB_MAX, *hi = lo + WB_MAX;
    for (int i = 0; i < np; i++) { int si = P->dir[d][i]; ps[i] = si == STREAMSET ? -1 : si; opt[i] = si == STREAMSET ? !k->sn : !REQUIRED[si]; }
    for (int q = 0; q < pr->nb; q++) {
        lo[q] = k->sn ? LLONG_MAX : 0; hi[q] = 0;
        for (int e = 0; e < k->sn; e++) { long long v = k->smv[e * WB_MAX + q] = comb_pr_text(pr, q, k->sv[e]); if (v < lo[q]) lo[q] = v; if (v > hi[q]) hi[q] = v; }
    }
    comb_prune_arr(sx, pr, &k->pa, ps, lo, opt, np, P->seps[s], 0, P->cat ? P->cat[s] : NULL);
    k->po[0] = 0;
}
/* piece n + 1 (the element e of the set si): its measures after those of the first n pieces, and the byte where it ends (-1: the candidate no longer starts as the
 * like says) */
static void cm_prune_add(MosaicComposer *k, int n, int si, int e) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; const CombPrune *pr = P->pr; int nb = pr->nb, str = si == STREAMSET; long long *c = k->pa.cur + (size_t)n * nb;
    for (int q = 0; q < nb; q++) c[nb + q] = c[q] + (str ? k->smv[e * WB_MAX + q] : pr->mv[si][(size_t)e * nb + q]) + (n ? k->pa.sepv[q] : 0);
    const char *s = str ? k->sv[e] : SET[si][e]; int o = k->po[n], sl = n ? P->seplen[k->ex_sep] : 0, l = str ? k->sl[e] : P->elen[si][e];
    k->po[n + 1] = o < 0 || (sl && !wb_pre_ok(&pr->w, o, P->seps[k->ex_sep], sl)) || !wb_pre_ok(&pr->w, o + sl, s, l) ? -1 : o + sl + l;
}
/* n pieces placed (nat of their joints take the separator of 'at'; -1: not known yet), the slots from i on still to come (P->np: only the tails): can a candidate still pass? Not cut
 * before the first piece (the tables count a separator before every slot after the first); with 'sep ... at' only the whole candidate is (the separator of each joint is known at the end) */
static int cm_prune_ok(const MosaicComposer *k, int i, int n, int nat) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; const CombPrune *pr = P->pr; int nb = pr->nb;
    if (!n || (P->cat && nat < 0)) return 1;
    if (k->po[n] < 0) return 0;
    long long c[WB_MAX]; const long long *cur = k->pa.cur + (size_t)n * nb;
    for (int q = 0; q < nb && nat > 0; q++) c[q] = cur[q] + nat * (k->pa.atv[q] - k->pa.sepv[q]);
    return comb_prune_fits(pr, &k->pa, i, nat > 0 ? c : cur);
}
static void cm_try(MosaicComposer *k, const char *s, int len) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan;
    if (!(k->flags & MOSAIC_C_NOFILTER)) {
        if (sx->filt_gen && !fx_where_ok(sx, (const StepFns *)sx->filt_x, s)) { k->skip(k->user, 1); return; }
        if (CM_PIECES(k) && sx->nfpc && !cm_plate(k, s)) { k->skip(k->user, 1); return; }
        if (P->lfilt) { int n = P->lwin ? cm_chars(s, len) : len; if (n < LMIN || (LMAX > 0 && n > LMAX)) { k->skip(k->user, 1); return; } }
    }
    k->cand(k->user, s, len);
}
static __attribute__((noinline)) void cm_variants(MosaicComposer *k, const char *s) {   /* the candidate and its variants, as the functions of a set give them (each once) */
    MosaicCtx *sx = k->sx; char *seed[1] = { (char *)s };
    if (!k->fx && !(k->fx = exp_ctx_new_arena(65536))) oom();
    if (k->cv) { k->fx->npc = cm_ends(k); k->fx->cols = k->cv; }
    exp_pipeline_p(sx, k->fx, STEPS[sx->cfn - 1], seed, 1); k->vgain += k->fx->n - 1;
    for (int i = 0; i < k->fx->n; i++) cm_try(k, k->fx->v[i], (int)strlen(k->fx->v[i]));
}
static void cm_final(MosaicComposer *k, const char *s, int len) {          /* s is NUL-terminated (the empty text is a candidate too) */
    if (__builtin_expect(k->sx->cfn != 0, 0)) cm_variants(k, s); else cm_try(k, s, len);   /* (the functions of the candidate are rare: the path without them stays short) */
}
/* the base with each tail (buf has room for the longest one) */
static void cm_tails(MosaicComposer *k, char *buf, int cl) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan;
    for (int ti = 0; ti < NTAILS; ti++) {
        int tl = P->taillen[ti];
        k->ex_tail = ti;
        memcpy(buf + cl, TAILS[ti], (size_t)tl); buf[cl + tl] = 0; cm_final(k, buf, cl + tl);
    }
}
/* the pieces glued with the separator, then the tails. A candidate of 0 or 1 piece is the same for every separator and direction: only in the first unit.
 * With the 'sep ... at' lines of the candidate the joints of the layout of the cell take its separator of 'at' (am), or the cell gives no candidate of R->n pieces */
static void cm_join(MosaicComposer *k, const CmParts *R, const char *sep, int seplen) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan;
    if (R->n < 2 && !k->first_cell) return;                                  /* (every piece missing is the empty text, a candidate) */
    uint64_t am = P->cat && k->ex_sep >= 0 ? P->cmask[(size_t)k->ex_sep * (size_t)(P->np + 1) + (size_t)R->n] : 0; if (am == CM_SKIP) return;
    if (CM_NOK(k) && !P->nok[R->n]) { k->skip(k->user, (uint64_t)NTAILS); return; }
    const char *as = am ? P->cat[k->ex_sep] : NULL; int asl = as ? (int)strlen(as) : 0;
#define CM_JA(i) ((i) < 64 && ((am >> (i)) & 1))                             /* joint i takes the separator of 'at' */
    int ln[R->n + 1]; size_t tot = 0;
    for (int i = 0; i < R->n; i++) { ln[i] = R->l ? R->l[i] : (int)strlen(R->p[i]); tot += (size_t)ln[i]; if (i) tot += (size_t)(CM_JA(i) ? asl : seplen); }
    if (CM_PRUNE(k) && !cm_prune_ok(k, P->np, R->n, am ? __builtin_popcountll(am) : 0)) { k->skip(k->user, (uint64_t)NTAILS); return; }
    char *buf = own_buf(&k->jb, &k->jbcap, tot + (size_t)P->maxtaillen + 2); int cl = 0;
    for (int i = 0; i < R->n; i++) { int jl = CM_JA(i) ? asl : seplen; if (i && jl) { memcpy(buf + cl, CM_JA(i) ? as : sep, (size_t)jl); cl += jl; } memcpy(buf + cl, R->p[i], (size_t)ln[i]); cl += ln[i]; }
    k->ex_parts = R; k->ex_el = NULL;
    cm_tails(k, buf, cl);
#undef CM_JA
}
/* the last floating set: the current pieces are pasted once and each element e0..e1-1 is inserted at every position (same order and candidates as cm_join) */
static void cm_last_floating(MosaicComposer *k, const CmParts *cur, int si, int e0, int e1, const char *sep, int seplen) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; int n = cur->n;
    if (n == 0 && !k->first_cell) return;
    if (CM_NOK(k) && !P->nok[n + 1]) { k->skip(k->user, (uint64_t)NTAILS * (uint64_t)(e1 - e0) * (uint64_t)(n + 1)); return; }
    int off[n + 1]; size_t jl = 0;
    for (int i = 0; i < n; i++) { off[i] = (int)jl; jl += (size_t)cur->l[i]; if (i < n - 1) jl += (size_t)seplen; }
    char *J = own_buf(&k->jb2, &k->jb2cap, jl + 1);
    for (int i = 0; i < n; i++) { memcpy(J + off[i], cur->p[i], (size_t)cur->l[i]); if (i < n - 1 && seplen) memcpy(J + off[i] + cur->l[i], sep, (size_t)seplen); }
    for (int e = e0; e < e1 && !STOP && !k->stop; e++) {
        const char *el = SET[si][e]; int el_l = P->elen[si][e];
        size_t tot = jl + (size_t)el_l + (n > 0 ? (size_t)seplen : 0);
        if (CM_PRUNE(k)) { cm_prune_add(k, n, si, e); if (!cm_prune_ok(k, P->np, n + 1, 0)) { k->skip(k->user, (uint64_t)NTAILS * (uint64_t)(n + 1)); continue; } }   /* the same measures at every position */
        for (int pos = 0; pos <= n; pos++) {
            k->ex_parts = cur; k->ex_el = el; k->ex_pos = pos;
            char *buf = own_buf(&k->jb, &k->jbcap, tot + (size_t)P->maxtaillen + 2); int cl = 0;
            if (n == 0) { memcpy(buf, el, (size_t)el_l); cl = el_l; }
            else if (pos == 0) { memcpy(buf, el, (size_t)el_l); cl = el_l; if (seplen) { memcpy(buf + cl, sep, (size_t)seplen); cl += seplen; } memcpy(buf + cl, J, jl); cl += (int)jl; }
            else if (pos == n) { memcpy(buf, J, jl); cl = (int)jl; if (seplen) { memcpy(buf + cl, sep, (size_t)seplen); cl += seplen; } memcpy(buf + cl, el, (size_t)el_l); cl += el_l; }
            else { memcpy(buf, J, (size_t)off[pos]); cl = off[pos]; memcpy(buf + cl, el, (size_t)el_l); cl += el_l; if (seplen) { memcpy(buf + cl, sep, (size_t)seplen); cl += seplen; }
                   memcpy(buf + cl, J + off[pos], jl - (size_t)off[pos]); cl += (int)(jl - (size_t)off[pos]); }
            cm_tails(k, buf, cl);
        }
    }
}
/* the last set of the backbone si, without floating sets: the prefix (pieces + separator) is written once, and for each element el[e0..e1-1] only the end */
static void cm_last_append(MosaicComposer *k, const CmParts *cur, int si, char *const *el, const int *ell, int e0, int e1, const char *sep, int seplen) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; int n = cur->n;
    if (n == 0 && !k->first_cell) return;
    if (CM_NOK(k) && !P->nok[n + 1]) { k->skip(k->user, (uint64_t)NTAILS * (uint64_t)(e1 - e0)); return; }
    size_t pl = 0; for (int i = 0; i < n; i++) pl += (size_t)cur->l[i] + (size_t)seplen;
    size_t maxel = 0; for (int e = e0; e < e1; e++) if ((size_t)ell[e] > maxel) maxel = (size_t)ell[e];
    char *buf = own_buf(&k->jb, &k->jbcap, pl + maxel + (size_t)P->maxtaillen + 2); size_t o = 0;
    for (int i = 0; i < n; i++) { memcpy(buf + o, cur->p[i], (size_t)cur->l[i]); o += (size_t)cur->l[i]; if (seplen) { memcpy(buf + o, sep, (size_t)seplen); o += (size_t)seplen; } }
    for (int e = e0; e < e1 && !STOP && !k->stop; e++) {
        int el_l = ell[e]; size_t tot = (n > 0 ? pl : 0) + (size_t)el_l;
        if (CM_PRUNE(k)) { cm_prune_add(k, n, si, e); if (!cm_prune_ok(k, P->np, n + 1, 0)) { k->skip(k->user, (uint64_t)NTAILS); continue; } }
        k->ex_parts = cur; k->ex_el = el[e]; k->ex_pos = n;
        memcpy(buf + (n > 0 ? pl : 0), el[e], (size_t)el_l);
        cm_tails(k, buf, (int)tot);
    }
}
/* the floating sets from jo on: each one absent (if optional) or one of its elements at every position among the current pieces */
static void cm_floating(MosaicComposer *k, const CmParts *cur, int jo, const char *sep, int seplen) {
    MosaicCtx *sx = k->sx;
    if (STOP || k->stop) return;
    if (CM_PIECES(k) && k->early && jo > 0 && !cm_pcheck(k, 1, jo, jo, MBK, cur, jo)) return;     /* the conditions whose last piece is the floating set before this one */
    if ((CM_PRUNE(k) && jo > 0 && jo < NFLOATING && !cm_prune_ok(k, MBK + jo, cur->n, -1)) || (CM_NOK(k) && !sx->cplan.cat && !cm_nok(k, MBK, jo, cur->n))) { CM_SKIP_PRUNED(k, cm_pruned(k, k->ex_dir, MBK, cur, jo)); return; }   /* (cm_join checks the whole candidate) */
    if (jo == NFLOATING) { cm_join(k, cur, sep, seplen); return; }
    int si = FLOATING[jo], cut = k->rt == MBK + jo, e0 = cut ? k->r0 : 0, e1 = cut ? k->r1 : NEL[si];   /* (a unit cut into pieces: as in cm_walk) */
    if (!REQUIRED[si] && !e0) { CM_CV(si, ""); cm_floating(k, cur, jo + 1, sep, seplen); }
    if (jo == NFLOATING - 1 && cur->l && !CM_PIECES(k) && !sx->cplan.cat) { cm_last_floating(k, cur, si, e0, e1, sep, seplen); return; }
    for (int e = e0; e < e1; e++) {
        if (CM_PRUNE(k)) cm_prune_add(k, cur->n, si, e);                     /* the same measures at every position */
        for (int pos = 0; pos <= cur->n; pos++) {
            CM_CV(si, SET[si][e]);
            const char *nxb[cur->n + 1]; int nxl[cur->n + 1]; CmParts nx = { nxb, cur->l ? nxl : NULL, cur->n + 1 }; int d = 0;
            for (int t = 0; t < pos; t++) { nx.p[d] = cur->p[t]; if (nx.l) nx.l[d] = cur->l[t]; d++; }
            nx.p[d] = SET[si][e]; if (nx.l) nx.l[d] = sx->cplan.elen[si][e]; d++;
            for (int t = pos; t < cur->n; t++) { nx.p[d] = cur->p[t]; if (nx.l) nx.l[d] = cur->l[t]; d++; }
            cm_floating(k, &nx, jo + 1, sep, seplen);
        }
    }
}
/* the backbone (order B) from slot t: each slot empty (if optional) or one of its elements */
static void cm_walk(MosaicComposer *k, const int *B, int t, CmParts *acc, const char *sep, int seplen) {
    MosaicCtx *sx = k->sx;
    if (STOP || k->stop) return;
    if (CM_PIECES(k) && k->early && !cm_pcheck(k, 0, t, t, t, acc, 0)) return;       /* the conditions whose last piece is the slot before this one */
    if ((CM_PRUNE(k) && !cm_prune_ok(k, t, acc->n, -1)) || (CM_NOK(k) && !sx->cplan.cat && !cm_nok(k, t, 0, acc->n))) {     /* (with 'sep ... at' only the whole candidate: cm_join) */ CM_SKIP_PRUNED(k, cm_pruned(k, k->ex_dir, t, acc, 0)); return; }
    if (t == MBK) { if (k->hook) k->hook(k->user, acc->p, acc->l, acc->n, sep, seplen, k->first_cell); else cm_floating(k, acc, 0, sep, seplen); return; }
    int si = B[t], last = t == MBK - 1 && NFLOATING == 0 && !k->hook && !CM_PIECES(k) && !sx->cplan.cat;       /* the last slot and no floating set: the prefix is pasted once */
    int str = si == STREAMSET, e0 = t == k->rt ? k->r0 : 0, e1 = str ? k->sn : t == k->rt ? k->r1 : NEL[si];   /* its elements (the pieces of the stream being walked; a unit cut into pieces: those of the piece) */
    int none = str ? !k->sn : !REQUIRED[si] && !e0;                         /* also the slot empty (the stream: only in the unit without it; a unit cut into pieces: with the first one) */
    char *const *v = str ? (char *const *)k->sv : SET[si]; const int *l = str ? k->sl : sx->cplan.elen[si];
    if (last) {
        if (none) cm_join(k, acc, sep, seplen);
        if (e0 < e1) cm_last_append(k, acc, si, v, l, e0, e1, sep, seplen);
        return;
    }
    if (none) { CM_CV(si, ""); cm_walk(k, B, t + 1, acc, sep, seplen); }
    for (int e = e0; e < e1; e++) {
        CM_CV(si, v[e]);
        acc->p[acc->n] = v[e]; acc->l[acc->n] = l[e]; acc->n++;
        if (CM_PRUNE(k)) cm_prune_add(k, acc->n - 1, si, e);
        cm_walk(k, B, t + 1, acc, sep, seplen);
        acc->n--;
    }
}
/* every direction and separator from the first slot, with the pieces of the stream in k->sv */
static void cm_all_cells(MosaicComposer *k) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan;
    for (int d = 0; d < P->ndir && !STOP && !k->stop; d++)
        for (int s = 0; s < P->nsep && !STOP && !k->stop; s++) {
            k->first_cell = d == 0 && s == 0; k->ex_dir = d; k->ex_sep = s; cm_prune_cell(k, d, s);
            const char *ab[MBK + NFLOATING + 2]; int al[MBK + NFLOATING + 2]; CmParts acc = { ab, al, 0 };
            cm_walk(k, P->dir[d], 0, &acc, P->seps[s], P->seplen[s]);
        }
}
/* a unit of work (mosaic_compose_unit, mosaic_device_unit): its direction *d, its separator *s, the element of each slot of its prefix el[t] (-1: the slot is empty; the last slot varies first, as in the
 * walk; without a backbone the slots are the floating sets, and el[t] = element * (n + 1) + position, with n pieces placed before it) and the piece of the next slot it walks, its elements *e0..*e1-1 (a unit
 * of the prefix and separator cut into nch consecutive units: the candidates in the same order) */
static void cm_unit(MosaicCtx *sx, long u, int *d, int *s, int *el, int *e0, int *e1) {
    const MosaicCompPlan *P = &sx->cplan; *d = P->ndir == 2 && u >= P->ubase[1]; long local = u - P->ubase[*d], c = local % P->nch[*d], pidx = local / P->nch[*d] / P->nsep; *s = (int)(local / P->nch[*d] % P->nsep);
    const int *B = P->dir[*d]; int pk = P->pk[*d], n = P->ch[*d] ? NEL[B[pk]] : 0; *e0 = (int)c * P->ch[*d]; *e1 = *e0 + P->ch[*d] < n ? *e0 + P->ch[*d] : n;
    for (int t = pk - 1; MBK && t >= 0; t--) { int radix = NEL[B[t]] + !REQUIRED[B[t]]; el[t] = (int)(pidx % radix) - !REQUIRED[B[t]]; pidx /= radix; }
    for (int t = 0, np = 0; !MBK && t < pk; t++) {
        long skip = REQUIRED[B[t]] ? 0 : (long)cm_placed(sx, t + 1, pk, np), each = (long)cm_placed(sx, t + 1, pk, np + 1);   /* the prefixes without this set, and with each element at each position */
        el[t] = -1; if (pidx >= skip) { pidx -= skip; el[t] = (int)(pidx / each); pidx %= each; np++; }
    }
}
static void cm_mem_unit(MosaicComposer *k, long u) {
    MosaicCtx *sx = k->sx; const MosaicCompPlan *P = &sx->cplan; int d, s, el[P->np + 1]; cm_unit(sx, u, &d, &s, el, &k->r0, &k->r1); const int *B = P->dir[d], pk = P->pk[d];
    k->first_cell = d == 0 && s == 0; k->ex_dir = d; k->ex_sep = s; cm_prune_cell(k, d, s);   /* the first unit: here also the candidates of fewer than 2 pieces */
    const char *ab[MBK + NFLOATING + 2]; int al[MBK + NFLOATING + 2]; CmParts acc = { ab, al, 0 };
    if (k->hook && !MBK) { if (!k->r0 && u < (long)P->nsep * P->nch[d]) k->hook(k->user, ab, al, 0, P->seps[s], P->seplen[s], k->first_cell); return; }   /* no backbone: one empty prefix for each separator */
    for (int t = 0; t < pk; t++) {                                          /* the prefix */
        int si = B[t], e = el[t], n = acc.n, at = n; if (!MBK && e >= 0) { at = e % (n + 1); e /= n + 1; }
        CM_CV(si, e >= 0 ? SET[si][e] : "");
        if (e < 0) continue;
        memmove(ab + at + 1, ab + at, (size_t)(n - at) * sizeof *ab); memmove(al + at + 1, al + at, (size_t)(n - at) * sizeof *al);
        ab[at] = SET[si][e]; al[at] = P->elen[si][e]; acc.n++; if (CM_PRUNE(k)) cm_prune_add(k, n, si, e);
    }
    k->rt = P->ch[d] ? pk : -1;                                             /* (what a check leaves out counts only the piece of the unit) */
    if (CM_PIECES(k) && k->early && pk > 1 && !cm_pcheck(k, !MBK, 1, pk - 1, MBK ? pk : 0, &acc, MBK ? 0 : pk)) ;   /* the conditions that the prefix settles (the walk checks the ones of the slot before its start) */
    else if (MBK) cm_walk(k, B, pk, &acc, P->seps[s], P->seplen[s]);
    else cm_floating(k, &acc, pk, P->seps[s], P->seplen[s]);
    k->rt = -1;
}
/* ---- the pieces of the stream, CM_LINES at a time ---- */
void mosaic_compose_piece(MosaicComposer *k, const char *piece, int own) { MOSAIC_CUR(k->sx); k->sv[0] = piece; k->sl[0] = (int)strlen(piece); k->sn = 1; k->own = own; cm_all_cells(k); k->sn = 0; }
void mosaic_compose_skip(MosaicComposer *k) { MOSAIC_CUR(k->sx); cm_all_cells(k); }
static void cm_flush(MosaicComposer *k) { if (k->sn) cm_all_cells(k); k->sn = 0; k->sbn = 0; if (k->stop) mosaic_stream_stop(k->st); }
static void cm_piece(void *u, const char *piece) {
    MosaicComposer *k = (MosaicComposer *)u; MosaicCtx *sx = k->sx; size_t l = strlen(piece) + 1;
    if (MBK + NFLOATING == 1 || (k->st->exp && k->st->exp->tr_in)) { mosaic_compose_piece(k, piece, k->own); cm_flush(k); return; }   /* no other set: as it is read; a traced hash: the string it came from lasts as long as the piece */
    if (k->sn == CM_LINES || k->sbn + l > k->sbcap) { cm_flush(k); if (k->stop) return; }
    if (l > k->sbcap) k->sb = (char *)own_realloc(k->sb, k->sbcap = l < 4096 ? 4096 : l);
    k->sv[k->sn] = (char *)memcpy(k->sb + k->sbn, piece, l); k->sl[k->sn++] = (int)l - 1; k->sbn += l;
}
static MosaicStream *cm_stream(MosaicComposer *k) { MosaicCtx *sx = k->sx; if (STREAMSET >= 0 && !k->st && !(k->st = mosaic_stream_open(sx, 1))) oom(); return k->st; }
/* the candidates of the unit u: of the sets in memory, of a chunk of the stream, or (the last unit, if the streamed set is optional) those without it */
void mosaic_compose_unit(MosaicComposer *k, long u) { MOSAIC_CUR(k->sx); MosaicCtx *sx = k->sx;
    if (STREAMSET < 0) cm_mem_unit(k, u);
    else if (u >= STREAM_NCH) mosaic_compose_skip(k);
    else { k->own = mosaic_stream_owner(sx, u); mosaic_stream_run(cm_stream(k), u, cm_piece, k); if (!k->stop) cm_flush(k); k->sn = 0; k->sbn = 0; }
}
void mosaic_compose_prefix(MosaicComposer *k, const char *const *p, const int *l, int n, const char *sep, int seplen, int first_cell) {   /* the floating sets around given backbone pieces */
    MOSAIC_CUR(k->sx); k->first_cell = first_cell; k->ex_dir = -1; k->ex_sep = -1; k->pon = 0; CmParts cur = { (const char **)p, (int *)l, n }; cm_floating(k, &cur, 0, sep, seplen);
}
/* every candidate (--list), in the order of a walk with one thread: the units of work in the order of their number; a streamed set is read ONCE, CM_LINES pieces at a time, each combined
 * with every direction, separator and combination of the other sets (the candidates without it, if it is optional, come last), and never held in memory */
void mosaic_compose_all(MosaicComposer *k) { MOSAIC_CUR(k->sx); MosaicCtx *sx = k->sx;
    for (long u = 0; u < sx->cplan.nunits && !STOP && !k->stop; u++) mosaic_compose_unit(k, u);
}
/* the threads of the parallel work: nth (want, 0 = all the CPUs; at most 64 and at most n, the units) */
static int cm_threads(int want, long n) { int nth = want > 0 ? want : sys_ncpu(); if (nth > 64) nth = 64; if (nth > n) nth = (int)n; return nth < 1 ? 1 : nth; }
/* fn(arg + t * size), t = 0 .. nth - 1, each in a thread with the stack of a walk, and the caller waits. The threads take the units one at a time, so a thread that cannot be created
 * leaves its share to the others; if none can, the caller runs fn once itself */
static void cm_par_run(MosaicCtx *sx, int nth, void *(*fn)(void *), void *arg, size_t size) {
    SysThread th[64]; int ok[64], made = 0;
    for (int t = 0; t < nth; t++) made += ok[t] = sys_thread_create_stack(&th[t], fn, (char *)arg + (size_t)t * size, mosaic_compose_stack_bytes(sx)) == 0;
    if (!made) fn(arg);
    for (int t = 0; t < nth; t++) if (ok[t]) sys_thread_join(&th[t]);
}
/* ---- every candidate as lines of text, composed by several threads (mosaic_compose_parallel): each thread fills a block of its own with the lines of its units and hands
 * it out, whole lines only, when it is full and at the end ---- */
#define CM_BLOCK ((size_t)1 << 20)                                         /* the bytes of a block: big writes, few calls of the host */
typedef struct { MosaicCtx *sx; MosaicBlockFn fn; void *user; long next, n; int stop; uint64_t lines; SysMutex lock; } CmPar;   /* next, stop: atomic */
typedef struct { MosaicComposer *k; CmPar *P; char *b; size_t n, cap; uint64_t lines; } CmParT;   /* one thread: its composer and its block */
static void cm_par_flush(CmParT *t) {                                      /* the block to the host, one thread at a time */
    CmPar *P = t->P;
    if (!t->n) return;
    sys_mutex_lock(&P->lock);
    if (!P->stop) { P->lines += t->lines; if (P->fn(P->user, t->b, t->n, t->lines)) __atomic_store_n(&P->stop, 1, __ATOMIC_RELAXED); }
    sys_mutex_unlock(&P->lock); t->n = 0; t->lines = 0;
}
static void cm_par_cand(void *u, const char *s, int len) {
    CmParT *t = (CmParT *)u; size_t need = 4 * (size_t)len + 1;
    if (t->n + need > t->cap) {
        cm_par_flush(t);
        if (__atomic_load_n(&t->P->stop, __ATOMIC_RELAXED)) { mosaic_composer_stop(t->k); return; }
        if (need > t->cap) { t->cap = need; free(t->b); t->b = (char *)xmalloc(need); }   /* a line longer than a block */
    }
    t->n += u8_line(t->b + t->n, s, (size_t)len); t->b[t->n++] = '\n'; t->lines++;
}
static void *cm_par_thread(void *a) {
    CmParT t = *(CmParT *)a; CmPar *P = t.P; MosaicCtx *sx = P->sx; MOSAIC_CUR(sx);     /* (the block and its counters on the stack of the thread, not side by side with the others') */
    t.k = mosaic_composer_new(sx, cm_par_cand, NULL, &t, 0); t.cap = CM_BLOCK; t.b = (char *)xmalloc(t.cap);
    for (long u; !__atomic_load_n(&P->stop, __ATOMIC_RELAXED) && !STOP && (u = __atomic_fetch_add(&P->next, 1, __ATOMIC_RELAXED)) < P->n; ) mosaic_compose_unit(t.k, u);
    cm_par_flush(&t); free(t.b); mosaic_composer_free(t.k);
    return NULL;
}
uint64_t mosaic_compose_parallel(MosaicCtx *sx, int threads, MosaicBlockFn fn, void *user) { MOSAIC_CUR(sx);
    CmPar P; memset(&P, 0, sizeof P); P.sx = sx; P.fn = fn; P.user = user; P.n = sx->cplan.nunits; sys_mutex_init(&P.lock);
    int nth = cm_threads(threads, P.n); CmParT T[64]; memset(T, 0, sizeof T);
    for (int t = 0; t < nth; t++) T[t].P = &P;
    cm_par_run(sx, nth, cm_par_thread, T, sizeof *T);
    sys_mutex_destroy(&P.lock);
    return P.lines;
}
static int cm_fwrite(void *f, const char *b, size_t n, uint64_t lines) { (void)lines; return fwrite(b, 1, n, (FILE *)f) != n; }
long long mosaic_compose_to_file(MosaicCtx *sx, int threads, FILE *out) {
    uint64_t n = mosaic_compose_parallel(sx, threads, cm_fwrite, out);
    return fflush(out) || ferror(out) ? -1 : (long long)n;
}

/* ---- what the host asks about the assembly without composing ---- */
/* the stack a thread needs to run mosaic_compose_all: the recursion is as deep as the number of slots (the backbone and the floating sets) */
size_t mosaic_compose_stack_bytes(const MosaicCtx *sx) { return ((size_t)MBK + (size_t)NFLOATING + 8) * 512 + ((size_t)8 << 20); }
/* representative units of work (the start, the next separator, the middle, the end of each direction): the tests and the measures of a device run on them */
int mosaic_sample_units(const MosaicCtx *sx, long out[7]) {
    const MosaicCompPlan *P = &sx->cplan; long N = P->nunits, last = N > 0 ? N - 1 : 0;
    out[0] = 0; out[1] = 1; out[2] = N / 4; out[3] = N / 2; out[4] = (3 * N) / 4; out[5] = P->ndir == 2 ? P->ubase[1] : N / 3; out[6] = last;
    for (int i = 0; i < 7; i++) if (out[i] > last) out[i] = last;                   /* (fewer than two units: every sample is a unit that exists) */
    return 7;
}
/* a candidate that the host has (not made by the composer): does it pass the conditions of the candidate (its conditions and the length window)? s has len bytes (it need not be NUL-terminated) */
int mosaic_candidate_ok(MosaicCtx *sx, const char *s, int len) { MOSAIC_CUR(sx);
    const MosaicCompPlan *P = &sx->cplan;
    if (sx->filt_gen) {
        char sb[1024]; char *t = len < (int)sizeof sb ? sb : (char *)xmalloc((size_t)len + 1);
        memcpy(t, s, (size_t)len); t[len] = 0; int ok = fx_where_ok(sx, (const StepFns *)sx->filt_x, t); if (t != sb) free(t);
        if (!ok) return 0;
    }
    if (!P->lfilt) return 1;
    int n = P->lwin ? cm_chars(s, len) : len;
    return n >= LMIN && !(LMAX > 0 && n > LMAX);
}
/* ---- mosaic_explain: how the candidate being handed out was made (inside the candidate callback) ---- */
static void ex_text(Sb *b, const char *s, int n) {          /* "..." with \ before " and \ */
    sb_add(b, "\""); for (int i = 0; i < n; i++) { if (s[i] == '"' || s[i] == '\\') sb_add(b, "\\"); sb_add(b, "%c", s[i]); } sb_add(b, "\"");
}
static const char *ex_setname(MosaicCtx *sx, int si) {                     /* (a set in parentheses: the set it is a part of, or its text, as in the summary of the sets) */
    int o = si >= 0 && SETNAME[si][0] == '<' ? named_parent(sx, si) : -1;
    return si < 0 ? "?" : set_lbl(sx, o >= 0 ? o : si);
}
/* a piece: the set it came from and, if it was produced by a hash function that was traced, the string hashed and the hash */
static void ex_piece(const MosaicComposer *k, const MosaicStream *st, const char *piece, int len, Sb *b) {
    MosaicCtx *sx = k->sx; int si = -1; const char *in = NULL; int kind = 0;
    int str = 0; for (int e = 0; e < k->sn; e++) str |= piece == k->sv[e];
    if (str) {
        si = k->own >= 0 ? k->own : STREAMSET; if (!st) st = k->st;
        if (st && st->exp && st->exp->tr_in) for (int x = 0; x < st->exp->n && x < st->exp->tr_cap; x++) if (st->exp->v[x] == piece) { in = st->exp->tr_in[x]; kind = st->exp->tr_k[x]; break; }
    }
    else for (int s = 0; s < NSETS && si < 0; s++) { if (!SET[s]) continue; for (int e = 0; e < NEL[s]; e++) if (SET[s][e] == piece) { si = s; if (TRACE_IN[s] && TRACE_IN[s][e]) { in = TRACE_IN[s][e]; kind = TRACE_K[s][e]; } break; } }
    static const char *const HN[] = { "", "sha256", "md5", "sha1", "sha512" };
    sb_add(b, "%s = ", ex_setname(sx, si));
    if (in) { sb_add(b, "%s(", kind >= 1 && kind <= 4 ? HN[kind] : "hash"); ex_text(b, in, (int)strlen(in)); sb_add(b, ")"); }
    else ex_text(b, piece, len);
}
int mosaic_explain(const MosaicComposer *k, const MosaicStream *st, char *out, int cap) {
    MosaicCtx *sx = k->sx; MOSAIC_CUR(sx); const MosaicCompPlan *P = &sx->cplan;
    if (!k->ex_parts || cap < 1) { if (cap > 0) out[0] = 0; return -1; }
    Sb b = { NULL, 0, 0 }; const CmParts *R = k->ex_parts; int n = R->n + (k->ex_el ? 1 : 0), w = 0;
    sb_add(&b, "pieces: ");
    for (int i = 0; i < n; i++) {
        const char *pc; int pl;
        if (k->ex_el && i == k->ex_pos) { pc = k->ex_el; pl = (int)strlen(pc); }
        else { int j = k->ex_el && i > k->ex_pos ? i - 1 : i; pc = R->p[j]; pl = R->l ? R->l[j] : (int)strlen(pc); }
        if (w++) sb_add(&b, ", ");
        ex_piece(k, st, pc, pl, &b);
    }
    if (k->ex_sep >= 0 && k->ex_sep < P->nsep && P->seplen[k->ex_sep] > 0 && n > 1) { sb_add(&b, "; separator "); ex_text(&b, P->seps[k->ex_sep], P->seplen[k->ex_sep]); }
    if (k->ex_sep >= 0 && P->cat && n > 1 && P->cmask[(size_t)k->ex_sep * (size_t)(P->np + 1) + (size_t)n]) { sb_add(&b, "; separator at "); ex_text(&b, P->cat[k->ex_sep], (int)strlen(P->cat[k->ex_sep])); }
    if (k->ex_tail > 0 && k->ex_tail < NTAILS) { sb_add(&b, "; tail "); ex_text(&b, TAILS[k->ex_tail], (int)strlen(TAILS[k->ex_tail])); }
    if (k->ex_dir == 1) sb_add(&b, "; direction: reverse");
    if (sx->cfn) sb_add(&b, "; then the functions of the candidate");
    int len = (int)(b.n < (size_t)cap - 1 ? b.n : (size_t)cap - 1); memcpy(out, b.s, (size_t)len); out[len] = 0; free(b.s);
    return len;
}
/* the assembly in words: the directions, the separators, the tails, the renders, the plans of the picks, the length window */
void mosaic_print_assembly(MosaicCtx *sx, FILE *out) { MOSAIC_CUR(sx);
    const MosaicCompPlan *P = &sx->cplan;
    fprintf(out, "directions: %d%s; separators %d%s; tails %d\n", P->ndir, P->ndir == 1 ? (MBK <= 1 ? " (at most one backbone set)" : " (the written order)") : "", NSEPS, sx->nacut ? " (and 'sep ... at' lines)" : "", NTAILS);
    fprintf(out, "renders:"); for (int i = 0; i < sx->nrnd; i++) fprintf(out, "%s %s", i ? "," : "", sx->rnd[i].name); fprintf(out, "\n");
    mosaic_print_plans(sx, out);
    if (P->lfilt) { if (LMAX > 0) fprintf(out, "candidate length window: %d..%d characters\n", LMIN, LMAX); else fprintf(out, "candidate length window: at least %d characters\n", LMIN); }
}
