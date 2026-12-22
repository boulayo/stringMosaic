/* mosaic_pieceexpr.h - THE PIECES OF A TEXT and count(P) of a text. A piece is a character, or an element of several characters of the sets that the condition names (the
 * longest that matches wins), or the part between two separators (units("-")). A piece is an object like those of a pick: a condition on it is a condition like the others (XN,
 * read by the binder at the level of a piece, LVL_PIECE), which sees its text, its place pos (from 1), the number of pieces n and, with 'pos - 1 in V', a class of another
 * piece. The same conditions are used in two places:
 *   - count(P) in the conditions on a text (where, the candidate, the numeric arguments, an object of a pick): the number of pieces of the text for which P is true;
 *   - the classes of the partitions: classes(V = in {a, e}, O = pos % 2 == 1, W = pos - 1 in V) name SUBSETS of the pieces (a piece can be in several classes), on which
 *     substring, extract and drop work (mosaic_expand.h).
 * Included after mosaic_pickcond.h, whose pe_xobj evaluates count(P) here (pe_tcount, declared in mosaic_internal.h). */

/* does the condition x look at the place of the piece or at the other pieces (then the pieces of a text are listed one by one)? */
static int px_dynamic(const XN *x) { return x && (x->kind == X_CTX || x->kind == X_AT || px_dynamic(x->a) || px_dynamic(x->b) || px_dynamic(x->c)); }
/* the texts of the sets that x names (also through the classes it names), added to out (px_nel of them: px_unique leaves each once) */
static int px_nel(const XN *x) { return x ? (x->kind == X_STRIN ? x->nslist : 0) + px_nel(x->a) + px_nel(x->b) + px_nel(x->c) : 0; }
static void px_elems(const XN *x, char **out, int *n) {
    if (!x) return;
    for (int i = 0; x->kind == X_STRIN && i < x->nslist; i++) out[(*n)++] = x->slist[i];
    px_elems(x->a, out, n); px_elems(x->b, out, n); px_elems(x->c, out, n);
}

/* the strings tok[0..n) (the longest first) by their first byte, as the left sides of replace: ix[b] - 1 is the first that starts with the byte b, ix[256 + k] - 1 the
 * next one after k */
static int *px_index(char *const *tok, int n) {
    int *ix = (int *)xcalloc(256 + (size_t)n, sizeof(int));
    for (int k = n - 1; k >= 0; k--) { int *h = &ix[(unsigned char)tok[k][0]]; ix[256 + k] = *h; *h = k + 1; }
    return ix;
}
/* the longest of the strings tok (indexed by ix) that starts s: its index, and in *len its bytes; -1 if none */
static inline int px_match(const char *s, char *const *tok, const int *ix, int *len) {
    for (int k = ix[(unsigned char)*s] - 1; k >= 0; k = ix[256 + k] - 1) { int l = 0; while (tok[k][l] && s[l] == tok[k][l]) l++; if (!tok[k][l]) { *len = l; return k; } }
    return -1;
}
/* the pieces of a text: separated by sep (units), otherwise the longest element of the dictionary tok (indexed by ix) that matches at that point, otherwise one character.
 * Returns how many; bs/be have room for strlen(s) + 2 */
static int px_units(const char *s, const char *sep, int seplen, char *const *tok, const int *ix, int *bs, int *be) {
    int slen = (int)strlen(s), n = 0;
    if (seplen) {
        int i = 0;
        for (;;) { const char *f = strstr(s + i, sep); bs[n] = i; be[n] = f ? (int)(f - s) : slen; n++; if (!f) break; i = (int)(f - s) + seplen; }
        return n;
    }
    for (int i = 0, len; i < slen; i += len) {
        if (px_match(s + i, tok, ix, &len) < 0) len = u8_clen((const unsigned char *)s + i, slen - i);
        bs[n] = i; be[n] = i + len; n++;
    }
    return n;
}
/* THE un PIECES OF s (bounds bs, be) AS OBJECTS: each one a string of its own, p[k] that of piece k (in out, which has room for strlen(s) + un + 1 bytes), and e the context of a
 * condition on them: for piece k, z->pos = k + 1 and e->str = p[k] */
static void px_objects(const char *s, const int *bs, const int *be, int un, char *out, const char **p, SlotCtx *z, XEnv *e) {
    for (int k = 0; k < un; k++) { p[k] = out; for (int i = bs[k]; i < be[k]; i++) *out++ = s[i]; *out++ = 0; }
    memset(z, 0, sizeof *z); z->n = un; memset(e, 0, sizeof *e); e->cc = e->ca = e->cb = z; e->cols = p;
}

/* ---------------------------------------------------------------------------------------------------- count(P) of a text */
static int pexpr_cmp_len(const void *a, const void *b) { size_t x = strlen(*(char *const *)a), y = strlen(*(char *const *)b); return x < y ? 1 : (x > y ? -1 : strcmp(*(char *const *)a, *(char *const *)b)); }
static int px_unique(char **el, int n) { qsort(el, (size_t)n, sizeof(char *), pexpr_cmp_len); int u = 0; for (int i = 0; i < n; i++) if (!u || strcmp(el[u - 1], el[i])) el[u++] = el[i]; return u; }   /* the longest first, each once */
static const PartDef pe_noparts = { 0, NULL, NULL, NULL, 0, 0, NULL, NULL };                 /* a set without classes */
/* THE NODE OF count(P) of a text, from the condition t on a piece and the classes d of the set (their strings are pieces too). who: 0 = the whole string (the pieces are those of
 * the classes / units of the set that owns the condition); PE_COLW + k = the piece that column k contributed (characters only) */
static void pe_tcount_fill(XN *x) {                                                          /* (again when the sets named in it get their elements: fx_srefs) */
    const XN *t = (const XN *)x->tsx; const PartDef *d = (const PartDef *)x->pd;
    for (int i = 0; i < x->nslist; i++) free(x->slist[i]);
    free(x->slist); free(x->list); free(x->key); free(x->str); x->key = NULL; x->str = NULL; x->num = 0;
    int n = 0, max = px_nel(t) + d->ntok; char **el = (char **)xmalloc(sizeof(char *) * (size_t)(max + 1)); px_elems(t, el, &n);
    for (int k = 0; k < d->ntok; k++) el[n++] = d->tok[k];                     /* the strings of the other classes of the set are pieces too, as in substring, extract and drop */
    n = px_unique(el, n);                                                                    /* the longest first: the first that matches is the longest */
    x->slist = (char **)xmalloc(sizeof(char *) * (size_t)(n ? n : 1)); x->list = (long long *)xmalloc(sizeof(long long) * (size_t)(n + 1));
    x->nslist = n; x->nlist = n;
    for (int i = 0; i < n; i++) x->slist[i] = xstrdup(el[i]);
    free(el); free(x->ix); x->ix = px_index(x->slist, n);
    if (px_dynamic(t) || d->seplen) {                                                       /* it looks at the position or the pieces are the parts between separators: the pieces of the text are listed */
        x->num = 1; if (d->seplen) x->str = xstrdup(d->sep);
    } else {                                                                                 /* the truth of each piece, and of an ASCII character that no piece matches */
        for (int i = 0; i < n; i++) x->list[i] = pe_xtext(NULL, t, x->slist[i], 0, NULL, 0) != 0;
        x->key = (long long *)xmalloc(sizeof(long long) * 128); x->key[0] = 0;
        for (int c = 1; c < 128; c++) { char ch[2] = { (char)c, 0 }; x->key[c] = pe_xtext(NULL, t, ch, 0, NULL, 0) != 0; }
    }
}
static XN *pe_tcount_make(MosaicCtx *sx, XN *t, const PartDef *d, int who) { XN *x = pe_new(sx, X_TCOUNT, T_N); x->tsx = t; x->pd = d; x->who = who; pe_tcount_fill(x); return x; }
static long long pe_tcount(const XN *n, const char *text) {
    long long c = 0; const char *p = text; const XN *t = (const XN *)n->tsx;
    if (n->num) {                                                                            /* dynamic: the pieces, then each one with its position */
        int slen = (int)strlen(text), bsb[2 * 130]; const char *pb[130]; char cb[2 * 130];          /* short texts: on the stack */
        size_t m = (size_t)slen + 2; char *blk = slen > 128 ? (char *)xmalloc(m * (2 * sizeof(int) + sizeof(char *) + 2)) : NULL;
        int *bs = blk ? (int *)blk : bsb, *be = bs + m; const char **ps = blk ? (const char **)(blk + m * 2 * sizeof(int)) : pb; char *pc = blk ? (char *)(ps + m) : cb;
        int un = px_units(text, n->str, n->str ? (int)strlen(n->str) : 0, n->slist, n->ix, bs, be);
        SlotCtx z; XEnv e; px_objects(text, bs, be, un, pc, ps, &z, &e);
        for (int k = 0; k < un; k++) { if (be[k] - bs[k] == 1 && (unsigned char)text[bs[k]] >= 0x80) continue; z.pos = k + 1; e.str = ps[k]; c += pe_xobj(t, &e) != 0; }      /* a byte that is not valid UTF-8 counts for nothing */
        free(blk);
        return c;
    }
    while (*p) {
        int l, hit = px_match(p, n->slist, n->ix, &l);
        if (hit >= 0) { c += n->list[hit]; p += l; continue; }
        l = (unsigned char)*p < 0x80 ? 1 : u8_clen((const unsigned char *)p, (int)strnlen(p, 4));
        if (l == 1 && (unsigned char)*p >= 0x80) { p++; continue; }                     /* a byte that is not valid UTF-8 counts for nothing */
        if (l == 1) c += n->key[(unsigned char)*p];
        else { char ch[8]; memcpy(ch, p, (size_t)l); ch[l] = 0; c += pe_xtext(NULL, t, ch, 0, NULL, 0) != 0; }
        p += l;
    }
    return c;
}
