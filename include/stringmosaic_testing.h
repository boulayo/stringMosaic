/* stringmosaic_testing.h - the knobs of the tests and of the measures: NOT part of the stable interface (they can change at any version).
 * A program includes it only to drive the module in its own tests (from its options or its environment). */
#ifndef STRINGMOSAIC_TESTING_H
#define STRINGMOSAIC_TESTING_H
#include "stringmosaic.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct MosaicTestOptions {
    int         text_index_mode;  /* 1 = sorted index of the substrings of text(...), 2 = positional mode (0 = depends on the memory) */
    long long   pick_budget;      /* nodes the exact count of a pick may explore before falling back on the estimate (0 = default) */
    double      pick_unit_size;   /* size of a unit of work of a pick, in weighted leaves (0 = default) */
    int         pick_stats;       /* 1 = report the plans and the estimates of the picks as messages */
    int         pick_strict;      /* 1 = an uncertain value at a leaf of a pick is an error (a bug of the pruning) */
    int         pick_no_prune;    /* 1 = no pruning in the inner nodes of a pick */
    int         pick_no_absorb;   /* 1 = no absorption of the admitted sets */
    uint64_t    pick_seed;        /* another seed for the estimates of the picks (0 = the fixed one): to measure how often their error holds */
    const char *dump_corpus;      /* a folder (NULL: none): every sets text the context reads is copied into it, with the data files it names (mosaic_pdump.h, tests/collect_corpus.py) */
} MosaicTestOptions;
void mosaic_set_test_options(MosaicCtx *c, const MosaicTestOptions *t);   /* before mosaic_build */
/* mosaic_parse_dump and mosaic_parse_ast are only in a module compiled with MOSAIC_TESTING (the tool stringmosaic; the library is built without them).
 * The tests of the readers (mosaic_pdump.h): builds the context like mosaic_build and prints to out, deterministically, what the readers built from the sets file (the sets, their
 * steps, the compiled conditions, the composites, the pools and the picks, the sections), once right after the reading and once after the build, then "result: ok|error".
 * 0 = ok, 2 = error (the messages went where the options say). */
int mosaic_parse_dump(MosaicCtx *c, FILE *out);
/* The tests of the syntax tree (mosaic_ast.h): every line of in is  START TEXT  (START: expr, header, pick_where, sep, chain); for each one the tree (an S-expression),
 * its canonical text and whether that text reads again as the same tree, or the error with its line and column (the messages go where the options say). 0 = every round trip
 * gave the same tree, 1 = one did not. */
int mosaic_parse_ast(MosaicCtx *c, FILE *in, FILE *out);

enum { MOSAIC_C_LATEPIECES = 2 };       /* mosaic_composer_new: the conditions of the candidate on pieces only on the finished candidates (to measure what the early check saves) */

#ifdef __cplusplus
}
#endif
#endif
