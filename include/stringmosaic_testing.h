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
} MosaicTestOptions;
void mosaic_set_test_options(MosaicCtx *c, const MosaicTestOptions *t);   /* before mosaic_build */

enum { MOSAIC_C_LATEPIECES = 2 };       /* mosaic_composer_new: the conditions of the candidate on pieces only on the finished candidates (to measure what the early check saves) */

#ifdef __cplusplus
}
#endif
#endif
