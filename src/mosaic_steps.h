/* mosaic_steps.h - the steps of the functions of a set.
 *
 * The header of a set lists functions in the order they are written ("leet swapcase replace(...) insert(...)"). Each function is a STEP; the steps of a set are a chain
 * (STEPS[i], then ->next). A step holds:
 *   - fns     its function (StepFns: what it does, its interval, its texts), its only, or its where;
 *   - rl      the table of a replace with a count or of leet (ReplaceList), npops its extract/drop operations (PartOp);
 *   - next    the following step.
 * Every step is applied to EVERYTHING the previous ones produced (the originals and their variants) and adds its own variants (S -> S + f(S)); with only they take
 * the place of the strings (S -> f(S)). The bounds min/max of the set are global: they are applied at the end, after the whole chain. */

/* a step owns its StepFns (with the table of a replace without a count), the table of a replace with a count and its extract/drop operations: steps_free releases the whole chain */
static void replacelist_free(ReplaceList *L) { if (!L) return; for (int r = 0; r < L->n; r++) { free(L->from[r]); free(L->to[r]); } free(L->from); free(L->to); free(L->flen); free(L); }      /* (flen holds tlen and nxt) */
static void stepfns_free(StepFns *x) { if (!x) return; for (int k = 0; k < LX_N; k++) nx_free(x->lxn[k]); if (x->one.op == MOSAIC_RS_REPLACE) replacelist_free((ReplaceList *)x->one.code); free(x->cref); free(x->wu); free((char *)x->one.text); free(x->cset); free(x); }
static void partdef_free(PartDef *d) {                                                  /* (the conditions of the classes are nodes of the context) */
    for (int c = 0; c < d->ncls; c++) free(d->name[c]);
    for (int k = 0; k < d->ntok; k++) free(d->tok[k]);
    free(d->name); free(d->cx); free(d->sep); free(d->tok); free(d->ix); free(d);
}
static void partop_free(PartOp *o) { for (int k = 0; k < o->ncon; k++) nx_free(o->con[k].x); partdef_free(o->def); free(o->con); free(o); }
static void steps_free(Step *s) {
    while (s) {
        Step *n = (Step *)s->next; stepfns_free((StepFns *)s->fns); replacelist_free((ReplaceList *)s->rl);
        for (int k = 0; k < s->npops; k++) partop_free((PartOp *)s->pops[k]);
        free((void *)s->pops); free(s); s = n;
    }
}
static int fns_only_where(const StepFns *x) { return x->nwu && !x->kw && !x->one.op; }                               /* a step that is a where(...) and nothing else */
/* a function that makes changes: from mn to mx of them, the string itself with none */
static int fns_changes(const StepFns *x) { return x->kw && x->kw != LXK_SUBSTRING && x->kw != LXK_LEFT && x->kw != LXK_RIGHT && x->kw != LXK_REPEAT && x->kw != LXK_ROTATE; }
static int steps_wcol(const Step *s) { for (; s; s = s->next) if (s->fns->wcol) return 1; return 0; }              /* a where of the chain reads the columns or n of its cross (ExpCtx.cols) */
static int step_active(const Step *s) { return s->npops || s->fns->kw || s->fns->one.op || s->fns->nwu; }

/* THE NATURAL VALUES of the numbers of a step, the same for a number written and for one calculated on the element: a negative number is 0 (rotate, left and right have a meaning for
 * it), repeat stops at its limit as in a render, and an interval of insert has no value beyond its own. An interval with mn > mx gives nothing */
static void fx_natural(StepFns *x) {
    if (x->kw != LXK_ROTATE && x->kw != LXK_LEFT && x->kw != LXK_RIGHT) { if (x->mn < 0) x->mn = 0; if (x->mx < 0) x->mx = 0; }
    if (x->kw == LXK_REPEAT) { if (x->mn > FN_MAXREP) x->mn = FN_MAXREP; if (x->mx > FN_MAXREP) x->mx = FN_MAXREP; }
    if (x->kw == LXK_INSERT && x->mx > FN_MAXINS) x->mx = FN_MAXINS;
    if (x->one.op) x->one.a = (int)fn_natural(x->one.op, x->one.a);
}
/* the step with its numbers for ONE element (el = its text; the properties len, bytes, count(...) are those of the conditions): x itself when none is a calculation, else its copy in o */
static const StepFns *fx_resolve(const StepFns *x, const char *el, StepFns *o) {
    if (!x->hasx) return x;
    long *f[LX_N] = { &o->mn, &o->mx, &o->dist }; *o = *x;
    for (int k = 0; k < LX_ONE; k++) if (x->lxn[k]) *f[k] = nx_eval(x->lxn[k], el);
    if (x->lxn[LX_ONE]) o->one.a = (int)nx_eval(x->lxn[LX_ONE], el);
    fx_natural(o); return o;
}
