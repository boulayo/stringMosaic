/* mosaic_ast.h - THE SYNTAX TREE of the sets language: the grammar of docs/LANGUAGE.md § A read by hand, by recursive descent with precedence
 * climbing for the binary operators, on the tokens of mosaic_lex.h; the canonical text of a tree.
 *
 *   tree       AstNode: a syntactic kind (AK_*), an operator (AO_*), the position of its first token, the text of its token and its children. NO name is resolved: a word is a
 *              name (AK_NAME), not a set, a column or a function of the pick; that is the binder's work. All the nodes of a tree and a copy of its text live in one
 *              arena (AstTree), freed in one go (ast_free).
 *   parser     ast_parse(tree, START, text, line): START says what the text is (an expression, the sets file, a list of renders). The errors carry the byte where they are
 *              (ast_msg shows its line of the file, with a '^'); the parser stops at the first one, wherever it is.
 *   canonical  ast_print_node: the text of a tree with the words of the language in lower case (a name that the binder found an object of a pool as written: its case counts; one
 *              that the readers found a name as the names compare it), one space around the binary operators, texts in double quotes (not an element of a list that needs
 *              none) and the parentheses only where the precedence needs them; the signature of the configuration is
 *              computed on it (mosaic_sig.h). Read again it is the same tree, for every text the parser accepts (ast_eq and --parse-ast: mosaic_pdump.h). */

/* ---------------------------------------------------------------------------------------------------- the tree */
enum {
    AK_NUM, AK_TEXT, AK_NAME, AK_QNAME, AK_BOOL, AK_CALL, AK_LIST, AK_TABLE, AK_RULE, AK_BIN, AK_NOT, AK_NEG, AK_IN, AK_LIKE, AK_MATCHES,
    AK_CASE, AK_WHEN, AK_ELSE, AK_DISTINCT, AK_WHEREARG, AK_PATEL, AK_ANY, AK_BARE, AK_RAW, AK_NAMED, AK_HEADER, AK_GROUP, AK_OPTQ, AK_UNION,
    AK_PICK, AK_WHERE, AK_SEP, AK_TAIL, AK_DIRS, AK_DECL, AK_RENDERS, AK_FILE, AK_NKINDS
};
static const char *const AK_NAMES[] = { "num", "text", "name", "qname", "bool", "call", "list", "table", "rule", "bin", "not", "neg", "in", "like", "matches",
    "case", "when", "else", "distinct", "wherearg", "pat", "any", "bare", "raw", "named", "header", "group", "optq", "union",
    "pick", "where", "sep", "tail", "directions", "decl", "renders", "file" };
typedef char ast_kind_names_ok[sizeof AK_NAMES / sizeof AK_NAMES[0] == AK_NKINDS ? 1 : -1];
enum { AO_NONE, AO_OR, AO_AND, AO_EQ, AO_NE, AO_LT, AO_LE, AO_GT, AO_GE, AO_ADD, AO_SUB, AO_MUL, AO_DIV, AO_MOD, AO_POW, AO_IN, AO_LIKE, AO_MATCHES };
static const char *const AO_TEXT[] = { "", "or", "and", "=", "!=", "<", "<=", ">", ">=", "+", "-", "*", "/", "%", "^", "in", "like", "matches" };
#define AF_PAREN 1u          /* written in parentheses (only for the rule 'a comparison does not follow another'; not part of the tree) */
#define AF_IMPLIED 2u        /* in / like / matches without a subject: the subject is implied (the text, the object) */
#define AF_NOT 4u            /* x not in S, x not like P, x not matches P */
#define AF_SUBJ 8u           /* case X when ...: the first child is the subject */
#define AF_REPL 16u          /* pick ... with replacement */
#define AF_BAREFORM 32u      /* a set of more items as an argument of a call, without its parentheses: distinct(a union b) */
#define AF_PER 64u           /* where CONDITION per NAME */
#define AF_AT 128u           /* sep SET at CONDITION */
#define AF_OFF 256u          /* [name]!: a set switched off */
#define AF_TRUE 512u         /* the boolean true */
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
    int tb, te;              /* the text of the node as it is written, from its first token to its last one (with the parentheses around it); of an argument of a call of the header (the
                                value of a named one): up to the ',' or the ')' */
    int xerr, xpos;          /* an argument that must be a number or a condition and is not one: its text read alone has a syntax error, at this byte (reported in its place) */
};
/* the starting symbols: what a text is */
enum { AST_EXPR, AST_FILE, AST_RENDERS, AST_NSTARTS };
static const char *const AST_START_NAMES[] = { "expr", "file", "renders" };
typedef struct AstBlk { struct AstBlk *next; size_t used, cap; } AstBlk;    /* a block of the arena (its bytes follow) */
typedef struct AstTree {
    AstBlk *blk;             /* the arena: the nodes and the text */
    char *src;               /* the text (of a file: its lines joined, lx_lines) */
    LxSeg *seg; int nseg;    /* its lines in the file (nseg 0: a text on its own) */
    int line, start;         /* the line of a text on its own (0: none) and the starting symbol */
    AstNode *root;
    int nerr, epos;          /* the syntax error (the parser stops at the first one) and its byte */
    struct AstTree *next;    /* the trees of the context (sx->trees), which live as long as it */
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
/* the place of the byte pos of the text: its line of the file (0: none); *s the line as it is written, *in the place in it */
static int ast_place(const AstTree *t, int pos, const char **s, int *in) {
    *s = t->src; *in = pos; if (!t->nseg) return t->line;
    int a = 0; for (int b = t->nseg - 1; a < b; ) { int m = (a + b + 1) / 2; if (t->seg[m].at <= pos) a = m; else b = m - 1; }
    *s = t->seg[a].s; *in += t->seg[a].in - t->seg[a].at; return t->seg[a].line;
}
static int ast_line(const AstTree *t, int pos) { const char *s; int in; return ast_place(t, pos, &s, &in); }
static int ut_line(const AstUnit *u) { return ast_line(u->t, u->a); }
/* THE MESSAGE OF AN ERROR at the byte pos of the text of t (pre: how it begins, "sets: "). Returns -2 */
static int ast_msg(MosaicCtx *sx, const char *pre, const AstTree *t, int pos, const char *fmt, ...) {
    const char *s; int in, line = ast_place(t, pos, &s, &in); va_list ap; va_start(ap, fmt); int r = lx_vdiag(sx, pre, line, lx_col(s, s + in), s, fmt, ap); va_end(ap); return r;
}
/* the text of an element of a list: a text in quotes or a bare text, its escapes decoded (the parser has checked them), in the arena of t */
static char *ast_entry(AstTree *t, const AstNode *e) { char *o = (char *)ast_alloc(t, (size_t)e->n + 1); int bad; lx_decode(e->s, e->s + e->n, o, &bad); return o; }
/* THE ARITHMETIC of the numbers of the expressions (SQL on the integers), the same in the folding of the constants (ast_const) and in the evaluators: an operator or a
 * numeric function (X_ADD ... X_MOD, X_POW ... X_SQRT; a, and b for two operands). A result beyond the bounds of the domain is the bound; / and % truncate toward zero, as in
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
    default: return pe_sqrt(a);                                                                /* X_SQRT */
    }
}
/* the numeric functions, of one argument: the node of the word (-1: not one) */
static int numfn(int kw) { return kw == LXK_ABS ? X_ABS : kw == LXK_SQRT ? X_SQRT : -1; }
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
    case AK_CALL:
        if ((f = numfn(lx_kw(n->s, (size_t)n->n))) < 0 || !n->kid || n->kid->next || !ast_const(n->kid, &a)) return 0;
        *v = pe_arith(f, a, 0); return 1;
    default: return 0;
    }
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
/* A SYNTAX ERROR at the place where the reading stops (at; NULL: the cursor); when it stops at the end of the text or at the '[' of what may be the next declaration, with a bracket
 * or a quote of this one never closed, where that opens */
static AstNode *ap_fail(AstP *P, const char *at) {
    if (P->bad) return NULL;
    P->bad = 1; if (P->silent) return NULL;
    if (!at) at = P->p;
    if (!*hc_ws(at) || *at == '[') { const char *o = lx_unclosed(P->from); if (o && o < at) at = o; }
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
static AstNode *ap_ends(AstP *P, AstNode *n, int tb) { if (n) { n->tb = tb; n->te = (int)(P->p - P->s0); } return n; }        /* the text of n: from tb to the cursor */
static int ap_at(AstP *P) { return (int)(ap_peek(P)->s - P->s0); }                                                            /* where the next token starts */
static const char *ap_ws(const char *p) { while (lx_space(*p)) p++; return p; }

/* THE WORDS OF THE HEADER are one table (HC_FNS, mosaic_header.h), which the parser reads too: the kinds of the arguments of a call (an integer or a calculation on the
 * element, one end of an interval (K or min, max), a text, a set (the characters of change and insert, distinct), the table of replace, a path, an end of range, a date, a condition
 * or a definition, a component) and what a word is */
enum { HA_INT = 1, HA_CNT, HA_TEXT, HA_SET, HA_TABLE, HA_PATH, HA_VALUE, HA_DATE, HA_BODY, HA_COMP };
static int hc_argkind(int kw, int i, int last);    /* the kind of the argument i of a call of the word kw (last: it is its last argument); 0: no kind (an expression or a text) */
static AstNode *ap_expr(AstP *P, int minp);
static AstNode *ap_prefix(AstP *P, int minp);
static int hc_argname(int kw, int name);            /* the word name can be the name of an argument of the word kw (classes: any name is one of a class; a word that is not of the header or has no arguments: the builder says it) */
static int hc_wordkind(int kw);                     /* the word kw in a header: 0 not a word of the header, 1 a source (cross, range, file ...), 2 another word (a function, only, a role) */
static AstNode *ap_set_term(AstP *P);
static AstNode *ap_hcall(AstP *P, AstNode *call);

static AstNode *ap_word_node(AstP *P) { LxTok t = *ap_peek(P); int b = ap_at(P); ap_next(P); return ap_ends(P, ap_tok(P, AK_NAME, &t), b); }
/* [name]: a name, whatever its characters, without quotes and beginning with a letter (lx_qname_bad) */
static AstNode *ap_qname(AstP *P) {
    LxTok t = *ap_peek(P); int b = ap_at(P); ap_next(P);
    const char *a = ap_ws(t.s + 1), *e = t.s + t.n - 1, *at; while (e > a && lx_space(e[-1])) e--;
    if (lx_qname_bad(a, (size_t)(e - a), &at)) return ap_fail(P, at == a ? t.s : at);
    return ap_ends(P, ap_tok(P, AK_QNAME, &t), b);
}
/* a name where a name goes: a word or [name] */
static AstNode *ap_name(AstP *P) { const LxTok *t = ap_peek(P); return t->kind == LX_NAME ? ap_qname(P) : t->kind == LX_WORD ? ap_word_node(P) : ap_fail(P, t->s); }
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
        if (*p == '"') { const char *q = lx_qend(p); if (!q) { ap_fail(P, p); return NULL; } p = q; }
    }
    return p;
}
/* one side of an element, read by the rule of every element (lx_item): a text in quotes (the whole side) or a bare text (the characters as they are: the binder decodes the
 * escapes) */
static AstNode *ap_item_text(AstP *P, const char *a, const char *e) {
    if (lx_item(&a, &e)) return ap_fail(P, a);
    AstNode *n = ap_new(P, e > a && *a == '"' ? AK_TEXT : AK_BARE, a); n->s = a; n->n = (int)(e - a); return ap_checked(P, n);
}
/* a LIST in braces: the elements are data, as in the lines of a set: a text in quotes, a bare text (up to the comma, without the spaces at its ends), range(...) or dates(...). The cursor is on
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
        LxTok w; const char *we = lx_tok(P->s0, q, LX_NAMES | LX_DATA, &w); int kw = w.kind == LX_WORD && *ap_ws(we) == '(' ? lx_kw(w.s, w.n) : 0, rg = kw == LXK_RANGE || kw == LXK_DATES;
        if (!table && w.kind == LX_WORD && (*we == '(' || rg)) {                                              /* range(...) or dates(...): another call is no generator */
            if (!rg) return ap_fail(P, q);
            ap_seek(P, q); it = ap_word_node(P); if (!ap_hcall(P, it)) return NULL; it->kind = AK_CALL; q = P->p;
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
        if (*q == ',') { q = ap_ws(q + 1); if (*q == '}') return ap_fail(P, q); continue; }                   /* {a, }: the empty text is written "" */
        if (*q == '}') { q++; break; }
        return *q ? ap_fail(P, q) : ap_fail(P, o.s);
    }
    ap_seek(P, q); return ap_ends(P, L, L->pos);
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
static AstNode *ap_plain(AstP *P);
/* the pattern of like / matches: a text in quotes */
static AstNode *ap_pattern_text(AstP *P, const LxTok *op) {
    LxTok t = *ap_peek(P);
    if (t.kind != LX_TEXT) return ap_fail(P, t.s);
    ap_next(P); AstNode *n = ap_tok(P, AK_TEXT, &t);
    return op->kw == LXK_MATCHES ? n : ap_checked(P, n);                                       /* a regular expression is written raw */
}
/* in / like / matches with the subject implied, at the start of an operand */
static AstNode *ap_test_rhs(AstP *P, int op, const LxTok *at, AstNode *subj) {
    AstNode *r = op != AO_IN ? ap_pattern_text(P, at) : ap_plain(P); if (!r) return NULL;
    AstNode *n = ap_new(P, op == AO_LIKE ? AK_LIKE : op == AO_MATCHES ? AK_MATCHES : AK_IN, subj ? P->s0 + subj->pos : at->s); n->s = at->s; n->n = (int)at->n;
    if (subj) { n->kid = subj; subj->next = r; } else { n->kid = r; n->fl |= AF_IMPLIED; }
    return n;
}
static AstNode *ap_prefix1(AstP *P, int minp) {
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
static AstNode *ap_prefix(AstP *P, int minp) { int b = ap_at(P); return ap_ends(P, ap_prefix1(P, minp), b); }
/* PRECEDENCE CLIMBING: an operand, then every operator of precedence >= minp with its right operand (left associative; one test per operand) */
static AstNode *ap_expr(AstP *P, int minp) {
    if (++P->depth > AST_MAXDEPTH) { P->depth--; return ap_fail(P, NULL); }
    int b = ap_at(P); AstNode *l = ap_prefix(P, minp);
    while (l) {
        int prec = 0, ntok = 1, op = ap_binop(P, &prec, &ntok);
        if (!op) break;
        if (prec < minp) break;
        LxTok at = *ap_peek(P);
        if (prec == PR_TEST && ap_is_test(l) && !(l->fl & AF_PAREN)) { l = ap_fail(P, at.s); break; }
        ap_next(P); if (ntok == 2) { if (op != AO_IN) at = *ap_peek(P); ap_next(P); }      /* (not in: the node starts at not; like and matches at their word) */
        if (prec == PR_TEST && op >= AO_IN) { if ((l = ap_ends(P, ap_test_rhs(P, op, &at, l), b)) && ntok == 2) l->fl |= AF_NOT; continue; }
        AstNode *r = ap_expr(P, prec == PR_TEST ? PR_ADD : prec + 1); if (!r) { l = NULL; break; }
        l = ap_ends(P, ap_two(P, AK_BIN, op, P->s0 + l->pos, l, r), b); l->s = at.s; l->n = (int)at.n;
    }
    P->depth--; return l;
}

/* ---- the sets ----
 * AN OPERAND: a name, [name], {list}, a call that gives a set (cross(...), range(...), file(...), distinct(...), ...), a set in parentheses: what follows in, sep, tail and from.
 * A SOURCE: an operand or pick N from OPERAND, each with its own parts right after it: sep SET [at CONDITION], tail SET and directions both of a cross or a permute, with
 * replacement and sep of a pick.
 * A SET, where a whole set goes (a declaration, a component, the set of change / insert, inside distinct(...) and in parentheses): the sources joined by union, then its steps
 * (functions and where) in the order they are applied, which hold for the whole set. What contains it says what may follow. A text in quotes is not a set */
static AstNode *ap_group(AstP *P);
static AstNode *ap_plain(AstP *P) {
    const LxTok *t = ap_peek(P); int b = ap_at(P);
    if (lx_sym(t, '{')) return ap_list(P);
    if (lx_sym(t, '(')) return ap_group(P);
    if (t->kind == LX_WORD) {
        LxTok t2; ap_peek2(P, &t2); int k = hc_wordkind(t->kw);
        if (lx_sym(&t2, '(') ? k != 1 : k) return ap_fail(P, t->s);                             /* a word of the header is never the bare name of a set, and only a source is called */
    }
    AstNode *n = ap_name(P); if (!n || n->kind != AK_NAME || !lx_sym(ap_peek(P), '(')) return n;
    n->kind = AK_CALL; return ap_ends(P, ap_hcall(P, n), b);
}
static int ast_ispart(const AstNode *n) { return n->kind == AK_SEP || n->kind == AK_TAIL || n->kind == AK_DIRS; }      /* a part of a source: its last children */
/* THE PARTS of the source n, right after it, in any order */
static AstNode *ap_parts(AstP *P, AstNode *n) {
    AstNode **tail = &n->kid; int pick = n->kind == AK_PICK, w = n->kind == AK_CALL ? lx_kw(n->s, (size_t)n->n) : 0;
    if (!pick && w != LXK_CROSS && w != LXK_PERMUTE) return n;
    while (*tail) tail = &(*tail)->next;
    for (;;) {
        LxTok t = *ap_peek(P); int kw = t.kind == LX_WORD ? t.kw : 0, b = ap_at(P); AstNode *x;
        if (pick && kw == LXK_WITH) {
            ap_next(P); if (!ap_word(ap_peek(P), LXK_REPLACEMENT)) return ap_fail(P, ap_peek(P)->s);
            ap_next(P); n->fl |= AF_REPL; ap_ends(P, n, n->tb); continue;
        }
        if (kw == LXK_SEP || (kw == LXK_TAIL && !pick)) {
            ap_next(P); AstNode *v = ap_plain(P); if (!v) return NULL;
            x = ap_one(P, kw == LXK_SEP ? AK_SEP : AK_TAIL, t.s, v);
            if (kw == LXK_SEP && ap_word(ap_peek(P), LXK_AT)) { ap_next(P); if (!(v->next = ap_expr(P, 1))) return NULL; x->fl |= AF_AT; }
        } else if (kw == LXK_DIRECTIONS && !pick) {
            ap_next(P); if (!ap_word(ap_peek(P), LXK_BOTH)) return ap_fail(P, ap_peek(P)->s);
            ap_next(P); x = ap_new(P, AK_DIRS, t.s);
        } else return n;
        *tail = ap_ends(P, x, b); tail = &x->next; ap_ends(P, n, n->tb);
    }
}
static AstNode *ap_source(AstP *P) {
    LxTok k = *ap_peek(P); int b = ap_at(P); AstNode *n;
    if (ap_word(&k, LXK_PICK)) {                                                                /* pick SIZE from POOL */
        ap_next(P); if (ap_word(ap_peek(P), LXK_FROM)) return ap_fail(P, ap_peek(P)->s);
        AstNode *size = ap_expr(P, 1); if (!size) return NULL;
        if (!ap_word(ap_peek(P), LXK_FROM)) return ap_fail(P, ap_peek(P)->s);
        ap_next(P); AstNode *pool = ap_plain(P); if (!pool) return NULL;
        n = ap_ends(P, ap_two(P, AK_PICK, 0, k.s, size, pool), b);
    } else n = ap_plain(P);
    return n ? ap_parts(P, n) : NULL;
}
/* a step of a set: where CONDITION [per NAME], which ends at the first word that cannot go on with the condition, or a word of the header with its arguments (a function, only) */
static AstNode *ap_step(AstP *P) {
    LxTok w = *ap_peek(P); int b = ap_at(P); AstNode *n;
    if (ap_word(&w, LXK_WHERE)) {
        ap_next(P); AstNode *c = ap_expr(P, 1); if (!c) return NULL;
        n = ap_one(P, AK_WHERE, w.s, c);
        if (ap_word(ap_peek(P), LXK_PER)) { ap_next(P); if (!(c->next = ap_name(P))) return NULL; n->fl |= AF_PER; }
    } else {
        if (!(n = ap_name(P))) return NULL;
        if (lx_sym(ap_peek(P), '(')) { n->kind = AK_CALL; if (!ap_hcall(P, n)) return NULL; }
    }
    return ap_ends(P, n, b);
}
/* A SET where a whole set goes: its items (the sources with union between them, the steps) in a header */
static AstNode *ap_setx(AstP *P) {
    int b = ap_at(P); AstNode *h = ap_new(P, AK_HEADER, ap_peek(P)->s), **tail = &h->kid;
    for (;;) {
        AstNode *it = ap_source(P); if (!it) return NULL;
        *tail = it; tail = &it->next;
        const LxTok *t = ap_peek(P); if (!ap_word(t, LXK_UNION)) break;
        *tail = ap_tok(P, AK_UNION, t); tail = &(*tail)->next; ap_next(P);
    }
    for (const LxTok *t; (t = ap_peek(P))->kind == LX_WORD && t->kw != LXK_UNION && hc_wordkind(t->kw) == 2; ) {
        AstNode *it = ap_step(P); if (!it) return NULL;
        *tail = it; tail = &it->next;
    }
    return ap_ends(P, h, b);
}
/* a set as an argument: one operand as it is, otherwise the set in parentheses that it is (AF_BAREFORM: written without them) */
static AstNode *ap_set_term(AstP *P) {
    AstNode *h = ap_setx(P); if (!h || !h->kid->next) return h ? h->kid : NULL;
    AstNode *g = ap_one(P, AK_GROUP, P->s0 + h->pos, h); g->fl |= AF_BAREFORM; return ap_ends(P, g, h->tb);
}
/* a set written in parentheses */
static AstNode *ap_group(AstP *P) {
    int b = ap_at(P); AstNode *g = ap_new(P, AK_GROUP, ap_peek(P)->s); ap_next(P);
    if (++P->depth > AST_MAXDEPTH) { P->depth--; return ap_fail(P, NULL); }
    AstNode *h = ap_setx(P); P->depth--; if (!h) return NULL;
    if (!lx_sym(ap_peek(P), ')')) return ap_fail(P, ap_peek(P)->s);
    ap_next(P); g->kid = h; return ap_ends(P, g, b);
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
/* NAME = value (in every call): a name (a word or [name]; a text in quotes is not one) followed by one '=' ('==' is a syntax error) */
static int ap_is_named(AstP *P) {
    const char *p0 = P->p; LxTok t = *ap_peek(P); int r = 0;
    if (t.kind == LX_WORD || t.kind == LX_NAME || t.kind == LX_TEXT) { ap_next(P); r = lx_sym(ap_peek(P), '='); }
    ap_seek(P, p0); return r;
}
/* NAME = value: a condition (cond: the classes), a list in braces, or an argument */
static AstNode *ap_named(AstP *P, int cond) {
    AstNode *nm = ap_name(P); if (!nm) return NULL;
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
        AstNode *a; int isn = kw != LXK_EXTRACT && kw != LXK_DROP && ap_is_named(P), tb = (int)(ap_peek(P)->s - P->s0); const char *end = lx_scan(P->p, ",)");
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

/* ---- the file ---- */
/* the chains of [@renders] (words and calls), one on each line, or more on a line with a comma between them */
static AstNode *ap_renders(AstP *P, const char *at) {
    AstNode *r = ap_new(P, AK_RENDERS, at), **rt = &r->kid, **tail = NULL; int line = -1;
    for (const LxTok *t; !ap_end(t = ap_peek(P)) && t->kind != LX_NAME; ) {
        int l = ast_line(P->t, ap_at(P));
        if (tail && lx_sym(t, ',')) { ap_next(P); tail = NULL; if (ap_peek(P)->kind != LX_WORD) return ap_fail(P, ap_peek(P)->s); continue; }
        if (t->kind != LX_WORD) return ap_fail(P, t->s);
        if (!tail || l != line) { *rt = ap_new(P, AK_HEADER, t->s); tail = &(*rt)->kid; rt = &(*rt)->next; }
        AstNode *it = ap_step(P); if (!it) return NULL;
        *tail = it; tail = &it->next; line = ast_line(P->t, it->te - 1);
    }
    return r;
}
/* THE FILE: the declarations, [name] (with '!': switched off) and its set, and the sections [@renders]. A line break is a space like the others: where a set is complete, a name
 * in brackets begins the next declaration */
static AstNode *ap_file(AstP *P) {
    AstNode *f = ap_new(P, AK_FILE, NULL), **tail = &f->kid;
    for (const LxTok *t; !ap_end(t = ap_peek(P)); ) {
        if (t->kind != LX_NAME) return ap_fail(P, t->s);
        LxTok k = *t; const char *a = ap_ws(k.s + 1), *e = k.s + k.n - 1; while (e > a && lx_space(e[-1])) e--;
        P->from = k.s; AstNode *d;
        if (e > a && *a == '@' && lx_is(a + 1, (size_t)(e - a - 1), LXK_RENDERS)) { ap_next(P); d = ap_renders(P, k.s); }
        else if ((d = ap_qname(P))) {
            d->kind = AK_DECL; if (lx_sym(ap_peek(P), '!')) { ap_next(P); d->fl |= AF_OFF; }
            d->kid = ap_setx(P); if (d->kid && !ap_end(ap_peek(P)) && ap_peek(P)->kind != LX_NAME) ap_fail(P, ap_peek(P)->s);
        }
        if (P->bad) return NULL;
        *tail = d; tail = &d->next;
    }
    return f;
}
/* THE PARSER: reads text (copied) as START; line: the line of a text on its own. 0 = ok (t->root), -1 = a syntax error (t->nerr, at t->epos) */
static int ast_parse(AstTree *t, int start, const char *text, int line) {
    memset(t, 0, sizeof *t); size_t len = strlen(text); char *f = (char *)ast_alloc(t, len + 1); memcpy(f, text, len + 1); int open = 0;
    t->src = f; t->line = line; t->start = start;
    if (start != AST_EXPR) {
        size_t nl = 1; for (const char *p = text; (p = strchr(p, '\n')); p++) nl++;
        t->src = (char *)ast_alloc(t, len + 2); t->seg = (LxSeg *)ast_alloc(t, sizeof *t->seg * nl); t->nseg = lx_lines(f, t->src, t->seg, &open);
    }
    AstP P; memset(&P, 0, sizeof P); P.t = P.et = t; P.s0 = P.from = P.p = t->src;
    t->root = start == AST_EXPR ? ap_at_end(&P, ap_expr(&P, 1)) : start == AST_FILE ? ap_file(&P) : ap_at_end(&P, ap_renders(&P, NULL));
    if (open && !t->nerr) ap_fail(&P, lx_unclosed(t->src));
    return t->nerr ? -1 : 0;
}
/* a text of the context, read as START into a tree that stays until the context is freed */
static AstTree *tree_read(MosaicCtx *sx, int start, const char *text) { AstTree *t = (AstTree *)xcalloc(1, sizeof *t); ast_parse(t, start, text, 0); t->next = sx->trees; sx->trees = t; return t; }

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
        for (int i = 0; a && !ast_ispart(a); a = a->next, i++) { const AstNode *g = a->kind == AK_OPTQ ? a->kid : a; sb_add(o, "%s", i ? lx_kw(n->s, (size_t)n->n) == LXK_PATTERN ? " " : ", " : ""); ast_print_node(o, g->kind == AK_GROUP ? g->kid : g, 1); if (g != a) sb_add(o, "?"); }
        sb_add(o, ")"); for (; a; a = a->next) ast_print_node(o, a, 1); break;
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
    case AK_PICK: sb_add(o, "pick "); ast_print_node(o, a, 1); sb_add(o, " from "); ast_print_node(o, a->next, PR_PRIMARY); if (n->fl & AF_REPL) sb_add(o, " with replacement"); for (a = a->next->next; a; a = a->next) ast_print_node(o, a, 1); break;
    case AK_WHERE: sb_add(o, "where "); ast_print_node(o, a, 1); if (n->fl & AF_PER) { sb_add(o, " per "); ast_print_node(o, a->next, 1); } break;
    case AK_SEP: case AK_TAIL: sb_add(o, n->kind == AK_SEP ? " sep " : " tail "); ast_print_node(o, a, 1); if (n->fl & AF_AT) { sb_add(o, " at "); ast_print_node(o, a->next, 1); } break;
    case AK_DIRS: sb_add(o, " directions both"); break;
    case AK_DECL: { const char *x; int k = ast_qtrim(n, &x); sb_add(o, "[%.*s]%s ", k, x, (n->fl & AF_OFF) ? "!" : ""); ast_print_node(o, a, 1); break; }
    case AK_RENDERS: sb_add(o, "[@renders] "); ast_kids(o, a, ", "); break;
    case AK_FILE: ast_kids(o, a, "\n"); break;
    default: sb_add(o, "?"); break;
    }
    if (par) sb_add(o, ")");
}
