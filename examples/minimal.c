/* minimal.c - the shortest complete use of StringMosaic: reads a sets file and prints every candidate, one per line.
 *   cc -I include src/stringmosaic.c examples/minimal.c -lm -lpthread -o minimal      (from the folder of the module)
 *   ./minimal my_sets.txt */
#include <stdio.h>
#include "stringmosaic/stringmosaic.h"

static void on_candidate(void *user, const char *s, int len) { (void)user; fwrite(s, 1, (size_t)len, stdout); fputc('\n', stdout); }

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s SETS_FILE\n", argv[0]); return 2; }
    MosaicOptions o; mosaic_options_init(&o);                 /* 1. the options: always from mosaic_options_init */
    o.sets_path = argv[1];
    MosaicCtx *m = mosaic_new(&o);                            /* 2. the context */
    if (!m) return 3;
    if (mosaic_build(m)                                       /* 3. read, check, plan the memory, expand (a message is already on stderr) */
        || (mosaic_view(m)->streaming && mosaic_stream_prepare(m, 1))   /*    a set that is not in memory: cut it into units */
        || mosaic_compose_prepare(m)) { mosaic_free(m); return 2; }     /* 4. the plan of the assembly */
    MosaicComposer *k = mosaic_composer_new(m, on_candidate, NULL, NULL, 0);   /* 5. a composer (one per thread) */
    mosaic_compose_all(k);                                    /* 6. every candidate, in order */
    mosaic_composer_free(k);
    mosaic_free(m);                                           /* 7. free */
    return 0;
}
