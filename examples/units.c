/* units.c - the work cut into units of work by the program itself: one machine (or one process) composes the units FIRST .. LAST - 1 of a sets file, the others the rest.
 *   cc -I include src/stringmosaic.c examples/units.c -lm -lpthread -o units      (from the folder of the module)
 *   ./units my_sets.txt                 the number of units and the two signatures of the file
 *   ./units my_sets.txt 0 10            the candidates of the units 0 .. 9, one per line
 * Every machine gives the same file and the same ram_budget: the module then takes the same choices and cuts the same units (the signatures are the same). */
#include <stdio.h>
#include <stdlib.h>
#include "stringmosaic/stringmosaic.h"

static void on_candidate(void *user, const char *s, int len) { (void)user; mosaic_print_text(stdout, s, len); fputc('\n', stdout); }
typedef struct { MosaicComposer *k; int own; } Feed;
static void on_piece(void *user, const char *piece) { Feed *f = (Feed *)user; mosaic_compose_piece(f->k, piece, f->own); }   /* a piece of the streamed set */

int main(int argc, char **argv) {
    if (argc != 2 && argc != 4) { fprintf(stderr, "usage: %s SETS_FILE [FIRST LAST]\n", argv[0]); return 2; }
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = argv[1];
    o.ram_budget = (uint64_t)1 << 30;                                /* a fixed budget, not 80% of the free memory: the same plan on every machine */
    MosaicCtx *m = mosaic_new(&o);
    if (!m) return 3;
    if (mosaic_build(m) || (mosaic_view(m)->streaming && mosaic_stream_prepare(m, 1)) || mosaic_compose_prepare(m)) { mosaic_free(m); return 2; }
    const MosaicView *v = mosaic_view(m);
    if (argc == 2) {
        printf("units: %ld\nsignature: %016llx\ncontent signature: %016llx\n", v->nunits, (unsigned long long)mosaic_signature(m), (unsigned long long)mosaic_content_signature(m));
        mosaic_free(m); return 0;
    }
    long first = atol(argv[2]), last = atol(argv[3]);
    if (last > v->nunits) last = v->nunits;
    MosaicComposer *k = mosaic_composer_new(m, on_candidate, NULL, NULL, 0);
    MosaicStream *st = v->streaming ? mosaic_stream_open(m, 1) : NULL;   /* the cursor of this thread on the streamed set */
    for (long u = first; u < last; u++) {
        if (!v->streaming) mosaic_compose_unit(k, u);               /* the sets in memory: a unit is a direction, a separator and a prefix */
        else if (u < v->stream_nch) { Feed f = { k, mosaic_stream_owner(m, u) }; mosaic_stream_run(st, u, on_piece, &f); }   /* a chunk of the streamed set */
        else mosaic_compose_skip(k);                                 /* the last unit, when the streamed set is optional: the candidates without it */
    }
    mosaic_stream_close(st);
    mosaic_composer_free(k);
    mosaic_free(m);
    return 0;
}
