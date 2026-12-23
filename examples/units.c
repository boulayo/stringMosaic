/* units.c - the work cut into units of work by the program itself: one machine (or one process) composes the units FIRST .. LAST - 1 of a sets file, the others the rest.
 *   cc -O2 -I include src/stringmosaic.c examples/units.c -lm -lpthread -o units      (from the folder of the module)
 *   ./units my_sets.txt                 the number of units and the two signatures of the file
 *   ./units my_sets.txt 0 10            the candidates of the units 0 .. 9, one per line
 * Every machine gives the same file and the same ram_budget: the module then takes the same choices and cuts the same units (the signatures are the same). */
#include <stdio.h>
#include <stdlib.h>
#include "stringmosaic.h"

static void on_candidate(void *user, const char *s, int len) { (void)user; mosaic_print_text(stdout, s, len); fputc('\n', stdout); }

int main(int argc, char **argv) {
    if (argc != 2 && argc != 4) { fprintf(stderr, "usage: %s SETS_FILE [FIRST LAST]\n", argv[0]); return 2; }
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = argv[1];
    o.ram_budget = (uint64_t)1 << 30;                                /* a fixed budget, not 80% of the free memory: the same plan on every machine */
    MosaicCtx *m = mosaic_new(&o);
    if (!m) return 3;
    if (mosaic_build(m) || mosaic_prepare(m, 1)) { mosaic_free(m); return 2; }
    const MosaicView *v = mosaic_view(m);
    if (argc == 2) {
        printf("units: %ld\nsignature: %016llx\ncontent signature: %016llx\n", v->nunits, (unsigned long long)mosaic_signature(m), (unsigned long long)mosaic_content_signature(m));
        mosaic_free(m); return 0;
    }
    long first = atol(argv[2]), last = atol(argv[3]);
    if (last > v->nunits) last = v->nunits;
    MosaicComposer *k = mosaic_composer_new(m, on_candidate, NULL, NULL, 0);
    for (long u = first; u < last; u++) mosaic_compose_unit(k, u);
    mosaic_composer_free(k);
    mosaic_free(m);
    return 0;
}
