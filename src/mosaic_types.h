/* mosaic_types.h - the internal data types of the module: sets, steps, composites, partitions. */
#ifndef MOSAIC_TYPES_H
#define MOSAIC_TYPES_H
#include <stdint.h>
#include <stddef.h>
#include <limits.h>

typedef struct { int n, maxk, mink, tmax; char **from, **to; int *flen, *tlen, *nxt, lead[256]; } ReplaceList;     /* the table of replace or leet; with a count (each occurrence replaced or not): maxk at most K occurrences replaced (0 = all, independent), mink at least; flen, tlen: the lengths of the two sides, tmax the longest right side (at least 1); lead[b] - 1: the last rule whose left side starts with the byte b, nxt[r] - 1 the one before it */
/* A UNIT of a text read once: its node in the tree of its line (mosaic_ast.h; the trees live until the context is freed) and the text src[a, e) that its messages show */
typedef struct AstUnit { struct AstTree *t; struct AstNode *n; int a, e; } AstUnit;
typedef struct { char **v; int n, line; char *name; AstUnit cond; } SepLine;   /* a 'sep' line under a cross or a pick, as written (sep_line): the separators v (a list, a text), or the set that gives them (name: a name, or the hidden set of a set of its own), and the condition after 'at' (cond.n NULL: none) */
typedef struct { int kind; AstUnit u; SepLine sep; } PkClause;                              /* a line under 'pick N from POOL': where / sep (mosaic_pickset.h) */
enum { PKC_WHERE, PKC_SEP };                                                                     /* the kind of a PkClause */
typedef struct { int set, line, repl; char *from; unsigned __int128 mask; PkClause *cl; int ncl, capl; } PkSet;   /* a set whose elements are the picks of a pool (mask: its sizes) */
typedef struct PartDef { int ncls; char **name; struct XN **cx; char *sep; int seplen; int ntok; char **tok; int *ix; } PartDef;   /* the classes: their names and their conditions on a piece (cx); units("-"): sep; the pieces of several characters that the classes name: tok (by their first byte in ix: px_index) */
enum { PK_CLASSES = 1, PK_UNITS, PK_COMBINE, PK_SEP, PK_EXTRACT, PK_DROP };      /* the first four are not functions: they are definitions (classes, units) or the source of a composite set (cross, sep) */
/* how far the elements of a set have been built (EXPDONE): not yet; done (or a streamed set: its sentinel); in progress (a cycle if met again); the elements as written, kept for a union read part after part */
enum { BUILD_TODO = 0, BUILD_DONE = 1, BUILD_IN_PROGRESS = 2, BUILD_RAW_PART = 3 };
/* the memory plan a saved state imposes (PLAN_FORCE): none; everything in RAM; the set PLAN_FORCE_SET generated on the fly */
enum { PLAN_FREE = 0, PLAN_ALL_RAM = 1, PLAN_LAZY_SET = 2 };
/* what a streamed source is made of (StreamSrc.gen): a file or a list of seeds; a composite rebuilt from its index; the substrings of a text; the picks of a pool */
enum { SRC_LINES = 0, SRC_COMPOSITE = 1, SRC_TEXT = 2, SRC_PICKS = 3 };
typedef struct { int kind, stage; AstUnit u; } PBr;                                              /* a partition of the header (classes, units, extract, drop): what is between its brackets */
typedef struct PartOp { int kind; const PartDef *def; int ncon; int *cls; long *lo, *hi; int *all; } PartOp;   /* hi < 0: open-ended; all: 'all' (all of them) */
typedef struct { int set; char *lit; char *tok; int lo, hi; int fl; char **inl; int ninl; char *txt; } CItem;                       /* set >= 0: a set (repeated from lo to hi times); lit: a fixed text; tok: the name as written, to be resolved at the end of the file; txt: a list in braces as written (its name in the messages) */
typedef struct { int nit; CItem *it; int nsep; char **sep; int lineno; int perm; int uni; int nodup;
                 int sepexact, tailexact, colsep; AstUnit *wu; int nwu, wfront; struct StepFns *wstep, *wcols, *wmix; char **atsep; int natsep, ncut; AstUnit *atu; void **atx; void *wn; int wline; SepLine *sl, *tl; int nsl, ntl, dir, dirln; char **tail; int ntail; } CombSpec;   /* the lines under the header: sepexact, tailexact = 'sep', 'tail' lines (exactly those separators and tails); colsep: 1 + the column of the word sep in its conditions, tail is the next one (0: they are not words there); wu/wstep = the 'where' lines, those on the concatenations in wstep (wfront: wu[0] is the where(...) right after the cross); atsep = the separators of the 'sep ... at' lines, atu/atx/atline = the condition of each one (an alternative layout); wn: the conjuncts of the where on n, the components present; sl = the 'sep' lines until the end of the file; tl, dir, dirln: the 'tail' and 'directions' lines (of the candidate only: lw_lower) */   /* inl/ninl: a set in braces (a single element = a fixed text, lit); fl: floating (it can be in any position); perm: written with permute */
typedef struct FiltPc { void *x; int nsets, *sets; int late, whole; int stage[2]; int fstage; } FiltPc;   /* a condition of the conditions of the candidate on pieces (a conjunct that names sets): x = the compiled condition (XN), sets = the sets it names (set indexes); whole: it reads the whole text too; stage/fstage/late: when the composer can check it (cm_prepare) */
/* the integer arguments of a function that can be written as a numeric expression on the element (StepFns.lx): rotate(K), repeat(min, max), substring / left / right (min, max), interleave(K, TEXT), pad(N, CHAR),
 * the counts of remove swap change insert leet swapcase replace (min, max) and the maxdistance of swap */
enum { LX_ROT, LX_REP0, LX_REP1, LX_SN0, LX_SN1, LX_IL, LX_PAD, LX_MIN, LX_MAX, LX_DIST, LX_N };
typedef struct StepFns {               /* ONE step of the functions of a set: every function written in the header (all of them live here, in the written order of the steps) */
    int only;                          /* 1 = only: the results of the function take the place of the strings (0: they are added) */
    int remove, swap, swapany;         /* remove(K): up to K characters removed; swap(K): up to K swaps of two adjacent characters (swapd: at a distance); swap any: of any two */
    int change; char *chset;           /* change(K, {..}): up to K characters replaced by one of chset (whole UTF-8 characters, no duplicates) */
    MosaicRenderStep one;              /* a function that gives one string (mosaic_onefn.h; op 0: none), its number and its text (rotate, pad, interleave; the digest of a hash) */
    int casek;                         /* case(K): K (INT_MAX = all the combinations), 0 = off */
    int hassub, sany; long sn0, sn1;   /* substring (sany: any position) / left / right (subend): the length of the substrings (range); LONG_MAX = open-ended */
    const struct PartDef *part_def;         /* the classes / units of the set (set when they are read): substring then works on the PIECES (strings of the classes, parts between separators), not on the characters */
    int swapd;                         /* swap(min, max, d): the maximum distance d (0 = that of swap/swapany) */
    int mincnt;                        /* remove / swap / change / insert / leet / swapcase (min, max): the minimum modifications (0 = from zero: the original is among the results) */
    int chK, chdone; char *chref;      /* change(K, NAME) / insert(K, NAME): the name of the set with the characters, resolved before the expansion (chdone = done) */
    int chins;                         /* 1 = chref/chK belong to an insert(K, NAME) and not to a change */
    int rotall;                        /* rotate(all): all the rotations */
    long rep0, rep1;                   /* repeat(n) / repeat(A..B): the string repeated from rep0 to rep1 times (0 = off) */
    int insK; char *insset;            /* insert(K, {..}): up to K characters of insset (concatenated, UTF-8) inserted in any position */
    AstUnit lx[LX_N]; struct NumX *lxn[LX_N]; int hasx, lxdone;   /* lx[k]: an argument that is a calculation (n NULL: the number in the field of the function; the field then holds a placeholder that only says the function is there); lxn[k]: its compiled form; hasx: an argument is computed for each element (a calculation that does not depend on the element is folded into the field when the sets are read). fx_resolve gives the numbers for one element */
    long cmx;                          /* the maximum count of replace(...) for one element (set by fx_resolve) */
    int subend;                        /* left(...) = 1, right(...) = -1 (substring with sany = 0): the end of the string the substrings start from */
    AstUnit *wu; int nwu; void *wx; int widx;   /* where(COND) and the where lines: the conditions (all must hold) and their compiled conjunction; widx: it uses idx (only as the first step: applied to the elements as they are listed) */
    const struct StepFns *wnext;         /* substring(...): the where(...) of the step right after it, used to produce only the windows that can pass (mosaic_pushdown.h) */
} StepFns;
typedef struct Step { const struct StepFns *fns; const ReplaceList *rl; const PartOp *const *pops; int npops; const struct Step *next; } Step;   /* a step: its function (fns; rl: the table of a replace with a count, or of leet) and its extract/drop operations, in the written order */
typedef struct { int *t; int cap; } SetIdx;

typedef struct { unsigned gen, hash; int idx; } ExpSlot;       /* a slot of the variants hash: valid if gen matches the context; the hash of the string is kept so that growing the table never touches the strings */
typedef struct {
    char **v; int n, cap;              /* variants and their number / capacity (grows by itself: no cap) */
    ExpSlot *hs; unsigned hsize, hmask, gen;/* open-addressing hash: hs[slot].idx = index, valid if hs[slot].gen == gen (the table doubles when it is half full) */
    char *arena; size_t acap, alen;    /* arena (per-line mode); NULL = xstrdup mode. When it is full another one is opened (the pointers already handed out stay valid) */
    char *arena0; size_t acap0;        /* the first arena, the one that is reused at every exp_reset */
    char **xa; int nxa, cxa;           /* additional arenas, freed by the next reset */
    void *tmp;                         /* work context for the functions that replace the variants (partitions), created on demand */
    void *post;                        /* the stream of a union: the context of the pieces of a part, before the functions of the union (created on demand) */
    unsigned char *pm; int tn0, track; /* 3.0 (only): pm[i] = 1 if the original i (i < tn0) was produced by the function of the step */
    char *wb; size_t wbc;              /* work buffer of the pipeline (kept between calls: no malloc per streamed line) */
    int *ib; size_t ibn;               /* work buffer of integers (the character bounds of an element): the same, for the functions that work on characters */
    unsigned char *kb; size_t kbn;     /* work buffer of the flags of the variants (which ones stay after only / where): kept between the steps and the lines */
    uint64_t bytes, blimit; int ovf;   /* (approximate) memory of the variants in xstrdup mode and its cap (0 = none); ovf = 1 if the cap was exceeded (exp_add returns -1) */
    char *pq[16]; size_t pqc[16]; unsigned pqh[16]; int pqi, pqn;   /* exp_add_pf: the strings waiting to enter (a ring), with their hash: their slot of the table is prefetched meanwhile */
    int trace; char **tr_in; unsigned char *tr_k; int tr_cap;   /* trace (MosaicOptions.trace): for the variant i produced by a hash function, tr_in[i] = the string hashed, tr_k[i] = the hash (NULL/0 otherwise) */
} ExpCtx;
typedef struct { const char *p; int l; } U8Unit;
typedef struct { int n; int *bs, *be, *rr; uint64_t *mem; } PUnits;                    /* mem[k]: the classes of the piece k as a bitmask; rr[k]: how many IDENTICAL pieces (same text, same classes) follow k without interruptions */
typedef struct { ExpCtx *t; const char *s; const PUnits *u; const PartDef *d; uint64_t named; int nc, *klo, *khi, *cnt, *suf; char *out; int nfull, n1; const int *s3; unsigned long long steps; int kind; } PDfs;     /* named: the classes of the operation; the pieces in none of them are always skipped (extract) or always kept (drop) */
typedef struct { ExpCtx *c; const Step *p; char *const *seeds; int nseeds; struct MosaicCtx *sx; } PePipeArgs;
typedef struct { const CombSpec *cs; long nsh; int mp; unsigned __int128 *lay; uint64_t *narr, *cum; } CombIx;   /* a cross: its shapes (nsh), the layouts of its 'sep ... at' lines for each number of pieces up to mp (64 each), the arrangements of its separators (narr), the elements before each shape (cum) */
typedef struct { const CombIx *ix; const CombSpec *cs; int npc, nf, sidx; int *cp, *bs, *ps; const char **bl, **pl; unsigned char *bfl, *used; long double pe; uint64_t amask; const char *asep, *tail; } CombGen;   /* a shape (cp: the copies of each component; bs, bl, bfl: its pieces in the written order, nf floating; pe: the concatenations of a template) and one of its templates (ps, pl: the pieces in their order; the separators; the tail) */
typedef struct { char *buf; size_t cap; int *idx; int icap; void *tc; CombGen g; long sh; uint64_t k0, k1; const char **cv; } LzCtx;   /* g: the shape sh and the template of the elements k0 .. k1 - 1 of the composite generated on the fly; cv: the pieces of its columns */
/* text(...): the source of the substrings of a text (mosaic_text.h) */
typedef struct { char **path; int npath; int maxc, minc, words, maxwords; unsigned views; int lineno; } TxSpec;
typedef struct TxIdx TxIdx;
/* One SOURCE of the streamed set (a set that is not kept in memory). A union read part after part has several (files, texts, parts in memory); every source has its own cut into units.
 *   gen 0, mem 0 : a file                                   gen 0, mem 1 : a list of seeds (a set generated on the fly, or the elements of an ordinary member of the group)
 *   gen 1        : a composite rebuilt from its index       gen 2        : the substrings of a text      gen 3 : the picks of a pool */
typedef struct GOcc { int set, nstage, sset[8]; const struct StepFns *swhere[8]; } GOcc;   /* a part of a union read part after part, and the unions above it (innermost first) */
typedef struct StreamSrc {
    int set;                           /* the set whose header functions apply to the pieces of this source */
    int gen, mem;
    char *path;                        /* gen 0, mem 0 */
    TxIdx *txi; int tx_dups;                 /* gen 2: the index (owned by the set, not by the source) and whether it is positional (the repeated substrings too) */
    int nstage, sset[8]; const struct StepFns *swhere[8];   /* a part of a union: the unions above it (innermost first), each one its 'where' and then its functions */
    char **seeds; long long nseeds; int owned, ord;   /* mem 1, gen 0: the seeds; owned = the list belongs to the source (it is freed with the context); ord = the elements of an ordinary member (already expanded) */
    long long size, lines, chunk; long nch, unit0; long double varmean; double vrel; int nonascii; int xform; int vest;
} StreamSrc;
typedef struct { int kind, set; struct AstTree *t; } RdLine;   /* a line of the file read once: what it is (0 the header of a set; a clause, LXK_WHERE, LXK_SEP, LXK_TAIL; a render, LXK_RENDERS), its set (-1: a section; -2: the renders of the program) and its tree */

/* the generators of elements of the header:  range 1950..2025 [step 5] [pad 4]   range a..z   dates 1980-01-01..1999-12-31 format {"DDMMYYYY", "DD/MM/YY"} */
typedef struct {
    int kind;                         /* 1 = numbers, 2 = characters, 3 = dates */
    long lo, hi, step; int pad;       /* numbers: from lo to hi in steps of step, with leading zeros up to pad digits; dates: days since the epoch */
    uint32_t c0, c1;                  /* characters: from c0 to c1 (code points) */
    char **fmt; int nfmt;             /* dates: the formats (YYYY YY MM M DD D and literal text) */
} HcGen;

#endif
