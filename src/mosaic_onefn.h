/* mosaic_onefn.h - the functions "one string in, one string out": the list that [@renders] and the sets share:
 *   uppercase lowercase capitalize swapcase reverse deaccent trim mirror double rotate(K) pad(N, C) interleave(K, TEXT) left(n) right(n) repeat(n) replace({...}) md5 sha1 sha256 sha512
 * (in a set left, right and repeat take (min, max) too: they are read as substring and as the repeat of fx_pass). The numbers can be calculations on the string the function is applied to
 * (len, bytes, count(...)): a value outside the field of the function leaves the string as it is. A step is a MosaicRenderStep (op, a, text). In [@renders] the
 * step REPLACES the string; in the sets the same code (fx_pass) gives the variant of every string, which is added to the others, or replaces them with 'only'. Only the code that
 * computes the result is here: the words with arguments are read by the header (hc_word, also for a chain: ch_fn), the buffers are the caller's: fn_maxlen(st, n) bytes (without
 * the NUL) are enough for the result of a string of n bytes. */

/* THE WORDS of the functions that give one string and take no arguments, with their step (the words with arguments are rows of the header, HC_FNS) */
typedef struct { int kw, op, a; } FnWord;
static const FnWord FN_WORDS[] = {
    { LXK_UPPERCASE, MOSAIC_RS_UPPER, 0 }, { LXK_LOWERCASE, MOSAIC_RS_LOWER, 0 }, { LXK_CAPITALIZE, MOSAIC_RS_CAPITALIZE, 0 }, { LXK_SWAPCASE, MOSAIC_RS_SWAPCASE, 0 },
    { LXK_REVERSE, MOSAIC_RS_REVERSE, 0 }, { LXK_DEACCENT, MOSAIC_RS_DEACCENT, 0 }, { LXK_TRIM, MOSAIC_RS_TRIM, 0 }, { LXK_MIRROR, MOSAIC_RS_MIRROR, 0 }, { LXK_DOUBLE, MOSAIC_RS_DOUBLE, 0 },
    { LXK_MD5, MOSAIC_RS_HASH, MOSAIC_HASH_MD5 }, { LXK_SHA1, MOSAIC_RS_HASH, MOSAIC_HASH_SHA1 }, { LXK_SHA256, MOSAIC_RS_HASH, MOSAIC_HASH_SHA256 },
    { LXK_SHA512, MOSAIC_RS_HASH, MOSAIC_HASH_SHA512 }, { 0, 0, 0 } };
static const FnWord *fn_word(int kw) { for (int i = 0; FN_WORDS[i].kw; i++) if (FN_WORDS[i].kw == kw) return &FN_WORDS[i]; return NULL; }
/* THE WORD OF A STEP (op, a): its row above, or the word of a function with a number (a row of the header, HC_FNS); the renders and --parse-dump name the steps with it */
static const char *fn_op_word(int op, int a) {
    static const int NUMW[][2] = { { MOSAIC_RS_ROTATE, LXK_ROTATE }, { MOSAIC_RS_PAD, LXK_PAD }, { MOSAIC_RS_INTERLEAVE, LXK_INTERLEAVE }, { MOSAIC_RS_LEFT, LXK_LEFT }, { MOSAIC_RS_RIGHT, LXK_RIGHT }, { MOSAIC_RS_REPEAT, LXK_REPEAT }, { MOSAIC_RS_REPLACE, LXK_REPLACE } };
    for (int i = 0; FN_WORDS[i].kw; i++) if (FN_WORDS[i].op == op && FN_WORDS[i].a == a) return LX_WORDTAB[FN_WORDS[i].kw].w;
    for (size_t i = 0; i < sizeof NUMW / sizeof NUMW[0]; i++) if (NUMW[i][0] == op) return LX_WORDTAB[NUMW[i][1]].w;
    return "?";
}
static void fn_quoted(Sb *b, const char *t) { sb_add(b, "\""); for (const char *c = t; *c; c++) { if (*c == '"' || *c == '\\') sb_add(b, "\\"); sb_add(b, "%c", *c); } sb_add(b, "\""); }   /* a text in quotes, as it is written */
static int fn_nchars(const char *v, int n) { int nch = 0; for (int i = 0; i < n; nch++) i += u8_clen((const unsigned char *)v + i, n - i); return nch; }
/* the field of the number of each function: a value outside it is an error in the text; a number that depends on len and falls outside it leaves the string as it is (repeat: nothing) */
static int fn_ok_rot(long k) { return k != 0 && k >= -100000 && k <= 100000; }        /* rotate(K) */
static int fn_ok_rep(long r) { return r >= 2 && r <= 100; }                           /* repeat(n) */
static int fn_ok_pad(long N) { return N != 0 && N >= -4096 && N <= 4096; }            /* pad(N, CHAR) */
static int fn_ok_il(long K) { return K >= 1; }                                        /* interleave(K, TEXT) */
static int fn_skip(const char *v, int n, long k) { int cut = 0; for (long q = 0; q < k; q++) cut += u8_clen((const unsigned char *)v + cut, n - cut); return cut; }   /* the byte where the first k characters end */
static int fn_rot_apply(const char *v, int n, int cut, char *o) { memcpy(o, v + cut, (size_t)(n - cut)); memcpy(o + (n - cut), v, (size_t)cut); o[n] = 0; return n; }
static int fn_mirror(const char *v, int n, char *o) { memcpy(o, v, (size_t)n); u8_reverse(v, n, o + n); o[2 * n] = 0; return 2 * n; }        /* the string followed by its reverse */
static int fn_double(const char *v, int n, char *o) {                                                                                  /* every character twice */
    int m = 0;
    for (int i = 0; i < n; ) { int l = u8_clen((const unsigned char *)v + i, n - i); memcpy(o + m, v + i, (size_t)l); m += l; memcpy(o + m, v + i, (size_t)l); m += l; i += l; }
    o[m] = 0; return m;
}
static int fn_trim(const char *v, int n, char *o) {                                                                                    /* no space at the ends, one between the words */
    int m = 0;
    for (int i = 0; i < n; i++) if (v[i] != ' ' || (m > 0 && o[m - 1] != ' ')) o[m++] = v[i];
    if (m > 0 && o[m - 1] == ' ') m--;
    o[m] = 0; return m;
}
/* pad(N, C): up to |N| characters with the character C (cl bytes); N > 0 on the right, N < 0 on the left; a string that is long enough stays as it is */
static int fn_pad(const char *v, int n, long N, const char *C, char *o) {
    int cl = (int)strlen(C); long want = N > 0 ? N : -N, nch = fn_nchars(v, n);
    long fill = want > nch ? want - nch : 0;
    if (N > 0) { memcpy(o, v, (size_t)n); for (long q = 0; q < fill; q++) memcpy(o + n + q * cl, C, (size_t)cl); }
    else { for (long q = 0; q < fill; q++) memcpy(o + q * cl, C, (size_t)cl); memcpy(o + fill * cl, v, (size_t)n); }
    o[n + fill * cl] = 0; return (int)(n + fill * cl);
}
/* interleave(K, TEXT): TEXT after every K characters, never at the end */
static int fn_interleave(const char *v, int n, const char *T, long K, char *o) {
    int tl = (int)strlen(T), m = 0, q = 0;
    for (int i = 0; i < n; q++) { int l = u8_clen((const unsigned char *)v + i, n - i); if (q > 0 && q % K == 0) { memcpy(o + m, T, (size_t)tl); m += tl; } memcpy(o + m, v + i, (size_t)l); m += l; i += l; }
    o[m] = 0; return m;
}
/* replacements: the rule with the longest left side that matches at s+i (index, or -1); of two rules with the same left side, the last one (E14): among those that start with s[i],
 * the last one first */
static int replace_match(const ReplaceList *L, const char *s, int n, int i) {
    int best = -1, bl = 0;
    for (int r = L->lead[(unsigned char)s[i]] - 1; r >= 0; r = L->nxt[r] - 1) { int l = L->flen[r]; if (l > bl && i + l <= n && !memcmp(s + i, L->from[r], (size_t)l)) { best = r; bl = l; } }
    return best;
}
/* replace({...}): all the occurrences replaced in one go (the inserted text is not re-examined). out must have n * tmax + 1 bytes */
static int replace_all(const ReplaceList *L, const char *s, int n, char *out) {
    int m = 0;
    for (int i = 0; i < n; ) {
        int r = replace_match(L, s, n, i);
        if (r < 0) out[m++] = s[i++];
        else { memcpy(out + m, L->to[r], (size_t)L->tlen[r]); m += L->tlen[r]; i += L->flen[r]; }
    }
    out[m] = 0; return m;
}
/* the bytes (without the NUL) that the result of the step can have for an input of n bytes */
static size_t fn_maxlen(const MosaicRenderStep *st, size_t n) {
    switch (st->op) {
    case MOSAIC_RS_HASH: return 128;
    case MOSAIC_RS_UPPER: case MOSAIC_RS_LOWER: case MOSAIC_RS_CAPITALIZE: case MOSAIC_RS_SWAPCASE: case MOSAIC_RS_DEACCENT: return n * 4 + 4;
    case MOSAIC_RS_MIRROR: case MOSAIC_RS_DOUBLE: return n * 2 + 2;
    case MOSAIC_RS_INTERLEAVE: return n + (n / (st->expr ? 1 : (size_t)st->a) + 1) * strlen(st->text) + 1;
    case MOSAIC_RS_PAD: return n + (size_t)(st->expr ? 4096 : st->a > 0 ? st->a : -st->a) * strlen(st->text) + 1;
    case MOSAIC_RS_REPEAT: return n * (size_t)(st->expr ? 100 : st->a) + 1;
    case MOSAIC_RS_REPLACE: return n * (size_t)((const ReplaceList *)st->code)->tmax + 1;
    default: return n + 1;
    }
}
/* the step on in (n bytes) -> out (room for fn_maxlen + 1 bytes); returns the length. in and out are different */
static int fn_apply(const MosaicCtx *sx, const MosaicRenderStep *st, const char *in, int n, char *out) {
    long a = st->a; int nch;
    if (st->expr) {                                                                                  /* the number is a calculation on the string: outside the field of the function the string stays as it is */
        int ok = !nx_eval((const NumX *)st->code, in, &a);
        if (ok) switch (st->op) { case MOSAIC_RS_ROTATE: ok = fn_ok_rot(a); break; case MOSAIC_RS_PAD: ok = fn_ok_pad(a); break; case MOSAIC_RS_INTERLEAVE: ok = fn_ok_il(a); if (a > 1000000) a = 1000000; break;
                                  case MOSAIC_RS_REPEAT: ok = !a || fn_ok_rep(a); break; default: break; }
        if (!ok) { memcpy(out, in, (size_t)n); out[n] = 0; return n; }
    }
    switch (st->op) {
    case MOSAIC_RS_HASH: return mosaic_hash_hex(&sx->hash, st->a, in, (size_t)n, out);
    case MOSAIC_RS_UPPER: return u8_case(in, n, out, 1);
    case MOSAIC_RS_LOWER: return u8_case(in, n, out, 0);
    case MOSAIC_RS_CAPITALIZE: return u8_case(in, n, out, 2);
    case MOSAIC_RS_SWAPCASE: return u8_case(in, n, out, 3);
    case MOSAIC_RS_DEACCENT: return u8_deaccent(in, n, out);
    case MOSAIC_RS_TRIM: return fn_trim(in, n, out);
    case MOSAIC_RS_REVERSE: return u8_reverse(in, n, out);
    case MOSAIC_RS_MIRROR: return fn_mirror(in, n, out);
    case MOSAIC_RS_DOUBLE: return fn_double(in, n, out);
    case MOSAIC_RS_ROTATE: nch = fn_nchars(in, n); return fn_rot_apply(in, n, nch < 2 ? 0 : fn_skip(in, n, ((a % nch) + nch) % nch), out);
    case MOSAIC_RS_PAD: return fn_pad(in, n, a, st->text, out);
    case MOSAIC_RS_INTERLEAVE: return fn_interleave(in, n, st->text, a, out);
    case MOSAIC_RS_REPEAT: for (long q = 0; q < a; q++) memcpy(out + q * n, in, (size_t)n); out[a * n] = 0; return (int)(a * n);
    case MOSAIC_RS_REPLACE: return replace_all((const ReplaceList *)st->code, in, n, out);
    case MOSAIC_RS_LEFT: case MOSAIC_RS_RIGHT: {                                   /* the first / the last a characters (none: the empty text; the string as it is if a < 0 or there are not more) */
        nch = fn_nchars(in, n); if (a < 0 || a >= nch) a = nch;
        int right = st->op == MOSAIC_RS_RIGHT, from = right ? fn_skip(in, n, nch - a) : 0, m = right ? n - from : fn_skip(in, n, a);
        memcpy(out, in + from, (size_t)m); out[m] = 0; return m;
    }
    default: memcpy(out, in, (size_t)n); out[n] = 0; return n;
    }
}
