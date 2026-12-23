/* mosaic_regex.h - a small regular-expression engine for the predicate  matches("pattern")  of the conditions.
 *
 * Why hand-made: the POSIX regex library is not available in MinGW and its worst-case performance is not guaranteed. Here the search is an automaton simulation
 * (Pike style) with time O(length of the text x size of the pattern): no pattern, however odd, can hang the program.
 *
 * Syntax (a subset of the usual one, on UTF-8 text by whole CHARACTERS):
 *     x          the character x                   .          any character
 *     [abc] [a-z0-9] [^abc]                        a character in the class / outside the class (inside, \d \w \s and the escapes can be used)
 *     \d \D      digit / non-digit (ASCII)        \w \W      ASCII letter, digit or _  /  everything else        \s \S   space, tab, newline  /  everything else
 *     \. \* \\ ...  the sign itself               \n \t \r \uXXXX \u{X...}   the escapes of every text; another letter or digit is an error
 *     ^  $       start / end of the text
 *     a|b        one or the other                 ( ... )    group (non-capturing)
 *     * + ?      zero or more, one or more, zero or one      {m}  {m,}  {m,n}    repetitions (at most 100)
 *     (?i) at the start of the pattern: ASCII upper and lower case are equal.
 *     \1 ... \9 (a back-reference: the same text a group found) is an error: an automaton cannot do it, and it is not read as the digit.
 * The search is "anywhere in the text" (like grep): for the whole text write ^...$. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

enum { RX_CHAR, RX_ANY, RX_CLASS, RX_SPLIT, RX_JMP, RX_BOL, RX_EOL, RX_MATCH };
typedef struct { int op, a, b; } RxI;
typedef struct { int neg, n; uint32_t (*r)[2]; } RxCls;
typedef struct RxProg { RxI *code; int n; RxCls *cls; int ncls; int icase; unsigned char (*tab)[128], *fin, q0; } RxProg;     /* tab: the automaton as a table for ASCII text (rx_table; NULL: too many states), fin[q]: the text can end in q */

enum { RN_CHAR, RN_ANY, RN_CLS, RN_CAT, RN_ALT, RN_STAR, RN_PLUS, RN_QUES, RN_REP, RN_BOL, RN_EOL, RN_EMPTY };
typedef struct RxN { int t, a, m, n; struct RxN *x, *y; } RxN;
typedef struct { const unsigned char *p, *e; char *err; size_t errn; int bad; RxProg *prog; int icase; int size; } RxP;

static uint32_t rx_dec(const unsigned char *p, const unsigned char *e, int *len) {     /* one character as u8_clen sees it (mosaic_util.h): a byte that is not valid UTF-8 stands for itself */
    int l = u8_clen(p, e - p > 4 ? 4 : (int)(e - p)); *len = l;
    return l == 1 ? p[0] : u8_dec(p, l);
}
#define RX_BAD "invalid regular expression"
static void rx_fail(RxP *q, const char *msg) { if (!q->bad) { q->bad = 1; snprintf(q->err, q->errn, "%s", msg); } }
static RxN *rx_node(RxP *q, int t, RxN *x, RxN *y) { RxN *n = (RxN *)xcalloc(1, sizeof *n); n->t = t; n->x = x; n->y = y; (void)q; return n; }
static void rx_nfree(RxN *n) { if (!n) return; rx_nfree(n->x); rx_nfree(n->y); free(n); }
static int rx_newcls(RxP *q) {
    RxProg *g = q->prog; g->cls = (RxCls *)xrealloc(g->cls, sizeof(RxCls) * (size_t)(g->ncls + 1));
    memset(&g->cls[g->ncls], 0, sizeof(RxCls)); return g->ncls++;
}
static void rx_cadd(RxCls *c, uint32_t lo, uint32_t hi) { c->r = (uint32_t (*)[2])realloc(c->r, sizeof(uint32_t[2]) * (size_t)(c->n + 1)); if (!c->r) oom(); c->r[c->n][0] = lo; c->r[c->n][1] = hi; c->n++; }
/* the class of an escape \d \w \s (neg = the uppercase version); 0 = not a class */
static int rx_shorthand(int ch, RxCls *c, int *neg) {
    *neg = 0;
    switch (ch) {
    case 'D': *neg = 1; /* fallthrough */
    case 'd': rx_cadd(c, '0', '9'); return 1;
    case 'W': *neg = 1; /* fallthrough */
    case 'w': rx_cadd(c, 'a', 'z'); rx_cadd(c, 'A', 'Z'); rx_cadd(c, '0', '9'); rx_cadd(c, '_', '_'); return 1;
    case 'S': *neg = 1; /* fallthrough */
    case 's': rx_cadd(c, ' ', ' '); rx_cadd(c, '\t', '\r'); return 1;
    }
    return 0;
}
/* the character of an escape that is not a class, q->p after its '\\': the escapes are those of every text (lx_esc) */
static uint32_t rx_escape_char(RxP *q) {
    char o[4], m[24]; int l, bad, k = lx_esc((const char *)q->p - 1, 0, (size_t)(q->e - q->p) + 1, o, &l, &bad), sign = k && o[0] == (char)*q->p;
    if (!k) { snprintf(m, sizeof m, "wrong escape \\%c", *q->p); rx_fail(q, m); return 0; }
    uint32_t c = sign ? rx_dec(q->p, q->e, &l) : rx_dec((const unsigned char *)o, (const unsigned char *)o + l, &l);          /* (a sign is a whole character, also outside ASCII) */
    q->p += sign ? l : k - 1; return c;
}
static RxN *rx_alt(RxP *q);
static RxN *rx_atom(RxP *q) {
    if (q->p >= q->e) return rx_node(q, RN_EMPTY, NULL, NULL);
    int l; uint32_t c;
    if (*q->p == '(') {
        q->p++; RxN *x = rx_alt(q);
        if (q->p >= q->e || *q->p != ')') { rx_fail(q, RX_BAD); return x; }
        q->p++; return x;
    }
    if (*q->p == '.') { q->p++; return rx_node(q, RN_ANY, NULL, NULL); }
    if (*q->p == '^') { q->p++; return rx_node(q, RN_BOL, NULL, NULL); }
    if (*q->p == '$') { q->p++; return rx_node(q, RN_EOL, NULL, NULL); }
    if (*q->p == '[') {
        q->p++; int ci = rx_newcls(q); RxCls *cl = &q->prog->cls[ci]; int first = 1;
        if (q->p < q->e && *q->p == '^') { cl->neg = 1; q->p++; }
        for (;;) {
            if (q->p >= q->e) { rx_fail(q, RX_BAD); break; }
            if (*q->p == ']' && !first) { q->p++; break; }
            first = 0; uint32_t lo;
            if (*q->p == '\\') {
                q->p++; if (q->p >= q->e) { rx_fail(q, RX_BAD); break; }
                int neg; RxCls tmp; memset(&tmp, 0, sizeof tmp);
                if (rx_shorthand(*q->p, &tmp, &neg)) {
                    if (neg) { rx_fail(q, RX_BAD); free(tmp.r); break; }
                    for (int k = 0; k < tmp.n; k++) rx_cadd(cl, tmp.r[k][0], tmp.r[k][1]);
                    free(tmp.r); q->p++; continue;
                }
                lo = rx_escape_char(q);
            } else { lo = rx_dec(q->p, q->e, &l); q->p += l; }
            uint32_t hi = lo;
            if (q->p + 1 < q->e && *q->p == '-' && q->p[1] != ']') {
                q->p++; if (*q->p == '\\') { q->p++; if (q->p >= q->e) { rx_fail(q, RX_BAD); break; } hi = rx_escape_char(q); }
                else { hi = rx_dec(q->p, q->e, &l); q->p += l; }
                if (hi < lo) { rx_fail(q, RX_BAD); break; }
            }
            rx_cadd(cl, lo, hi);
        }
        RxN *n = rx_node(q, RN_CLS, NULL, NULL); n->a = ci; return n;
    }
    if (*q->p == '\\') {
        q->p++; if (q->p >= q->e) { rx_fail(q, RX_BAD); return rx_node(q, RN_EMPTY, NULL, NULL); }
        if (*q->p >= '1' && *q->p <= '9') { rx_fail(q, "back-references are not supported"); return rx_node(q, RN_EMPTY, NULL, NULL); }
        int ci = rx_newcls(q), neg; RxCls *cl = &q->prog->cls[ci];
        if (rx_shorthand(*q->p, cl, &neg)) { cl->neg = neg; q->p++; RxN *n = rx_node(q, RN_CLS, NULL, NULL); n->a = ci; return n; }
        q->prog->ncls--;                                                        /* it was not a class: the one just opened is removed */
        free(cl->r);
        c = rx_escape_char(q); RxN *n = rx_node(q, RN_CHAR, NULL, NULL); n->a = (int)c; return n;
    }
    if (*q->p == '*' || *q->p == '+' || *q->p == '?') { rx_fail(q, RX_BAD); q->p++; return rx_node(q, RN_EMPTY, NULL, NULL); }
    c = rx_dec(q->p, q->e, &l); q->p += l;
    RxN *n = rx_node(q, RN_CHAR, NULL, NULL); n->a = (int)c; return n;
}
static RxN *rx_rep(RxP *q) {
    RxN *x = rx_atom(q);
    for (;;) {
        if (q->p >= q->e || q->bad) return x;
        if (*q->p == '*') { q->p++; x = rx_node(q, RN_STAR, x, NULL); }
        else if (*q->p == '+') { q->p++; x = rx_node(q, RN_PLUS, x, NULL); }
        else if (*q->p == '?') { q->p++; x = rx_node(q, RN_QUES, x, NULL); }
        else if (*q->p == '{') {
            const unsigned char *s = q->p + 1; char *e1; long m = strtol((const char *)s, &e1, 10), n = m;
            if (e1 == (const char *)s) { rx_fail(q, RX_BAD); return x; }
            if (*e1 == ',') { e1++; if (*e1 == '}') n = -1; else { char *e2; n = strtol(e1, &e2, 10); if (e2 == e1) { rx_fail(q, RX_BAD); return x; } e1 = e2; } }
            if (*e1 != '}') { rx_fail(q, RX_BAD); return x; }
            if (m < 0 || m > 100 || n > 100 || (n >= 0 && n < m)) { rx_fail(q, RX_BAD); return x; }
            q->p = (const unsigned char *)e1 + 1; RxN *r = rx_node(q, RN_REP, x, NULL); r->m = (int)m; r->n = (int)n; x = r;
        } else return x;
    }
}
static RxN *rx_cat(RxP *q) {
    RxN *x = NULL;
    while (q->p < q->e && *q->p != '|' && *q->p != ')' && !q->bad) { RxN *y = rx_rep(q); x = x ? rx_node(q, RN_CAT, x, y) : y; }
    return x ? x : rx_node(q, RN_EMPTY, NULL, NULL);
}
static RxN *rx_alt(RxP *q) {
    RxN *x = rx_cat(q);
    while (q->p < q->e && *q->p == '|' && !q->bad) { q->p++; RxN *y = rx_cat(q); x = rx_node(q, RN_ALT, x, y); }
    return x;
}
static int rx_emit(RxP *q, int op, int a, int b) {
    RxProg *g = q->prog;
    if (g->n >= 20000) { rx_fail(q, "the pattern is too large"); return 0; }
    g->code = (RxI *)xrealloc(g->code, sizeof(RxI) * (size_t)(g->n + 1));
    g->code[g->n].op = op; g->code[g->n].a = a; g->code[g->n].b = b; return g->n++;
}
static void rx_gen(RxP *q, const RxN *n) {
    if (!n || q->bad) return;
    RxProg *g = q->prog; int s1, s2;
    switch (n->t) {
    case RN_CHAR: rx_emit(q, RX_CHAR, n->a, 0); break;
    case RN_ANY: rx_emit(q, RX_ANY, 0, 0); break;
    case RN_CLS: rx_emit(q, RX_CLASS, n->a, 0); break;
    case RN_BOL: rx_emit(q, RX_BOL, 0, 0); break;
    case RN_EOL: rx_emit(q, RX_EOL, 0, 0); break;
    case RN_EMPTY: break;
    case RN_CAT: rx_gen(q, n->x); rx_gen(q, n->y); break;
    case RN_ALT: s1 = rx_emit(q, RX_SPLIT, 0, 0); g->code[s1].a = g->n; rx_gen(q, n->x); s2 = rx_emit(q, RX_JMP, 0, 0); g->code[s1].b = g->n; rx_gen(q, n->y); g->code[s2].a = g->n; break;
    case RN_STAR: s1 = rx_emit(q, RX_SPLIT, 0, 0); g->code[s1].a = g->n; rx_gen(q, n->x); s2 = rx_emit(q, RX_JMP, s1, 0); (void)s2; g->code[s1].b = g->n; break;
    case RN_PLUS: s1 = g->n; rx_gen(q, n->x); s2 = rx_emit(q, RX_SPLIT, s1, 0); g->code[s2].b = g->n; break;
    case RN_QUES: s1 = rx_emit(q, RX_SPLIT, 0, 0); g->code[s1].a = g->n; rx_gen(q, n->x); g->code[s1].b = g->n; break;
    case RN_REP:
        for (int k = 0; k < n->m; k++) rx_gen(q, n->x);
        if (n->n < 0) { s1 = rx_emit(q, RX_SPLIT, 0, 0); g->code[s1].a = g->n; rx_gen(q, n->x); rx_emit(q, RX_JMP, s1, 0); g->code[s1].b = g->n; }
        else for (int k = n->m; k < n->n; k++) { s1 = rx_emit(q, RX_SPLIT, 0, 0); g->code[s1].a = g->n; rx_gen(q, n->x); g->code[s1].b = g->n; }
        break;
    }
}
static void rx_free(RxProg *p) { if (!p) return; for (int i = 0; i < p->ncls; i++) free(p->cls[i].r); free(p->cls); free(p->code); free(p->tab); free(p->fin); free(p); }
static inline uint32_t rx_fold(uint32_t c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
static int rx_class_has(const RxProg *g, const RxCls *c, uint32_t ch) {
    int in = 0;
    for (int k = 0; k < c->n && !in; k++) in = ch >= c->r[k][0] && ch <= c->r[k][1];
    if (!in && g->icase && ch < 128) { uint32_t o = (ch >= 'a' && ch <= 'z') ? ch - 32 : ((ch >= 'A' && ch <= 'Z') ? ch + 32 : ch); for (int k = 0; k < c->n && !in; k++) in = o >= c->r[k][0] && o <= c->r[k][1]; }
    return in != c->neg;
}
/* adds thread pc to round 'gen' (and those reachable without consuming characters). at_start / at_end: the position is the start / the end of the text */
static void rx_add(const RxProg *g, int *list, int *nl, int *mark, int gen, int pc0, int at_start, int at_end, int *stk) {
    int sp = 0; stk[sp++] = pc0;
    while (sp) {
        int pc = stk[--sp];
        if (mark[pc] == gen) continue;
        mark[pc] = gen;
        const RxI *i = &g->code[pc];
        switch (i->op) {
        case RX_JMP: stk[sp++] = i->a; break;
        case RX_SPLIT: stk[sp++] = i->b; stk[sp++] = i->a; break;
        case RX_BOL: if (at_start) stk[sp++] = pc + 1; break;
        case RX_EOL: if (at_end < 0) list[(*nl)++] = pc; else if (at_end) stk[sp++] = pc + 1; break;     /* (-1: it is not known yet, rx_table) */
        default: list[(*nl)++] = pc; break;
        }
    }
}
static int rx_takes(const RxProg *g, const RxI *i, uint32_t ch) { return i->op == RX_ANY || (i->op == RX_CLASS ? rx_class_has(g, &g->cls[i->a], ch) : i->op == RX_CHAR && (g->icase ? rx_fold(ch) == rx_fold((uint32_t)i->a) : ch == (uint32_t)i->a)); }
/* THE TABLE: a state is the set of the instructions where the automaton can be after some text (every position is also a start: the search is anywhere); state 0 = found */
enum { RX_STATES = 255 };
static void rx_table(RxProg *g) {
    int n = g->n, ns = 2, gen = 0, *mark = (int *)xcalloc((size_t)(5 * n + 8), sizeof(int)), *l = mark + n, *stk = l + n + 2, nl = 0;
    unsigned char *in = (unsigned char *)xcalloc((size_t)(RX_STATES + 1) * (size_t)n, 1);                                /* in[q * n + pc]: pc is in the state q */
    g->tab = (unsigned char (*)[128])xcalloc(RX_STATES, 128); g->fin = (unsigned char *)xcalloc(RX_STATES, 1);
    rx_add(g, l, &nl, mark, ++gen, 0, 1, -1, stk); g->q0 = 1; for (int k = 0; k < nl; k++) { in[n + l[k]] = 1; if (g->code[l[k]].op == RX_MATCH) g->q0 = 0; }
    for (int q = 1; q < ns && ns < RX_STATES; q++) {
        nl = 0; gen++; for (int pc = 0; pc < n; pc++) if (in[q * n + pc]) rx_add(g, l, &nl, mark, gen, pc, 0, 1, stk);      /* the text ends here */
        for (int k = 0; k < nl; k++) g->fin[q] |= g->code[l[k]].op == RX_MATCH;
        for (int ch = 0; ch < 128; ch++) {
            unsigned char *to = in + ns * n; int z = 1, found = 0; nl = 0; gen++; memset(to, 0, (size_t)n);
            for (int pc = 0; pc < n; pc++) if (in[q * n + pc] && rx_takes(g, &g->code[pc], (uint32_t)ch)) rx_add(g, l, &nl, mark, gen, pc + 1, 0, -1, stk);
            rx_add(g, l, &nl, mark, gen, 0, 0, -1, stk);
            for (int k = 0; k < nl; k++) { to[l[k]] = 1; found |= g->code[l[k]].op == RX_MATCH; }
            if (!found) { while (memcmp(in + z * n, to, (size_t)n)) z++; ns += z == ns; } else z = 0;
            g->tab[q][ch] = (unsigned char)z; if (ns == RX_STATES) break;
        }
    }
    if (ns == RX_STATES) { free(g->tab); g->tab = NULL; }
    free(in); free(mark);
}
/* compiles the pattern pat. NULL = error (described in err) */
static RxProg *rx_compile(const char *pat, char *err, size_t errn) {
    RxProg *g = (RxProg *)xcalloc(1, sizeof *g);
    RxP q; memset(&q, 0, sizeof q); q.err = err; q.errn = errn; q.prog = g; err[0] = 0;
    if (!strncmp(pat, "(?i)", 4)) { g->icase = 1; pat += 4; }
    q.p = (const unsigned char *)pat; q.e = q.p + strlen(pat);
    RxN *root = rx_alt(&q);
    if (!q.bad && q.p < q.e) rx_fail(&q, RX_BAD);
    if (!q.bad) { rx_gen(&q, root); rx_emit(&q, RX_MATCH, 0, 0); }
    rx_nfree(root);
    if (q.bad) { rx_free(g); return NULL; }
    rx_table(g); return g;
}
/* 1 if the pattern occurs anywhere in s */
static int rx_search(const RxProg *g, const char *s) {
    if (g->tab) {
        unsigned q = g->q0; const unsigned char *c = (const unsigned char *)s;
        for (; q && *c && *c < 128; c++) q = g->tab[q][*c];
        if (!q || !*c) return !q || g->fin[q];
    }
    int n = g->n; int small = n <= 1024;
    int sbuf[5 * 1024 + 16]; int *buf = small ? sbuf : (int *)malloc(sizeof(int) * (size_t)(5 * n + 16)); if (!buf) oom();
    int *cl = buf, *nlst = buf + n, *mark = buf + 2 * n, *stk = buf + 3 * n + 4;               /* stk: up to 2 entries per instruction */ int ncl = 0, nnl = 0, gen = 0, res = 0;
    for (int i = 0; i < n; i++) mark[i] = 0;
    const unsigned char *p = (const unsigned char *)s, *e = p + strlen(s);
    int at_start = 1; gen = 1;
    for (;;) {
        int at_end = p >= e;
        rx_add(g, cl, &ncl, mark, gen, 0, at_start, at_end, stk);                       /* another start here: the search is anywhere in the text */
        uint32_t ch = 0; int l = 0; if (!at_end) ch = rx_dec(p, e, &l);
        int next_end = !at_end && (p + l >= e);
        gen++; nnl = 0;
        for (int k = 0; k < ncl; k++) {
            const RxI *i = &g->code[cl[k]];
            if (i->op == RX_MATCH) { res = 1; goto done; }
            if (at_end) continue;
            if (rx_takes(g, i, ch)) rx_add(g, nlst, &nnl, mark, gen, cl[k] + 1, 0, next_end, stk);
        }
        if (at_end) break;
        { int *t = cl; cl = nlst; nlst = t; ncl = nnl; }
        p += l; at_start = 0;
    }
done:
    if (!small) free(buf);
    return res;
}
