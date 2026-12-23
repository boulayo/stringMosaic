/* mosaic_picktypes.h - types and constants of the picks (mosaic_pickengine.h): the readers and the binder need them too. */
#ifndef MOSAIC_PICKTYPES_H
#define MOSAIC_PICKTYPES_H
#include <ctype.h>
#include <stdarg.h>
#include <limits.h>
#define PE_MAXT   65536      /* (distinct) object types in a pool (multiple of 64): the real cap, because the types allowed in a position are 16-bit indexes (uint16_t) */
#define PE_MAXA   16         /* attributes (including the columns of a cross) */
#define PE_MAXV   256        /* values per attribute */
#define PE_MAXM   127        /* objects picked at most: the sizes of a pick and the cut masks are unsigned __int128 (bits 1..127); at 127 objects the number of arrangements is out of any practical reach anyway */
#define PE_MAXPOOLS 8
#define PE_MAXPICKS 16
#define PE_MAXREQ 12         /* the items of disjoint(...), one for each condition */
#define PE_MAXLINES 64
#define PE_MAXAGG 64         /* functions per plan */
#define PE_NAMEMAX 1024      /* a name in a condition (a column, a set, a label, an object): up to 1023 characters, as every name of the file */
#define PE_NEG    (-1000000000000000LL)
#define PE_POS    ( 1000000000000000LL)
typedef struct { uint64_t w[PE_MAXT / 64]; } TSet;
static inline int ts_has(const TSet *s, int t) { return (int)((s->w[t >> 6] >> (t & 63)) & 1u); }
static inline void ts_add(TSet *s, int t) { s->w[t >> 6] |= 1ull << (t & 63); }
#define PE_UNNAMED "_column"                       /* the name (and the position) of a column written in parentheses that cites no declared set, or several: it cannot be named in a condition */
typedef struct { char name[PE_NAMEMAX]; int nv; char *val[PE_MAXV]; } PeAttr;              /* attribute: ordered list of values (the order matters: comparisons, scales, sorting) */
typedef struct {
    const char *why;                                       /* a cross without columns: why (NULL otherwise) */
    char name[32], label[96]; int na, nt, pset, built, strmode;
      /* strmode: fictitious 'pool' to evaluate conditions on the text of an element (no objects) */
    PeAttr at[PE_MAXA];
    int16_t av[PE_MAXT][PE_MAXA];                                                          /* av[type][attribute] = index of the value (-1: the object does not have that attribute) */
    char *tpl;                                                                             /* the template of the names of the items of a cross ({attribute}{attribute}) */
    PkHash ix;                                                                             /* name -> item (pe_item_find) */
    char *name0[PE_MAXT];                                                                  /* the name of every item (owned by the pool) */
    int ntog, captog; char **tog; int next; struct { char *name; int mul; } ext[PE_MAXT];           /* the excluded names, and the items written one by one until the pool is built (mul: how many times = its copies) */
    int hasmul; long capacity; unsigned char emul[PE_MAXT];                                 /* an item written more than once is several copies: emul[t] = how many times type t can come out (at most 127); capacity = items that can come out in all */
    TSet all;                                                                              /* the live types (the excluded ones and those removed by a where are not in it) */
    int fin, nalive;                                                                       /* fin: spellings already computed */
} PePool;
typedef struct { int pos, rpos, n, seg, spos, nseg, sn; } SlotCtx;                  /* pos 1..n; rpos = n-pos+1; seg 1..nseg; spos within the segment; sn = objects of the segment */
enum { CV_POS, CV_RPOS, CV_N, CV_SEG, CV_SPOS, CV_NSEG, CV_SN, CV_IDX };
enum { T_B, T_N, T_S, T_P };                                       /* bool, number, text (a column), pair variable */
enum { X_NUM, X_ATTR, X_CTX, X_SET, X_ADD, X_SUB, X_MUL, X_DIV, X_MOD, X_NEG, X_CMP, X_INL, X_AND, X_OR, X_NOT, X_IF, X_AGG, X_AT, X_PV, X_KEY, X_SPROP, X_SPRED, X_STRIN, X_TCOUNT, X_SCMP,
       X_POW, X_ABS, X_SQRT };
enum { SP_LEN, SP_BYTES };
#define SP_NUMV 50                                                     /* internal: the number a text writes, compared (LLONG_MIN: none, equal to nothing) */
#define SP_NUM0 51                                                     /* internal: the number a text writes, in a calculation (0: none) */
#define PE_COLW 1000                                                   /* who >= PE_COLW: the column (component) who - PE_COLW of a cross, under its 'where' */                                  /* the numeric properties of the text: len and bytes (the others, vowels, digits..., are sets: count(in vowels)) */
enum { SQ_LIKE, SQ_MATCHES };
enum { OP_GE, OP_GT, OP_LE, OP_LT, OP_EQ, OP_NE };
enum { AG_COUNT, AG_SUM, AG_MAX, AG_MIN, AG_GROUPS, AG_VALUES, AG_RUN, AG_DISJOINT, AG_PAIR, AG_PATTERN };
#define SC_MAXIT 8                                                               /* elements of a pattern */
enum { LVL_PICK, LVL_OBJ, LVL_PAIR, LVL_GAP, LVL_PIECE };                    /* what a condition looks at: the whole pick, one object (or a text), a pair, the joint of 'sep ... at', a piece of a text */
typedef struct { long long lo, hi; } Iv;
struct XN;
typedef struct PeAgg {
    int kind; struct XN *val, *flt, *pp;                            /* val: value expression, flt: filter (count counts only the objects that satisfy it), pp: predicate (of the object, or of the pair for count_pairs) */
    int size, circ, rel;                                           /* size of the groups / length of the scale / the pairs: 0 side by side, 1 every pair (a before b) */
    int nreq; struct XN *req[PE_MAXREQ];
    int id, nd;                                                    /* id in the plan; number of values of the domain (groups, values, scale) */
    int16_t *dixT;                                                 /* the domain index of each object type (-1 none): one table per function, shared by its copies in the plans */
    /* ---- tables and bounds, per plan (filled in pe_agg_statics) ---- */
    long long *tv; unsigned char *tf; unsigned char *pt;           /* [position*nt + type]: value and "this object counts"; pt[typeA*nt + typeB]: the pair satisfies the predicate (only if it does not depend on the position) */
    long long Slo[PE_MAXM + 2], Shi[PE_MAXM + 2];                  /* sum of the contributions from positions d onwards: minimum and maximum */
    int Clo[PE_MAXM + 2], Chi[PE_MAXM + 2];                        /* how many objects are "counted" from positions d onwards: minimum and maximum */
    long long Vlo[PE_MAXM + 2], Vhi[PE_MAXM + 2];                  /* max/min: minimum and maximum value among the objects that could be counted from positions d onwards */
    unsigned char *availd;                                         /* [d * PE_MAXV + v]: the domain value v can still appear from positions d onwards (per plan) */
    uint64_t *reach[PE_MAXM + 1]; long long rbase; int rw;          /* sum: for each depth, which overall values can still be obtained with the remaining positions (bitset from rbase); NULL if the interval is too wide */
    int nit, slo[SC_MAXIT], shi[SC_MAXIT]; struct XN *sc[SC_MAXIT];  /* pattern(...): elements (condition on the object, minimum and maximum repetitions) */
    int ndfa, nsym, sstart; int *strans; unsigned char *sacc, *sokd;    /* pattern: deterministic automaton (state after each object, transitions per symbol, accepting states, "can still be completed" per depth and state) */
    int chain, cstrict, casc, cperc; long long *ckey;               /* ascending/descending without 'where': the rule is a monotone chain (used by the look-ahead pruning, see pe_chain_ok) */
    long long satmass; int objonly, anypair;                      /* physical objects that count in total (only if the contribution does not depend on the position); whether a pair can ever satisfy the predicate */
} PeAgg;
typedef struct XN {
    int kind, type, attr, who, op, lvl;
    long long num; TSet *set; struct XN *a, *b, *c; long long *list; int nlist; PeAgg *agg; long long *key;    /* set: the types of an X_SET (8 KB, shared by the clones of the node); key: table per type (X_KEY) */
    void *rx, *tsx; char *str; char **slist; int nslist; int sref; const void *pd; int *ix;     /* sref: X_STRIN of a declared set (index + 1), filled when the set of the condition is built (fx_srefs); pd: the classes of X_TCOUNT */
    uint64_t asc[2];                                                     /* X_SPRED: the string; X_STRIN: its elements of one character as their codes in list (sorted) and the ASCII ones also as the bits asc,
                                                                            the others in slist (sorted); X_TCOUNT: the condition on a piece (tsx, an XN), the pieces (slist, longest first, by their first byte in ix: px_index) with list[i] = 1 if piece i counts */
} XN;
typedef struct { const PePool *D; int cur, A, B; const SlotCtx *cc, *ca, *cb; const char *str; const char *const *cols; } XEnv;   /* cols: the pieces, when known: of the columns of a cross (PE_COLW + k), or of a text whose piece is the object */     /* str: the text of the current object when it is not an object of the pool (elements of a set, a piece of a text) */
typedef struct NumX { XN *n; const PePool *D; } NumX;      /* a numeric expression on the text of an element, compiled by the reader of the conditions: n is computed for each element (D: the pool of the conditions on texts) */
typedef struct {
    char name[32], label[96]; int pool; unsigned __int128 mmask; int repl, seen;      /* label: the set as written (the messages); mmask: bit m = "m objects are picked"; repl: with replacement */
    char **ssimple; int nsimple; char **sat; int nat;               /* the simple separators and those of 'sep ... at' (nat = 0: the joints of the segments use the simple ones) */
    int nrule, ncut; XN *rule[PE_MAXLINES], *cut[PE_MAXLINES];       /* the where lines and the conditions of the 'sep ... at' lines */
    int tset;                                                         /* the set whose conditions on the whole string (pk_text_ok) every string of this pick must pass; -1 none */
    int whole;                                                        /* a rule also reads the whole string (count(...) = 1 or len > 3): decided at the leaf, on every string (pe_leaf_emit) */
} PePick;
typedef struct {
    int ext, m; unsigned __int128 mask; int nseg, ecop, dead; const unsigned char *emul;        /* mask: bit g = category separator after object g (1..m-1); ecop: how many times the same object type can come out */
    const PePool *D; SlotCtx sc[PE_MAXM];
    int nallow[PE_MAXM]; uint16_t *allow[PE_MAXM];              /* types allowed in each position (from conditions such as count(...) == 0 at the top level of the rules) */
    int ncon; XN *con[PE_MAXLINES];
    int nagg; PeAgg *agg[PE_MAXAGG];
    int uses_simple, uses_at; long double combos;                /* which separators the layout uses; combinations of separators for each leaf */
    long double est;                                                 /* candidates (bare, without tails) of this plan: used to size the work units */
    int est_kind; double relerr;                                       /* how 'est' was found: 0 exact, 1 estimated, 2 estimated but unreliable; relerr = the relative standard error of the estimate */
    int est_bad;                                                     /* 1 = 'est' comes from too few valid random probes: it can be wrong by orders of magnitude (even 0) */
    long maxlen;                                                     /* maximum length of a bare candidate of this plan: used to size the buffers, no cap */
    int njc; const PeAgg *jag[PE_MAXLINES]; unsigned __int128 jal[PE_MAXLINES]; int *jrank, jstrict; int *jsuf[PE_MAXLINES];   /* jrank: with a global ordering, the rank of each type (the next object has a rank >= the last one); jsuf[j][r]: copies of objects counted by j with rank >= r */                  /* joint look-ahead: count(...) conditions on disjoint sets of objects, with the values they allow (bit v = v objects): the objects still needed cannot exceed the free places */
    int nchain; struct PeChain { long long *key; int strict, asc, perc; long long *ks[PE_MAXM]; int nks[PE_MAXM]; } *chain;   /* monotone chains required by the rules (feasibility look-ahead) */
} PePlan;
static inline int pe_ecop(const PePlan *P, int t) { return P->emul ? (int)P->emul[t] : P->ecop; }       /* how many times type t can come out in this plan */
typedef struct { int plan; int dp; uint16_t pre[8]; } PeUnit;
typedef struct {
    const PePlan *P; int d;
    int seq[PE_MAXM]; unsigned char used[PE_MAXT];                              /* used: how many times each type has come out (at most 127, the copies of an object) */
    long long gv[PE_MAXAGG][PE_MAXM]; unsigned char gf[PE_MAXAGG][PE_MAXM];     /* for each function and position: value and "this object counts" (see pe_place) */
    long long gacc[PE_MAXAGG][PE_MAXM + 1];                                     /* gacc[g][i]: current total of the first i objects (count, sum, groups, maximum...: depends on the function type), written by pe_place */
    unsigned char ord[PE_MAXM + 1][PE_MAXLINES], ordn[PE_MAXM + 1];         /* the order in which the rules are tried at every depth (pe_eval_plan), and for how many rules it was set up */
    const char *text; int sure;                            /* the whole string, when it is known (pe_leaf_emit), and whether the rules were already true above the leaf */
    struct MosaicCtx *sx;                                  /* the context (the leaf callbacks get it from here) */
} PeSt;
enum { V_F = 0, V_T = 1, V_U = 2 };
typedef struct { uint64_t w[4]; } ScSet;
typedef int (*PeLeaf)(PeSt *S, void *u);                                          /* returns 1 to stop the exploration */
typedef struct { PeUnit *v; long n, cap; int plan, dp; long cap_total; int over; } PePre;     /* the prefixes of depth dp of a plan (at most cap_total: beyond that, over) */


#endif
