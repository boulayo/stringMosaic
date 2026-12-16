/* all_strings.c - every candidate of a sets file into a text file, one per line, with all the cores of the machine.
 *   cc -I include src/stringmosaic.c examples/all_strings.c -lm -lpthread -o all_strings      (from the folder of the module)
 *   ./all_strings my_sets.txt out.txt [THREADS]       THREADS: 0 or none = all the CPUs; 1 = in the order of mosaic_compose_all
 * The lines are those of stringmosaic --list (mosaic_print_text: a candidate with a newline or a byte that is not UTF-8 stays on one line). */
#include <stdio.h>
#include <stdlib.h>
#include "stringmosaic/stringmosaic.h"

int main(int argc, char **argv) {
    if (argc != 3 && argc != 4) { fprintf(stderr, "usage: %s SETS_FILE OUT_FILE [THREADS]\n", argv[0]); return 2; }
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = argv[1];
    MosaicCtx *m = mosaic_new(&o);
    if (!m) return 3;
    if (mosaic_build(m) || (mosaic_view(m)->streaming && mosaic_stream_prepare(m, 1)) || mosaic_compose_prepare(m)) { mosaic_free(m); return 2; }
    FILE *out = fopen(argv[2], "wb");
    if (!out) { perror(argv[2]); mosaic_free(m); return 2; }
    long long n = mosaic_compose_to_file(m, argc == 4 ? atoi(argv[3]) : 0, out);   /* each thread writes whole blocks of lines, one fwrite per block */
    if (fclose(out) || n < 0) { fprintf(stderr, "%s: cannot write\n", argv[2]); mosaic_free(m); return 2; }
    fprintf(stderr, "%lld lines written to %s\n", n, argv[2]);
    mosaic_free(m);
    return 0;
}
