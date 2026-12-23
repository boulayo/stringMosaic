/* mosaic_render.h - the RENDERS: the forms in which a host tries every candidate ([@renders]). Each one is a chain of functions applied to the
 * whole candidate, in the written order, with the words of the language: raw (the candidate as it is) and the functions it shares with the sets (mosaic_onefn.h):
 * uppercase lowercase capitalize swapcase reverse deaccent trim mirror double rotate(K) pad(N, C) interleave(K, TEXT) left(n) right(n) repeat(n) replace({...}) md5 sha1 sha256 sha512.
 * The module reads them, says what each one is (mosaic_render_steps) and computes them (mosaic_render); a host that has a faster way for some chains recognizes them from
 * their steps and computes those itself. A chain is read by the parser of mosaic_ast.h and its functions are checked by the words of the header (ch_read).
 * The renders come from the text given by the host (MosaicOptions.renders, which replaces the section), else from the section, else from the host's default
 * (MosaicOptions.default_renders), else "raw". One chain per line, or more on a line with a comma between them, in the order they are written; a chain written twice is an error. */

typedef struct MosaicRender { MosaicRenderStep *st; int n; char *name; } MosaicRender;   /* st[0..n): the steps (n = 0: raw); name: the canonical text */

static void fn_step_free(MosaicRenderStep *st) { free((char *)st->text); free((char *)st->expr); if (st->op == MOSAIC_RS_REPLACE) replacelist_free((ReplaceList *)st->code); else nx_free((NumX *)st->code); }
static void rn_free_one(MosaicRender *r) { for (int k = 0; k < r->n; k++) fn_step_free(&r->st[k]); free(r->st); free(r->name); memset(r, 0, sizeof *r); }
static void rn_free(MosaicCtx *sx) { for (int i = 0; i < sx->nrnd; i++) rn_free_one(&sx->rnd[i]); free(sx->rnd); sx->rnd = NULL; sx->nrnd = 0; }

/* two chains are the same: the same steps, with the same numbers, calculations and texts */
static int fn_same(const MosaicRenderStep *a, int na, const MosaicRenderStep *b, int nb) {
    if (na != nb) return 0;
    for (int k = 0; k < na; k++) if (a[k].op != b[k].op || a[k].a != b[k].a || strcmp(a[k].expr ? a[k].expr : "", b[k].expr ? b[k].expr : "") || strcmp(a[k].text ? a[k].text : "", b[k].text ? b[k].text : "")) return 0;
    return 1;
}
/* the canonical text of a step, as it is written */
static void fn_step_name(Sb *b, const MosaicRenderStep *st) {
    const char *w = fn_op_word(st->op, st->a);
    switch (st->op) {
    case MOSAIC_RS_INTERLEAVE: case MOSAIC_RS_PAD: sb_add(b, "%s(", w); if (st->expr) sb_add(b, "%s", st->expr); else sb_add(b, "%d", st->a); sb_add(b, ", "); fn_quoted(b, st->text); sb_add(b, ")"); return;
    case MOSAIC_RS_ROTATE: case MOSAIC_RS_LEFT: case MOSAIC_RS_RIGHT: case MOSAIC_RS_REPEAT:                       /* a word and its number */
        sb_add(b, "%s(", w); if (st->expr) sb_add(b, "%s)", st->expr); else sb_add(b, "%d)", st->a); return;
    case MOSAIC_RS_REPLACE: sb_add(b, "%s(%s)", w, st->text); return;
    default: sb_add(b, "%s", w);
    }
}
/* a function of the header in a chain (nd: its node, f0: its row, s: its step): its arguments read and checked by hc_word, as in a header; a function that gives several strings
 * there is an error here (rotate, left, right and repeat give one when their two numbers are the same); a number that is a calculation on the string is compiled now (pre and what: the
 * beginning of its messages; a calculation of numbers is a number already, checked by hc_word). 0 or -2 */
static int ch_fn(HB *H, AstNode *nd, const HcFn *f0, MosaicRenderStep *s, const char *pre, const char *what) {
    MosaicCtx *sx = H->sx; HdrCanon o; memset(&o, 0, sizeof o); int slot = -1;
    int rc = hc_word(H, &o, f0, nd); StepFns *x = rc ? NULL : (StepFns *)o.last->fns;
    int op = !x || x->mn != x->mx || !ut_same(&x->lx[LX_MIN], &x->lx[LX_MAX]) ? 0 : x->kw == LXK_LEFT ? MOSAIC_RS_LEFT : x->kw == LXK_RIGHT ? MOSAIC_RS_RIGHT : x->kw == LXK_REPEAT ? MOSAIC_RS_REPEAT : x->kw == LXK_ROTATE ? MOSAIC_RS_ROTATE : 0;
    if (op) { s->op = op; s->a = (int)x->mn; slot = LX_MIN; }                                         /* (one number) */
    else if (x && x->one.op && !x->cref) { *s = x->one; x->one.text = NULL; x->one.code = NULL; slot = LX_ONE; }
    else if (x) { H->epos = nd->pos; rc = hc_err(sx, H->line, "'%.*s' gives several strings, and here a function gives one", nd->te - nd->tb, H->t->src + nd->tb); }
    if (!rc && slot >= 0 && x->lx[slot].n) {                                                         /* a calculation on the string: the same reader of the conditions as for the sets */
        if (!(s->code = bd_numx_line(sx, &x->lx[slot], -1, pre, what))) rc = -2;
        else { char *c = hc_dup(ut_s(&x->lx[slot]), (size_t)ut_n(&x->lx[slot])); s->a = 0; s->expr = hc_nospace(c); free(c); }
    }
    hc_free(&o); return rc;
}
/* A CHAIN (raw is a word too), the node h of the tree t: its steps *st, *n in the written order. pre and what: the beginning of the messages. 0, or -2 after the message with a '^' under
 * the place (the caller frees what is read) */
static int ch_read(MosaicCtx *sx, AstTree *t, const AstNode *h, const char *pre, const char *what, MosaicRenderStep **st, int *n) {
    int lineno = ast_line(t, h->pos), rc = 0; HB H; memset(&H, 0, sizeof H); H.sx = sx; H.t = t; H.line = lineno; char msg[480] = ""; sx->hc_cap = msg;
    for (AstNode *it = h->kid; it && !rc; it = it->next) {
        int kw = it->kind == AK_NAME || it->kind == AK_CALL ? lx_kw(it->s, (size_t)it->n) : 0;
        const HcFn *f = hc_row(kw); MosaicRenderStep s; memset(&s, 0, sizeof s); H.epos = it->pos;
        if (kw == LXK_RAW) { if (*n || it->next || it->kid) rc = hc_err(sx, lineno, "'raw' is a render on its own"); continue; }
        if (!f || !(f->fl & HF_STEP)) rc = hc_err(sx, lineno, LX_SYNTAX);                          /* not a word of a chain */
        else rc = ch_fn(&H, it, f, &s, pre, what);
        if (rc) { fn_step_free(&s); continue; }
        *st = (MosaicRenderStep *)xrealloc(*st, sizeof **st * (size_t)(*n + 1)); (*st)[(*n)++] = s;
    }
    sx->hc_cap = NULL;
    if (rc && msg[0]) ast_msg(sx, pre, t, H.epos, "%s%s", strcmp(msg, LX_SYNTAX) ? what : "", msg);
    return rc;
}
/* A RENDER: the chain h of t, added to the renders of the context, after the others; pre and what: the beginning of its messages. 0 or -2 */
static int rn_line(MosaicCtx *sx, AstTree *t, const AstNode *h, const char *pre, const char *what) {
    MosaicRender r; memset(&r, 0, sizeof r); Sb nm = { NULL, 0, 0 }; int rc = ch_read(sx, t, h, pre, what, &r.st, &r.n);
    for (int k = 0; k < r.n && !rc; k++) { if (k) sb_add(&nm, " "); fn_step_name(&nm, &r.st[k]); }
    r.name = nm.s ? nm.s : xstrdup("raw");
    for (int i = 0; i < sx->nrnd && !rc; i++) if (fn_same(sx->rnd[i].st, sx->rnd[i].n, r.st, r.n)) rc = lx_diag(sx, pre, ast_line(t, h->pos), 0, NULL, "%sthe render '%s' is written twice", what, r.name);
    if (rc) { rn_free_one(&r); return -2; }
    sx->rnd = (MosaicRender *)xrealloc(sx->rnd, sizeof *sx->rnd * (size_t)(sx->nrnd + 1)); sx->rnd[sx->nrnd++] = r; return 0;
}
/* the renders of the host, or its default when the file has none, else raw: a text read as a section [@renders], with the file (rn_read: the sets they cite are used, lw_lower). 0 or -2 */
static const char *rn_host(const MosaicCtx *sx) { return sx->opt_renders || !sx->opt_default_renders ? "renders" : "default renders"; }
static int rn_read(MosaicCtx *sx) {
    int own = 0; for (const AstNode *d = sx->trees->root->kid; d; d = d->next) if (d->kind == AK_RENDERS) own = 1;
    if (own && !sx->opt_renders) return 0;
    AstTree *t = tree_read(sx, AST_RENDERS, sx->opt_renders ? sx->opt_renders : sx->opt_default_renders ? sx->opt_default_renders : "raw"); for (int k = 0; k < t->nseg; k++) t->seg[k].line = 0;      /* (no lines of the sets file) */
    char pre[80]; snprintf(pre, sizeof pre, "renders: %s: ", rn_host(sx)); return t->nerr ? ast_msg(sx, pre, t, t->epos, LX_SYNTAX) : 0;
}
/* the renders of the context: the sections [@renders] (checked anyway), then the host's text in their place */
static int rn_setup(MosaicCtx *sx) {
    AstTree *h = sx->trees->root->kind == AK_RENDERS ? sx->trees : NULL, *f = h ? h->next : sx->trees; const AstNode *own = NULL; rn_free(sx);
    for (const AstNode *d = f->root->kid; d; d = d->next) if (d->kind == AK_RENDERS) { if (!own) own = d; for (const AstNode *c = d->kid; c; c = c->next) if (rn_line(sx, f, c, "sets: ", "[@renders]: ")) return -2; }
    if (own && !sx->nrnd) return lx_diag(sx, "sets: ", ast_line(f, own->pos), 0, NULL, "[@renders] enables no render");
    if (!h) return 0;
    char pre[80]; snprintf(pre, sizeof pre, "renders: %s: ", rn_host(sx)); rn_free(sx);
    for (const AstNode *c = h->root->kid; c; c = c->next) if (rn_line(sx, h, c, pre, "")) return -2;
    if (!sx->nrnd) { mosaic_msg(sx, "renders: %s enables no render\n", rn_host(sx)); return -2; }
    return 0;
}

/* ---- the public functions ---- */
int mosaic_render_count(const MosaicCtx *sx) { return sx->nrnd; }
const char *mosaic_render_name(const MosaicCtx *sx, int id) { return id >= 0 && id < sx->nrnd ? sx->rnd[id].name : NULL; }
int mosaic_render_steps(const MosaicCtx *sx, int id, const MosaicRenderStep **steps) {
    if (id < 0 || id >= sx->nrnd) { if (steps) *steps = NULL; return -1; }
    if (steps) *steps = sx->rnd[id].st;
    return sx->rnd[id].n;
}
int mosaic_render_maxlen(const MosaicCtx *sx, int id, int len) {
    if (id < 0 || id >= sx->nrnd || len < 0) return -1;
    size_t n = (size_t)len, mx = n;                                          /* mx: the biggest string of the chain (the two buffers of mosaic_render must hold every step) */
    for (int k = 0; k < sx->rnd[id].n; k++) {
        const MosaicRenderStep *st = &sx->rnd[id].st[k];
        n = fn_maxlen(st, n);
        if (n > mx) mx = n;
        if (mx > (size_t)INT_MAX / 8) return INT_MAX / 2;
    }
    return (int)mx + 1;
}
int mosaic_render(const MosaicCtx *sx, int id, const char *s, int len, char *out, int cap) { MOSAIC_CUR((MosaicCtx *)sx);      /* (the context in use: its messages if the memory runs out) */
    if (id < 0 || id >= sx->nrnd || len < 0 || cap < 1) return -1;
    const MosaicRender *r = &sx->rnd[id];
    if (r->n == 0) { if (len + 1 > cap) return -1; memcpy(out, s, (size_t)len); out[len] = 0; return len; }
    int need = mosaic_render_maxlen(sx, id, len); if (need < 0 || need > cap) return -1;
    char stackbuf[4096]; char *tmp = need <= (int)sizeof stackbuf ? stackbuf : (char *)xmalloc((size_t)need);
    const char *in = s; int n = len; char *a = r->n % 2 ? out : tmp, *b = r->n % 2 ? tmp : out;      /* the last step writes into out */
    for (int k = 0; k < r->n; k++) { n = fn_apply(sx, &r->st[k], in, n, a); in = a; char *t = a; a = b; b = t; }
    if (tmp != stackbuf) free(tmp);
    return n;
}
int mosaic_render_step(const MosaicCtx *sx, const MosaicRenderStep *st, const char *s, int len, char *out, int cap) { MOSAIC_CUR((MosaicCtx *)sx);
    return len < 0 || fn_maxlen(st, (size_t)len) >= (size_t)cap ? -1 : fn_apply(sx, st, s, len, out);
}
