/* mosaic_ast.h - THE SYNTAX TREE of the sets language: the grammar of docs/LANGUAGE.md § A read by hand, by recursive descent with precedence
 * climbing for the binary operators, on the tokens of mosaic_lex.h; the canonical text of a tree.
 *
 *   tree       AstNode: a syntactic kind (AK_*), an operator (AO_*), the position of its first token, the text of its token and its children. NO name is resolved: a word is a
 *              name (AK_NAME), not a set, a column or a function of the pick; that is the binder's work. All the nodes of a tree and a copy of its text live in one
 *              arena (AstTree), freed in one go (ast_free).
 *   parser     ast_parse(tree, START, text, line): START says what the text is (an expression, a header, a line of a pick or of a cross, a chain). The errors
 *              carry the byte where they are (the reader prints them with the line, the column and a '^'); the parser stops at the first one, wherever it is.
 *   canonical  ast_print: the text of a tree with the words of the language in lower case (a name that the binder found an object of a pool as written: its case counts; one
 *              that the readers found a name as the names compare it), one space around the binary operators, texts in double quotes (not an element of a list that needs
 *              none) and the parentheses only where the precedence needs them; the signature of the configuration is
 *              computed on it (mosaic_sig.h). ast_parse(ast_print(ast_parse(x))) is the same tree as ast_parse(x), for every text the parser accepts (ast_eq and
 *              --parse-ast: mosaic_pdump.h). */

/* ---------------------------------------------------------------------------------------------------- the tree */
enum {
    AK_NUM, AK_TEXT, AK_NAME, AK_QNAME, AK_BOOL, AK_CALL, AK_LIST, AK_TABLE, AK_RULE, AK_BIN, AK_NOT, AK_NEG, AK_IN, AK_LIKE, AK_MATCHES,
    AK_CASE, AK_WHEN, AK_ELSE, AK_DISTINCT, AK_WHEREARG, AK_PATEL, AK_ANY, AK_BARE, AK_RAW, AK_NAMED, AK_HEADER, AK_GROUP, AK_OPTQ, AK_UNION,
    AK_PICK, AK_WHERE, AK_PICKWHERE, AK_SEP, AK_NKINDS
};
static const char *const AK_NAMES[] = { "num", "text", "name", "qname", "bool", "call", "list", "table", "rule", "bin", "not", "neg", "in", "like", "matches",
    "case", "when", "else", "distinct", "wherearg", "pat", "any", "bare", "raw", "named", "header", "group", "optq", "union",
    "pick", "where", "pickwhere", "sep" };
typedef char ast_kind_names_ok[sizeof AK_NAMES / sizeof AK_NAMES[0] == AK_NKINDS ? 1 : -1];
enum { AO_NONE, AO_OR, AO_AND, AO_EQ, AO_NE, AO_LT, AO_LE, AO_GT, AO_GE, AO_ADD, AO_SUB, AO_MUL, AO_DIV, AO_MOD, AO_POW, AO_IN, AO_LIKE, AO_MATCHES };
static const char *const AO_TEXT[] = { "", "or", "and", "=", "!=", "<", "<=", ">", ">=", "+", "-", "*", "/", "%", "^", "in", "like", "matches" };
#define AF_PAREN 1u          /* written in parentheses (only for the rule 'a comparison does not follow another'; not part of the tree) */
#define AF_IMPLIED 2u        /* in / like / matches without a subject: the subject is implied (the text, the object) */
#define AF_NOT 4u            /* x not in S, x not like P, x not matches P */
#define AF_SUBJ 8u           /* case X when ...: the first child is the subject */
#define AF_REPL 16u          /* pick ... with replacement */
#define AF_BAREFORM 32u      /* where COND without parentheses (the condition takes the rest; the canonical form is where(COND)), a set without its parentheses (a union b) */
#define AF_PER 64u           /* a where line of a pick with 'per NAME' */
#define AF_AT 128u           /* a sep line with 'at CONDITION' */
#define AF_TRUE 512u         /* the boolean true */
#define AF_TRAIL 1024u       /* a list whose last element is empty: {a, } (an error in a condition; not part of the tree) */
#define AF_CASE 2048u        /* a name whose case counts: the binder found it an object of a pool (the canonical text writes it as it is, even if it is a word of the language) */
#define AF_VALUE 4096u       /* a calculation of numbers that the builder of the header read as its value (left(2 + 3) is left(5)): the canonical text writes the value */
#define AF_FOLD 8192u        /* a name that the readers found a name (of a set, a column, a class...): the canonical text writes it as the names compare it */
typedef struct AstNode AstNode;
struct AstNode {
    unsigned char kind, op;  /* AK_*, AO_* */
    unsigned short fl;       /* AF_* */
    int pos;                 /* the byte of the text where the node starts */
    const char *s; int n;    /* the text of its token: a number, a name, a text with its quotes, the word of a call or of a member, a bare or raw text, the repetition of a pattern element,
                                the operator of a binary node, of in, like and matches */
    AstNode *kid, *next;     /* the children, in order */
    unsigned char bk, bt;    /* the binder (mosaic_bind.h): what the node means (BK_*) and its type (T_*); 0 before binding */
    unsigned short bf;       /* the binder: flags (BF_*) */
    int bw;                  /* the binder: whose it is (0 the object, 1 and 2 the objects of a pair, PE_COLW + k a column) or an index */
    long long bv;            /* the binder: a value (a number, a label, a position, an attribute, a property, an operator) */
    void *bx;                /* the binder: what else the lowering needs (a resolved list, a row of the table of the functions) */
    int tb, te;              /* an argument of a call of the header (the value of a named one): its text as written, up to the ',' or the ')' (mosaic_header.h) */
    int xerr, xpos;          /* an argument that must be a number or a condition and is not one: its text read alone has a syntax error, at this byte (reported in its place) */
};
/* the starting symbols: what a text is */
enum { AST_EXPR, AST_HEADER, AST_PICKWHERE, AST_SEP, AST_CHAIN, AST_NSTARTS };
static const char *const AST_START_NAMES[] = { "expr", "header", "pick_where", "sep", "chain" };
typedef struct AstBlk { struct AstBlk *next; size_t used, cap; } AstBlk;    /* a block of the arena (its bytes follow) */
typedef struct AstTree {
    AstBlk *blk;             /* the arena: the nodes and the copy of the text */
    char *src;               /* the text, copied */
    int line, start;         /* the line of the sets file (0: none) and the starting symbol */
    AstNode *root;           /* (a header with an error: the items read before it, ap_header) */
    int nerr, epos;          /* the syntax error (the parser stops at the first one) and its byte */
    char *full; int off;     /* the whole line of the file the text is a part of, as it is written, and where the text starts in it: what every message shows, with the column
                                in it (NULL: the text itself) */
} AstTree;
static void *ast_alloc(AstTree *t, size_t n) {
    n = (n + 7) & ~(size_t)7;
    if (!t->blk || t->blk->used + n > t->blk->cap) { size_t cap = n > 8000 ? n : 8000; AstBlk *b = (AstBlk *)xmalloc(sizeof(AstBlk) + cap); b->next = t->blk; b->used = 0; b->cap = cap; t->blk = b; }
    void *p = (char *)(t->blk + 1) + t->blk->used; t->blk->used += n; return p;
}
static void ast_free(AstTree *t) { for (AstBlk *b = t->blk, *nx; b; b = nx) { nx = b->next; free(b); } memset(t, 0, sizeof *t); }
/* A UNIT (mosaic_types.h): its text, the part of its line (a number the header wrote for a calculation: the text of its node); a unit added to a list */
static const char *ut_s(const AstUnit *u) { return u->e > u->a ? u->t->src + u->a : u->n->s; }
static int ut_n(const AstUnit *u) { return u->e > u->a ? u->e - u->a : u->n->n; }
static int ut_same(const AstUnit *a, const AstUnit *b) { return !a->n || !b->n ? a->n == b->n : ut_n(a) == ut_n(b) && !memcmp(ut_s(a), ut_s(b), (size_t)ut_n(a)); }   /* written the same */
static void ut_add(AstUnit **a, int *n, AstUnit u) { *a = (AstUnit *)xrealloc(*a, sizeof **a * (size_t)(*n + 1)); (*a)[(*n)++] = u; }
/* where the text of the node n ends (after its last token, its closing bracket, its 'end'; a node written in parentheses: after the ')') */
static const char *ast_end(const char *src, const AstNode *n) {
    const char *e; const AstNode *last = n->kid; while (last && last->next) last = last->next;
    if (n->kind == AK_GROUP && (n->fl & AF_BAREFORM)) return ast_end(src, n->kid);                     /* a set written without its parentheses */
    switch (n->kind) {
    case AK_WHERE: if (n->fl & AF_BAREFORM) { e = ast_end(src, n->kid); break; } /* fall through */
    case AK_CALL: case AK_LIST: case AK_GROUP: case AK_TABLE: { const char *o = src + n->pos; while (*o && !strchr("({", *o)) o++; const char *c = *o ? lx_close(src, o) : NULL; e = c ? c + 1 : o; break; }
    case AK_CASE: e = last ? ast_end(src, last) : src + n->pos; while (lx_space(*e)) e++; if (lx_is(e, 3, LXK_END)) e += 3; break;
    case AK_NAME: case AK_NUM: case AK_TEXT: case AK_QNAME: case AK_BOOL: case AK_BARE: case AK_RAW: e = n->s + n->n; break;
    case AK_OPTQ: e = ast_end(src, n->kid); while (lx_space(*e)) e++; if (*e == '?') e++; break;
    case AK_PICK: e = ast_end(src, n->kid->next); if (n->fl & AF_REPL) { LxTok w; lx_tok(src, e, LX_NAMES, &w); e = lx_tok(src, w.s + w.n, LX_NAMES, &w); } break;
    default: e = last ? ast_end(src, last) : src + n->pos; break;
    }
    if (n->fl & AF_PAREN) { const char *p = e; while (lx_space(*p)) p++; if (*p == ')') e = p + 1; }
    return e;
}
/* the text of an element of a list: a text in quotes or a bare text, its escapes decoded (the parser has checked them), in the arena of t */
static char *ast_entry(AstTree *t, const AstNode *e) { char *o = (char *)ast_alloc(t, (size_t)e->n + 1); int bad; lx_decode(e->s, e->s + e->n, o, &bad); return o; }
/* THE ARITHMETIC of the numbers of the expressions (SQL on the integers), the same in the folding of the constants (ast_const) and in the evaluators: an operator or a
 * numeric function (X_ADD ... X_MOD, X_POW ... X_LEAST; a, and b for two operands). A result beyond the bounds of the domain is the bound; / and % truncate toward zero, as in
 * PostgreSQL (-7 / 2 = -3, -7 % 2 = -1), and by 0 they give 0; sqrt is the integer part (0 for a negative number), a negative power the integer part of 1 / x^-y */
static long long pe_clamp(__int128 x) { return x > PE_POS ? PE_POS : (x < PE_NEG ? PE_NEG : (long long)x); }
static long long pe_pow(long long x, long long y) {
    if (x == 0 || x == 1 || y == 0) return y == 0 ? 1 : x;                                    /* (0 to a negative power: dividing by 0 gives 0) */
    if (x == -1) return y % 2 ? -1 : 1;
    if (y < 0) return 0;
    __int128 r = 1, b = x < 0 ? -x : x; int odd = (int)(y & 1); while (y-- > 0 && r <= PE_POS) r *= b;
    return pe_clamp(x < 0 && odd ? -r : r);
}
static long long pe_sqrt(long long x) { if (x <= 0) return 0; long long r = (long long)sqrt((double)x); while (r * r > x) r--; while ((r + 1) * (r + 1) <= x) r++; return r; }
static long long pe_arith(int k, long long a, long long b) {
    switch (k) {
    case X_ADD: return pe_clamp((__int128)a + b);
    case X_SUB: return pe_clamp((__int128)a - b);
    case X_MUL: return pe_clamp((__int128)a * b);
    case X_DIV: return b ? a / b : 0;
    case X_MOD: return b ? a % b : 0;
    case X_POW: return pe_pow(a, b);
    case X_ABS: return a < 0 ? -a : a;
    case X_SIGN: return (a > 0) - (a < 0);
    case X_SQRT: return pe_sqrt(a);
    case X_GREATEST: return a > b ? a : b;
    default: return a < b ? a : b;                                                             /* X_LEAST */
    }
}
/* the numeric functions of SQL: their node, their arguments (at least, at most); a function of one argument has no b */
static const struct { int kw, x, lo, hi; } NUMFN[] = { { LXK_ABS, X_ABS, 1, 1 }, { LXK_SIGN, X_SIGN, 1, 1 }, { LXK_SQRT, X_SQRT, 1, 1 }, { LXK_MOD, X_MOD, 2, 2 },
                                                       { LXK_POWER, X_POW, 2, 2 }, { LXK_GREATEST, X_GREATEST, 1, 64 }, { LXK_LEAST, X_LEAST, 1, 64 } };
static int numfn(int kw) { for (int i = 0; i < (int)(sizeof NUMFN / sizeof NUMFN[0]); i++) if (NUMFN[i].kw == kw) return i; return -1; }
/* THE VALUE of a calculation made only of numbers (numbers, true and false, the operators, the numeric functions and brackets: 2 - 2, -1, (1 + 1) * 3, abs(-2)), computed
 * as the conditions compute it, when the text is read: 1 = it is one */
static int ast_const(const AstNode *n, long long *v) {
    static const int K[] = { [AO_ADD] = X_ADD, [AO_SUB] = X_SUB, [AO_MUL] = X_MUL, [AO_DIV] = X_DIV, [AO_MOD] = X_MOD, [AO_POW] = X_POW };
    long long a, b; int f;
    switch (n->kind) {
    case AK_NUM: *v = 0; for (int i = 0; i < n->n; i++) { *v = *v * 10 + (n->s[i] - '0'); if (*v > PE_POS) *v = PE_POS; } return 1;
    case AK_BOOL: *v = (n->fl & AF_TRUE) != 0; return 1;
    case AK_NEG: if (!ast_const(n->kid, &a)) return 0; *v = -a; return 1;
    case AK_BIN:
        if (n->op < AO_ADD || n->op > AO_POW || !ast_const(n->kid, &a) || !ast_const(n->kid->next, &b)) return 0;
        *v = pe_arith(K[n->op], a, b); return 1;
    case AK_CALL: {
        int c = 0; if ((f = numfn(lx_kw(n->s, (size_t)n->n))) < 0) return 0;
        for (const AstNode *k = n->kid; k; k = k->next, c++) if (!ast_const(k, &b) || c >= NUMFN[f].hi) return 0; else *v = c ? pe_arith(NUMFN[f].x, *v, b) : b;
        if (c < NUMFN[f].lo) return 0;
        if (NUMFN[f].hi == 1) *v = pe_arith(NUMFN[f].x, *v, 0);
        return 1;
    }
    default: return 0;
    }
}
/* the empty text of a list is written "" ({a, } is an error, as {a, , b}); in a condition (and a list of the header) the place of the '}' of the first list of n (n or
 * what is inside it) whose last element is empty, -1 if none */
static int ast_trail(const AstTree *t, const AstNode *n) {
    int p = n->kind == AK_LIST && (n->fl & AF_TRAIL) ? (int)(lx_close(t->src, t->src + n->pos) - t->src) : -1;
    for (const AstNode *k = n->kid; k && p < 0; k = k->next) p = ast_trail(t, k);
    return p;
}

/* ---------------------------------------------------------------------------------------------------- the parser */
typedef struct {
    AstTree *t, *et; const char *s0, *from, *p;   /* the tree (its arena), where the error goes, the text, where the text read now starts and the cursor (after the last token read) */
    LxTok tk; const char *te; int have;  /* the next token, read ahead, and where it ends */
    int depth, silent, bad;     /* nesting; an attempt whose errors are not recorded; an error is going back up */
} AstP;
#define AST_MAXDEPTH 200
static const LxTok *ap_peek(AstP *P) { if (!P->have) { P->te = lx_tok(P->s0, P->p, LX_NAMES, &P->tk); P->have = 1; } return &P->tk; }
static void ap_next(AstP *P) { ap_peek(P); P->p = P->te; P->have = 0; }
static void ap_seek(AstP *P, const char *p) { P->p = p; P->have = 0; }
static void ap_peek2(AstP *P, LxTok *t2) { ap_peek(P); lx_tok(P->s0, P->te, LX_NAMES, t2); }    /* the token after the next one */
static int ap_word(const LxTok *t, int kw) { return t->kind == LX_WORD && t->kw == kw; }
static int ap_sym2(const LxTok *t, const char *s) { return t->kind == LX_SYM && t->n == 2 && t->s[0] == s[0] && t->s[1] == s[1]; }
static int ap_end(const LxTok *t) { return t->kind == LX_END; }
/* A SYNTAX ERROR at the place where the reading stops (at; NULL: the cursor); when it stops at the end of the text with a bracket or a quote still open, where that opens */
static AstNode *ap_fail(AstP *P, const char *at) {
    if (P->bad) return NULL;
    P->bad = 1; if (P->silent) return NULL;
    if (!at) at = P->p;
    if (!*hc_ws(at)) { const char *o = lx_unclosed(P->from); if (o) at = o; }
    if (!P->et->nerr++) P->et->epos = (int)(at - P->s0);
    return NULL;
}
/* a bracket or a quote that is never closed: the error where it opens (at: where the text that does not end starts, when the brackets before it do not match) */
static AstNode *ap_open(AstP *P, const char *at) { const char *o = lx_unclosed(P->from); return ap_fail(P, o ? o : at); }
static AstNode *ap_new(AstP *P, int kind, const char *at) { AstNode *n = (AstNode *)ast_alloc(P->t, sizeof *n); memset(n, 0, sizeof *n); n->kind = (unsigned char)kind; n->pos = (int)((at ? at : P->p) - P->s0); return n; }
static AstNode *ap_tok(AstP *P, int kind, const LxTok *t) { AstNode *n = ap_new(P, kind, t->s); n->s = t->s; n->n = (int)t->n; return n; }
static AstNode *ap_span(AstP *P, int kind, const char *a, const char *e) {      /* a node for the text a..e without the spaces at its two ends */
    while (a < e && lx_space(*a)) a++;
    while (e > a && lx_space(e[-1]) && !(e - 1 > a && e[-2] == '\\')) e--;
    AstNode *n = ap_new(P, kind, a); n->s = a; n->n = (int)(e - a); return n;
}
/* a text or a bare text whose escapes are those of the lexicon (lx_decode: \\ \" \' \n \r \t \uXXXX \u{X...} and '\' + a sign; any other is an error, at its backslash): n, or NULL
 * after the error (the pattern of matches and the paths are taken as they are written and are not checked) */
static AstNode *ap_checked(AstP *P, AstNode *n) {
    if (!n) return NULL;
    char *o = (char *)ast_alloc(P->t, (size_t)n->n + 1); int bad, k = lx_decode(n->s, n->s + n->n, o, &bad);
    return k ? ap_fail(P, n->s + k - 1) : n;
}
static AstNode *ap_one(AstP *P, int kind, const char *at, AstNode *kid) { AstNode *n = ap_new(P, kind, at); n->kid = kid; return n; }
static AstNode *ap_two(AstP *P, int kind, int op, const char *at, AstNode *a, AstNode *b) { AstNode *n = ap_new(P, kind, at); n->op = (unsigned char)op; n->kid = a; if (a) a->next = b; else n->kid = b; return n; }
static const char *ap_ws(const char *p) { while (lx_space(*p)) p++; return p; }

/* THE WORDS OF THE HEADER are one table (HC_FNS, mosaic_header.h), which the parser reads too: the kinds of the arguments of a call (an integer or a calculation on the
 * element, all too, a count (K or min, max), a text, a set (the characters of change and insert, distinct), the table of replace, a path, an end of range, a date, a condition
 * or a definition, a component) and what a word is */
enum { HA_INT = 1, HA_INTALL, HA_CNT, HA_TEXT, HA_SET, HA_TABLE, HA_PATH, HA_VALUE, HA_DATE, HA_BODY, HA_COMP };
static int hc_argkind(int kw, int i, int last);    /* the kind of the argument i of a call of the word kw (last: it is its last argument); 0: no kind (an expression or a text) */
static AstNode *ap_expr(AstP *P, int minp);
static int hc_argname(int kw, int name);            /* the word name can be the name of an argument of the word kw (classes: any name is one of a class; a word that is not of the header or has no arguments: the builder says it) */
static int hc_wordkind(int kw);                     /* the word kw in a header: 0 not a word of the header, 1 a source (cross, range, file ...), 2 another word (a function, only, a role) */
static AstNode *ap_set_term(AstP *P);
static AstNode *ap_hcall(AstP *P, AstNode *call);

/* A NAME where a name goes (a set, a column, a class): a word, or a number, with the words and numbers attached to it by hyphens (bad-words, v-a, set-2: decided
 * by the place in the grammar, not by the names declared) */
static AstNode *ap_set_word(AstP *P) {
    LxTok t = *ap_peek(P); ap_next(P);
    const char *e = t.s + t.n;
    for (;;) {
        LxTok h = *ap_peek(P); if (!lx_sym(&h, '-') || h.sp || h.s != e) break;
        LxTok w; lx_tok(P->s0, h.s + 1, LX_NAMES, &w); if ((w.kind != LX_WORD && w.kind != LX_NUM) || w.sp) break;
        ap_seek(P, w.s + w.n); e = w.s + w.n;
    }
    AstNode *n = ap_new(P, AK_NAME, t.s); n->s = t.s; n->n = (int)(e - t.s); return n;
}
/* [name]: a name, whatever its characters, without quotes and beginning with a letter (lx_qname_bad) */
static AstNode *ap_qname(AstP *P) {
    LxTok t = *ap_peek(P); ap_next(P);
    const char *a = ap_ws(t.s + 1), *e = t.s + t.n - 1, *at; while (e > a && lx_space(e[-1])) e--;
    if (lx_qname_bad(a, (size_t)(e - a), &at)) return ap_fail(P, e == a ? t.s : at);
    return ap_tok(P, AK_QNAME, &t);
}
/* the end of the element of a list (or of a side of a rule) that starts at p: the ',' or the '}' (or the '=>' when arrow) outside quotes; a backslash takes the character that follows. NULL
 * after an error */
static const char *ap_item_end(AstP *P, const char *p, int arrow) {
    for (; *p && *p != ',' && *p != '}'; p++) {
        if (*p == '\\' && p[1] == 'u' && p[2] == '{') {                       /* \u{X...}: its braces are part of the escape */
            const char *c = p + 3; while (isxdigit((unsigned char)*c)) c++;
            if (*c == '}') { p = c; continue; }
        }
        if (*p == '\\' && p[1]) { p++; continue; }
        if (arrow && p[0] == '=' && p[1] == '>') return p;
        if (*p == '{') { ap_fail(P, p); return NULL; }
        if (lx_qopen(P->s0, p)) { const char *q = lx_qend(p); if (!q) { ap_fail(P, p); return NULL; } p = q; }
    }
    return p;
}
/* one side of an element, read by the rule of every element (lx_item): a text in quotes (the whole side) or a bare text (the characters as they are: the binder decodes the
 * escapes) */
static AstNode *ap_item_text(AstP *P, const char *a, const char *e) {
    if (lx_item(P->s0, &a, &e)) return ap_fail(P, a);
    AstNode *n = ap_new(P, e > a && *a == '"' ? AK_TEXT : AK_BARE, a); n->s = a; n->n = (int)(e - a); return ap_checked(P, n);
}
/* a LIST in braces: the elements are data, as in the lines of a set: a text in quotes, a bare text (up to the comma, without the spaces at its ends) or range(...). The cursor is on
 * the '{'. table = 1: the rules of replace, FROM => TO */
static AstNode *ap_braces(AstP *P, int table) {
    LxTok o = *ap_peek(P); AstNode *L = ap_new(P, table ? AK_TABLE : AK_LIST, o.s); AstNode **tail = &L->kid;
    const char *q = o.s + 1;
    for (;;) {
        q = ap_ws(q);
        if (*q == '}') { q++; break; }
        if (!*q) return ap_fail(P, o.s);
        if (*q == ',') return ap_fail(P, q);
        AstNode *it = NULL;
        LxTok w; const char *we = lx_tok(P->s0, q, LX_NAMES | LX_DATA, &w); int rg = w.kind == LX_WORD && *ap_ws(we) == '(' && lx_kw(w.s, w.n) == LXK_RANGE;
        if (!table && w.kind == LX_WORD && (*we == '(' || rg)) {                                              /* range(A, B, STEP): another call is no generator */
            if (!rg) return ap_fail(P, q);
            ap_seek(P, q); it = ap_set_word(P); if (!ap_hcall(P, it)) return NULL; it->kind = AK_CALL; q = P->p;
        } else if (table) {
            const char *ar = ap_item_end(P, q, 1); if (!ar) return NULL;
            if (ar[0] != '=' || ar[1] != '>') return ap_fail(P, q);
            const char *e = ap_item_end(P, ar + 2, 0); if (!e) return NULL;
            AstNode *a = ap_item_text(P, q, ar), *b = a ? ap_item_text(P, ar + 2, e) : NULL; if (!b) return NULL;
            if (!a->n) return ap_fail(P, q);
            it = ap_two(P, AK_RULE, 0, q, a, b); q = e;
        } else {
            const char *e = ap_item_end(P, q, 0); if (!e) return NULL;
            it = ap_item_text(P, q, e); if (!it) return NULL; q = e;
        }
        *tail = it; tail = &it->next;
        q = ap_ws(q);
        if (*q == ',') { q++; if (*ap_ws(q) == '}') L->fl |= AF_TRAIL; continue; }
        if (*q == '}') { q++; break; }
        return *q ? ap_fail(P, q) : ap_fail(P, o.s);
    }
    ap_seek(P, q); return L;
}
static AstNode *ap_list(AstP *P) { return ap_braces(P, 0); }
/* a call with expressions as its arguments: count(P), sum(E, P), count(distinct X), ascending(K, where P), count(x, y, C). The cursor is on the '(' */
static AstNode *ap_arg(AstP *P) {
    const LxTok *t = ap_peek(P); LxTok t2; ap_peek2(P, &t2);
    int pre = ap_word(t, LXK_DISTINCT) ? AK_DISTINCT : ap_word(t, LXK_WHERE) ? AK_WHEREARG : 0;
    if (pre && !lx_sym(&t2, ',') && !lx_sym(&t2, ')') && !ap_end(&t2)) {
        const char *at = t->s; ap_next(P); AstNode *e = ap_expr(P, 1); return e ? ap_one(P, pre, at, e) : NULL;
    }
    return ap_expr(P, 1);
}
static AstNode *ap_args(AstP *P, AstNode *call, AstNode *(*one)(AstP *)) {
    ap_next(P); AstNode **tail = &call->kid;
    if (lx_sym(ap_peek(P), ')')) { ap_next(P); return call; }
    for (;;) {
        AstNode *a = one(P); if (!a) return NULL;
        *tail = a; tail = &a->next;
        const LxTok *t = ap_peek(P);
        if (lx_sym(t, ',')) { ap_next(P); continue; }
        if (lx_sym(t, ')')) { ap_next(P); return call; }
        return ap_fail(P, t->s);
    }
}
/* pattern(e1 e2 ...): each element is '.', a name or a condition in parentheses, followed (attached) by a repetition: ? * + {n} {n,} {n,m} */
static AstNode *ap_primary(AstP *P);
static AstNode *ap_patel(AstP *P) {
    const LxTok *t = ap_peek(P); AstNode *x;
    if (lx_sym(t, '.')) { x = ap_tok(P, AK_ANY, t); ap_next(P); }
    else {                                                                                     /* B (x == 1) is two elements: a word is a call only when its '(' is attached */
        LxTok t0 = *t, t2; ap_peek2(P, &t2);
        if (t0.kind == LX_WORD && t0.kw != LXK_CASE && t0.kw != LXK_TRUE && t0.kw != LXK_FALSE && lx_sym(&t2, '(') && t2.sp) { x = ap_tok(P, AK_NAME, &t0); ap_next(P); }
        else x = ap_primary(P);
    }
    if (!x) return NULL;
    const LxTok *r = ap_peek(P); AstNode *el = ap_one(P, AK_PATEL, P->s0 + x->pos, x);
    if (r->sp || r->kind != LX_SYM || r->n != 1) return el;
    if (strchr("?*+", r->s[0])) { el->s = r->s; el->n = 1; ap_next(P); return el; }
    if (r->s[0] != '{') return el;
    const char *a = r->s, *e = strchr(a, '}'); if (!e) return ap_fail(P, a);
    for (const char *c = a + 1; c < e; c++) if (!((*c >= '0' && *c <= '9') || *c == ',' || lx_space(*c))) return ap_fail(P, a);
    el->s = a; el->n = (int)(e + 1 - a); ap_seek(P, e + 1); return el;
}
static AstNode *ap_pattern_args(AstP *P, AstNode *call) {
    ap_next(P); AstNode **tail = &call->kid;
    for (;;) {
        const LxTok *t = ap_peek(P);
        if (lx_sym(t, ')')) { ap_next(P); return call; }
        if (ap_end(t)) return ap_fail(P, t->s);
        if (lx_sym(t, ',')) { ap_next(P); continue; }
        AstNode *e = ap_patel(P); if (!e) return NULL;
        *tail = e; tail = &e->next;
    }
}
/* case [X] when A then R ... [else R] end (the two forms of SQL) */
static AstNode *ap_case(AstP *P) {
    LxTok c = *ap_peek(P); ap_next(P); AstNode *n = ap_new(P, AK_CASE, c.s); AstNode **tail = &n->kid;
    if (!ap_word(ap_peek(P), LXK_WHEN)) { AstNode *s = ap_expr(P, 1); if (!s) return NULL; *tail = s; tail = &s->next; n->fl |= AF_SUBJ; }
    if (!ap_word(ap_peek(P), LXK_WHEN)) return ap_fail(P, ap_peek(P)->s);
    while (ap_word(ap_peek(P), LXK_WHEN)) {
        const char *at = ap_peek(P)->s; ap_next(P);
        AstNode *w = ap_expr(P, 1); if (!w) return NULL;
        if (!ap_word(ap_peek(P), LXK_THEN)) return ap_fail(P, ap_peek(P)->s);
        ap_next(P); AstNode *r = ap_expr(P, 1); if (!r) return NULL;
        AstNode *wn = ap_two(P, AK_WHEN, 0, at, w, r); *tail = wn; tail = &wn->next;
    }
    if (ap_word(ap_peek(P), LXK_ELSE)) { const char *at = ap_peek(P)->s; ap_next(P); AstNode *r = ap_expr(P, 1); if (!r) return NULL; AstNode *en = ap_one(P, AK_ELSE, at, r); *tail = en; tail = &en->next; }
    if (!ap_word(ap_peek(P), LXK_END)) return ap_fail(P, ap_peek(P)->s);
    ap_next(P); return n;
}
static AstNode *ap_primary(AstP *P) {
    LxTok t = *ap_peek(P);
    switch (t.kind) {
    case LX_NUM: ap_next(P); return ap_tok(P, AK_NUM, &t);
    case LX_TEXT: ap_next(P); return ap_checked(P, ap_tok(P, AK_TEXT, &t));
    case LX_NAME: return ap_qname(P);
    case LX_BAD: case LX_END: case LX_ESC: return ap_fail(P, t.s);
    case LX_SYM:
        if (lx_sym(&t, '(')) {
            ap_next(P); AstNode *e = ap_expr(P, 1); if (!e) return NULL;
            if (!lx_sym(ap_peek(P), ')')) return ap_fail(P, ap_peek(P)->s);
            ap_next(P); e->fl |= AF_PAREN; return e;
        }
        if (lx_sym(&t, '{')) return ap_list(P);
        return ap_fail(P, t.s);
    default: break;
    }
    switch (t.kw) {                                                                          /* the words that have a place in the grammar */
    case LXK_TRUE: case LXK_FALSE: { ap_next(P); AstNode *n = ap_tok(P, AK_BOOL, &t); if (t.kw == LXK_TRUE) n->fl |= AF_TRUE; return n; }
    case LXK_CASE: return ap_case(P);
    default:                                                                                 /* a reserved word is never a value ([like] is the name); the others (count, pos...) are names where a value goes, a call when '(' follows */
        if (LX_WORDTAB[t.kw].flags & LW_RES) return ap_fail(P, t.s);
    }
    ap_next(P); LxTok n2 = *ap_peek(P);
    if (lx_sym(&n2, '(')) {                                                                    /* a call */
        AstNode *c = ap_tok(P, AK_CALL, &t);
        if (t.kw == LXK_PATTERN) return ap_pattern_args(P, c);
        if (t.kw == LXK_RANGE) return ap_hcall(P, c);
        LxTok s, z; ap_peek2(P, &s); lx_tok(P->s0, s.s + s.n, LX_NAMES, &z);
        if (t.kw == LXK_COUNT && lx_sym(&s, '*') && lx_sym(&z, ')')) { ap_seek(P, z.s + 1); return c; }      /* count(*), the objects */
        if (t.kw == LXK_COUNT && lx_sym(&s, ')')) return ap_fail(P, s.s);                                      /* (count() is an error) */
        return ap_args(P, c, ap_arg);
    }
    return ap_tok(P, AK_NAME, &t);
}
/* the operators between two operands: or (1), and (2), the tests (4: comparisons, in, not in, like, matches; one per operand), + - (5), * / % (6), ^ (7: above * as in
 * PostgreSQL, and left associative). 'not' (3) and the unary minus (8) are prefixes: -2 ^ 2 is (-2) ^ 2 */
enum { PR_OR = 1, PR_AND, PR_NOT, PR_TEST, PR_ADD, PR_MUL, PR_POW, PR_UNARY, PR_PRIMARY };
static int ap_binop(AstP *P, int *prec, int *ntok) {
    const LxTok *t = ap_peek(P); *ntok = 1;
    if (t->kind == LX_WORD) {
        if (t->kw == LXK_OR) { *prec = PR_OR; return AO_OR; }
        if (t->kw == LXK_AND) { *prec = PR_AND; return AO_AND; }
        *prec = PR_TEST;
        if (t->kw == LXK_IN) return AO_IN;
        if (t->kw == LXK_LIKE || t->kw == LXK_MATCHES) return t->kw == LXK_LIKE ? AO_LIKE : AO_MATCHES;
        if (t->kw != LXK_NOT) return 0;
        LxTok t2; ap_peek2(P, &t2); int o = ap_word(&t2, LXK_IN) ? AO_IN : ap_word(&t2, LXK_LIKE) ? AO_LIKE : ap_word(&t2, LXK_MATCHES) ? AO_MATCHES : 0;
        if (o) *ntok = 2;                                                                      /* x not in, and x not like, x not matches */
        return o;
    }
    if (t->kind != LX_SYM) return 0;
    *prec = PR_TEST;
    if (t->n == 2) return ap_sym2(t, "!=") ? AO_NE : ap_sym2(t, "<=") ? AO_LE : ap_sym2(t, ">=") ? AO_GE : 0;
    switch (t->s[0]) {
    case '=': return AO_EQ; case '<': return AO_LT; case '>': return AO_GT;
    case '+': *prec = PR_ADD; return AO_ADD; case '-': *prec = PR_ADD; return AO_SUB;
    case '*': *prec = PR_MUL; return AO_MUL; case '/': *prec = PR_MUL; return AO_DIV; case '%': *prec = PR_MUL; return AO_MOD; case '^': *prec = PR_POW; return AO_POW;
    }
    return 0;
}
static int ap_is_test(const AstNode *n) { return (n->kind == AK_BIN && n->op >= AO_EQ && n->op <= AO_GE) || n->kind == AK_IN || n->kind == AK_LIKE || n->kind == AK_MATCHES; }
/* the pattern of like / matches: a text in quotes */
static AstNode *ap_pattern_text(AstP *P, const LxTok *op) {
    LxTok t = *ap_peek(P);
    if (t.kind != LX_TEXT) return ap_fail(P, t.s);
    ap_next(P); AstNode *n = ap_tok(P, AK_TEXT, &t);
    return op->kw == LXK_MATCHES ? n : ap_checked(P, n);                                       /* a regular expression is written raw */
}
/* in / like / matches with the subject implied, at the start of an operand */
static AstNode *ap_test_rhs(AstP *P, int op, const LxTok *at, AstNode *subj) {
    AstNode *r = op != AO_IN ? ap_pattern_text(P, at) : ap_set_term(P); if (!r) return NULL;
    AstNode *n = ap_new(P, op == AO_LIKE ? AK_LIKE : op == AO_MATCHES ? AK_MATCHES : AK_IN, subj ? P->s0 + subj->pos : at->s); n->s = at->s; n->n = (int)at->n;
    if (subj) { n->kid = subj; subj->next = r; } else { n->kid = r; n->fl |= AF_IMPLIED; }
    return n;
}
static AstNode *ap_prefix(AstP *P, int minp) {
    LxTok t = *ap_peek(P);
    if (ap_word(&t, LXK_NOT)) {
        if (minp > PR_NOT) return ap_fail(P, t.s);
        ap_next(P); AstNode *a = ap_expr(P, PR_NOT); return a ? ap_one(P, AK_NOT, t.s, a) : NULL;
    }
    if (ap_word(&t, LXK_IN) || ap_word(&t, LXK_LIKE) || ap_word(&t, LXK_MATCHES)) {
        if (minp > PR_TEST) return ap_fail(P, t.s);
        ap_next(P); return ap_test_rhs(P, t.kw == LXK_IN ? AO_IN : t.kw == LXK_LIKE ? AO_LIKE : AO_MATCHES, &t, NULL);
    }
    if (lx_sym(&t, '-')) { ap_next(P); AstNode *a = ap_prefix(P, PR_UNARY); return a ? ap_one(P, AK_NEG, t.s, a) : NULL; }
    if (lx_sym(&t, '+')) { ap_next(P); return ap_prefix(P, PR_UNARY); }                          /* +N: the number itself */
    return ap_primary(P);
}
/* PRECEDENCE CLIMBING: an operand, then every operator of precedence >= minp with its right operand (left associative; one test per operand) */
static AstNode *ap_expr(AstP *P, int minp) {
    if (++P->depth > AST_MAXDEPTH) { P->depth--; return ap_fail(P, NULL); }
    AstNode *l = ap_prefix(P, minp);
    while (l) {
        int prec = 0, ntok = 1, op = ap_binop(P, &prec, &ntok);
        if (!op) break;
        if (prec < minp) break;
        LxTok at = *ap_peek(P);
        if (prec == PR_TEST && ap_is_test(l) && !(l->fl & AF_PAREN)) { l = ap_fail(P, at.s); break; }
        ap_next(P); if (ntok == 2) { if (op != AO_IN) at = *ap_peek(P); ap_next(P); }      /* (not in: the node starts at not; like and matches at their word) */
        if (prec == PR_TEST && op >= AO_IN) { if ((l = ap_test_rhs(P, op, &at, l)) && ntok == 2) l->fl |= AF_NOT; continue; }
        AstNode *r = ap_expr(P, prec == PR_TEST ? PR_ADD : prec + 1); if (!r) { l = NULL; break; }
        l = ap_two(P, AK_BIN, op, P->s0 + l->pos, l, r); l->s = at.s; l->n = (int)at.n;
    }
    P->depth--; return l;
}

/* ---- the sets and the header ----
 * AN OPERAND: a name, [name], {list}, a call that gives a set (cross(...), range(...), file(...), distinct(...), ...), pick N from OPERAND, or a set in parentheses.
 * A SET, where a set goes (after in and sep, a component, the set of change / insert, inside distinct(...) and in parentheses): the operands joined by union, then its steps
 * (the functions, where), which hold for the whole set. It reaches the end of what contains it (the ')' or the ',' that closes it, the end of a where without parentheses,
 * which takes the rest) or a word that cannot go on with a set (and, or, a comparison, then, at ...). A text in quotes is not a set */
static AstNode *ap_group(AstP *P);
static AstNode *ap_pick(AstP *P);
static AstNode *ap_where_item(AstP *P);
static AstNode *ap_operand(AstP *P) {
    const LxTok *t = ap_peek(P);
    if (lx_sym(t, '{')) return ap_list(P);
    if (lx_sym(t, '(')) return ap_group(P);
    if (t->kind == LX_NAME) return ap_qname(P);
    if (ap_word(t, LXK_PICK)) return ap_pick(P);
    if (t->kind != LX_WORD && t->kind != LX_NUM) return ap_fail(P, t->s);                       /* (a text in quotes is not a set) */
    LxTok t2; ap_peek2(P, &t2); int k = hc_wordkind(t->kw);
    if (lx_sym(&t2, '(') ? k != 1 : k) return ap_fail(P, t->s);                                 /* a word of the header is never the bare name of a set, and only a source is called */
    AstNode *n = ap_set_word(P);
    if (lx_sym(ap_peek(P), '(')) { n->kind = AK_CALL; return ap_hcall(P, n); }
    return n;
}
/* a step of a set: where, or a word of the header with its arguments (a function, only) */
static AstNode *ap_step(AstP *P) { if (ap_word(ap_peek(P), LXK_WHERE)) return ap_where_item(P); AstNode *n = ap_set_word(P); if (lx_sym(ap_peek(P), '(')) { n->kind = AK_CALL; return ap_hcall(P, n); } return n; }
/* A SET where a set goes: its items (the operands, union, the steps) in a header; a where without parentheses ends it. After an error (P->bad) the items read before it */
static AstNode *ap_setx(AstP *P) {
    AstNode *h = ap_new(P, AK_HEADER, ap_peek(P)->s), **tail = &h->kid; int steps = 0;
    for (AstNode *it = ap_operand(P); it; ) {
        *tail = it; tail = &it->next;
        const LxTok *t = ap_peek(P);
        if (it->kind == AK_WHERE && (it->fl & AF_BAREFORM)) break;
        if (ap_word(t, LXK_UNION)) {
            if (steps) { ap_fail(P, t->s); break; }
            AstNode *u = ap_tok(P, AK_UNION, t); ap_next(P);
            if (ap_end(ap_peek(P))) { ap_fail(P, u->s); break; }
            if ((it = ap_operand(P))) { *tail = u; tail = &u->next; }
        } else if (t->kind == LX_WORD && (t->kw == LXK_WHERE || hc_wordkind(t->kw) == 2)) { steps = 1; it = ap_step(P); }
        else if (lx_sym(t, '{') || lx_sym(t, '(') || t->kind == LX_NAME || (t->kind == LX_WORD && hc_wordkind(t->kw) == 1 && *ap_ws(t->s + t->n) == '(')) { ap_fail(P, t->s); break; }
        else break;
    }
    return h;
}
/* a set where a set goes: one operand as it is, otherwise the set in parentheses that it is (AF_BAREFORM: written without them) */
static AstNode *ap_set_term(AstP *P) {
    AstNode *h = ap_setx(P); if (P->bad || !h->kid->next) return P->bad ? NULL : h->kid;
    AstNode *g = ap_one(P, AK_GROUP, P->s0 + h->pos, h); g->fl |= AF_BAREFORM; return g;
}
/* a set written in parentheses */
static AstNode *ap_group(AstP *P) {
    AstNode *into = ap_new(P, AK_GROUP, ap_peek(P)->s); LxTok o = *ap_peek(P); ap_next(P);
    if (lx_sym(ap_peek(P), ')')) return ap_fail(P, o.s);
    AstNode *h = ap_setx(P); if (P->bad) return NULL;
    if (!lx_sym(ap_peek(P), ')')) return ap_fail(P, ap_peek(P)->s);
    ap_next(P); into->kid = h; return into;
}
/* the end of a unit: nothing may follow */
static AstNode *ap_at_end(AstP *P, AstNode *n) {
    if (!n) return NULL;
    return ap_end(ap_peek(P)) ? n : ap_fail(P, ap_peek(P)->s);
}
/* an argument of a function of the header: an expression when the whole argument is one, otherwise its text as an element of a list (pad(5, -), interleave(1, don't)); one
 * that must be a number or a condition (need) and is not one keeps the place of the error of its text read alone, as an expression (xerr: the builder reports it there) */
static AstNode *ap_harg(AstP *P, int need) {
    const char *a0 = P->p, *st = ap_ws(a0);
    if (*st == '{') return ap_list(P);                                                         /* a list: its errors are the list's */
    P->silent++; AstNode *e = ap_expr(P, 1); P->silent--;
    if (e && !P->bad && (lx_sym(ap_peek(P), ',') || lx_sym(ap_peek(P), ')'))) return e;
    P->bad = 0;
    const char *end = lx_scan(st, ",)"); if (!end) return ap_open(P, st);
    AstNode *n = ap_item_text(P, st, end); if (!n) return NULL;                              /* the rule of an element of a list */
    if (!n->n) return ap_fail(P, st);
    if (need) {                                                                                 /* its text alone: its end marked while it is read */
        AstTree er; memset(&er, 0, sizeof er); AstP Q = *P; Q.et = &er; Q.from = n->s; char *z = (char *)n->s + n->n, c = *z; *z = 0; ap_seek(&Q, n->s);
        AstNode *x = ap_at_end(&Q, ap_expr(&Q, 1)); *z = c;
        if (x) n = x; else { n->xerr = 1; n->xpos = er.epos; }
    }
    ap_seek(P, end); return n;
}
/* a path or a date: the text as it is written (file(C:\my lists\names.txt), dates(2024-02-28, ...)) */
static AstNode *ap_raw(AstP *P) {
    const char *st = ap_ws(P->p), *end = lx_scan(st, ",)");
    if (!end) return ap_open(P, st);
    AstNode *n = ap_span(P, AK_RAW, st, end); if (!n->n) return ap_fail(P, st);
    ap_seek(P, end); return n;
}
/* NAME = value (in every call): a name (a word, also with hyphens, or [name]; a text in quotes is not one) followed by one '=' ('==' is a syntax error) */
static int ap_is_named(AstP *P) {
    const char *p0 = P->p; LxTok t = *ap_peek(P); int r = 0;
    if (t.kind == LX_WORD || t.kind == LX_NAME || t.kind == LX_TEXT) { if (t.kind != LX_WORD) ap_next(P); else ap_set_word(P); r = lx_sym(ap_peek(P), '='); }
    ap_seek(P, p0); return r;
}
/* NAME = value: a condition (cond: the classes), a list in braces, or an argument */
static AstNode *ap_named(AstP *P, int cond) {
    const LxTok *t = ap_peek(P); if (t->kind == LX_TEXT) return ap_fail(P, t->s);
    AstNode *nm = ap_peek(P)->kind == LX_NAME ? ap_qname(P) : ap_set_word(P); if (!nm) return NULL;
    ap_next(P); const char *vs = ap_peek(P)->s;
    if (lx_sym(ap_peek(P), ',') || lx_sym(ap_peek(P), ')')) return ap_fail(P, nm->s);
    AstNode *v = cond ? ap_expr(P, 1) : lx_sym(ap_peek(P), '{') ? ap_list(P) : ap_harg(P, 0); if (!v) return NULL;
    v->tb = (int)(vs - P->s0);
    AstNode *n = ap_new(P, AK_NAMED, nm->s); n->s = nm->s; n->n = nm->n; n->kid = v; return n;
}
/* a component of cross / permute / floating: a set (or floating(...)), optional with '?' */
static AstNode *ap_component(AstP *P) {
    LxTok t2; ap_peek2(P, &t2); AstNode *x = ap_word(ap_peek(P), LXK_FLOATING) && lx_sym(&t2, '(') ? ap_step(P) : ap_set_term(P); if (!x) return NULL;
    if (lx_sym(ap_peek(P), '?')) { ap_next(P); return ap_one(P, AK_OPTQ, P->s0 + x->pos, x); }
    return x;
}
/* THE ARGUMENTS OF A CALL of the header, read as the row of its word says (hc_argkind: a keyword, never a name declared in the file): NAME = value in every call, a component
 * a set with its '?', a path or a date its text as written, the table of replace a table, the others an expression or a text. The cursor is on the '(' */
static AstNode *ap_hcall(AstP *P, AstNode *call) {
    int kw = lx_kw(call->s, (size_t)call->n);
    ap_next(P); AstNode **tail = &call->kid; int named = 0;
    if (lx_sym(ap_peek(P), ')')) { ap_next(P); return call; }
    for (int i = 0;; i++) {
        AstNode *a; int isn = ap_is_named(P), tb = (int)(ap_peek(P)->s - P->s0); const char *end = lx_scan(P->p, ",)");
        int k = hc_argkind(kw, i, end && *end == ')');
        if (isn) { a = ap_named(P, k == HA_BODY); if (a && !hc_argname(kw, lx_kw(a->s, (size_t)a->n))) return ap_fail(P, a->s); }
        else if (named) return ap_fail(P, ap_peek(P)->s);
        else if (k == HA_COMP) a = ap_component(P);
        else if (k == HA_PATH || k == HA_DATE) a = ap_raw(P);
        else if (k == HA_TABLE && lx_sym(ap_peek(P), '{')) a = ap_braces(P, 1);
        else if (k == HA_SET) a = ap_set_term(P);                                                  /* the last argument of change / insert, distinct(...): change(1, s union {y}) */
        else a = ap_harg(P, (k >= HA_INT && k <= HA_CNT) || k == HA_BODY);
        if (!a) return NULL;
        named |= isn; *tail = a; tail = &a->next;
        const LxTok *t = ap_peek(P);
        AstNode *v = isn ? a->kid : a; if (!isn) v->tb = tb;
        v->te = (int)(t->s - P->s0);
        if (lx_sym(t, ',')) { ap_next(P); continue; }
        if (lx_sym(t, ')')) { ap_next(P); return call; }
        return ap_fail(P, t->s);
    }
}
/* where(COND) or where COND (without parentheses: the condition takes the rest of the header, or of what contains the set: its ')' or ',') */
static AstNode *ap_where_item(AstP *P) {
    LxTok w = *ap_peek(P); ap_next(P); AstNode *W = ap_new(P, AK_WHERE, w.s);
    const LxTok *t = ap_peek(P);
    if (ap_end(t) || lx_sym(t, ')') || lx_sym(t, ',')) return ap_fail(P, w.s);
    if (lx_sym(t, '(')) {
        const char *e = lx_scan(t->s + 1, ")"); if (!e) return ap_open(P, t->s);
        if (*ap_ws(t->s + 1) == ')') return ap_fail(P, w.s);
        LxTok f; lx_tok(P->s0, e + 1, LX_NAMES, &f);
        if (!(ap_word(&f, LXK_AND) || ap_word(&f, LXK_OR) || (f.kind == LX_SYM && strchr("=!<>+-*/%", f.s[0])))) {   /* where(COND): followed by something that does not go on with it */
            ap_next(P); AstNode *c = ap_expr(P, 1);
            if (c && (!lx_sym(ap_peek(P), ')') || ap_peek(P)->s != e)) c = ap_fail(P, ap_peek(P)->s);
            if (!c) return NULL;
            ap_seek(P, e + 1); W->kid = c; return W;
        }
    }
    AstNode *c = ap_expr(P, 1);
    if (c && !ap_end(ap_peek(P)) && !lx_sym(ap_peek(P), ')') && !lx_sym(ap_peek(P), ',')) c = ap_fail(P, ap_peek(P)->s);
    if (!c) return NULL;
    W->kid = c; W->fl |= AF_BAREFORM; return W;
}
/* pick SIZE from POOL [with replacement] */
static AstNode *ap_pick(AstP *P) {
    LxTok k = *ap_peek(P); ap_next(P);
    if (ap_end(ap_peek(P)) || ap_word(ap_peek(P), LXK_FROM)) return ap_fail(P, k.s);
    AstNode *size = ap_expr(P, 1); if (!size) return NULL;
    if (!ap_word(ap_peek(P), LXK_FROM)) return ap_fail(P, ap_peek(P)->s);
    ap_next(P); AstNode *pool = ap_operand(P); if (!pool) return NULL;
    AstNode *n = ap_two(P, AK_PICK, 0, k.s, size, pool);
    if (ap_word(ap_peek(P), LXK_WITH)) {
        ap_next(P); if (!ap_word(ap_peek(P), LXK_REPLACEMENT)) return ap_fail(P, ap_peek(P)->s);
        ap_next(P); n->fl |= AF_REPL;
    }
    return n;
}
/* an item of a header or of a chain that is not an operand: where, a word of the header with its arguments (also a source written without its '(': the builder says it) */
static AstNode *ap_hitem(AstP *P) {
    LxTok t = *ap_peek(P);
    if (t.kind == LX_SYM && !lx_sym(&t, '{') && !lx_sym(&t, '(')) return ap_fail(P, t.s);
    return t.kind == LX_WORD ? ap_step(P) : ap_operand(P);
}
/* THE HEADER of a set: its roles and its steps, anywhere, and ONE source: the operands joined by union, read as a set where a set goes (ap_setx: the steps after it go on
 * in the header). A pick followed by union is one operand: pick 1 from p union q is (pick 1 from p) union q. The signs ? and ! go right after the name (the reader
 * of the file reads them there). It is the root from the start: after an error, the items read before it (hdr_build) */
static AstNode *ap_header(AstP *P) {
    AstNode *h = P->t->root = ap_new(P, AK_HEADER, NULL), **tail = &h->kid; int src = 0;
    for (const LxTok *t; !ap_end(t = ap_peek(P)); ) {
        LxTok t2; ap_peek2(P, &t2); int k = t->kind == LX_WORD ? hc_wordkind(t->kw) : 0;
        if (ap_word(t, LXK_UNION)) return ap_fail(P, t->s);                                    /* (union goes between two sets, before the functions) */
        if (t->kind == LX_WORD ? !k ? t->kw != LXK_WHERE : k == 1 && lx_sym(&t2, '(') : !(t->kind == LX_SYM && !lx_sym(t, '{') && !lx_sym(t, '('))) {    /* an operand */
            if (src) return ap_fail(P, t->s);
            for (*tail = ap_setx(P)->kid; *tail; ) tail = &(*tail)->next;
            if (P->bad) return NULL;
            src = 1; continue;
        }
        AstNode *it = ap_hitem(P); if (!it) return NULL;
        *tail = it; tail = &it->next;
    }
    return h;
}

/* ---- the lines ---- */
/* a where line of a pick: CONDITION [per NAME] */
static AstNode *ap_pick_where(AstP *P) {
    AstNode *e = ap_expr(P, 1); if (!e) return NULL;
    AstNode *n = ap_one(P, AK_PICKWHERE, P->s0 + e->pos, e);
    if (ap_word(ap_peek(P), LXK_PER)) {
        ap_next(P); const LxTok *t = ap_peek(P);
        if (t->kind != LX_WORD && t->kind != LX_NUM && t->kind != LX_NAME) return ap_fail(P, t->s);
        AstNode *c = t->kind == LX_NAME ? ap_qname(P) : ap_set_word(P); if (!c) return NULL;
        e->next = c; n->fl |= AF_PER;
    }
    return ap_at_end(P, n);
}
/* a sep line: a set (a bare word is a name; range(1, 2) is a set; a text in quotes is not one), then [at CONDITION] */
static AstNode *ap_sep(AstP *P) {
    const char *s0 = ap_peek(P)->s; AstNode *v = ap_set_term(P);
    if (!v) return NULL;
    AstNode *n = ap_one(P, AK_SEP, s0, v);
    if (ap_word(ap_peek(P), LXK_AT)) {
        LxTok at = *ap_peek(P); ap_next(P);
        if (ap_end(ap_peek(P))) return ap_fail(P, at.s);
        AstNode *c = ap_at_end(P, ap_expr(P, 1)); if (!c) return NULL;
        v->next = c; n->fl |= AF_AT;
    }
    return ap_at_end(P, n);
}
/* a line of [@renders]: the items of a chain (words and calls) */
static AstNode *ap_chain(AstP *P) {
    AstNode *h = ap_new(P, AK_HEADER, NULL); AstNode **tail = &h->kid;
    while (!ap_end(ap_peek(P))) {
        AstNode *it = ap_hitem(P); if (!it) return NULL;
        *tail = it; tail = &it->next;
    }
    return h;
}
/* THE PARSER: reads text (copied) as START; line: the line of the sets file. 0 = ok (t->root), -1 = a syntax error (t->nerr, at t->epos) */
static int ast_parse(AstTree *t, int start, const char *text, int line) {
    memset(t, 0, sizeof *t); size_t len = strlen(text);
    t->src = (char *)ast_alloc(t, len + 1); memcpy(t->src, text, len + 1); t->line = line; t->start = start;
    AstP P; memset(&P, 0, sizeof P); P.t = P.et = t; P.s0 = P.from = P.p = t->src;
    AstNode *r = NULL;
    switch (start) {
    case AST_EXPR: r = ap_at_end(&P, ap_expr(&P, 1)); break;
    case AST_HEADER: ap_header(&P); r = t->root; break;
    case AST_PICKWHERE: r = ap_pick_where(&P); break;
    case AST_SEP: r = ap_sep(&P); break;
    case AST_CHAIN: r = ap_chain(&P); break;
    }
    t->root = r; return t->nerr ? -1 : 0;
}

/* ---------------------------------------------------------------------------------------------------- the canonical text */
/* a name in brackets: its text without the brackets and the spaces at its edges (*s, the length) */
static int ast_qtrim(const AstNode *n, const char **s) { const char *x = ap_ws(n->s + 1), *e = n->s + n->n - 1; while (e > x && lx_space(e[-1])) e--; *s = x; return (int)(e - x); }
static int ast_prec(const AstNode *n) {
    switch (n->kind) {
    case AK_BIN: return n->op == AO_OR ? PR_OR : n->op == AO_AND ? PR_AND : n->op <= AO_GE ? PR_TEST : n->op <= AO_SUB ? PR_ADD : n->op == AO_POW ? PR_POW : PR_MUL;
    case AK_NOT: return PR_NOT;
    case AK_IN: case AK_LIKE: case AK_MATCHES: return PR_TEST;
    case AK_NEG: return PR_UNARY;
    default: return PR_PRIMARY;
    }
}
/* the word of a call: the word of the language in lower case, another word as written */
static void ast_word(Sb *o, const char *s, int n) { int k = lx_kw(s, (size_t)n); if (k) sb_add(o, "%s", LX_WORDTAB[k].w); else sb_add(o, "%.*s", n, s); }
/* a name as the names compare it (Name and name are written the same) */
static void ast_fold(Sb *o, const char *s, int n) { for (const char *e = s + n, *p = s; s < e; p = s) { uint32_t c = name_char(&s); char b[4]; if (c < 0x110000u) sb_add(o, "%.*s", u8_enc(c, b), b); else sb_add(o, "%c", *p); } }
/* a text in quotes that is the same element of a list without them ({a} and {"a"}): the length of its text, otherwise 0 */
static int ast_plain(const AstNode *n) {
    int k = n->kind == AK_TEXT ? n->n - 2 : 0;
    for (int i = 1; i <= k; i++) if (!isalnum((unsigned char)n->s[i]) && n->s[i] != '_' && n->s[i] != '-' && n->s[i] != '.' && (unsigned char)n->s[i] < 0x80) return 0;
    return k > 0 ? k : 0;
}
static void ast_print_node(Sb *o, const AstNode *n, int minp);
static void ast_kids(Sb *o, const AstNode *k, const char *sep) { for (int i = 0; k; k = k->next, i++) { if (i) sb_add(o, "%s", sep); ast_print_node(o, k, 1); } }
static void ast_print_node(Sb *o, const AstNode *n, int minp) {
    long long v; if ((n->fl & AF_VALUE) && ast_const(n, &v)) { sb_add(o, v < 0 && minp > PR_ADD ? "(%lld)" : "%lld", v); return; }
    int p = ast_prec(n), par = p < minp; const AstNode *a = n->kid;
    if (par) sb_add(o, "(");
    switch (n->kind) {
    case AK_NAME: if (n->fl & AF_FOLD) { ast_fold(o, n->s, n->n); break; } if (!(n->fl & AF_CASE)) { ast_word(o, n->s, n->n); break; } /* fall through */   /* a word of the language in lower case, a name as written */
    case AK_NUM: case AK_BARE: case AK_RAW: case AK_TEXT: sb_add(o, "%.*s", n->n, n->s); break;                  /* a text in quotes as written (the escapes stay escapes) */
    case AK_QNAME: { const char *x; int k = ast_qtrim(n, &x); sb_add(o, "["); if (n->fl & AF_FOLD) ast_fold(o, x, k); else sb_add(o, "%.*s", k, x); sb_add(o, "]"); break; }
    case AK_BOOL: sb_add(o, "%s", (n->fl & AF_TRUE) ? "true" : "false"); break;
    case AK_ANY: sb_add(o, "."); break;
    case AK_UNION: sb_add(o, "union"); break;
    case AK_CALL:                                                                                  /* a set as an argument needs no parentheses: cross(a uppercase, b union c?) */
        ast_word(o, n->s, n->n); sb_add(o, !a && lx_kw(n->s, (size_t)n->n) == LXK_COUNT ? "(*" : "(");
        for (int i = 0; a; a = a->next, i++) { const AstNode *g = a->kind == AK_OPTQ ? a->kid : a; sb_add(o, "%s", i ? lx_kw(n->s, (size_t)n->n) == LXK_PATTERN ? " " : ", " : ""); ast_print_node(o, g->kind == AK_GROUP ? g->kid : g, 1); if (g != a) sb_add(o, "?"); }
        sb_add(o, ")"); break;
    case AK_LIST: case AK_TABLE: sb_add(o, "{"); for (int i = 0; a; a = a->next, i++) { int k = ast_plain(a); sb_add(o, i ? ", " : ""); if (k) sb_add(o, "%.*s", k, a->s + 1); else ast_print_node(o, a, 1); } sb_add(o, "}"); break;
    case AK_RULE: ast_print_node(o, a, 1); sb_add(o, " => "); ast_print_node(o, a->next, 1); break;
    case AK_BIN: ast_print_node(o, a, p == PR_TEST ? PR_ADD : p); sb_add(o, " %s ", AO_TEXT[n->op]); ast_print_node(o, a->next, p == PR_TEST ? PR_ADD : p + 1); break;
    case AK_NOT: sb_add(o, "not "); ast_print_node(o, a, PR_NOT); break;
    case AK_NEG: sb_add(o, "-"); ast_print_node(o, a, PR_UNARY); break;
    case AK_IN: case AK_LIKE: case AK_MATCHES: {
        const char *w = n->kind == AK_LIKE ? "like" : n->kind == AK_MATCHES ? "matches" : "in";
        if (!(n->fl & AF_IMPLIED)) { ast_print_node(o, a, PR_ADD); sb_add(o, " "); a = a->next; }
        sb_add(o, "%s%s ", (n->fl & AF_NOT) ? "not " : "", w); ast_print_node(o, a, PR_PRIMARY); break;
    }
    case AK_CASE:
        sb_add(o, "case ");
        if (n->fl & AF_SUBJ) { ast_print_node(o, a, 1); sb_add(o, " "); a = a->next; }
        for (; a; a = a->next) {
            if (a->kind == AK_WHEN) { sb_add(o, "when "); ast_print_node(o, a->kid, 1); sb_add(o, " then "); ast_print_node(o, a->kid->next, 1); sb_add(o, " "); }
            else { sb_add(o, "else "); ast_print_node(o, a->kid, 1); sb_add(o, " "); }
        }
        sb_add(o, "end"); break;
    case AK_DISTINCT: sb_add(o, "distinct "); ast_print_node(o, a, 1); break;
    case AK_WHEREARG: sb_add(o, "where "); ast_print_node(o, a, 1); break;
    case AK_PATEL: ast_print_node(o, a, PR_PRIMARY); for (int i = 0; i < n->n; i++) if (!lx_space(n->s[i])) sb_add(o, "%c", n->s[i]); break;
    case AK_NAMED: ast_word(o, n->s, n->n); sb_add(o, " = "); ast_print_node(o, a, 1); break;
    case AK_HEADER: ast_kids(o, a, " "); break;
    case AK_GROUP: sb_add(o, "("); ast_print_node(o, a, 1); sb_add(o, ")"); break;
    case AK_OPTQ: ast_print_node(o, a, PR_PRIMARY); sb_add(o, "?"); break;
    case AK_PICK: sb_add(o, "pick "); ast_print_node(o, a, 1); sb_add(o, " from "); ast_print_node(o, a->next, PR_PRIMARY); if (n->fl & AF_REPL) sb_add(o, " with replacement"); break;
    case AK_WHERE: sb_add(o, "where("); ast_print_node(o, a, 1); sb_add(o, ")"); break;
    case AK_PICKWHERE: ast_print_node(o, a, 1); if (n->fl & AF_PER) { sb_add(o, " per "); ast_print_node(o, a->next, 1); } break;
    case AK_SEP: ast_print_node(o, a, 1); if (n->fl & AF_AT) { sb_add(o, " at "); ast_print_node(o, a->next, 1); } break;
    default: sb_add(o, "?"); break;
    }
    if (par) sb_add(o, ")");
}
/* THE CANONICAL TEXT of a tree, appended to o */
static void ast_print(Sb *o, const AstTree *t) { if (t->root) ast_print_node(o, t->root, 1); }
