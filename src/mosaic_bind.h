/* mosaic_bind.h - THE BINDER of the sets language: the syntax tree of mosaic_ast.h gets its names resolved, its types and its levels
 * checked, and is then LOWERED to the structures the engine uses: XN (the conditions, the rules of the picks, the numeric arguments of the functions, the conditions on the
 * pieces of a text: count(...) of a text, the classes) and PartOp (the counts of extract and drop). The names are resolved here and only here: the parser never looks at what
 * is declared (the header, whose words are those of a table, is built by mosaic_header.h).
 *
 *   context    BindCx: what the names of a text can be (the sets declared, the pool of a pick with its columns and its objects, the columns of a cross or of the candidate, the classes of
 *              the set, the two objects of a pair, count(a, b, C)) and the LEVEL of the text: a whole pick (LVL_PICK), one object or the text of an element (LVL_OBJ), a pair of objects
 *              (LVL_PAIR), the joint of 'sep ... at' (LVL_GAP), a piece of a text (LVL_PIECE: count(...) of a text, the classes), an object like the others.
 *   binder     bd_expr: every node of the tree gets what it means (AstNode.bk: BK_*), its type (bt: T_B a condition, T_N a number, T_C a value of a column, T_S a text,
 *              T_P an object of a pair) and what the lowering needs (bw, bv, bx). A name is looked up in the scopes in one order (bd_lookup); what each level allows is two tables
 *              (BD_LVMSG for the constructs, BD_SYMMSG for the names).
 *   functions  BD_FNS: ONE table of the functions of the conditions, with their levels, their arguments, the type of their result and their messages; one check of the number and
 *              of the kind of the arguments for all of them (bd_call). What a function MEANS (the PeAgg it fills) stays one case per function (bd_lower_call).
 *   lowering   bd_lower: the nodes the engine evaluates (mosaic_pickcond.h, mosaic_pieceexpr.h).
 *   units      THE READER OF THE CONDITIONS: every text of a condition that the reader of the file finds, with its line: the where of a text (a header, the where lines
 *              of a cross or of a union, the candidate, the parts of a where line of a pick about the whole string: bd_where), a where line of a pick with per (bd_pick_line),
 *              the condition of 'sep ... at' (bd_cut_line), classes(...), the counts of extract and drop (bd_classes_line, bd_counts_line), a numeric argument of a function
 *              (bd_numx_line). An error is reported once (bd_report): "sets: line L, column C: ", what the unit is, the message, then the text with a '^' under
 *              the place.
 *
 * The decisions of the language apply: [name] is always a name and "..." always a text (in [bad words] is the set, in {"bad words"} the text); the division rounds
 * down; the hyphen is the minus where a calculation can be (len-1 is len - 1 whatever is declared). Membership is always written with in: a set alone (a list,
 * a name, a text) is never a condition. After a comparison a text is written in quotes and a bare word is a name, whatever is compared (a column of a cross, a piece,
 * a column of a pool, an object of a pair). */

/* ---------------------------------------------------------------------------------------------------- what a node means once bound */
enum {
    BK_NONE,
    BK_NUM,        /* a number (bv); a boolean (bt T_B); a label of case (BF_LABEL, bv its code) */
    BK_CTX,        /* a position of an object: bv = CV_*, bw = whose */
    BK_ATTR,       /* a column of the pool: bv = the attribute, bw = whose */
    BK_VAL,        /* a value of a column: bv = its index + 1, bw = the attribute */
    BK_SPROP,      /* len, bytes, or a column read as a number (SP_NUMV): bv = SP_*, bw = whose */
    BK_TEXT,       /* the text of a column of a cross: bw = whose */
    BK_PV,         /* one of the two objects of a pair: bw = 1 or 2 */
    BK_ITEMS,      /* the object is one of a list (bx: BList; bw = whose): the objects of a pool, texts, or a declared set read when it is expanded */
    BK_IN,         /* x in SET: the object (bw) is one of its set, the last child (BK_ITEMS or BK_ANYOF) */
    BK_ANYOF,      /* (A union B ...) after in: one of the sets (each BK_ITEMS or BK_ANYOF) */
    BK_INL,        /* a number or a value is one of a list (bx: BList of codes); the subject is the first child */
    BK_SPRED,      /* like / matches: bv = SQ_*, bw = whose, bx = the pattern */
    BK_TCOUNT,     /* count(PIECES) of the text: bw = whose; the pieces are the last child */
    BK_SEQ,        /* two columns of a cross with the same text: bw, bv = the two */
    BK_SAMEOBJ,    /* a == b in a pair: the same object of the pool (bv = the operator) */
    BK_ARITH,      /* + - * / % ^ and the numeric functions: bv = X_ADD ... X_MOD, X_POW ... X_LEAST, on the children in order */
    BK_NEG, BK_CMP, BK_AND, BK_OR, BK_NOT,
    BK_CASE,       /* case ... end */
    BK_CALL,       /* a function of the table: bx = its row */
    BK_SKIP,       /* the node stands for its first child (distinct X) */
    BK_CLS         /* a class of the pieces (in V): bx = its condition, an XN */
};
#define BF_LABEL 1u       /* a label, or a case that gives labels */
#define BF_NEG 2u         /* != and not in: the result is negated */
#define BF_ATTR 4u        /* a column or a value of one is inside (the comparisons of a column) */
#define BF_CTX 8u         /* a position is inside (pos, n, ..., idx) */
#define BF_POS 16u        /* a position other than idx and n is inside */
#define BF_N 32u          /* n is inside */
#define BF_GAP 64u        /* a position at the joint of 'sep ... at' */
#define BF_INFLAGS (BF_ATTR | BF_CTX | BF_POS | BF_N)    /* what a node gets from its children */
/* a resolved list: texts (s: the objects of a pool, or texts), codes (v: numbers, values + 1, labels), a declared set taken when the set of the condition is built (sref = the set
 * + 1) */
enum { BLM_TYPES, BLM_TEXTS, BLM_SREF, BLM_CODES };
typedef struct { int mode, n, sref; char **s; long long *v; } BList;

/* ---------------------------------------------------------------------------------------------------- the functions of the conditions: THE TABLE */
enum { BA_COND = 1, BA_VAL, BA_NUM, BA_DOM, BA_ATTR, BA_INT, BA_PATEL, BA_KEY, BA_PIECES, BA_COLUMN };
#define BO_CIRCULAR 1u    /* run(..., circular) */
#define BO_SEGMENT 2u     /* ascending(..., segment) */
#define BO_STRICT 4u      /* ascending(..., strict) */
#define BO_WHERE 8u       /* ascending(..., where P) */
#define BO_COND 16u       /* run(..., P): one condition among the options */
#define BO_KEY 32u        /* ascending(K1, K2): more keys among the options */
#define BR_COLS 1u        /* only with the columns of a cross (len(COLUMN)) */
#define LVM(l) (1u << (l))
enum { LC_LIKE, LC_MATCHES, LC_TCOUNT, LC_AGG, LC_N };     /* the constructs that hold for a single object (their messages: BD_LVMSG) */
typedef struct BFn {
    int kw, distinct;                  /* the word, and whether the first argument is 'distinct X' */
    unsigned levels; int lc, rf;       /* where it is this function; whose messages it uses where it is not (BD_LVMSG); BR_* */
    int agg, type;                     /* the function of the engine (AG_*, -1 none) and the type of the result */
    unsigned char arg[3]; int nfix, nmax;   /* the arguments in order (nfix are needed); the last one can be repeated up to nmax times */
    int lo, hi;                        /* the range of the integer argument (hi 0: up to the number of values of the column) */
    unsigned opts;                     /* what can follow the arguments, in any order (BO_*) */
    const char *range;                 /* when the integer argument is out of range (%s: the function, or %d: the number of values of the column) */
    const char *toomany;               /* when the repeated argument is written too many times (%d: the maximum) */
} BFn;
#define BD_PICK LVM(LVL_PICK)
static const BFn BD_FNS[] = {
    { LXK_COUNT,       0, BD_PICK, LC_AGG, 0, AG_COUNT,    T_N, { BA_COND },               1, 1, 0, 0, 0, NULL, NULL },
    { LXK_COUNT,       1, BD_PICK, LC_AGG, 0, AG_VALUES,   T_N, { BA_VAL, BA_COND },       1, 2, 0, 0, 0, NULL, NULL },
    { LXK_SUM,         0, BD_PICK, LC_AGG, 0, AG_SUM,      T_N, { BA_NUM, BA_COND },       1, 2, 0, 0, 0, NULL, NULL },
    { LXK_MAX,         0, BD_PICK, LC_AGG, 0, AG_MAX,      T_N, { BA_NUM, BA_COND },       1, 2, 0, 0, 0, NULL, NULL },
    { LXK_MIN,         0, BD_PICK, LC_AGG, 0, AG_MIN,      T_N, { BA_NUM, BA_COND },       1, 2, 0, 0, 0, NULL, NULL },
    { LXK_GROUPS,      0, BD_PICK, LC_AGG, 0, AG_GROUPS,   T_N, { BA_DOM, BA_INT, BA_COND }, 2, 3, 1, 8, 0, "%s(): the size goes from 1 to 8", NULL },
    { LXK_VALUES,      0, BD_PICK, LC_AGG, 0, AG_VALUES,   T_N, { BA_DOM, BA_INT, BA_COND }, 2, 3, 1, 8, 0, "%s(): the size goes from 1 to 8", NULL },
    { LXK_RUN,         0, BD_PICK, LC_AGG, 0, AG_RUN,      T_B, { BA_ATTR, BA_INT },       2, 2, 2, 0, BO_CIRCULAR | BO_COND, "run(): the length goes from 2 to %d", NULL },
    { LXK_DISJOINT,    0, BD_PICK, LC_AGG, 0, AG_DISJOINT, T_B, { BA_COND },               1, PE_MAXREQ, 0, 0, 0, NULL, "disjoint(): at most %d items" },
    { LXK_PATTERN,     0, BD_PICK, LC_AGG, 0, AG_PATTERN,  T_B, { BA_PATEL },              1, SC_MAXIT, 0, 0, 0, NULL, "pattern(): at most %d elements" },
    { LXK_FIRST,       0, BD_PICK, LC_AGG, 0, AG_COUNT,    T_B, { BA_COND },               1, 1, 0, 0, 0, NULL, NULL },
    { LXK_LAST,        0, BD_PICK, LC_AGG, 0, AG_COUNT,    T_B, { BA_COND },               1, 1, 0, 0, 0, NULL, NULL },
    { LXK_ADJACENT,    0, BD_PICK, LC_AGG, 0, AG_PAIR,     T_B, { BA_COND, BA_COND },      2, 2, 0, 0, 0, NULL, NULL },
    { LXK_ASCENDING,   0, BD_PICK, LC_AGG, 0, AG_PAIR,     T_B, { BA_KEY },                1, 1, 0, 0, BO_SEGMENT | BO_STRICT | BO_WHERE | BO_KEY, NULL, NULL },
    { LXK_DESCENDING,  0, BD_PICK, LC_AGG, 0, AG_PAIR,     T_B, { BA_KEY },                1, 1, 0, 0, BO_SEGMENT | BO_STRICT | BO_WHERE | BO_KEY, NULL, NULL },
    { LXK_COUNT,       0, BD_PICK, LC_AGG, 0, AG_PAIR,     T_N, { 0 },                     3, 3, 0, 0, 0, NULL, NULL },             /* count(x, y, C): the pairs (bd_count_pairs) */
    { LXK_COUNT,       0, LVM(LVL_OBJ), LC_TCOUNT, 0, -1, T_N, { BA_PIECES },             1, 1, 0, 0, 0, NULL, NULL },             /* the pieces of the text of an object */
    { LXK_LEN,         0, LVM(LVL_OBJ), LC_TCOUNT, BR_COLS, -1, T_N, { BA_COLUMN },       1, 1, 0, 0, 0, NULL, NULL },
    { LXK_BYTES,       0, LVM(LVL_OBJ), LC_TCOUNT, BR_COLS, -1, T_N, { BA_COLUMN },       1, 1, 0, 0, 0, NULL, NULL },
};
#define BD_NFNS ((int)(sizeof BD_FNS / sizeof BD_FNS[0]))
/* the constructs that hold for a single object, and what they say where they cannot be: [construct][level] (NULL: allowed; %s: the text, or the function) */
#define BD_GAPOPS "'sep ... at' allows only pos, n, numbers and operators"
#define BD_PIECEFN "%s() is not allowed in a condition on a piece of a text"
#define BD_WHOLE "%s() works on the whole pick: it cannot be used here"
static const char *const BD_LVMSG[LC_N][5] = {
    /*              LVL_PICK                                  LVL_OBJ  LVL_PAIR                                              LVL_GAP                                  LVL_PIECE */
    [LC_LIKE]    = { "like \"...\" refers to a single item",     NULL, "like cannot be used inside a pair",                BD_GAPOPS ": like is not allowed here",    NULL },
    [LC_MATCHES] = { "matches \"...\" refers to a single item",  NULL, "matches cannot be used inside a pair",             BD_GAPOPS ": matches is not allowed here", NULL },
    [LC_TCOUNT]  = { NULL,                                       NULL, "count() cannot be used inside a pair",             BD_GAPOPS ": count() is not allowed here", BD_PIECEFN },
    [LC_AGG]     = { NULL, BD_WHOLE, BD_WHOLE, BD_GAPOPS ": %s() is not allowed here", BD_PIECEFN },
};
/* what a name can be, in the order it is looked for (bd_lookup), and what it says where it cannot be: [symbol][level] (%s: the name; NULL: allowed) */
enum { SY_NONE, SY_PV, SY_COLUMN, SY_CTX, SY_ATTR, SY_SPROP, SY_ITEM, SY_SET, SY_N };
#define BD_GAPNAME "'sep ... at' allows only pos and n: \"%s\" is not allowed"
#define BD_UNKNOWN "unknown name \"%s\""
#define BD_INPAIR "inside a pair '%s' needs the item it is about"
#define BD_PIECENAME "'%s' is not allowed in a condition on a piece of a text"
static const char *const BD_SYMMSG[SY_N][5] = {
    /*             LVL_PICK                                    LVL_OBJ  LVL_PAIR                                                          LVL_GAP     LVL_PIECE */
    [SY_NONE]   = { BD_UNKNOWN,                                NULL, NULL,                                                             BD_GAPNAME, NULL },
    [SY_PV]     = { NULL,                                      NULL, NULL,                                                             BD_GAPNAME, BD_PIECENAME },
    [SY_COLUMN] = { NULL,                                      NULL, NULL,                                                             BD_GAPNAME, BD_PIECENAME },
    [SY_CTX]    = { "'%s' describes the position of a single item", NULL, BD_INPAIR, BD_GAPNAME, BD_PIECENAME },
    [SY_ATTR]   = { "'%s' refers to a single item",            NULL, BD_INPAIR, BD_GAPNAME, BD_PIECENAME },
    [SY_SPROP]  = { "'%s' refers to a single item",            NULL, BD_INPAIR, BD_GAPNAME, NULL },
    [SY_ITEM]   = { "'%s' refers to a single item",            NULL, NULL,                                                             BD_GAPNAME, BD_PIECENAME },
    [SY_SET]    = { BD_UNKNOWN,                                NULL, NULL,                                                             BD_GAPNAME, NULL },
};
/* the positions a level allows (a bit per CV_*): the whole pick and a pair only n and nseg (the others need an object), the joint and a piece only pos and n */
static const unsigned BD_CTXOK[5] = { (1u << CV_N) | (1u << CV_NSEG), ~0u, (1u << CV_N) | (1u << CV_NSEG), (1u << CV_POS) | (1u << CV_N), (1u << CV_POS) | (1u << CV_N) };

/* the functions of one kind of node: never inlined in the recursion, so that a long chain (a and b and c ... 4000 times) costs a small frame per level */
#define BD_DEEP static __attribute__((noinline))

/* ---------------------------------------------------------------------------------------------------- the context */
typedef struct BindCx {
    MosaicCtx *sx; AstTree *t;
    const PePool *D; const PePick *E;  /* the pool the objects and the columns come from (FXW_D: the text of an element) */
    int lvl, owner1;                   /* the level; the set whose condition it is (+ 1, 0: none) */
    const CombSpec *colcs;             /* the columns: the components of a cross (its where lines) or the sets (the candidate) */
    const char *pv[2];                 /* the two objects of a pair, count(a, b, C) */
    const PartDef *pd;                 /* the classes that can be named among the pieces (those defined before) */
    AstNode *per; int perv;            /* 'per': the column (its name, bound) and the value while lowering */
    int bad, epos; char emsg[2400];    /* the first error: its byte in the text and its message (a name of 1023 characters fits) */
    int a, e; char keep;               /* the unit: its text src[a, e) (bd_open marks its end, bd_shut puts back the character there) */
} BindCx;

static int bd_fail(BindCx *B, int pos, const char *fmt, ...) {
    if (B->bad) return -1;
    B->bad = 1; B->epos = pos < 0 ? 0 : pos; va_list ap; va_start(ap, fmt); vsnprintf(B->emsg, sizeof B->emsg, fmt, ap); va_end(ap); return -1;
}
static char *bd_dup(BindCx *B, const char *s, size_t n) { char *r = (char *)ast_alloc(B->t, n + 1); memcpy(r, s, n); r[n] = 0; return r; }
static int bd_nkids(const AstNode *n) { int c = 0; for (const AstNode *k = n->kid; k; k = k->next) c++; return c; }
static const char *bd_at(const BindCx *B, int pos) { return B->t->src + pos; }
/* the text of a name: a word or a number as written, [name] without its brackets */
static const char *bd_text(BindCx *B, const AstNode *n) {
    if (n->kind == AK_QNAME) { const char *x; int k = ast_qtrim(n, &x); return bd_dup(B, x, (size_t)k); }
    return bd_dup(B, n->s, (size_t)n->n);
}
static int bd_isword(const AstNode *n) { return n->kind == AK_NAME || n->kind == AK_NUM || n->kind == AK_BOOL; }     /* one word as written (a name, a number, true) */
/* a name of the user written like a word of the language: an object of the pair, a column, an object of the pool (a value of a column is a text, never a name: U) */
static int bd_username(const BindCx *B, const char *w) {
    for (int i = 0; i < 2; i++) if (B->pv[i] && name_eq(B->pv[i], w)) return 1;
    const PePool *D = B->D; if (!D) return 0;
    return pe_find_attr(D, w) >= 0 || pe_item_find(D, w) >= 0;
}
/* the word of the language that w is here (0: a name): in lower case it is the word; with capitals too, if it is a word of the conditions and no name of the user is written so */
static int bd_kw(const BindCx *B, const char *w) {
    int k = lx_kw(w, strlen(w)); if (!k) return 0;
    int up = 0; for (const char *c = w; *c; c++) if (*c >= 'A' && *c <= 'Z') up = 1;
    if (!up) return k;
    return (LX_WORDTAB[k].flags & LW_COND) && !bd_username(B, w) ? k : 0;
}
static int bd_ctxvar(int kw) { for (int i = 0; kw && i < (int)(sizeof PE_CTXKW / sizeof PE_CTXKW[0]); i++) if (PE_CTXKW[i] == kw) return i; return -1; }
static int bd_sprop(int kw) { return kw == LXK_LEN ? SP_LEN : kw == LXK_BYTES ? SP_BYTES : -1; }
static int bd_numeric(const AstNode *n) { return n->bt == T_N || n->bt == T_C || n->bt == T_B; }     /* a boolean is 1 or 0 */
static void bd_in(AstNode *n, const AstNode *k) { if (k) n->bf |= k->bf & BF_INFLAGS; }
static BList *bd_list_new(BindCx *B, int mode, int cap) {
    BList *L = (BList *)ast_alloc(B->t, sizeof *L); memset(L, 0, sizeof *L); L->mode = mode;
    if (mode == BLM_CODES) L->v = (long long *)ast_alloc(B->t, sizeof(long long) * (size_t)(cap > 0 ? cap : 1));
    else L->s = (char **)ast_alloc(B->t, sizeof(char *) * (size_t)(cap > 0 ? cap : 1));
    return L;
}
/* the next token after the node n: where an operator that is missing would be */
static int bd_after(const BindCx *B, const AstNode *n) { const char *e = ast_end(B->t->src, n); while (lx_space(*e)) e++; return (int)(e - B->t->src); }
/* a construct that holds for a single object, at the level of the text: 0, or the message (BD_LVMSG) */
static int bd_level(BindCx *B, int pos, int c) { const char *m = BD_LVMSG[c][B->lvl]; return m ? bd_fail(B, pos, "%s", m) : 0; }
/* the text does not follow the grammar of the conditions, at pos (a list or a text alone is never a condition; a function with a form of its own written otherwise) */
static int bd_syntax(BindCx *B, int pos) { return bd_fail(B, pos, LX_SYNTAX); }
/* a label of case: its code (a label is a name: red = RED) */
static long long bd_label(BindCx *B, const char *w) {
    MosaicCtx *sx = B->sx;
    for (int i = 0; i < sx->nlab; i++) if (name_eq(sx->lab[i], w)) return -1000000000000LL + i;
    sx->lab = (char **)xrealloc(sx->lab, sizeof(char *) * (size_t)(sx->nlab + 1)); sx->lab[sx->nlab] = xstrdup(w); return -1000000000000LL + sx->nlab++;
}
/* A DECLARED SET j NAMED IN A CONDITION (written w, at pos) is worth its elements after its functions, taken when the set of the condition is built (set_cited): a set, or
 * the candidate, is built after the picks are made, and its condition gets them later (1: an sref); the conditions of a pick and the chains of [@renders] are made
 * now (0: the elements are SET[j]). j is an INGREDIENT of the set whose condition it is (of the set of this pick): like the sets cited by cross or change, it does not enter the
 * candidates on its own; of the candidate (its columns are the sets, also when a piece is compared with it) or of a chain of [@renders] it is only off. -1 with the error */
static int bd_cite(BindCx *B, int pos, const char *w, int j) {
    MosaicCtx *sx = B->sx; int owner = B->owner1 - 1;
    if (owner < 0 && B->E) for (int i = 0; i < NSETS; i++) if (PICK_NAME[i] && !strcmp(PICK_NAME[i], B->E->name)) { owner = i; break; }
    if (j == owner) return bd_fail(B, pos, MSG_SELF, w);
    if (USER_OFF[j] && owner >= 0) return bd_fail(B, pos, "'%s' is switched off (!) but '%s' uses it as an ingredient", w, set_lbl(sx, owner));   /* (the conditions of the candidate may read it) */
    if (TEXT_SPEC[j]) return bd_fail(B, pos, "'%s' reads from a text: a condition cannot name it", w);
    if (owner >= 0) { if (!PARENT_COMPOSITE[j]) PARENT_COMPOSITE[j] = owner + 1; OFF[j] = 1; }
    else if (!PARENT_COMPOSITE[j]) OFF[j] = 1;
    cite_add(sx, j, owner);
    if (B->D->strmode && (owner >= 0 ? !PICK_NAME[owner] : B->colcs != NULL)) return 1;
    const char *why = set_cited(sx, j, owner);
    return !why ? 0 : *why ? bd_fail(B, pos, "'%s' %s", w, why) : (B->bad = 1, -1);
}
/* the column w (the word kw of the language, 0: not one) of the cross: its index (the first with this name), *nk how many are called so; -1 if none. In the where lines of the
 * candidate the words sep and tail are its separator and its tail (the columns after its sets) */
static int bd_column(const BindCx *B, const char *w, int kw, int *nk) {
    const CombSpec *cs = B->colcs; int k0 = -1; *nk = 0;
    if (!cs || !B->D || !B->D->strmode || B->lvl == LVL_PIECE) return -1;
    if (!B->owner1 && (kw == LXK_SEP || kw == LXK_TAIL)) { *nk = 1; return cs->nit - 2 + (kw == LXK_TAIL); }
    for (int k = 0; k < cs->nit; k++) if (cs->it[k].tok && name_eq(cs->it[k].tok, w)) { if (k0 < 0) k0 = k; (*nk)++; }
    return k0;
}
/* a component written once is a column, also with '?' (its text is "" when it is absent); written more than once or floating it is not one piece */
static int bd_column_ok(BindCx *B, int pos, const char *w, int k0, int nk) {
    const CItem *it = &B->colcs->it[k0];
    if (nk > 1 || it->hi > 1 || it->fl) return bd_fail(B, pos, it->fl ? "'%s' is floating: it cannot be a column" : "'%s' is written more than once in the cross: it cannot be a column", w);
    return 0;
}

/* ---------------------------------------------------------------------------------------------------- numbers and lists */
/* a number as written: at most 10^12 */
static int bd_number(BindCx *B, const AstNode *n, long long *v) {
    long long x = 0; *v = 0;
    for (int i = 0; i < n->n; i++) { x = x * 10 + (n->s[i] - '0'); if (x > 1000000000000LL) return bd_fail(B, n->pos, "number too large (the maximum is 1000000000000)"); }
    *v = x; return 0;
}
/* -5 written attached is the number -5 (- 5 is the minus of 5: the same value) */
static int bd_negnum(const AstNode *n) { return n->kind == AK_NEG && n->kid->kind == AK_NUM && n->kid->pos == n->pos + 1; }
static int bd_is_range(const AstNode *e) { return e->kind == AK_CALL && lx_kw(e->s, (size_t)e->n) == LXK_RANGE; }
/* THE ELEMENTS of a list (L: a list in braces, or range(...) alone) as texts, read by the reader of the lists of the header (ls_items: one rule for range everywhere). what: the
 * list, for the messages. NULL with the error */
static BList *bd_texts(BindCx *B, const AstNode *L, const char *what) {
    MosaicCtx *sx = B->sx; char msg[480] = "", *keep = sx->hc_cap, **it; int n, pos;
    sx->hc_cap = msg; int rc = ls_items(sx, B->t, L, what, &it, &n, &pos); sx->hc_cap = keep;
    if (rc) { bd_fail(B, pos, "%s", msg); return NULL; }
    BList *out = bd_list_new(B, BLM_TEXTS, n); for (int i = 0; i < n; i++) out->s[out->n++] = bd_dup(B, it[i], strlen(it[i]));
    hc_items_free(it, n); return out;
}
/* an integer element of a list (a bare -12 or 7): 1 = it is one */
static int bd_intext(const char *s, long long *v) {
    const char *p = s; int neg = *p == '-'; if (neg) p++;
    if (!isdigit((unsigned char)*p)) return 0;
    long long x = 0; for (; isdigit((unsigned char)*p); p++) { x = x * 10 + (*p - '0'); if (x > 1000000000000LL) return 0; }
    if (*p) return 0;
    *v = neg ? -x : x; return 1;
}
static int bd_cmp_ll(const void *a, const void *b) { long long x = *(const long long *)a, y = *(const long long *)b; return x < y ? -1 : (x > y); }
static void bd_sort(BList *L, int uniq) {
    if (L->n < 2) return;
    qsort(L->v, (size_t)L->n, sizeof(long long), bd_cmp_ll);
    if (!uniq) return;
    int k = 1; for (int i = 1; i < L->n; i++) if (L->v[i] != L->v[k - 1]) L->v[k++] = L->v[i];
    L->n = k;
}
/* THE ELEMENTS of a list as codes, for 'in' after a number or a column (attr >= 0: the values of the column, else the numbers): sorted, each once. 0, or -1 with the error */
static int bd_codes(BindCx *B, const AstNode *L, int attr, BList **out) {
    const PeAttr *A = attr >= 0 ? &B->D->at[attr] : NULL; BList *t = bd_texts(B, L, "in"), *c = t ? bd_list_new(B, BLM_CODES, t->n) : NULL;
    for (int i = 0; c && i < t->n; i++) {
        long long v; int x = A ? pe_find_val(A, t->s[i]) : 0;
        if (A && x < 0) return bd_fail(B, L->pos, "'%s' is not a value of %s", t->s[i], A->name);
        if (!A && !bd_intext(t->s[i], &v)) return bd_fail(B, L->pos, "\"%.20s\" in the list is not a number", t->s[i]);
        c->v[c->n++] = A ? x + 1 : v;
    }
    if (!c) return -1;
    bd_sort(c, 1); *out = c; return 0;
}
static int bd_nentries(const AstNode *L) { int n = 0; for (const AstNode *e = L->kid; e; e = e->next) n++; return n; }

/* ---------------------------------------------------------------------------------------------------- names */
typedef struct { int kind, idx, nk; } BSym;
/* WHAT A NAME IS, in one order: an object of the pair, a column of the cross (the column wins over a position), a position, a column of the cross of the set named after its functions
 * (an error), a column of the pool, len and bytes (an object of the pool with that name wins), an object of the pool, a class of the pieces or a declared set */
static int bd_class(const BindCx *B, const char *w) { for (int i = 0; B->pd && i < B->pd->ncls; i++) if (name_eq(B->pd->name[i], w)) return i; return -1; }
static BSym bd_lookup(BindCx *B, const char *w, int kw) {
    BSym y = { SY_NONE, -1, 0 }; MosaicCtx *sx = B->sx; const PePool *D = B->D;
    for (int i = 0; i < 2; i++) if (B->pv[i] && name_eq(B->pv[i], w)) { y.kind = SY_PV; y.idx = i + 1; return y; }
    if (B->lvl != LVL_GAP && (y.idx = bd_column(B, w, kw, &y.nk)) >= 0) { y.kind = SY_COLUMN; return y; }
    if ((y.idx = bd_ctxvar(kw)) >= 0) { y.kind = SY_CTX; return y; }
    if ((y.idx = pe_find_attr(D, w)) >= 0) { y.kind = SY_ATTR; return y; }
    int item = pe_item_find(D, w);
    if ((y.idx = bd_sprop(kw)) >= 0 && item < 0) { y.kind = SY_SPROP; return y; }
    if (item >= 0) { y.kind = SY_ITEM; y.idx = item; return y; }
    if ((y.idx = bd_class(B, w)) >= 0 || (y.idx = hc_find_set(sx, w)) >= 0) { y.kind = SY_SET; return y; }
    y.idx = -1; return y;
}
/* the texts L as the set of n (who: its object): among the pieces none is empty (pos: where the set is written) */
static int bd_items(BindCx *B, AstNode *n, BList *L, int who, int pos) {
    for (int i = 0; B->lvl == LVL_PIECE && i < L->n; i++) if (!L->s[i][0]) return bd_fail(B, pos, "an element of a set cannot be empty");
    n->bk = BK_ITEMS; n->bt = T_B; n->bw = who; n->bx = L; return 0;
}
/* the elements of the declared set j (written w) as a list of the object (who): texts, or (a pick) each an object of the pool */
static int bd_set_items(BindCx *B, int pos, const char *w, int j, AstNode *n, int who) {
    MosaicCtx *sx = B->sx; int later = bd_cite(B, pos, w, j); if (later < 0) return -1;
    BList *L = bd_list_new(B, later ? BLM_SREF : B->D->strmode ? BLM_TEXTS : BLM_TYPES, later ? 0 : NEL[j]); L->sref = j + 1;
    for (int k = 0; k < NEL[j] && !later; k++) {
        if (!B->D->strmode && pe_item_find(B->D, SET[j][k]) < 0) return bd_fail(B, pos, "\"%s\" (an element of the set) is not an item of pool '%s'", SET[j][k], B->D->label);
        L->s[L->n++] = SET[j][k];
    }
    return bd_items(B, n, L, who, pos);
}
/* one object of the pool, or (in a text) one text: the object (who) is it (a name of an object keeps its case: AF_CASE) */
static void bd_one_item(BindCx *B, AstNode *n, const char *w, int who) {
    BList *L = bd_list_new(B, B->D->strmode ? BLM_TEXTS : BLM_TYPES, 1); L->s[L->n++] = (char *)w;
    n->bk = BK_ITEMS; n->bt = T_B; n->bw = who; n->bx = L; n->fl |= AF_CASE;
}
/* U: AFTER A COMPARISON (and after 'when') a text is written in quotes and a bare word is a name: w, no name there, is the error; so is the name of a set or of an object where a
 * value goes (membership is written with in) */
static int bd_bare(BindCx *B, const AstNode *r, const char *w) { return bd_fail(B, r->pos, "'%s' is not a value", w); }
#define BD_NOTINPOOL "'%s' is not a column, a set or an object of the pool '%s'"
/* A NAME where a value goes: what it is (bd_lookup), whether the level allows it (BD_SYMMSG, BD_CTXOK), and its meaning */
BD_DEEP int bd_name(BindCx *B, AstNode *n, const char *w, int kw) {
    BSym y = bd_lookup(B, w, kw);
    const char *m = BD_SYMMSG[y.kind][B->lvl];
    if (y.kind == SY_CTX && ((BD_CTXOK[B->lvl] >> y.idx) & 1u)) m = NULL;
    if (m) return bd_fail(B, n->pos, m, w);
    n->fl |= AF_FOLD;
    switch (y.kind) {
    case SY_PV: n->bk = BK_PV; n->bt = T_P; n->bw = y.idx; return 0;
    case SY_COLUMN: if (bd_column_ok(B, n->pos, w, y.idx, y.nk)) return -1; n->bk = BK_TEXT; n->bt = T_S; n->bw = PE_COLW + y.idx; return 0;
    case SY_CTX: n->bk = BK_CTX; n->bt = T_N; n->bv = y.idx; n->bf |= BF_CTX | (y.idx == CV_N ? BF_N : y.idx != CV_IDX ? BF_POS : 0) | (B->lvl == LVL_GAP ? BF_GAP : 0); return 0;
    case SY_ATTR: n->bk = BK_ATTR; n->bt = T_C; n->bv = y.idx; n->bf |= BF_ATTR; return 0;
    case SY_SPROP: n->bk = BK_SPROP; n->bt = T_N; n->bv = y.idx; return 0;
    case SY_ITEM: case SY_SET: return bd_bare(B, n, w);
    default:
        if (B->D->strmode) return bd_fail(B, n->pos, "unknown name '%s'", w);
        return bd_fail(B, n->pos, BD_NOTINPOOL, w, B->D->label);
    }
}

/* ---------------------------------------------------------------------------------------------------- expressions */
static int bd_expr(BindCx *B, AstNode *n);
static int bd_call(BindCx *B, AstNode *n);
static int bd_bool(BindCx *B, AstNode *n, const char *what) { if (bd_expr(B, n)) return -1; return n->bt == T_B ? 0 : bd_fail(B, n->pos, "%s expects a condition (true/false), not a number", what); }
/* the elements of a list in braces L (or range(...)) where the object is one of them: texts (in a text) or objects of the pool */
static int bd_list_items(BindCx *B, AstNode *L, int who) {
    BList *out = bd_texts(B, L, "set"); if (!out) return -1;
    if (!B->D->strmode) out->mode = BLM_TYPES;
    if (!B->D->strmode) for (int i = 0; i < out->n; i++) if (pe_item_find(B->D, out->s[i]) < 0) return bd_fail(B, L->pos, "\"%s\" is not an item of pool '%s'", out->s[i], B->D->label);
    return bd_items(B, L, out, who, L->pos);
}
/* the subject of a comparison is a column of a cross and the other side a number (year >= 1990): the column is read as a number */
static int bd_starts_number(const BindCx *B, const AstNode *r) { const char *p = bd_at(B, r->pos); p += *p == '-'; return *p >= '0' && *p <= '9'; }
static const int BD_CMPOP[] = { [AO_EQ] = OP_EQ, [AO_NE] = OP_NE, [AO_LT] = OP_LT, [AO_LE] = OP_LE, [AO_GT] = OP_GT, [AO_GE] = OP_GE };
/* the labels a case gives (its results and its else, also through a case inside them) */
static int bd_case_gives(const AstNode *n, long long code) {
    if (n->bk == BK_NUM) return (n->bf & BF_LABEL) && n->bv == code;
    if (n->bk != BK_CASE) return 0;
    for (const AstNode *k = n->kid; k; k = k->next) if ((k->kind == AK_WHEN && bd_case_gives(k->kid->next, code)) || (k->kind == AK_ELSE && bd_case_gives(k->kid, code))) return 1;
    return 0;
}
/* a label after = / != or in a list: its code, with the error if no then / else of the case l gives it */
static int bd_label_of(BindCx *B, const AstNode *l, AstNode *r, const char *where) {
    if (r->kind != AK_NAME || isdigit((unsigned char)r->s[0]))
        return bd_fail(B, r->pos, "a label is expected %s", where);
    const char *w = bd_text(B, r); long long code = bd_label(B, w);
    if (!bd_case_gives(l, code)) return bd_fail(B, r->pos, "'%s' is not a label of this case", w);
    r->bk = BK_NUM; r->bt = T_N; r->bv = code; r->bf |= BF_LABEL; return 0;
}
/* r after the column at of the pool: one of its values, a text in quotes or a number, as it is declared (value == "K", value == 10, value == -1: the minus attached to the
 * number). 1 = the value, 0 = something else, still to bind (a column, a position, a calculation, a number that is not a value), -1 with the error (a bare word
 * that is no name: true and false too) */
static int bd_value(BindCx *B, AstNode *r, int at) {
    int neg = bd_negnum(r); if (r->kind != AK_TEXT && !bd_isword(r) && !neg) return 0;
    const PeAttr *A = &B->D->at[at]; const char *w = r->kind == AK_TEXT ? ast_entry(B->t, r) : neg ? bd_dup(B, bd_at(B, r->pos), (size_t)r->kid->n + 1) : bd_text(B, r);
    if (r->kind != AK_TEXT && r->kind != AK_NUM && !neg) { int kw = bd_kw(B, w); return pe_find_attr(B->D, w) < 0 && bd_ctxvar(kw) < 0 && bd_sprop(kw) < 0 ? bd_bare(B, r, w) : 0; }
    int v = pe_find_val(A, w);
    if (v < 0) return r->kind == AK_TEXT ? bd_fail(B, r->pos, "\"%s\" is not a value of %s", w, A->name) : 0;
    r->bk = BK_VAL; r->bt = T_C; r->bw = at; r->bv = v + 1; r->bf |= BF_ATTR; return 1;
}
/* COMPARISONS: a label with its labels, an object or a text with a text or a name (= != only), a column of a cross with a number, a column of the pool with its values, numbers */
BD_DEEP int bd_cmp(BindCx *B, AstNode *n) {
    AstNode *l = n->kid, *r = l->next; int op = BD_CMPOP[n->op], opos = (int)(n->s - B->t->src);
    if (bd_expr(B, l)) return -1;
    if (l->bf & BF_LABEL) {
        if (op != OP_EQ && op != OP_NE) return bd_fail(B, opos, "a label (the result of case) can only be compared with = or !=");
        if (bd_label_of(B, l, r, "after the comparison")) return -1;
        n->bk = BK_CMP; n->bt = T_B; n->bv = op; return 0;
    }
    if (l->bk == BK_TEXT && l->bw >= PE_COLW && (bd_starts_number(B, r) || (op != OP_EQ && op != OP_NE))) { l->bk = BK_SPROP; l->bv = SP_NUMV; l->bt = T_N; }
    if (l->bt == T_P || l->bt == T_S) {
        if (op != OP_EQ && op != OP_NE) return bd_fail(B, opos, "an item can only be compared with = or !=");
        if (op == OP_NE) n->bf |= BF_NEG;
        if (r->kind != AK_TEXT && !bd_isword(r) && r->kind != AK_QNAME) return bd_fail(B, r->pos, "an item name is expected after the comparison");
        const char *w = r->kind == AK_TEXT ? ast_entry(B->t, r) : bd_text(B, r);
        if (r->kind != AK_TEXT && r->kind != AK_NUM) {                                             /* a bare word: another column, the other object of the pair */
            int nk, k2 = l->bw >= PE_COLW ? bd_column(B, w, r->kind == AK_NAME ? bd_kw(B, w) : 0, &nk) : -1;                                /* name != surname: two columns of a cross compared as texts */
            if (k2 >= 0) { if (bd_column_ok(B, r->pos, w, k2, nk)) return -1; n->bk = BK_SEQ; n->bt = T_B; n->bw = l->bw; n->bv = PE_COLW + k2; return 0; }
            int pv2 = 0; for (int i = 0; i < 2; i++) if (B->pv[i] && name_eq(B->pv[i], w)) pv2 = i + 1;
            if (pv2) { n->bk = BK_SAMEOBJ; n->bt = T_B; n->bw = l->bw; n->bv = pv2; return 0; }                    /* a == b: the same object of the pool */
            return bd_bare(B, r, w);
        }
        bd_one_item(B, n, w, l->bw);                                                               /* a text, or the object of the pool written so */
        if (!B->D->strmode && pe_item_find(B->D, w) < 0) return bd_fail(B, r->pos, "\"%s\" is not an item of pool '%s'", w, B->D->label);
        return 0;
    }
    if (!bd_numeric(l)) return bd_fail(B, opos, "the comparison expects a number or an attribute on its left");
    if (l->bk == BK_ATTR && bd_value(B, r, (int)l->bv) < 0) return -1;
    long long tv; if (!r->bk && r->kind == AK_TEXT && !bd_intext(ast_entry(B->t, r), &tv)) { n->bk = BK_NUM; n->bt = T_B; n->bv = op == OP_NE; return 0; }   /* a number and a text that is no
                                                                                    number: never equal, as a column that is no number (len = "abc" is false) */
    if (!r->bk && bd_expr(B, r)) return -1;
    if (!bd_numeric(r)) return bd_fail(B, r->pos, "the comparison expects a number or an attribute on its right");
    if (l->bk == BK_ATTR && r->bk == BK_NUM) return bd_fail(B, r->pos, "'%lld' is not a value of %s", r->bv, B->D->at[l->bv].name);
    if ((l->bt == T_C && !(r->bf & BF_ATTR)) || (r->bt == T_C && !(l->bf & BF_ATTR))) {
        const AstNode *a = l->bt == T_C ? l : r; int at = a->bk == BK_VAL ? a->bw : (int)a->bv; const char *an = B->D->at[at].name;
        return bd_fail(B, opos, "the attribute %s cannot be compared with this", an);
    }
    if (l->bt == T_C && r->bt == T_C) {
        int la = l->bk == BK_VAL ? l->bw : (int)l->bv, ra = r->bk == BK_VAL ? r->bw : (int)r->bv;
        if (la != ra) return bd_fail(B, opos, "different attributes cannot be compared (%s and %s)", B->D->at[la].name, B->D->at[ra].name);
    }
    n->bk = BK_CMP; n->bt = T_B; n->bv = op; bd_in(n, l); bd_in(n, r); return 0;
}
/* x * y and x ^ y written with numbers only: a result beyond the domain is an error (computed, it is the bound) */
static int bd_big(BindCx *B, int x, const AstNode *l, const AstNode *r, int pos) {
    long double v = x == X_MUL ? (long double)l->bv * r->bv : x == X_POW && r->bv > 0 ? powl(fabsl((long double)l->bv), (long double)r->bv) : 0;
    return l->bk == BK_NUM && r->bk == BK_NUM && (v > PE_POS || v < PE_NEG) ? bd_fail(B, pos, "number too large (the result exceeds 1e15)") : 0;
}
/* + - * / % ^: numbers (a boolean is 1 or 0), never a label */
BD_DEEP int bd_arith(BindCx *B, AstNode *n) {
    static const int K[] = { [AO_ADD] = X_ADD, [AO_SUB] = X_SUB, [AO_MUL] = X_MUL, [AO_DIV] = X_DIV, [AO_MOD] = X_MOD, [AO_POW] = X_POW };
    AstNode *l = n->kid, *r = l->next; int opos = (int)(n->s - B->t->src);
    if (bd_expr(B, l) || bd_expr(B, r)) return -1;
    if (!bd_numeric(l) || !bd_numeric(r)) return bd_fail(B, opos, "arithmetic expects numbers");
    if ((l->bf | r->bf) & BF_LABEL) return bd_fail(B, opos, "a label (the result of case) is a name, not a number: it cannot enter a calculation");
    if (bd_big(B, K[n->op], l, r, opos)) return -1;
    n->bk = BK_ARITH; n->bt = T_N; n->bv = K[n->op]; bd_in(n, l); bd_in(n, r);
    return 0;
}
/* a set after 'in' that is not a name, a list or a union of sets is a set of its own, built as a header builds one (hdr_build: a hidden set, its where compiled now), and
 * cited as a name, its text in parentheses: in (cross({A}, {h})) is in ah with [ah] cross({A}, {h}). The set, -1 after the message (written by hdr_build) */
static int bd_hidden_set(BindCx *B, AstNode *t, const char **w) {
    MosaicCtx *sx = B->sx; const char *src = B->t->src; char *nm = NULL; int n0 = NSETS;
    *w = bd_dup(B, src + t->pos, (size_t)(ast_end(src, t) - src - t->pos));
    if (hdr_build(sx, "in ", B->t, t, -1, &nm, 0)) { B->bad = 1; return -1; }
    int j = set_find(sx, nm); free(nm); for (int i = n0; i < NSETS; i++) if (set_ready(sx, i)) { B->bad = 1; return -1; }
    return j;
}
#define BD_NOCLASS "\"%s\" is not a set or a class defined before"     /* (among the pieces: a class can name only the classes before it) */
/* THE SET AFTER 'in', where the object (who) or the text is one of it: a list, range(A, B), a name (a class of the pieces, an object, a declared or predefined set), sets
 * joined by union, also one inside another, or any other set, a set of its own (a set in parentheses, cross(...), a pick). The node t gets what it is (BK_CLS,
 * BK_ITEMS, BK_ANYOF) */
static int bd_in_set(BindCx *B, AstNode *t, int who) {
    if (t->kind == AK_LIST || bd_is_range(t)) return bd_list_items(B, t, who);
    if (t->kind == AK_NAME || t->kind == AK_QNAME) {                                         /* a class, an object of the pool, a set (in a text only a set) */
        const char *w = bd_text(B, t); int j;
        if ((j = bd_class(B, w)) >= 0) { t->bk = BK_CLS; t->bt = T_B; t->bx = B->pd->cx[j]; return 0; }
        if (pe_item_find(B->D, w) >= 0) { bd_one_item(B, t, w, who); return 0; }
        if ((j = hc_find_set(B->sx, w)) >= 0) return bd_set_items(B, t->pos, w, j, t, who);
        if (B->sx->lw_name && name_eq(w, B->sx->lw_name)) return bd_fail(B, t->pos, MSG_SELF, w);           /* the candidate, written as a cross, named in its own lines */
        if (B->D->strmode) return bd_fail(B, t->pos, B->lvl == LVL_PIECE ? BD_NOCLASS : "unknown name '%s'", w);
        return bd_fail(B, t->pos, BD_NOTINPOOL, w, B->D->label);
    }
    int k = 0, uni = t->kind == AK_GROUP; for (AstNode *it = uni ? t->kid->kid : NULL; it; it = it->next, k++) uni &= (k & 1) == (it->kind == AK_UNION) && (it->kind != AK_CALL || bd_is_range(it));
    if (!uni || !(k & 1)) { const char *w; int j = bd_hidden_set(B, t, &w); return j < 0 ? -1 : bd_set_items(B, t->pos, w, j, t, who); }     /* a set of its own */
    for (AstNode *it = t->kid->kid; it; it = it->next ? it->next->next : NULL) if (bd_in_set(B, it, who)) return -1;
    t->bk = BK_ANYOF; t->bt = T_B; return 0;
}
/* the elements of the declared set j, written w, as codes (the values of the column attr, or numbers); a set taken when the set of the condition is built: its numbers then (fx_srefs) */
static int bd_set_codes(BindCx *B, AstNode *n, int pos, const char *w, int j, int attr) {
    MosaicCtx *sx = B->sx;
    if (j < 0) return bd_fail(B, pos, B->lvl == LVL_PIECE ? BD_NOCLASS : "no set named '%s'", w);
    int later = bd_cite(B, pos, w, j); if (later < 0) return -1;
    BList *L = bd_list_new(B, BLM_CODES, NEL[j]); L->sref = later ? j + 1 : 0;
    for (int k = 0; k < NEL[j] && !later; k++) {
        long long v;
        if (attr >= 0) { int x = pe_find_val(&B->D->at[attr], SET[j][k]); if (x < 0) return bd_fail(B, pos, "'%s' is not a value of %s", SET[j][k], B->D->at[attr].name); v = x + 1; }
        else if (!bd_intext(SET[j][k], &v)) return bd_fail(B, pos, "'%s' (an element of the set %s) is not a number", SET[j][k], w);
        L->v[L->n++] = v;
    }
    bd_sort(L, 1); n->bx = L; return 0;
}
/* IN: the object or the text is one of a set; a number or a column is one of a list; a label one of its labels; the piece at the place of a number is in a class */
BD_DEEP int bd_in_expr(BindCx *B, AstNode *n) {
    AstNode *l = (n->fl & AF_IMPLIED) ? NULL : n->kid, *t = l ? l->next : n->kid; int neg = (n->fl & AF_NOT) != 0, opos = (int)(n->s - B->t->src);
    if (neg) n->bf |= BF_NEG;
    if (!l) {                                                                                      /* in {a, b}: the subject is the text of the object */
        if (B->lvl == LVL_PICK) return bd_fail(B, n->pos, "'in' without a column refers to a single item");
        if (B->lvl == LVL_GAP) return bd_fail(B, n->pos, BD_GAPNAME, "in");
        if (B->lvl == LVL_PAIR) { AstNode tmp = *n; return bd_name(B, &tmp, "in", LXK_IN); }
    } else if (bd_expr(B, l)) return -1;
    int who = l ? l->bw : 0;
    if (l && (l->bf & BF_LABEL)) {                                                                /* in {red, black} after a case with labels */
        if (t->kind != AK_LIST) return bd_fail(B, t->pos, "'in' expects a list of labels");
        BList *L = bd_list_new(B, BLM_CODES, bd_nentries(t));
        for (AstNode *e = t->kid; e; e = e->next) {
            int lab = e->kind == AK_BARE && e->n && !isdigit((unsigned char)e->s[0]); for (int i = 0; lab && i < e->n; i++) lab = name_ch(e->s[i]);
            if (!lab) return bd_fail(B, e->pos, "a label is expected in the list");
            AstNode w = *e; w.kind = AK_NAME; if (bd_label_of(B, l, &w, "in the list")) return -1;
            L->v[L->n++] = w.bv;
        }
        bd_sort(L, 0); n->bk = BK_INL; n->bt = T_B; n->bx = L; return 0;
    }
    if (!l || l->bt == T_S || l->bt == T_P) {                                                     /* the object (a in G) or the text: one of a set */
        if (bd_in_set(B, t, who)) return -1;
        n->bk = BK_IN; n->bt = T_B; n->bw = who; return 0;
    }
    if (!bd_numeric(l)) return bd_fail(B, opos, "'in' expects an attribute or a number on its left");
    if ((t->kind == AK_NAME || t->kind == AK_QNAME) && bd_class(B, bd_text(B, t)) >= 0) { bd_in_set(B, t, 0); n->bk = BK_IN; n->bt = T_B; return 0; }     /* pos - 1 in V */
    int attr = l->bk == BK_ATTR ? (int)l->bv : -1;
    n->bk = BK_INL; n->bt = T_B; bd_in(n, l);
    BList *L; if (t->kind == AK_LIST || bd_is_range(t)) { if (bd_codes(B, t, attr, &L)) return -1; n->bx = L; return 0; }        /* in {2, 5}, in range(A, B) */
    AstNode *nm = t->kind == AK_GROUP && t->kid->kid && !t->kid->kid->next ? t->kid->kid : t;      /* value in (faces) */
    if (nm->kind == AK_NAME || nm->kind == AK_QNAME) return bd_set_codes(B, n, nm->pos, bd_text(B, nm), hc_find_set(B->sx, bd_text(B, nm)), attr);
    const char *w; int j = bd_hidden_set(B, t, &w);                                                 /* another set, as its name */
    return j < 0 ? -1 : bd_set_codes(B, n, t->pos, w, j, attr);
}
/* like "a%" / matches "re" (x not like, x not matches: negated): the text of the object, or a column of a cross written before it */
BD_DEEP int bd_pred(BindCx *B, AstNode *n) {
    int like = n->kind == AK_LIKE; AstNode *l = (n->fl & AF_IMPLIED) ? NULL : n->kid, *p = l ? l->next : n->kid;
    if (bd_level(B, n->pos, like ? LC_LIKE : LC_MATCHES)) return -1;
    int who = 0;
    if (l) {
        int nk, k = (l->kind == AK_NAME || l->kind == AK_QNAME) ? bd_column(B, bd_text(B, l), l->kind == AK_NAME ? bd_kw(B, bd_text(B, l)) : 0, &nk) : -1;
        if (k < 0) return bd_syntax(B, (int)(n->s - B->t->src));
        if (bd_column_ok(B, l->pos, bd_text(B, l), k, nk)) return -1;
        who = PE_COLW + k;
    }
    const char *a = p->s + 1, *e = p->s + p->n - 1; char *pat = (char *)ast_alloc(B->t, (size_t)(e - a) + 1); size_t m = 0;
    if (like) {                                                                                    /* % any characters, _ one character: the bytes 1 and 2 of pe_like */
        for (const char *c = a; c < e; ) {
            char b[4]; int bl = 1, bad;
            if (*c == '%' || *c == '_') { b[0] = *c == '%' ? 1 : 2; c++; }
            else if (*c == '\\' && c + 1 < e && (c[1] == '%' || c[1] == '_')) { b[0] = c[1]; c += 2; }
            else if (*c == '\\') { int k = lx_esc(a, (size_t)(c - a), (size_t)(e - a), b, &bl, &bad); if (!k) { b[0] = c[1]; k = 2; } c += k; if (bl == 1 && (b[0] == 1 || b[0] == 2)) return bd_fail(B, p->pos, "the characters 1 and 2 cannot be used in a like pattern"); }
            else { b[0] = *c++; if (b[0] == 1 || b[0] == 2) return bd_fail(B, p->pos, "the characters 1 and 2 cannot be used in a like pattern"); }
            memcpy(pat + m, b, (size_t)bl); m += (size_t)bl;
        }
    } else {                                                                                       /* a regular expression is written raw: only \" (the quote) loses its backslash */
        for (const char *c = a; c < e; c++) { if (*c == '\\' && c[1] == '"') c++; else if (*c == '\\') pat[m++] = *c++; pat[m++] = *c; }
        pat[m] = 0;
        char rerr[160]; RxProg *rx = rx_compile(pat, rerr, sizeof rerr); if (!rx) return bd_fail(B, p->pos, "matches \"%s\": %s", pat, rerr);
        rx_free(rx);
    }
    pat[m] = 0;
    n->bk = BK_SPRED; n->bt = T_B; n->bv = like ? SQ_LIKE : SQ_MATCHES; n->bw = who; n->bx = pat; if (n->fl & AF_NOT) n->bf |= BF_NEG; return 0;
}
/* the result after then / else: a word that is not a column, a position or a property is a label; else a number */
static int bd_case_result(BindCx *B, AstNode *r) {
    if (r->kind == AK_NAME && !isdigit((unsigned char)r->s[0])) {                               /* (true and false are 1 and 0, never labels) */
        const char *w = bd_text(B, r); int kw = bd_kw(B, w);
        if (pe_find_attr(B->D, w) < 0 && bd_ctxvar(kw) < 0 && bd_sprop(kw) < 0) { r->bk = BK_NUM; r->bt = T_N; r->bv = bd_label(B, w); r->bf |= BF_LABEL; return 0; }
    }
    if (bd_expr(B, r)) return -1;
    if (!bd_numeric(r) || ap_is_test(r) || r->kind == AK_NOT || (r->kind == AK_BIN && (r->op == AO_AND || r->op == AO_OR)))
        return bd_fail(B, r->pos, "case: the result after 'then' / 'else' is a number, a numeric expression or a label");
    return 0;
}
/* CASE [subject] when ... then ... [else ...] end: a number (or a label) for each object */
BD_DEEP int bd_case(BindCx *B, AstNode *n) {
    AstNode *s = (n->fl & AF_SUBJ) ? n->kid : NULL; int nw = 0;
    if (s) {
        if (ap_is_test(s) || s->kind == AK_NOT || (s->kind == AK_BIN && (s->op == AO_AND || s->op == AO_OR))) return bd_syntax(B, s->pos);
        if (bd_expr(B, s)) return -1;
    }
    for (AstNode *k = s ? s->next : n->kid; k; k = k->next) {
        if (k->kind == AK_ELSE) { if (bd_case_result(B, k->kid)) return -1; if (k->kid->bf & BF_LABEL) n->bf |= BF_LABEL; bd_in(n, k->kid); continue; }
        if (++nw > 64) return bd_fail(B, k->pos, "case: too many 'when' (at most 64)");
        AstNode *c = k->kid, *r = c->next;
        if (!s) { if (bd_bool(B, c, "'when'")) return -1; bd_in(n, c); }
        else if (s->bk == BK_ATTR) {                                                              /* case value when "A" ... / when {A, K} */
            const char *an = B->D->at[s->bv].name; int v = 0;
            if (c->kind == AK_LIST) { BList *L; if (bd_codes(B, c, (int)s->bv, &L)) return -1; c->bk = BK_INL; c->bx = L; }
            else if ((v = bd_value(B, c, (int)s->bv)) < 0) return -1;
            else if (!v) return c->kind == AK_NUM ? bd_fail(B, c->pos, "'%.*s' is not a value of %s", c->n, c->s, an) : bd_fail(B, c->pos, "case %s: a value of %s is expected after 'when'", an, an);
        } else {
            if (!bd_numeric(s)) return bd_fail(B, s->pos, "case: the subject is an attribute or a number");
            if (ap_is_test(c) || c->kind == AK_NOT || (c->kind == AK_BIN && (c->op == AO_AND || c->op == AO_OR))) return bd_syntax(B, c->pos);
            if (bd_expr(B, c)) return -1;
            bd_in(n, c);
        }
        if (bd_case_result(B, r)) return -1;
        if (r->bf & BF_LABEL) n->bf |= BF_LABEL;
        bd_in(n, r);
    }
    if (s) bd_in(n, s);
    n->bk = BK_CASE; n->bt = T_N; return 0;
}
/* value(a), pos(a): a column, a position or a property of one of the two objects of a pair (pv: which one) */
BD_DEEP int bd_member(BindCx *B, AstNode *n, int pv) {
    const char *m = bd_dup(B, n->s, (size_t)n->n);
    int kw = bd_kw(B, m), cv = bd_ctxvar(kw), at = pe_find_attr(B->D, m), sp = bd_sprop(kw);
    n->bw = pv;
    if (cv >= 0) { n->bk = BK_CTX; n->bt = T_N; n->bv = cv; n->bf |= BF_CTX | (cv == CV_N ? BF_N : cv != CV_IDX ? BF_POS : 0); }
    else if (at >= 0) { n->bk = BK_ATTR; n->bt = T_C; n->bv = at; n->bf |= BF_ATTR; }
    else if (sp >= 0) { n->bk = BK_SPROP; n->bt = T_N; n->bv = sp; }
    else return bd_fail(B, n->pos, "'%s' is not a column nor a position variable", m);
    return 0;
}
/* BIND AN EXPRESSION: what every node means, its type, the checks of the levels and the types */
static int bd_expr(BindCx *B, AstNode *n) {
    if (B->bad) return -1;
    switch (n->kind) {
    case AK_NUM: { long long v; if (bd_number(B, n, &v)) return -1; n->bk = BK_NUM; n->bt = T_N; n->bv = v; return 0; }
    case AK_BOOL: n->bk = BK_NUM; n->bt = T_B; n->bv = (n->fl & AF_TRUE) ? 1 : 0; return 0;
    case AK_NEG:
        if (bd_negnum(n)) { long long v; if (bd_number(B, n->kid, &v)) return -1; n->bk = BK_NUM; n->bt = T_N; n->bv = -v; return 0; }
        if (bd_expr(B, n->kid)) return -1;
        if (n->kid->bf & BF_LABEL) return bd_fail(B, n->pos, "a label (the result of case) is a name, not a number");
        n->bk = BK_NEG; n->bt = T_N; bd_in(n, n->kid); return 0;
    case AK_TEXT: {                                                                         /* a text where a number goes: the number it writes ("2" is 2, as in PHP 8) */
        long long v; const char *t = ast_entry(B->t, n);
        if (!bd_intext(t, &v)) return bd_fail(B, n->pos, "\"%s\" is a text: here a number or a condition goes", t);
        n->bk = BK_NUM; n->bt = T_N; n->bv = v; return 0; }
    case AK_LIST: return bd_syntax(B, n->pos);
    case AK_NAME: { const char *w = bd_text(B, n); return bd_name(B, n, w, bd_kw(B, w)); }
    case AK_QNAME: return bd_name(B, n, bd_text(B, n), 0);
    case AK_CALL: return bd_call(B, n);
    case AK_BIN:
        if (n->op == AO_AND || n->op == AO_OR) {
            const char *w = n->op == AO_AND ? "'and'" : "'or'";
            if (bd_expr(B, n->kid) || bd_expr(B, n->kid->next)) return -1;
            if (n->kid->bt != T_B) return bd_fail(B, n->kid->pos, "%s expects a condition (true/false), not a number", w);
            if (n->kid->next->bt != T_B) return bd_fail(B, n->kid->next->pos, "%s expects a condition (true/false), not a number", w);
            n->bk = n->op == AO_AND ? BK_AND : BK_OR; n->bt = T_B; bd_in(n, n->kid); bd_in(n, n->kid->next); return 0;
        }
        return n->op <= AO_GE ? bd_cmp(B, n) : bd_arith(B, n);
    case AK_NOT:
        if (bd_expr(B, n->kid)) return -1;
        if (n->kid->bt != T_B) return bd_fail(B, n->pos, "'not' expects a condition");
        n->bk = BK_NOT; n->bt = T_B; bd_in(n, n->kid); return 0;
    case AK_IN: return bd_in_expr(B, n);
    case AK_LIKE: case AK_MATCHES: return bd_pred(B, n);
    case AK_CASE: return bd_case(B, n);
    default: return bd_syntax(B, n->pos);
    }
}

/* A CONDITION ON A PIECE of a text (count(P) of a text, a class): a condition like the others, at the level of a piece; a number needs its comparison */
static int bd_piece(BindCx *B, AstNode *p) {
    if (bd_expr(B, p)) return -1;
    int a = bd_after(B, p); return p->bt == T_B ? 0 : bd_fail(B, a, "a condition is expected, not a number");
}

/* ---------------------------------------------------------------------------------------------------- the functions: one check of the arguments for all */
/* what the lowering of a call needs: its row, its arguments once the options are taken out, the options, and per argument the repetition (pattern) */
typedef struct { const BFn *f; unsigned opts; int narg, rel; AstNode *arg[16]; int lo[16], hi[16]; AstNode *cond, *where; const PartDef *pd; long long k; } BCall;
/* the kind of argument number i of the row: the one in its place, or the repeated one; 0 if there is none */
static int bd_argkind(const BFn *f, int i) {
    if (i >= f->nmax) return 0;
    if (f->nmax > 3 && !f->arg[1]) return f->arg[0];
    return i < 3 ? f->arg[i] : 0;
}
/* the text after the '(' of a call (where an argument that is missing would be) */
static int bd_after_paren(const BindCx *B, const AstNode *c) { const char *p = bd_at(B, c->pos) + c->n; while (*p && *p != '(') p++; if (*p) p++; while (lx_space(*p)) p++; return (int)(p - B->t->src); }
/* the closing bracket of a call (where an argument that is missing would be) */
static int bd_close(const BindCx *B, const AstNode *c) { const char *e = ast_end(B->t->src, c); return (int)(e - B->t->src) - (e > B->t->src && e[-1] == ')' ? 1 : 0); }
/* the repetition of an element of pattern: ? * + {n} {n,} {n,m} */
static int bd_repeat(BindCx *B, const AstNode *e, int *lo, int *hi) {
    *lo = *hi = 1; if (!e->n) return 0;
    char c = e->s[0];
    if (c == '?') { *lo = 0; *hi = 1; return 0; }
    if (c == '*') { *lo = 0; *hi = PE_MAXM; return 0; }
    if (c == '+') { *lo = 1; *hi = PE_MAXM; return 0; }
    const char *p = e->s + 1; long long a = 0, b; while (lx_space(*p)) p++;
    if (!isdigit((unsigned char)*p)) return bd_syntax(B, e->pos);
    while (isdigit((unsigned char)*p)) { a = a * 10 + (*p++ - '0'); if (a > 1000) break; }
    while (lx_space(*p)) p++;
    b = a;
    if (*p == ',') { p++; while (lx_space(*p)) p++; if (isdigit((unsigned char)*p)) { b = 0; while (isdigit((unsigned char)*p)) { b = b * 10 + (*p++ - '0'); if (b > 1000) break; } } else b = PE_MAXM; }
    if (a > PE_MAXM) a = PE_MAXM;
    if (b > PE_MAXM) b = PE_MAXM;
    if (b < a || b < 1) return bd_fail(B, e->pos, "pattern(): invalid repetition");
    *lo = (int)a; *hi = (int)b; return 0;
}
/* ONE ARGUMENT, by its kind in the table (fn: the function, for the messages; i: its place among the arguments, -1 for an option). The arguments are about one object:
 * they are bound at the level of an object */
static int bd_arg(BindCx *B, BCall *c, const char *fn, AstNode *a, int kind, int i) {
    const BFn *f = c->f; int lv = B->lvl, rc = 0; B->lvl = LVL_OBJ;
    switch (kind) {
    case BA_COND:                                                                              /* a condition on the object */
        rc = bd_expr(B, a);
        if (!rc && a->bt != T_B && a->bk == BK_SPROP) rc = bd_fail(B, a->pos, "%s(): '%s' is a number, not a condition", fn, LX_WORDTAB[PE_SPKW[a->bv]].w);
        else if (!rc && a->bt != T_B) rc = bd_fail(B, a->pos, "%s(): a condition on the item is expected", fn);
        break;
    case BA_VAL: {                                                                             /* distinct X: a value of the object, the same wherever the object is */
        AstNode *v = a->kid; a->bk = BK_SKIP;
        if (!(rc = bd_expr(B, v))) {
            if (!bd_numeric(v)) rc = bd_fail(B, v->pos, "count(distinct ...): a column, a case or a numeric expression of the object is expected");
            else if (v->bf & (BF_POS | BF_N)) rc = bd_fail(B, v->pos, "count(distinct ...): the value cannot depend on the position of the object nor on n");
        }
        break;
    }
    case BA_NUM:                                                                               /* a number of the object (never a label) */
        if (!(rc = bd_expr(B, a))) {
            if (!bd_numeric(a)) rc = bd_fail(B, a->pos, "%s(): a number, a column or a text property is expected", fn);
            else if (a->bf & BF_LABEL) rc = bd_fail(B, a->pos, "%s(): a case with labels gives names, not numbers", fn);
        }
        break;
    case BA_DOM: case BA_ATTR:                                                                 /* a column of the pool or a text property: values with a domain (run: a column) */
        if (!(rc = bd_expr(B, a))) {
            if (a->bk != BK_ATTR && a->bk != BK_SPROP) rc = bd_fail(B, a->pos, "%s(): a column of the pool or a text property (len, bytes) is expected", fn);
            else if (kind == BA_ATTR && a->bk != BK_ATTR) rc = bd_fail(B, a->pos, "run(): the first argument must be an attribute");
        }
        break;
    case BA_INT: {                                                                             /* a number in a range (run: up to the values of its column): a calculation of numbers */
        int hi = f->hi ? f->hi : (c->arg[0] && c->arg[0]->bk == BK_ATTR ? B->D->at[c->arg[0]->bv].nv : 0); long long v = 0;
        if (!ast_const(a, &v) || v < f->lo || v > hi) rc = f->hi ? bd_fail(B, a->pos, f->range, fn) : bd_fail(B, a->pos, f->range, hi);
        c->k = v; break;
    }
    case BA_PATEL: {                                                                           /* an element of pattern: . (any object), an object or a condition, with its repetition */
        AstNode *x = a->kid; a->bk = BK_SKIP;
        const char *w = x->kind == AK_NAME || x->kind == AK_QNAME ? bd_text(B, x) : NULL;             /* an object by its name is an element: pattern(B+ R*) */
        if (x->kind == AK_ANY) { x->bk = BK_NUM; x->bt = T_B; x->bv = 1; }
        else if (w && bd_lookup(B, w, x->kind == AK_NAME ? bd_kw(B, w) : 0).kind == SY_ITEM) bd_one_item(B, x, w, 0);
        else if ((rc = bd_expr(B, x))) break;
        else if (x->bt != T_B) { rc = bd_fail(B, x->pos, "pattern(): an element is not a condition on the item"); break; }
        rc = bd_repeat(B, a, &c->lo[i], &c->hi[i]); break;
    }
    }
    if (!rc && i >= 0 && i < 16) c->arg[i] = a;
    B->lvl = lv; return rc;
}
/* the name w of an object of a pair is also an object of the pool, a column or a declared set (in any case): what it is, in what; 0 if none */
static int bd_clash(BindCx *B, const char *w, char *what, size_t cap) {
    const PePool *D = B->D;
    for (int t = 0; t < D->nt; t++) if (D->name0[t] && name_eq(D->name0[t], w)) { snprintf(what, cap, "the name of an object of the pool ('%.60s')", D->name0[t]); return 1; }
    for (int a = 0; a < D->na; a++) if (name_eq(D->at[a].name, w)) { snprintf(what, cap, "the name of a column"); return 1; }
    if (hc_find_set(B->sx, w) >= 0) { snprintf(what, cap, "the name of a declared set"); return 1; }
    return 0;
}
#define BD_NOARG "%s(): an argument is missing"
#define BD_NOKEY "%s: a key is expected"
/* a sort key: idx, a column or a text property */
static int bd_key(BindCx *B, AstNode *k, const char *who, int nk) {
    if (nk >= 3) return bd_fail(B, k->pos, "%s: at most 3 keys", who);
    const char *w = bd_text(B, k); int kw = k->kind == AK_QNAME ? 0 : bd_kw(B, w), at = pe_find_attr(B->D, w), sp = bd_sprop(kw);
    if (bd_ctxvar(kw) == CV_IDX) { k->bk = BK_CTX; k->bt = T_N; k->bv = CV_IDX; }
    else if (at >= 0) { k->bk = BK_ATTR; k->bt = T_C; k->bv = at; }
    else if (sp >= 0) { k->bk = BK_SPROP; k->bt = T_N; k->bv = sp; }
    else return bd_fail(B, k->pos, "%s: '%s' is not a key", who, w);
    return 0;
}
/* ascending(K1 [, K2 ...] [, segment] [, strict] [, where P]): the keys and the options in any order after the first key */
static int bd_ascending(BindCx *B, BCall *c, const char *fn, AstNode *n) {
    char who[48]; snprintf(who, sizeof who, "%s()", fn);
    for (AstNode *k = n->kid; k; k = k->next) {
        int kw = k->kind == AK_NAME ? bd_kw(B, bd_text(B, k)) : 0;
        if (!c->narg && (!(bd_isword(k) || k->kind == AK_QNAME) || kw == LXK_SEGMENT || kw == LXK_STRICT)) return bd_fail(B, k->pos, BD_NOKEY, who);
        if (kw == LXK_SEGMENT) { k->bk = BK_SKIP; c->opts |= BO_SEGMENT; continue; }
        if (kw == LXK_STRICT) { k->bk = BK_SKIP; c->opts |= BO_STRICT; continue; }
        if (k->kind == AK_WHEREARG) { if (bd_arg(B, c, fn, k->kid, BA_COND, -1)) return -1; k->bk = BK_SKIP; c->where = k->kid; continue; }
        if (!(bd_isword(k) || k->kind == AK_QNAME)) return bd_fail(B, k->pos, BD_NOKEY, who);
        if (bd_key(B, k, who, c->narg)) return -1;
        c->arg[c->narg++] = k;
    }
    return c->narg ? 0 : bd_fail(B, bd_close(B, n), BD_NOARG, fn);
}
/* count(a, b, CONDITION): the pairs of objects, a before b, that satisfy the condition, which is about the two objects */
static int bd_count_pairs(BindCx *B, BCall *c, const char *fn, AstNode *n) {
    AstNode *a1 = n->kid, *a2 = a1->next, *cd = a2->next;
    const char *w1 = bd_text(B, a1), *w2 = bd_text(B, a2);
    int r1 = bd_ctxvar(bd_kw(B, w1)) >= 0, r2 = bd_ctxvar(bd_kw(B, w2)) >= 0;                 /* (a reserved word cannot be written here: the parser refuses it) */
    if (pe_find_attr(B->D, w1) >= 0 || pe_find_attr(B->D, w2) >= 0 || name_eq(w1, w2) || r1 || r2)
        return bd_fail(B, a1->pos, "the item names of the pair (%s, %s) must differ from each other and from attributes, groups and reserved words", w1, w2);
    for (int k = 0; k < 2; k++) {                                                             /* a name that is also an object, a column or a set would be read as that */
        const char *w = k ? w2 : w1; char what[80 + PE_NAMEMAX]; if (!bd_clash(B, w, what, sizeof what)) continue;
        return bd_fail(B, (k ? a2 : a1)->pos, "%s: '%s' is also %s", fn, w, what);
    }
    int lv = B->lvl; const char *s0 = B->pv[0], *s1 = B->pv[1];
    B->lvl = LVL_PAIR; B->pv[0] = w1; B->pv[1] = w2; int rc = bd_expr(B, cd); B->lvl = lv; B->pv[0] = s0; B->pv[1] = s1;
    if (rc) return -1;
    if (cd->bt != T_B) return bd_fail(B, cd->pos, "%s(): a condition on the two items is expected", fn);
    c->cond = cd; return 0;
}
/* count(P) of the text of the object; count(COLUMN, P) under a cross: P is a condition on a piece (an object of the pool of the texts), which sees the classes of the set */
BD_DEEP int bd_tcount(BindCx *B, BCall *c, AstNode *n) {
    MosaicCtx *sx = B->sx; int na = bd_nkids(n); AstNode *p = n->kid;
    if (!na) return bd_fail(B, bd_after_paren(B, n), BD_NOARG, "count");
    n->bw = 0;
    if (na == 2 && B->D->strmode && B->colcs && (p->kind == AK_NAME || p->kind == AK_QNAME)) {                          /* count(COLUMN, in CLASS): the characters of one piece */
        const char *w = bd_text(B, p); int nk, k = bd_column(B, w, p->kind == AK_NAME ? bd_kw(B, w) : 0, &nk);
        if (k < 0) return bd_fail(B, p->pos, "count(%s, ...): '%s' is not a column of the cross", w, w);
        if (bd_column_ok(B, p->pos, w, k, nk)) return -1;
        n->bw = PE_COLW + k;
        p->bk = BK_SKIP; p = p->next;
    } else if (na != 1) return bd_fail(B, p->next->pos, "count(): too many arguments");
    const PartDef *d = (!n->bw && B->owner1 > 0 && PART_DEF && PART_DEF[B->owner1 - 1]) ? PART_DEF[B->owner1 - 1] : &pe_noparts;
    const PePool *D = B->D; const PartDef *pd = B->pd; int lv = B->lvl;
    B->D = FXW_D; B->pd = d; B->lvl = LVL_PIECE; int rc = bd_piece(B, p); B->D = D; B->pd = pd; B->lvl = lv;
    if (rc) return -1;
    c->cond = p; c->pd = d; n->bk = BK_TCOUNT; n->bt = T_N; return 0;
}
/* a numeric function (NUMFN[f]) at the level of the call: its arguments are numbers there, as the operands of an operator */
BD_DEEP int bd_numfn(BindCx *B, AstNode *n, int f, const char *fn) {
    int na = 0;
    for (AstNode *a = n->kid; a; a = a->next, na++) {
        if (na >= NUMFN[f].hi) return bd_fail(B, a->pos, "%s(): too many arguments", fn);
        if (bd_expr(B, a)) return -1;
        if (!bd_numeric(a) || (a->bf & BF_LABEL)) return bd_fail(B, a->pos, "%s(): a number is expected", fn);
        bd_in(n, a);
    }
    if (na < NUMFN[f].lo || (na == 2 && bd_big(B, NUMFN[f].x, n->kid, n->kid->next, n->pos))) return na < NUMFN[f].lo ? bd_fail(B, bd_close(B, n), BD_NOARG, fn) : -1;
    n->bk = BK_ARITH; n->bt = T_N; n->bv = NUMFN[f].x; return 0;
}
/* A CALL: the row of the table for its word and its level (or why it is not a function here), then its arguments: how many (the table), each by its kind, the options */
BD_DEEP int bd_call(BindCx *B, AstNode *n) {
    const char *w = bd_dup(B, n->s, (size_t)n->n); int kw = bd_kw(B, w), lvl = B->lvl, pv = 0;
    for (int i = 0; i < 2 && lvl == LVL_PAIR && bd_nkids(n) == 1 && n->kid->kind == AK_NAME; i++) if (B->pv[i] && name_eq(B->pv[i], bd_text(B, n->kid))) pv = i + 1;
    if (pv) return bd_member(B, n, pv);                                                        /* value(a), pos(a), count(a) in a pair: the column, also named like a function */
    if (numfn(kw) >= 0) return bd_numfn(B, n, numfn(kw), LX_WORDTAB[kw].w);
    int distinct = n->kid && n->kid->kind == AK_DISTINCT;
    const BFn *f = NULL, *other = NULL;
    int pair = kw == LXK_COUNT && lvl == LVL_PICK && bd_nkids(n) == 3 && n->kid->kind == AK_NAME && n->kid->next->kind == AK_NAME;
    for (int i = 0; pair && i < BD_NFNS; i++) if (BD_FNS[i].kw == LXK_COUNT && BD_FNS[i].agg == AG_PAIR) f = &BD_FNS[i];     /* count(a, b, C) */
    for (int i = 0; i < BD_NFNS && !f; i++) {
        const BFn *g = &BD_FNS[i]; if (g->kw != kw || ((g->rf & BR_COLS) && !(B->D->strmode && B->colcs))) continue;
        if (!(g->levels & LVM(lvl))) { other = g; continue; }
        if (g->distinct == distinct || g->agg < 0) f = g;                                       /* count(distinct X) of a pick has a row of its own */
    }
    const char *fn = kw ? LX_WORDTAB[kw].w : w;
    if (!f && other) { const char *m = BD_LVMSG[other->lc][lvl]; return bd_fail(B, n->pos, m ? m : "%s() is not allowed here", fn); }
    if (!f) {                                                                                  /* not a function: what the word is, then the '(' that cannot follow it */
        AstNode tmp = *n; tmp.kind = AK_NAME; if (bd_name(B, &tmp, w, kw)) return -1;
        const char *p = bd_at(B, n->pos) + n->n; while (lx_space(*p)) p++;
        return bd_syntax(B, (int)(p - B->t->src));
    }
    BCall *c = (BCall *)ast_alloc(B->t, sizeof *c); memset(c, 0, sizeof *c); c->f = f;
    n->bk = BK_CALL; n->bt = (unsigned char)f->type; n->bx = c;
    if (f->rf & BR_COLS) {                                                                     /* len(COLUMN), bytes(COLUMN): the length of a column */
        AstNode *a = n->kid; int nk = 0, k = bd_nkids(n) == 1 && (a->kind == AK_NAME || a->kind == AK_QNAME) ? bd_column(B, bd_text(B, a), a->kind == AK_NAME ? bd_kw(B, bd_text(B, a)) : 0, &nk) : -1;
        if (k < 0) return bd_fail(B, n->pos, "%s(...) takes a column of the cross", fn);
        if (bd_column_ok(B, a->pos, bd_text(B, a), k, nk)) return -1;
        n->bk = BK_SPROP; n->bt = T_N; n->bv = bd_sprop(kw); n->bw = PE_COLW + k; return 0;
    }
    if (f->agg < 0) return bd_tcount(B, c, n);
    if (f->kw == LXK_COUNT && f->agg == AG_PAIR) return bd_count_pairs(B, c, fn, n);
    if (f->kw == LXK_ASCENDING || f->kw == LXK_DESCENDING) return bd_ascending(B, c, fn, n);
    int na = 0;
    for (AstNode *a = n->kid; a; a = a->next) {
        if (na >= f->nfix && f->opts) {                                                       /* after the arguments it needs: an option word, or the one condition */
            int okw = a->kind == AK_NAME ? bd_kw(B, bd_text(B, a)) : 0;
            if ((f->opts & BO_CIRCULAR) && okw == LXK_CIRCULAR) { a->bk = BK_SKIP; c->opts |= BO_CIRCULAR; continue; }
            if (f->opts & BO_COND) {
                if (c->cond) return bd_fail(B, a->pos, "%s(): only one condition on the items is allowed", fn);
                if (bd_arg(B, c, fn, a, BA_COND, -1)) return -1;
                c->cond = a; continue;
            }
        }
        int kind = bd_argkind(f, na);
        if (!kind) return f->toomany ? bd_fail(B, a->pos, f->toomany, f->nmax) : bd_fail(B, a->pos, "%s(): too many arguments", fn);
        if (bd_arg(B, c, fn, a, kind, na)) return -1;
        na++;
    }
    c->narg = na;
    return na < f->nfix && !(na == 0 && f->kw == LXK_COUNT && !f->distinct && B->per) ? bd_fail(B, bd_close(B, n), BD_NOARG, fn) : 0;
}

/* ---------------------------------------------------------------------------------------------------- the lowering: the bound tree -> the structures of the engine */
static XN *bd_lower(BindCx *B, const AstNode *n);
BD_DEEP XN *bd_lower_items(BindCx *B, const AstNode *n) {
    MosaicCtx *sx = B->sx; const BList *L = (const BList *)n->bx; XN *x;
    if (L->mode == BLM_SREF) { x = pe_new(sx, X_STRIN, T_B); x->who = n->bw; x->sref = L->sref; }
    else if (L->mode == BLM_TEXTS) x = pe_strin_node(sx, L->s, L->n, n->bw);
    else { x = pe_set_node(sx, n->bw); for (int i = 0; i < L->n; i++) { int t = pe_item_find(B->D, L->s[i]); if (t >= 0) ts_add(x->set, t); } }
    return x;
}
static XN *bd_inl(MosaicCtx *sx, XN *subj, const BList *L) {
    XN *x = pe_new(sx, X_INL, T_B); x->a = subj; x->nlist = L->n; x->sref = L->sref;
    if (L->n) { x->list = (long long *)xmalloc(sizeof(long long) * (size_t)L->n); memcpy(x->list, L->v, sizeof(long long) * (size_t)L->n); }
    return x;
}
/* the condition of 'per COLUMN' for the value being lowered: COLUMN == VALUE, and with it the condition of count(...) / sum(...) */
static XN *bd_restrict(BindCx *B, XN *flt) {
    if (!B->per) return flt;
    MosaicCtx *sx = B->sx; XN *v = pe_new(sx, X_VAL, T_C); v->attr = (int)B->per->bv; v->num = B->perv + 1;
    XN *c = pe_bin(sx, X_CMP, T_B, bd_lower(B, B->per), v); c->op = OP_EQ;
    return flt ? pe_bin(sx, X_AND, T_B, c, flt) : c;
}
/* THE DOMAIN of the values of e (groups, values, run, count(distinct)): a column, or a number of the object (its distinct values, in the order of the first object that has
 * one); the index of the value of each object in ag->dixT (-1: none). 0, or -1 with the error */
static int bd_dom(BindCx *B, PeAgg *ag, XN *e, int pos) {
    const PePool *D = B->D; ag->nd = 0; ag->dixT = (int16_t *)xmalloc(sizeof(int16_t) * (size_t)(D->nt > 0 ? D->nt : 1)); memset(ag->dixT, -1, sizeof(int16_t) * (size_t)D->nt);
    if (e->kind == X_ATTR) { ag->nd = D->at[e->attr].nv; for (int t = 0; t < D->nt; t++) ag->dixT[t] = D->av[t][e->attr]; return 0; }
    long long dom[PE_MAXV];
    for (int t = 0; t < D->nt; t++) {
        SlotCtx z; memset(&z, 0, sizeof z); XEnv env = { D, t, t, t, &z, &z, &z, NULL, NULL }; long long rv = pe_xobj(e, &env);
        int f = -1; for (int i = 0; i < ag->nd; i++) if (dom[i] == rv) f = i;
        if (f < 0) {
            if (ag->nd >= PE_MAXV) return bd_fail(B, pos, "'%s' has too many different values (max %d) to be used here", e->kind == X_SPROP ? LX_WORDTAB[PE_SPKW[e->attr]].w : "the expression", PE_MAXV);
            dom[ag->nd] = rv; f = ag->nd++;
        }
        ag->dixT[t] = (int16_t)f;
    }
    return 0;
}
/* THE KEY of each object for ascending / descending: its keys (a column, a number of the text, idx) one after the other; NULL with the error */
static long long *bd_keys(BindCx *B, XN *const *keys, int nk, int pos) {
    const PePool *D = B->D; long long *tab = (long long *)xcalloc((size_t)(D->nt > 0 ? D->nt : 1), sizeof(long long));
    for (int t = 0; t < D->nt; t++) for (int i = 0; i < nk; i++) {
        long long part = keys[i]->kind == X_CTX ? t + 1 : keys[i]->kind == X_ATTR ? D->av[t][keys[i]->attr] + 1 : pe_sprop((int)keys[i]->attr, D->name0[t]);
        part += 1 << 19; if (part < 0 || part >= 1 << 20) { free(tab); bd_fail(B, pos, "a value is outside the range -500000..500000 allowed for sort keys"); return NULL; }
        tab[t] = tab[t] * (1 << 20) + part;
    }
    return tab;
}
/* WHAT A FUNCTION OF THE PICK MEANS: the PeAgg it fills (one case per function: this is the meaning, not the reading) */
/* the pair is side by side when its condition says pos(b) = pos(a) + 1, written in any way: the two sides differ by pos(b) - pos(a) - 1 (k: the coefficients of pos(a), pos(b),
 * the constant; s the sign) */
static int bd_lin(const XN *n, long long k[3], long long s) {
    switch (n->kind) {
    case X_NUM: k[2] += s * n->num; return 1;
    case X_CTX: if (n->num != CV_POS || n->who < 1) return 0; k[n->who - 1] += s; return 1;
    case X_ADD: case X_SUB: return bd_lin(n->a, k, s) && bd_lin(n->b, k, n->kind == X_ADD ? s : -s);
    case X_NEG: return bd_lin(n->a, k, -s);
    default: return 0;
    }
}
/* the conjuncts of the condition p of a pair (joined by and) without those that say it is side by side (*side: the engine then looks only at the pairs side by side) */
static XN *bd_unnear(XN *p, int *side) {
    long long k[3] = { 0, 0, 0 };
    if (p->kind == X_AND) { XN *a = bd_unnear(p->a, side), *b = bd_unnear(p->b, side); if (!a || !b) return a ? a : b; p->a = a; p->b = b; return p; }
    if (p->kind == X_CMP && p->op == OP_EQ && bd_lin(p->a, k, 1) && bd_lin(p->b, k, -1) && k[0] == -k[1] && k[1] == -k[2] && (k[1] == 1 || k[1] == -1)) { *side = 1; return NULL; }
    return p;
}
BD_DEEP XN *bd_lower_call(BindCx *B, const AstNode *n) {
    MosaicCtx *sx = B->sx; const BCall *c = (const BCall *)n->bx; const BFn *f = c->f; PeAgg *ag; XN *r;
    switch (f->kw) {
    case LXK_COUNT:
        if (f->agg == AG_PAIR) { int side = 0; XN *p = bd_unnear(bd_lower(B, c->cond), &side); ag = pe_agg_new(sx, AG_PAIR); ag->rel = !side; ag->pp = p ? p : pe_num_node(sx, 1); return pe_agg_node(sx, ag); }
        if (!f->distinct) { ag = pe_agg_new(sx, AG_COUNT); ag->flt = bd_restrict(B, c->narg ? bd_lower(B, c->arg[0]) : NULL); return pe_agg_node(sx, ag); }
        ag = pe_agg_new(sx, AG_VALUES); ag->size = 1; ag->val = bd_lower(B, c->arg[0]->kid); if (bd_dom(B, ag, ag->val, c->arg[0]->pos)) return NULL;
        ag->flt = bd_restrict(B, c->narg > 1 ? bd_lower(B, c->arg[1]) : NULL); return pe_agg_node(sx, ag);
    case LXK_SUM: case LXK_MAX: case LXK_MIN:
        ag = pe_agg_new(sx, f->agg); ag->val = bd_lower(B, c->arg[0]); ag->flt = c->narg > 1 ? bd_lower(B, c->arg[1]) : NULL;
        if (f->kw == LXK_SUM) ag->flt = bd_restrict(B, ag->flt);
        return pe_agg_node(sx, ag);
    case LXK_GROUPS: case LXK_VALUES: case LXK_RUN:
        ag = pe_agg_new(sx, f->agg); ag->val = bd_lower(B, c->arg[0]); if (bd_dom(B, ag, ag->val, c->arg[0]->pos)) return NULL;
        ag->size = (int)c->k; ag->flt = f->kw == LXK_RUN ? (c->cond ? bd_lower(B, c->cond) : NULL) : c->narg > 2 ? bd_lower(B, c->arg[2]) : NULL; ag->circ = (c->opts & BO_CIRCULAR) != 0;
        r = pe_agg_node(sx, ag); r->type = (int)f->type; return r;
    case LXK_DISJOINT:
        ag = pe_agg_new(sx, AG_DISJOINT);
        for (int i = 0; i < c->narg; i++) ag->req[i] = bd_lower(B, c->arg[i]);
        ag->nreq = c->narg; r = pe_agg_node(sx, ag); r->type = T_B; return r;
    case LXK_PATTERN:
        ag = pe_agg_new(sx, AG_PATTERN);
        for (int i = 0; i < c->narg; i++) { ag->sc[i] = bd_lower(B, c->arg[i]->kid); ag->slo[i] = c->lo[i]; ag->shi[i] = c->hi[i]; }
        ag->nit = c->narg; r = pe_agg_node(sx, ag); r->type = T_B; return r;
    case LXK_FIRST: case LXK_LAST: {                                                          /* first(P) = count(pos == 1 and P) >= 1; last(P): from the end */
        XN *p = bd_lower(B, c->arg[0]), *ctx = pe_new(sx, X_CTX, T_N); ctx->num = f->kw == LXK_FIRST ? CV_POS : CV_RPOS;
        ag = pe_agg_new(sx, AG_COUNT); ag->flt = pe_bin(sx, X_AND, T_B, pe_cmp_n(sx, ctx, OP_EQ, 1), p); return pe_cmp_n(sx, pe_agg_node(sx, ag), OP_GE, 1);
    }
    case LXK_ADJACENT: {                                                                       /* an object P right before an object Q */
        XN *p1 = bd_lower(B, c->arg[0]), *p2 = bd_lower(B, c->arg[1]);
        ag = pe_agg_new(sx, AG_PAIR); ag->pp = pe_bin(sx, X_AND, T_B, pe_at(sx, 1, p1), pe_at(sx, 2, p2)); return pe_cmp_n(sx, pe_agg_node(sx, ag), OP_GE, 1);
    }
    case LXK_ASCENDING: case LXK_DESCENDING: {                                                 /* the pairs that break the order are counted: none */
        XN *keys[3]; int nk = c->narg; for (int i = 0; i < nk; i++) keys[i] = bd_lower(B, c->arg[i]);
        long long *tab = bd_keys(B, keys, nk, n->pos); if (!tab) return NULL;
        int asc = f->kw == LXK_ASCENDING, strict = (c->opts & BO_STRICT) != 0, perseg = (c->opts & BO_SEGMENT) != 0;
        XN *ka = pe_key_node(sx, tab, 1), *kb = pe_key_node(sx, tab, 2), *wp = c->where ? bd_lower(B, c->where) : NULL;
        XN *cond = pe_bin(sx, X_CMP, T_B, asc ? ka : kb, asc ? kb : ka); cond->op = strict ? OP_LT : OP_LE;
        if (wp) cond = pe_bin(sx, X_OR, T_B, pe_bin(sx, X_NOT, T_B, pe_bin(sx, X_AND, T_B, pe_at(sx, 1, wp), pe_at(sx, 2, wp)), NULL), cond);
        if (perseg) { XN *sa = pe_new(sx, X_CTX, T_N), *sb = pe_new(sx, X_CTX, T_N); sa->num = sb->num = CV_SEG; sa->who = 1; sb->who = 2;
                      XN *same = pe_bin(sx, X_CMP, T_B, sa, sb); same->op = OP_EQ; cond = pe_bin(sx, X_OR, T_B, pe_bin(sx, X_NOT, T_B, same, NULL), cond); }
        ag = pe_agg_new(sx, AG_PAIR); ag->rel = wp ? 1 : 0; ag->pp = pe_bin(sx, X_NOT, T_B, cond, NULL);
        if (!wp) { ag->chain = 1; ag->cstrict = strict; ag->casc = asc; ag->cperc = perseg; ag->ckey = tab; }
        return pe_cmp_n(sx, pe_agg_node(sx, ag), OP_EQ, 0);
    }
    }
    return NULL;
}
/* case ... end: the whens from the last one, X_IF(condition, result, the rest); with a subject, the subject is one XN shared by the conditions */
BD_DEEP XN *bd_lower_case(BindCx *B, const AstNode *n) {
    MosaicCtx *sx = B->sx; XN *x;
    const AstNode *s = (n->fl & AF_SUBJ) ? n->kid : NULL, *w[64]; int nw = 0; XN *subj = s ? bd_lower(B, s) : NULL, *def = NULL;
    for (const AstNode *k = s ? s->next : n->kid; k; k = k->next) { if (k->kind == AK_ELSE) def = bd_lower(B, k->kid); else w[nw++] = k; }
    XN *cond[64], *res[64];
    for (int i = 0; i < nw; i++) {
        const AstNode *c = w[i]->kid;
        if (!s) cond[i] = bd_lower(B, c);
        else if (c->bk == BK_INL) cond[i] = bd_inl(sx, subj, (const BList *)c->bx);
        else if (c->bk == BK_VAL && s->bk == BK_ATTR) { BList one = { BLM_CODES, 1, 0, NULL, (long long *)&c->bv }; cond[i] = bd_inl(sx, subj, &one); }
        else { cond[i] = pe_bin(sx, X_CMP, T_B, subj, bd_lower(B, c)); cond[i]->op = OP_EQ; }
        res[i] = bd_lower(B, c->next);
    }
    if (!def) def = pe_num_node(sx, 0);
    x = def; for (int i = nw - 1; i >= 0; i--) { XN *f = pe_new(sx, X_IF, T_N); f->a = cond[i]; f->b = res[i]; f->c = x; x = f; }
    return x;
}
/* LOWER AN EXPRESSION: one XN per bound node */
static XN *bd_lower(BindCx *B, const AstNode *n) {
    MosaicCtx *sx = B->sx; XN *x, *a, *b;
    if (B->bad) return NULL;
    switch (n->bk) {
    case BK_NUM: x = pe_num_node(sx, n->bv); x->type = n->bt; return x;
    case BK_CTX: x = pe_new(sx, X_CTX, T_N); x->num = n->bv; x->who = n->bw; if (n->bf & BF_GAP) x->lvl = LVL_GAP; return x;
    case BK_ATTR: x = pe_new(sx, X_ATTR, T_C); x->attr = (int)n->bv; x->who = n->bw; return x;
    case BK_VAL: x = pe_new(sx, X_VAL, T_C); x->attr = n->bw; x->num = n->bv; return x;
    case BK_SPROP: x = pe_new(sx, X_SPROP, T_N); x->attr = (int)n->bv; x->who = n->bw; return x;
    case BK_TEXT: x = pe_new(sx, X_NAME, T_S); x->who = n->bw; return x;
    case BK_PV: x = pe_new(sx, X_PV, T_P); x->who = n->bw; return x;
    case BK_ITEMS: return pe_neg(sx, bd_lower_items(B, n), (n->bf & BF_NEG) != 0);
    case BK_IN:                                                                                /* (the subject is a number: the piece at that place is in the class) */
        x = bd_lower(B, (n->fl & AF_IMPLIED) ? n->kid : n->kid->next);
        if (!(n->fl & AF_IMPLIED) && bd_numeric(n->kid)) x = pe_bin(sx, X_AT, T_B, x, bd_lower(B, n->kid));
        return pe_neg(sx, x, (n->bf & BF_NEG) != 0);
    case BK_CLS: return (XN *)n->bx;
    case BK_ANYOF:                                                                             /* (A union B): one of the sets, X_OR from the first */
        x = NULL; for (const AstNode *it = n->kid->kid; it; it = it->next) if (it->kind != AK_UNION) { XN *s2 = bd_lower(B, it); x = x ? pe_bin(sx, X_OR, T_B, x, s2) : s2; }
        return x;
    case BK_INL: return pe_neg(sx, bd_inl(sx, bd_lower(B, n->kid), (const BList *)n->bx), (n->bf & BF_NEG) != 0);
    case BK_SPRED:
        x = pe_new(sx, X_SPRED, T_B); x->attr = (int)n->bv; x->who = n->bw; x->str = xstrdup((const char *)n->bx);
        if (n->bv == SQ_MATCHES) { char rerr[160]; x->rx = rx_compile(x->str, rerr, sizeof rerr); }
        return pe_neg(sx, x, (n->bf & BF_NEG) != 0);
    case BK_TCOUNT: { const BCall *c = (const BCall *)n->bx; return pe_tcount_make(sx, bd_lower(B, c->cond), c->pd, n->bw); }
    case BK_SEQ: a = pe_new(sx, X_NAME, T_S); a->who = n->bw; b = pe_new(sx, X_NAME, T_S); b->who = (int)n->bv; return pe_neg(sx, pe_bin(sx, X_SEQ, T_B, a, b), (n->bf & BF_NEG) != 0);
    case BK_SAMEOBJ:
        a = pe_new(sx, X_CTX, T_N); a->num = CV_IDX; a->who = n->bw; b = pe_new(sx, X_CTX, T_N); b->num = CV_IDX; b->who = (int)n->bv;
        x = pe_bin(sx, X_CMP, T_B, a, b); x->op = (n->bf & BF_NEG) ? OP_NE : OP_EQ; return x;
    case BK_ARITH: a = bd_lower(B, n->kid); for (const AstNode *k = n->kid->next; k; k = k->next) a = pe_bin(sx, (int)n->bv, T_N, a, bd_lower(B, k));          /* (greatest(x, y, z): of x and y, then of z) */
                   return n->bv >= X_ABS && n->bv <= X_SQRT ? pe_bin(sx, (int)n->bv, T_N, a, NULL) : a;
    case BK_NEG: return pe_bin(sx, X_NEG, T_N, bd_lower(B, n->kid), NULL);
    case BK_CMP: a = bd_lower(B, n->kid); b = bd_lower(B, n->kid->next); x = pe_bin(sx, X_CMP, T_B, a, b); x->op = (int)n->bv; return x;
    case BK_AND: case BK_OR: a = bd_lower(B, n->kid); b = bd_lower(B, n->kid->next); return pe_bin(sx, n->bk == BK_AND ? X_AND : X_OR, T_B, a, b);
    case BK_NOT: return pe_bin(sx, X_NOT, T_B, bd_lower(B, n->kid), NULL);
    case BK_CASE: return bd_lower_case(B, n);
    case BK_CALL: return bd_lower_call(B, n);
    case BK_SKIP: return bd_lower(B, n->kid);
    default: bd_fail(B, n->pos, "internal error: a node that is not bound"); return NULL;
    }
}

/* ---------------------------------------------------------------------------------------------------- the units: the texts of the conditions, as the reader of the file finds them */
static void bd_init(BindCx *B, MosaicCtx *sx, AstTree *t, const PePool *D, const PePick *E, int lvl, int owner1, const CombSpec *colcs) {
    memset(B, 0, sizeof *B); B->sx = sx; B->t = t; B->D = D; B->E = E; B->lvl = lvl; B->owner1 = owner1; B->colcs = colcs;
}
/* THE ERROR at pos of the text of t (a unit, or a line): the whole line of the file with the column in it (a text that is not a line of the file: from a); head (NULL: "sets: "), the line and the column, what the text is (pre)
 * and the message (a syntax error: the message alone), then the text with a '^' under the place. -2 */
static int ut_diag(MosaicCtx *sx, const char *head, const AstTree *t, int a, int pos, const char *pre, const char *msg) {
    const char *src = t->full ? t->full : t->src + a; Sb p = { NULL, 0, 0 }; sb_add(&p, "%s", pre ? pre : "");
    lx_diag(sx, head ? head : "sets: ", t->line, t->full ? lx_col(src, src + t->off + pos) : lx_col(src, t->src + pos), src, "%s%s", p.s && strcmp(msg, LX_SYNTAX) ? p.s : "", msg); free(p.s); return -2;
}
static int bd_report(MosaicCtx *sx, const BindCx *B, const char *head, const char *pre) { return B->emsg[0] ? ut_diag(sx, head, B->t, B->a, B->epos, pre, B->emsg) : -2; }   /* (no message: written already) */
/* A LINE OF THE FILE (what it is: kind, set, as RdLine) read once as START into a tree that stays until the context is freed (a condition: a where line, a line of a pick,
 * with the rule of the empty text of its lists) */
static AstTree *rd_tree(MosaicCtx *sx, int kind, int set, int start, const char *text, int line) {
    AstTree *t = (AstTree *)xcalloc(1, sizeof *t); ast_parse(t, start, text, line);
    if (sx->rd_full) { t->full = (char *)ast_alloc(t, strlen(sx->rd_full) + 1); strcpy(t->full, sx->rd_full); t->off = sx->rd_off; sx->rd_full = NULL; }
    int p = t->nerr || (start != AST_EXPR && start != AST_PICKWHERE) ? -1 : ast_trail(t, t->root);
    if (p >= 0) { t->nerr = 1; t->epos = p; }
    sx->lines = (RdLine *)xrealloc(sx->lines, sizeof *sx->lines * (size_t)(sx->nlines + 1)); sx->lines[sx->nlines++] = (RdLine){ kind, set, t }; return t;
}
/* A UNIT TO BIND: the binder on the pool D at the level lvl (owner1: the set whose condition it is + 1) and the text of the unit alone while it is bound: its end is marked
 * (bd_shut puts it back), so that its messages show it as it is written. A list of it whose last element is empty is an error. 0, or -1 with the error in B */
static int bd_open(BindCx *B, MosaicCtx *sx, const AstUnit *u, const PePool *D, const PePick *E, int lvl, int owner1, const CombSpec *colcs) {
    bd_init(B, sx, u->t, D, E, lvl, owner1, colcs); B->a = u->a; B->e = u->e;
    if (u->e > u->a) { B->keep = u->t->src[u->e]; u->t->src[u->e] = 0; }                  /* (a number the header wrote has no text of its own) */
    int p = ast_trail(u->t, u->n); return p >= 0 ? bd_syntax(B, p) : 0;
}
static void bd_shut(const BindCx *B) { if (B->e > B->a) B->t->src[B->e] = B->keep; }
/* the conjuncts of a condition joined by 'and' (not in parentheses), in order */
static int bd_conj(AstNode *n, AstNode **out, int n0, int max) {
    if (n->kind == AK_BIN && n->op == AO_AND && !(n->fl & AF_PAREN)) { n0 = bd_conj(n->kid, out, n0, max); return bd_conj(n->kid->next, out, n0, max); }
    if (n0 < max) out[n0] = n;
    return n0 + 1;
}
/* A CONDITION ON THE TEXT OF AN ELEMENT, bound (cur: its set; first: written before its functions, idx is allowed): *widx, it uses idx. NULL with the error */
static XN *bd_text_cond(BindCx *B, AstNode *root, int cur, int first, int *widx) {
    MosaicCtx *sx = B->sx; *widx = 0;
    if (bd_expr(B, root)) return NULL;
    if (root->bt != T_B) { bd_fail(B, root->pos, "expected a condition (true or false) on the text of the variant"); return NULL; }
    if ((root->bf & BF_CTX) && !((root->bf & BF_N) && B->colcs && !(root->bf & BF_POS))) {          /* (n under a cross, the pieces present: comb_nsplit) */
        if (!first || (root->bf & (BF_POS | BF_N))) { bd_fail(B, root->pos, "the condition can use only the text properties and predicates"); return NULL; }
        if (IS_STREAMSPEC(cur) || (COMPOSITE[cur] && !COMPOSITE[cur]->uni) || PICK_NAME[cur]) { bd_fail(B, root->pos, "idx (the place of the element in the list) needs a list written in the file"); return NULL; }
        *widx = 1;
    }
    return bd_lower(B, root);
}
/* THE where OF A TEXT: the conditions u[0, n) (all of them must hold, in their order; front: the first one, the where of the header, before all the others together) of a header
 * or a list (cur: its set), of a cross (colcs: its columns), of a union or of the candidate. x->wx, x->widx; 0, or -2 after the error */
static int bd_where(MosaicCtx *sx, StepFns *x, const AstUnit *u, int n, int front, int cur, const CombSpec *colcs) {
    fxw_init(sx); XN *h = NULL, *all = NULL; int first = cur >= 0 && STEPS[cur] && x == STEPS[cur]->fns;
    for (int k = 0; k < n; k++) {
        BindCx B; int widx = 0; XN *c = bd_open(&B, sx, &u[k], FXW_D, NULL, LVL_OBJ, cur + 1, colcs) ? NULL : bd_text_cond(&B, u[k].n, cur, first, &widx);
        if (!c) bd_report(sx, &B, NULL, NULL);
        bd_shut(&B); if (!c) return -2;
        x->widx |= widx; if (front && !k) h = c; else all = all ? pe_bin(sx, X_AND, T_B, all, c) : c;
    }
    x->wx = h && all ? pe_bin(sx, X_AND, T_B, h, all) : h ? h : all; return 0;
}
/* the words of a condition: fn(word, its length, its word of the language, it is followed by '(', inside brackets), in the order of the text (the elements of a list are data) */
typedef int (*BdWordFn)(const char *s, int n, int kw, int call, int deep, void *u);
static int bd_words(const AstNode *n, int deep, BdWordFn fn, void *u);
static int bd_words_kids(const AstNode *k, int deep, BdWordFn fn, void *u) { for (; k; k = k->next) if (bd_words(k, deep, fn, u)) return 1; return 0; }
static int bd_words(const AstNode *n, int deep, BdWordFn fn, void *u) {
    int d = deep + ((n->fl & AF_PAREN) ? 1 : 0);
    switch (n->kind) {
    case AK_NAME: case AK_NUM: case AK_BOOL: return fn(n->s, n->n, lx_kw(n->s, (size_t)n->n), 0, d, u);
    case AK_CALL: return fn(n->s, n->n, lx_kw(n->s, (size_t)n->n), 1, d, u) || bd_words_kids(n->kid, d + 1, fn, u);
    case AK_LIST: case AK_GROUP: return bd_words_kids(n->kid, d + 1, fn, u);
    case AK_IN: case AK_LIKE: case AK_MATCHES:
        if (!(n->fl & AF_IMPLIED) && bd_words(n->kid, d, fn, u)) return 1;
        if (n->kind != AK_IN && fn(n->s, n->n, lx_kw(n->s, (size_t)n->n), 0, d, u)) return 1;
        return bd_words((n->fl & AF_IMPLIED) ? n->kid : n->kid->next, d, fn, u);
    default: return bd_words_kids(n->kid, d, fn, u);
    }
}
static int bd_w_pick(const char *s, int n, int kw, int call, int deep, void *u) { (void)s; (void)n; (void)deep; (void)u; return kw == LXK_N || kw == LXK_NSEG || (call && (LX_WORDTAB[kw].flags & LW_AGG)); }
typedef struct { const PePool *D; const char *found; } BdColW;
static int bd_w_column(const char *s, int n, int kw, int call, int deep, void *u) {      /* a column of the pick outside the brackets */
    BdColW *c = (BdColW *)u; (void)kw; (void)call; if (deep) return 0;
    for (int i = 0; i < c->D->na; i++) if (name_at(s, c->D->at[i].name) == s + n) { c->found = c->D->at[i].name; return 1; }
    return 0;
}
static int bd_w_whole(const char *s, int n, int kw, int call, int deep, void *u) { (void)s; (void)n; (void)call; if (!deep && (LX_WORDTAB[kw].flags & (LW_SQ | LW_SPROP))) { *(int *)u = kw; return 1; } return 0; }
/* 'per COLUMN' repeats count(...) and sum(...): no other function of the pick can be in the condition. The calls it repeats; -1 with the error */
static int bd_per_calls(BindCx *B, const AstNode *n, const char *pn) {
    int c = 0;
    if (n->kind == AK_CALL) {
        int kw = lx_kw(n->s, (size_t)n->n);
        if (kw == LXK_COUNT || kw == LXK_SUM) return 1;
        if (kw == LXK_DISTINCT || (LX_WORDTAB[kw].flags & LW_AGG)) return bd_fail(B, n->pos, "'per %s': only count(...) and sum(...) can be repeated for each value (found %.*s(...))", pn, n->n, n->s);
    }
    for (const AstNode *k = n->kid; k; k = k->next) { int r = bd_per_calls(B, k, pn); if (r < 0) return -1; c += r; }
    return c;
}
/* A WHERE LINE OF A PICK: the conjuncts that use no function of the pick (nor n) talk about the whole string produced: they join the chain sx->pkw[set] (pk_text_ok checks them);
 * the others are one rule of the pick E, repeated for each value of the column after 'per'. 0, -1 with the error, -2 after a message */
static int bd_pick_where(BindCx *B, AstNode *root, int set, PePick *E) {
    MosaicCtx *sx = B->sx; const PePool *D = B->D; AstNode *e = root->kid, *per = (root->fl & AF_PER) ? e->next : NULL; int nc = bd_conj(e, NULL, 0, 0), nr = 0, ntx = 0;
    AstNode **cj = (AstNode **)ast_alloc(B->t, sizeof(AstNode *) * (size_t)nc * 2), **rest = cj + nc; XN **tx = (XN **)ast_alloc(B->t, sizeof(XN *) * (size_t)nc); bd_conj(e, cj, 0, nc);
    for (int i = 0; i < nc; i++) {
        AstNode *c = cj[i];
        if (!(per && i == nc - 1) && !bd_words(c, 0, bd_w_pick, NULL)) {                          /* about the whole string */
            BdColW cw = { D, NULL };
            if (bd_words(c, 0, bd_w_column, &cw)) return bd_fail(B, c->pos, "'%s' is a column of the pick: a condition without count(), sum()... is about the whole string", cw.found);
            BindCx T; bd_init(&T, sx, B->t, FXW_D, NULL, LVL_OBJ, set + 1, NULL); int widx;
            XN *x = bd_text_cond(&T, c, -1, 0, &widx);
            if (!x) { B->bad = 1; B->epos = T.epos; memcpy(B->emsg, T.emsg, sizeof B->emsg); return -1; }
            cj[ntx] = c; tx[ntx++] = x; continue;
        }
        int kw = 0;
        if (!(per && i == nc - 1) && bd_words(c, 0, bd_w_whole, &kw)) return bd_fail(B, c->pos, "'%s' is about the whole string and count, sum... about the items of the pick: the two are joined only with 'and'", LX_WORDTAB[kw].w);
        rest[nr++] = c;
    }
    int na = D->na, a = -1, nv = 1;
    if (nr && per) {
        const char *pn = bd_text(B, per); for (int i = 0; i < na; i++) if (name_eq(D->at[i].name, pn)) a = i;
        if (a < 0) return bd_fail(B, per->pos, "'per %s': '%s' is not an attribute of the pool '%s'", pn, pn, D->label);
        if ((nv = D->at[a].nv) > 60) return bd_fail(B, per->pos, "'per %s': %d values is too many (at most 60 conditions are repeated)", pn, nv);
        int ncalls = 0; for (int i = 0; i < nr; i++) { int c = bd_per_calls(B, rest[i], pn); if (c < 0) return -1; ncalls += c; }
        if (!ncalls) return bd_fail(B, per->pos, "'per %s' needs count(...) or sum(...) in the condition", pn);
        int lv = B->lvl; B->lvl = LVL_OBJ; int rc = bd_expr(B, per); B->lvl = lv; if (rc) return -1;
        if (per->bk != BK_ATTR) return bd_fail(B, per->pos, "'per %s': '%s' is not an attribute of the pool '%s'", pn, pn, D->label);
        B->per = per;
    }
    for (int i = 0; i < nr; i++) { if (bd_expr(B, rest[i])) return -1; if (nr > 1 && rest[i]->bt != T_B) return bd_fail(B, rest[i]->pos, "'and' expects a condition (true/false), not a number"); }
    if (nr && rest[0]->bt != T_B) return bd_fail(B, rest[0]->pos, "'where' needs a condition (true or false)");
    XN *all = NULL;
    for (int v = 0; v < nv && nr; v++) {
        B->perv = v; XN *one = NULL;
        for (int i = 0; i < nr; i++) { XN *x = bd_lower(B, rest[i]); if (!x) return -1; one = one ? pe_bin(sx, X_AND, T_B, one, x) : x; }
        all = all ? pe_bin(sx, X_AND, T_B, all, one) : one;
    }
    if (sx->npkw < NSETS) { sx->pkw = (void **)xrealloc(sx->pkw, sizeof(void *) * (size_t)NSETS); for (int i = sx->npkw; i < NSETS; i++) sx->pkw[i] = NULL; sx->npkw = NSETS; }
    for (int i = 0; i < ntx; i++) { StepFns *st = (StepFns *)xcalloc(1, sizeof *st); st->wx = tx[i]; st->wnext = (const StepFns *)sx->pkw[set]; sx->pkw[set] = st; }   /* all of them must hold: a chain */
    return nr && pe_pick_rule(sx, E, all, B->t->line) ? -2 : 0;
}
static int bd_pick_line(MosaicCtx *sx, int set, PePick *E, const AstUnit *u) {
    fxw_init(sx); BindCx B; int rc = bd_open(&B, sx, u, &PE_POOLS[E->pool], E, LVL_PICK, 0, NULL);
    if (!rc) rc = bd_pick_where(&B, u->n, set, E);
    if (rc == -1) rc = bd_report(sx, &B, NULL, NULL);
    bd_shut(&B); return rc;
}
/* THE CONDITION OF 'sep ... at' (text: after 'at'): pos (the pieces before the joint) and n. Of the pick E, or (E NULL) of a cross. NULL after the error */
static XN *bd_cut(BindCx *B, AstNode *root, int cross) {
    if (bd_expr(B, root)) return NULL;
    if (root->bt != T_B) { bd_fail(B, root->pos, cross ? "a condition on pos (pieces before the joint) and n (all the pieces) is expected" : "'sep ... at' expects a condition on pos / n"); return NULL; }
    return bd_lower(B, root);
}
static XN *bd_cut_line(MosaicCtx *sx, const PePick *E, const AstUnit *u) {
    fxw_init(sx); BindCx B;
    XN *x = bd_open(&B, sx, u, E ? &PE_POOLS[E->pool] : FXW_D, E, LVL_GAP, 0, NULL) ? NULL : bd_cut(&B, u->n, E == NULL);
    if (!x) bd_report(sx, &B, NULL, NULL);
    bd_shut(&B); return x;
}
/* CLASSES(NAME = expression, ...): the classes of the set cur (the arguments of the call c, NAME = value as in every call), added to d (a class can name the ones before it).
 * 0, or -1 with the error */
static int bd_classes(BindCx *B, AstNode *c, PartDef *d) {
    for (AstNode *k = c->kid; k; k = k->next) {
        AstNode *x = k->kid; const char *w = k->s; int nw = *w == '[' ? ast_qtrim(k, &w) : k->n; w = bd_dup(B, w, (size_t)nw);
        for (int i = 0; i < d->ncls; i++) if (name_eq(d->name[i], w)) return bd_fail(B, k->pos, "class defined twice: %s", w);
        if (d->ncls >= 63) return bd_fail(B, k->pos, "at most 63 classes");
        B->pd = d; if (bd_piece(B, x)) return -1;
        XN *cx = bd_lower(B, x); if (!cx) return -1;
        d->name = (char **)xrealloc(d->name, sizeof(char *) * (size_t)(d->ncls + 1)); d->cx = (XN **)xrealloc(d->cx, sizeof(XN *) * (size_t)(d->ncls + 1));
        d->name[d->ncls] = xstrdup(w); d->cx[d->ncls++] = cx;
    }
    return 0;
}
static int bd_classes_line(MosaicCtx *sx, int cur, PartDef *d, const AstUnit *u) {
    fxw_init(sx); BindCx B; int rc = bd_open(&B, sx, u, FXW_D, NULL, LVL_PIECE, cur + 1, NULL);
    if (rc || bd_classes(&B, u->n, d)) rc = bd_report(sx, &B, NULL, rc ? NULL : "classes: ");          /* (the rule of the empty text of a list is not about the classes) */
    bd_shut(&B); return rc;
}
/* THE COUNTS OF EXTRACT AND DROP: count(in CLASS) compared with a number (= >= > <= <), = all, in {consecutive numbers}, joined with 'and' (two limits of a class add up) */
static int bd_counts(BindCx *B, AstNode *root, const PartDef *d, PartOp *op) {
    int nc = bd_conj(root, NULL, 0, 0); AstNode **cj = (AstNode **)ast_alloc(B->t, sizeof(AstNode *) * (size_t)nc); bd_conj(root, cj, 0, nc);
    for (int i = 0; i < nc; i++) {
        AstNode *c = cj[i], *l = c->kind == AK_BIN || (c->kind == AK_IN && !(c->fl & AF_IMPLIED)) ? c->kid : NULL, *r = l ? l->next : NULL;
        AstNode *a = l && l->kind == AK_CALL && bd_nkids(l) == 1 && l->kid->kind == AK_IN && (l->kid->fl & AF_IMPLIED) ? l->kid->kid : NULL;     /* count(in CLASS) */
        if (c->fl & AF_PAREN || !a || (l->fl & AF_PAREN) || bd_kw(B, bd_dup(B, l->s, (size_t)l->n)) != LXK_COUNT || (a->kind != AK_NAME && a->kind != AK_QNAME))
            return bd_syntax(B, c->pos);                                                          /* (count(in CLASS) compared with a number is the form of each part) */
        const char *nm = bd_text(B, a);
        int ci = -1; for (int k = 0; k < d->ncls; k++) if (name_eq(d->name[k], nm)) ci = k;
        if (ci < 0) return bd_fail(B, a->pos, "the class is not defined in 'classes(...)': %s", nm);
        int dup = -1; for (int k = 0; k < op->ncon; k++) if (op->cls[k] == ci) dup = k;
        long lo = 0, hi = -1; int all = 0;
        if (c->kind == AK_IN) {
            if (c->fl & AF_NOT) return bd_syntax(B, c->pos);
            BList *L = NULL;
            if (r->kind != AK_LIST || bd_codes(B, r, -1, &L) || !L->n || L->v[0] < 0) { B->bad = 0; return bd_fail(B, r->pos, "count(in CLASS) in: a list of numbers is expected: %s", nm); }
            if (L->v[L->n - 1] - L->v[0] + 1 != L->n) return bd_fail(B, r->pos, "count(in CLASS) in {...}: the numbers must be consecutive: %s", nm);
            lo = (long)L->v[0]; hi = (long)L->v[L->n - 1];
        } else {
            int o = c->op == AO_EQ ? 0 : c->op == AO_GE ? 1 : c->op == AO_LE ? 2 : c->op == AO_GT ? 3 : c->op == AO_LT ? 4 : -1;
            if (o < 0) return bd_syntax(B, (int)(c->s - B->t->src));
            long long v;
            if (o == 0 && r->kind == AK_NAME && bd_kw(B, bd_text(B, r)) == LXK_ALL) all = 1;
            else if (ast_const(r, &v) && v >= 0 && v <= INT_MAX) {
                switch (o) { case 0: lo = hi = (long)v; break; case 1: lo = (long)v; break; case 2: hi = (long)v; break; case 3: lo = (long)v + 1; break; default: if (v == 0) return bd_fail(B, r->pos, "count(in CLASS) < 0 can never hold: %s", nm); hi = (long)v - 1; break; }
            } else return bd_fail(B, r->pos, "count(in CLASS) is compared with a number: %s", nm);
        }
        if (dup >= 0) {
            if (all || op->all[dup]) return bd_fail(B, c->pos, "count(in CLASS) = all cannot be combined with another limit of the same class: %s", nm);
            if (lo > op->lo[dup]) op->lo[dup] = lo;
            if (hi >= 0 && (op->hi[dup] < 0 || hi < op->hi[dup])) op->hi[dup] = hi;
            if (op->hi[dup] >= 0 && op->lo[dup] > op->hi[dup]) return bd_fail(B, c->pos, "the limits of this class can never hold together: %s", nm);
            continue;
        }
        op->cls = (int *)xrealloc(op->cls, sizeof(int) * (size_t)(op->ncon + 1)); op->lo = (long *)xrealloc(op->lo, sizeof(long) * (size_t)(op->ncon + 1));
        op->hi = (long *)xrealloc(op->hi, sizeof(long) * (size_t)(op->ncon + 1)); op->all = (int *)xrealloc(op->all, sizeof(int) * (size_t)(op->ncon + 1));
        op->cls[op->ncon] = ci; op->lo[op->ncon] = lo; op->hi[op->ncon] = hi; op->all[op->ncon] = all; op->ncon++;
    }
    return 0;
}
static int bd_counts_line(MosaicCtx *sx, PartOp *op, const PartDef *d, const AstUnit *u) {
    fxw_init(sx); BindCx B; int rc = bd_open(&B, sx, u, FXW_D, NULL, LVL_PIECE, 0, NULL);
    if (!rc && u->n->xerr) rc = bd_syntax(&B, u->n->xpos);                      /* (extract(count(in V) == 1 && ...): the error of its text read alone) */
    if (rc || bd_counts(&B, u->n, d, op)) rc = bd_report(sx, &B, NULL, NULL);
    bd_shut(&B); return rc;
}
/* A NUMERIC ARGUMENT of a function: a number on the text of the element (len, bytes, count(...), numbers, + - * / %) */
static NumX *bd_numx(BindCx *B, AstNode *root) {
    const AstNode *op = NULL; for (const AstNode *x = root; !(x->fl & AF_PAREN) && ((x->kind == AK_BIN && (x->op < AO_ADD || x->op > AO_POW)) || ((x->kind == AK_IN || x->kind == AK_LIKE || x->kind == AK_MATCHES) && !(x->fl & AF_IMPLIED))); x = x->kid) op = x;
    if (op) { if (!bd_expr(B, op->kid)) bd_fail(B, (int)(op->s - B->t->src), "a number is needed here, not a condition"); return NULL; }
    if (bd_expr(B, root)) return NULL;
    if (root->bt == T_B) { bd_fail(B, root->pos, "a number is needed here, and this is a condition (true or false)"); return NULL; }
    if (root->bt != T_N) { bd_fail(B, root->pos, "a number is needed here"); return NULL; }
    if (root->bf & BF_CTX) { bd_fail(B, root->pos, "a number on the text of the element can use only its properties and predicates"); return NULL; }
    XN *n = bd_lower(B, root); if (!n) return NULL;
    NumX *x = (NumX *)xcalloc(1, sizeof *x); x->n = n; x->D = B->D;
    return x;
}
/* the numeric argument u of a function of the set cur (-1: none) or of a chain (head: the beginning of its messages, what: the section); NULL after the error */
static NumX *bd_numx_line(MosaicCtx *sx, const AstUnit *u, int cur, const char *head, const char *what) {
    fxw_init(sx); BindCx B;
    NumX *x = bd_open(&B, sx, u, FXW_D, NULL, LVL_OBJ, cur + 1, NULL) ? NULL : bd_numx(&B, u->n);
    if (!x) bd_report(sx, &B, head, what);
    bd_shut(&B); return x;
}
/* the numeric arguments of the function of a step (the calculations on the element: a calculation of numbers is a number since the header was read), compiled */
static int fx_args_compile(MosaicCtx *sx, const Step *s, int cur) {
    StepFns *x = (StepFns *)s->fns;
    if (!x->hasx || x->lxdone) return 0;
    for (int k = 0; k < LX_N; k++) if (x->lx[k].n && !(x->lxn[k] = bd_numx_line(sx, &x->lx[k], cur, NULL, ""))) return -2;
    x->lxdone = 1; return 0;
}
static int fx_where_compile_chain(MosaicCtx *sx, int cur) {
    for (const Step *s = STEPS[cur]; s; s = s->next) if (s->fns && fx_args_compile(sx, s, cur)) return -2;
    for (const Step *s = STEPS[cur]; s; s = s->next) if (s->fns && s->fns->nwu && !s->fns->wx && bd_where(sx, (StepFns *)s->fns, s->fns->wu, s->fns->nwu, 0, cur, NULL)) return -2;
    const StepFns *prev = NULL;                                                      /* substring followed by a step that is only a where: the where can choose the windows (mosaic_pushdown.h) */
    for (const Step *s = STEPS[cur]; s; s = s->next) {
        int only_where = s->fns && s->fns->wx && fns_only_where(s->fns) && !s->rl && !s->npops;
        if (prev && prev->hassub && only_where) ((StepFns *)prev)->wnext = s->fns;
        prev = s->fns;
    }
    return 0;
}
