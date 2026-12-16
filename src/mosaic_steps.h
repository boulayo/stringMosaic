/* mosaic_steps.h - the steps of the functions of a set.
 *
 * The header of a set lists functions in the order they are written ("leet swapcase replace(...) insert(...)"). Each function is a STEP; the steps of a set are a chain
 * (STEPS[i], then ->next). A step holds:
 *   - x       its functions (StepFns): the fields of one function (remove, swap, change, substring, where, ...) plus its only and its minimum count;
 *   - rl      the table of a replace with a count or of leet (ReplaceList), npops its extract/drop operations (PartOp);
 *   - next    the following step.
 * Every step is applied to EVERYTHING the previous ones produced (the originals and their variants) and adds its own variants (S -> S + f(S)); with only they take
 * the place of the strings (S -> f(S)). The bounds min/max of the set are global: they are applied at the end, after the whole chain. */

/* a step owns its StepFns (with the table of a replace without a count), the table of a replace with a count and its extract/drop operations: steps_free releases the whole chain */
static void replacelist_free(ReplaceList *L) { if (!L) return; for (int r = 0; r < L->n; r++) { free(L->from[r]); free(L->to[r]); } free(L->from); free(L->to); free(L->flen); free(L); }      /* (flen holds tlen and nxt) */
static void stepfns_free(StepFns *x) { if (!x) return; for (int k = 0; k < LX_N; k++) nx_free(x->lxn[k]); if (x->one.op == MOSAIC_RS_REPLACE) replacelist_free((ReplaceList *)x->one.code); free(x->chref); free(x->wu); free(x->insset); free((char *)x->one.text); free(x->chset); free(x); }
static void partop_free(PartOp *o) { if (!o) return; free(o->cls); free(o->lo); free(o->hi); free(o->all); free(o); }
static void steps_free(Step *s) {
    while (s) {
        Step *n = (Step *)s->next; stepfns_free((StepFns *)s->fns); replacelist_free((ReplaceList *)s->rl);
        for (int k = 0; k < s->npops; k++) partop_free((PartOp *)s->pops[k]);
        free((void *)s->pops); free(s); s = n;
    }
}
static int fns_any(const StepFns *x) { return x->only || x->hasx || x->casek || x->hassub || x->swapd || x->mincnt || x->chref || x->nwu || x->rotall || x->rep0 || x->insK || x->remove || x->swap || x->swapany || x->change || x->one.op; }
static int fns_only_where(const StepFns *x) { StepFns z = *x; z.nwu = 0; return x->nwu && !fns_any(&z); }       /* a step that is a where(...) and nothing else */
static int step_active(const Step *s) { return (s->fns && fns_any(s->fns)) || s->rl || s->npops; }

/* The integer arguments that are calculations: the numbers for ONE element (el = its text; the properties len, bytes, count(...) are those of the conditions). o is a copy of the step with the numbers in the fields of the function.
 * 0 = ok; -1 = a value outside the field of the function (not an error: rotate, pad and interleave leave the element as it is, the others give nothing for it); 1 = the element as
 * it is, also with only (M1-c): a count of changes below 1 that asks for none (zero changes), a repeat computed to 1 (once); a repeat computed to 0 times is the empty text
 * (B6-a), as a length computed to 0. The fields are the ones the reader checks for a number written as it is. */
static int fx_resolve(const StepFns *x, const char *el, StepFns *o) {
    *o = *x; long v;
#define LXV(k) (nx_eval(x->lxn[k], el, &v) ? -1 : 0)
    if (x->lx[LX_ROT].n) { if (LXV(LX_ROT) || !fn_ok_rot(v)) return -1; o->one.a = (int)v; }
    if (x->lx[LX_REP0].n) { if (LXV(LX_REP0)) return -1; o->rep0 = v; }
    if (x->lx[LX_REP1].n) { if (LXV(LX_REP1)) return -1; o->rep1 = v; }
    if (x->lx[LX_REP0].n || x->lx[LX_REP1].n) { if (o->rep0 == 1 && o->rep1 == 1) return 1; if ((o->rep0 || o->rep1) && (!fn_ok_rep(o->rep0) || !fn_ok_rep(o->rep1) || o->rep1 < o->rep0)) return -1; }
    if (x->lx[LX_SN0].n) { if (LXV(LX_SN0) || v < 0) return -1; o->sn0 = v; }        /* (B4b-6: a length computed to 0 is the empty text) */
    if (x->lx[LX_SN1].n) { if (LXV(LX_SN1) || v < 0) return -1; o->sn1 = v; }
    if ((x->lx[LX_SN0].n || x->lx[LX_SN1].n) && o->sn1 != LONG_MAX && o->sn1 < o->sn0) return -1;
    if (x->lx[LX_IL].n) { if (LXV(LX_IL) || !fn_ok_il(v)) return -1; o->one.a = (int)(v > 1000000 ? 1000000 : v); }
    if (x->lx[LX_PAD].n) { if (LXV(LX_PAD) || !fn_ok_pad(v)) return -1; o->one.a = (int)v; }
    if (x->lx[LX_DIST].n) { if (LXV(LX_DIST) || v < 1) return -1; o->swapd = v > 1 ? (int)(v > 0x7FFFFFFFL ? 0x7FFFFFFFL : v) : 0; o->swap = o->swap ? o->swap : o->swapany; o->swapany = 0; }
    if (x->lx[LX_MIN].n || x->lx[LX_MAX].n) {                                   /* the counts: both are in lx when one of them depends on len */
        long mn = 0, mx = 1;
        if (x->lx[LX_MIN].n) { if (LXV(LX_MIN)) return -1; mn = v; }
        if (x->lx[LX_MAX].n) { if (LXV(LX_MAX)) return -1; mx = v > INT_MAX ? INT_MAX : v; }
        if (mx < 1 && mn < 1) return 1;
        if (mn < 0 || mn > INT_MAX || mx < mn) return -1;
        if (x->insK > 0 || x->chins) { if (mx > 8) return -1; }
        o->mincnt = (int)mn; o->cmx = mx; if (o->chref) o->chK = (int)mx;
        if (o->remove) o->remove = (int)mx;
        if (o->swap) o->swap = (int)mx;
        if (o->swapany) o->swapany = (int)mx;
        if (o->change) o->change = (int)mx;
        if (o->insK) o->insK = (int)mx;
        if (o->casek) o->casek = (int)mx;
    }
#undef LXV
    o->hasx = 0; return 0;
}
/* the step for the element v (NULL: the element gets nothing from it); xr is the room for the copy */
static const StepFns *fx_for(const StepFns *x, const char *v, StepFns *xr) { if (!x->hasx) return x; return fx_resolve(x, v, xr) ? NULL : xr; }
