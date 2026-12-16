/* mosaic_pipeline.h - THE PIPELINE of a set: the steps of its header applied one after the other to its seeds, with the functions of mosaic_expand.h and of
 * mosaic_functions.h; on a thread with a big stack when a step recurses per character on a long element. */
/* a step on the current content: every function of the step adds its variants (with only they take the place of the strings, with where some strings go) */
static void exp_do_step(MosaicCtx *sx, ExpCtx *c, const Step *s, char **bb, size_t *bc) {
    FxSnap sn; fx_pre(c, s, &sn);
    exp_pass_replace(c, s, bb, bc);
    exp_pass_part(sx, c, s);
    if (s->fns && s->fns->remove > 0) exp_pass_remove(c, s->fns, bb, bc);
    exp_pass_rest(c, s, bb, bc);
    fx_pass(sx, c, s, bb, bc);
    fx_post(sx, c, s, &sn);
}
static void exp_pipeline_impl(MosaicCtx *sx, ExpCtx *c, const Step *p, char *const *seeds, int nseeds) {
    exp_reset(c);
    if (!c->arena && nseeds > 64) exp_reserve(c, nseeds < (1 << 18) ? (long)nseeds * 4 : (1L << 20));      /* a whole set at once: tables sized up front instead of doubling many times */
    char *bb = c->wb; size_t bc = c->wbc;              /* work buffer of the context: grows with the longest element and stays for the next call */
    for (int k = 0; k < nseeds; k++) exp_add(c, seeds[k]);
    for (const Step *s = p; s; s = s->next) exp_do_step(sx, c, s, &bb, &bc);           /* each step on the result of the previous ones, the first on the seeds */
    c->wb = bb; c->wbc = bc;
}
/* Some functions are recursive, one level per character (or per piece): for a very long element the pipeline runs on a thread with a big enough stack.
 * This way there is no cap on the length of an element and the order of the variants stays identical to what it has always been. */
static void *exp_pipe_thr(void *v) { PePipeArgs *a = (PePipeArgs *)v; MosaicCtx *sx = a->sx; MOSAIC_CUR(sx); exp_pipeline_impl(sx, a->c, a->p, a->seeds, a->nseeds); return NULL; }
static int steps_recursive(const Step *p) {                                               /* a step of the chain recurses per character: remove, change, insert, case(K), replace(each) and leet, extract / drop */
    for (const Step *s = p; s; s = s->next) {
        const StepFns *x = s->fns;
        if (x && (x->remove || x->change || x->casek || x->insK || x->chref)) return 1;
        if (s->npops || s->rl) return 1;
    }
    return 0;
}
static void exp_pipeline_p(MosaicCtx *sx, ExpCtx *c, const Step *p, char *const *seeds, int nseeds) {
    if (!steps_recursive(p)) { exp_pipeline_impl(sx, c, p, seeds, nseeds); return; }    /* no recursion per character (uppercase, substring, swap...): any length on this stack */
    size_t maxn = 0; for (int k = 0; k < nseeds; k++) { size_t l = strlen(seeds[k]); if (l > maxn) maxn = l; }
    size_t mult = 1; for (const Step *s = p; s && mult < ((size_t)1 << 20); s = s->next) { const ReplaceList *L = s->rl ? s->rl : s->fns && s->fns->one.op == MOSAIC_RS_REPLACE ? (const ReplaceList *)s->fns->one.code : NULL; if (L) mult *= (size_t)L->tmax; }
    maxn *= mult < ((size_t)1 << 20) ? mult : (size_t)1 << 20;                              /* the replacements of all the steps can lengthen the element (at most tmax times each) */
    if (maxn < 2000) { exp_pipeline_impl(sx, c, p, seeds, nseeds); return; }                /* short elements: the recursion fits in any stack */
    PePipeArgs a = { c, p, seeds, nseeds, sx }; SysThread th;
    size_t stack = (maxn + 1024) * 512 + ((size_t)1 << 20);
    if (sys_thread_create_stack(&th, exp_pipe_thr, &a, stack)) { mosaic_msg(sx, "out of memory: cannot reserve a stack (%zu MB) for an element of %zu characters\n", stack >> 20, maxn); ERR = 1; STOP_INT = 1; return; }
    sys_thread_join(&th);
}
/* the pipeline of a set (the options of its title) */
static void exp_pipeline(MosaicCtx *sx, ExpCtx *c, int i, char *const *seeds, int nseeds) { exp_pipeline_p(sx, c, STEPS[i], seeds, nseeds); }
