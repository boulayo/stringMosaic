/* alloc_check.c - the module asks for no memory for each element or candidate (built with the module inside and run by tests/t_api.py): the threads of a context share the list of its
 * blocks, so a function that asked for some at every word would make them wait for each other. Every file is walked with 1000 and with 4000 words: the requests must be almost as many. Usage: alloc_check FOLDER (a folder where it may write a file). Exit code 0 = everything as expected. */
#include <stdio.h>
#include <stdlib.h>
static long COUNT;
static void *count_malloc(size_t n) { COUNT++; return malloc(n); }
static void *count_calloc(size_t n, size_t z) { COUNT++; return calloc(n, z); }
static void *count_realloc(void *p, size_t n) { COUNT++; return realloc(p, n); }
#define malloc count_malloc
#define calloc count_calloc
#define realloc count_realloc
#include "../src/stringmosaic.c"

static const char *const STEPS_[] = {               /* the functions and the conditions of an element, once for each way of working */
    "uppercase", "lowercase only", "capitalize", "swapcase(1)", "reverse only", "trim", "double", "mirror", "repeat(2)", "rotate(1)", "left(2)", "right(-1) only", "left(len - 1) only", "pad(9, \"x\")",
    "interleave(1, \"x\")", "insert(1, {x, y})", "remove(1)", "remove(len / 3) only", "swap(1)", "swap(1, 2)", "change(1, {x, y})", "change(1, {\xC3\xA0, \xC3\xA8})", "leet", "replace({a => 4, e => 33})",
    "substring(2)", "substring(1, 3) where len <= 2 and like \"a%\"", "substring(1, 3) where count(in vowels) = 1", "sha256", "md5 only", "units(\"a\") drop(pos = 1)", "classes(V = in vowels) extract(in V) only",
    "drop(in vowels) only", "extract(count(in vowels) = 1)", "drop(count(in vowels) = len / 2) only", "where matches \"^[a-m]+$\"", "where matches \"^(\xC3\xA0|b)*c\"", "where count(in vowels) = 1", "where like \"%an%\" or len in {3, 5}",
    "where case when len > 5 then \"x\" else \"y\" end = \"x\"", NULL };
static const char *const FILES[] = {                /* whole files: %d is the number of words */
    "[n] {range(1, %d)}\n[a] {x, y}\n[k] cross(a, n) sep {\"\", \"-\"} where a = \"x\" or n > 5", "[n] {range(1, %d)}\n[a] {x, y}\n[k] cross(a, floating(n)) where count(in digits) = 2", "[n] {range(1, %d)}\n[k] pick 1 from n where len > 1 reverse only",
    "[n] {range(1, %d)}\n[a] {x, y}\n[c] cross(n, a) drop(in digits) only\n[k] cross(c, a)", "[n] {range(1, %d)}\n[k] distinct(n) union n", NULL };
static void quiet(void *u, const MosaicMessage *m) { if (m->level == MOSAIC_LEVEL_ERROR) { printf("%s: %s\n", (const char *)u, m->text); } }
static void nothing(void *u, const char *s, int len) { (void)s; (void)len; ++*(long *)u; }
static long requests(const char *text, long *cands) {
    MosaicOptions o; mosaic_options_init(&o); o.sets_text = text; o.message = quiet; o.message_user = (void *)text; *cands = 0;
    MosaicCtx *m = mosaic_new(&o); if (!m || mosaic_build(m) || mosaic_prepare(m, 1)) { mosaic_free(m); return -1; }
    COUNT = 0; MosaicComposer *k = mosaic_composer_new(m, nothing, NULL, cands, 0); mosaic_compose_all(k); mosaic_composer_free(k); mosaic_free(m); return COUNT;
}
int main(int argc, char **argv) {
    static char text[2][1024], words[1 << 16]; int bad = 0, n = 0; if (argc < 2) return 2;
    for (int way = 0; way < 2; way++) for (int i = 0; way ? FILES[i] != NULL : STEPS_[i] != NULL; i++, n++) {       /* 0: a step on a file read part after part; 1: the whole files */
        long r[2], c[2];
        for (int z = 0; z < 2; z++) {
            int nw = z ? 4000 : 1000; char path[512], *w = words; snprintf(path, sizeof path, "%s/w%d.txt", argv[1], nw);
            for (int k = 0; k < nw; k++) w += sprintf(w, "%c%c%c%c%s%c", 'a' + k % 7, 'a' + k / 7 % 13, 'a' + k / 91 % 26, 'a' + k * 7 % 11, k % 3 ? "e" : "an", '\n');
            if (way == 0) { FILE *f = fopen(path, "wb"); if (!f) return 2; fputs(words, f); fclose(f); }
            if (way) snprintf(text[z], sizeof text[z], FILES[i], nw); else snprintf(text[z], sizeof text[z], "[k] file(\"%s\") %s", path, STEPS_[i]);
            r[z] = requests(text[z], &c[z]);
        }
        if (r[0] < 0 || r[1] < 0 || r[1] - r[0] > 100) { bad = 1; printf("FAIL %s: %ld requests of memory with 1000 words (%ld candidates), %ld with 4000 (%ld candidates)\n", way ? FILES[i] : STEPS_[i], r[0], c[0], r[1], c[1]); }
    }
    if (!bad) printf("OK   the requests of memory do not grow with the words: %d files\n", n);
    return bad;
}
