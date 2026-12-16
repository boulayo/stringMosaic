/* count.c - how many candidates a sets file gives, before and after the conditions of the candidate, with the messages of the module filtered by the program.
 *   cc -I include src/stringmosaic.c examples/count.c -lm -lpthread -o count      (from the folder of the module)
 *   ./count my_sets.txt */
#include <stdio.h>
#include "stringmosaic/stringmosaic.h"

typedef struct { int errors, warnings; } Seen;
static void on_message(void *user, const MosaicMessage *msg) {      /* every message of the module comes here, one line at a time */
    Seen *seen = (Seen *)user;
    if (msg->first && msg->level == MOSAIC_LEVEL_ERROR) seen->errors++;
    if (msg->first && msg->level == MOSAIC_LEVEL_WARNING) seen->warnings++;
    if (msg->level > MOSAIC_LEVEL_WARNING) return;                   /* the notes and the reports are left out */
    fprintf(stderr, "%s\n", msg->text);
    if (msg->first && msg->code == MOSAIC_MSG_MEMORY_LIMIT) fprintf(stderr, "(this program has no option for a bigger budget: give it more free memory)\n");
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s SETS_FILE\n", argv[0]); return 2; }
    Seen seen = { 0, 0 };
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = argv[1]; o.message = on_message; o.message_user = &seen;
    MosaicCtx *m = mosaic_new(&o);
    if (!m) return 3;
    if (mosaic_build(m) || (mosaic_view(m)->streaming && mosaic_stream_prepare(m, 1)) || mosaic_compose_prepare(m)) {
        fprintf(stderr, "%d error(s)\n", seen.errors); mosaic_free(m); return 2;
    }
    MosaicCountOptions co; mosaic_count_options_init(&co);
    co.exact_limit = 1e9L;                                           /* compose and count exactly up to a billion candidates before the conditions, otherwise estimate */
    MosaicCountResult r; mosaic_count_after_filters(m, &co, &r);
    char num[96], rest[400]; mosaic_count_describe(&r, num, sizeof num, rest, sizeof rest);
    printf("before the conditions: %s%.0Lf\n", r.before_estimated ? "about " : "", r.before);
    printf("candidates: %s%s%s%s\n", num, *rest ? " (" : "", rest, *rest ? ")" : "");
    if (seen.warnings) printf("warnings: %d\n", seen.warnings);
    mosaic_free(m);
    return 0;
}
