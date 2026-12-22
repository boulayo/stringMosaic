/* stringmosaic_cli.c - the command-line tool of StringMosaic: reads a sets file and prints its candidates, their number or its sets.
 * It uses only the public interface (stringmosaic.h; stringmosaic_testing.h for the options of the tests), so it is also the complete example of how a
 * program uses the library.
 *
 *   stringmosaic [OPTIONS] SETS_FILE: the options are in the table OPTS below, which --help and --help-tests print; tests/parse_diff.py compares two builds with
 *   --parse-dump, tests/t_ast.py runs --parse-ast (they need the module compiled with MOSAIC_TESTING, as the Makefile and CMake build the tool).
 * Exit code: 0 = ok, 2 = error in the options, in the sets file or in writing the candidates (the message is on stderr), 3 = out of memory or (--twice, --contexts)
 * different results. */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "stringmosaic.h"
#include "stringmosaic_testing.h"
#ifdef _WIN32
#include <windows.h>
#define flockfile _lock_file
#define funlockfile _unlock_file
typedef HANDLE Thread;
typedef struct { void *(*fn)(void *); void *arg; } ThreadStart;
static DWORD WINAPI thread_tramp(LPVOID p) { ThreadStart *s = (ThreadStart *)p; s->fn(s->arg); free(s); return 0; }
static int thread_start(Thread *t, void *(*fn)(void *), void *arg, size_t stack) {
    ThreadStart *s = (ThreadStart *)malloc(sizeof *s); if (!s) return -1; s->fn = fn; s->arg = arg;
    *t = CreateThread(NULL, stack, thread_tramp, s, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL); if (!*t) { free(s); return -1; } return 0;
}
static void thread_join(Thread t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }
/* argv arrives in the ANSI code page: the arguments are read again in UTF-16 and converted to UTF-8, the encoding the module expects for the paths
 * (CommandLineToArgvW is in shell32: link with -lshell32 if the compiler does not do it by default). The console shows UTF-8 too, so that A♥ is printed as written (the previous code page comes back at exit) */
static UINT old_cp; static void restore_cp(void) { SetConsoleOutputCP(old_cp); }
static void win_utf8_args(int *argc, char ***argv) {
    int wc = 0; LPWSTR *wa = CommandLineToArgvW(GetCommandLineW(), &wc);
    if (wa && wc > 0) {
        char **na = (char **)calloc((size_t)wc + 1, sizeof(char *)); int ok = na != NULL;
        for (int i = 0; i < wc && ok; i++) {
            int n = WideCharToMultiByte(CP_UTF8, 0, wa[i], -1, NULL, 0, NULL, NULL);
            na[i] = n > 0 ? (char *)malloc((size_t)n) : NULL;
            if (!na[i]) ok = 0; else WideCharToMultiByte(CP_UTF8, 0, wa[i], -1, na[i], n, NULL, NULL);
        }
        if (ok) { *argc = wc; *argv = na; }
    }
    if (wa) LocalFree(wa);
    DWORD m; if ((GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &m) || GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE), &m)) && (old_cp = GetConsoleOutputCP()) != CP_UTF8) { SetConsoleOutputCP(CP_UTF8); atexit(restore_cp); }
}
static FILE *utf8_fopen(const char *path) {                    /* the path of --out, UTF-8 as the arguments: as UTF-16 to _wfopen */
    wchar_t w[4096]; return MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 4096) > 0 ? _wfopen(w, L"wb") : NULL;
}
#else
#include <pthread.h>
typedef pthread_t Thread;
static FILE *utf8_fopen(const char *path) { return fopen(path, "wb"); }
static int thread_start(Thread *t, void *(*fn)(void *), void *arg, size_t stack) {
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, stack); int r = pthread_create(t, &a, fn, arg); pthread_attr_destroy(&a); return r;
}
static void thread_join(Thread t) { pthread_join(t, NULL); }
#endif

/* the messages of the module: the text on stderr (with --quiet, user != NULL: only the errors and the warnings) */
static void on_message(void *user, const MosaicMessage *m) { if (!user || m->level < MOSAIC_LEVEL_NOTE) fprintf(stderr, "%s\n", m->text); }
typedef struct { const char *file, *past, *only, *outp; uint64_t ram; int threads, list, count, explain, quiet, dump, count_exact, pdump, several; long double count_limit; uint64_t count_sample, limit; MosaicTestOptions t; } Args;
/* --parse-dump: the messages are part of the dump (level, line of the sets file, code, text; "message +" continues the message above) */
static void on_message_dump(void *user, const MosaicMessage *m) {
    static const char *const LV[] = { "?", "error", "warning", "note", "info" };
    FILE *f = (FILE *)user;
    if (m->first) fprintf(f, "message %s line=%d code=%d: %s\n", m->level >= 1 && m->level <= 4 ? LV[m->level] : LV[0], m->line, m->code, m->text);
    else fprintf(f, "message +: %s\n", m->text);
}
/* --parse-ast: the messages (the errors of the parser) are printed in the output, between the blocks */
static void on_message_out(void *user, const MosaicMessage *m) { FILE *f = (FILE *)user; fprintf(f, "%s\n", m->text); }
static int run_parse_ast(const Args *a, FILE *out) {
    FILE *in = fopen(a->past, "rb"); if (!in) { fprintf(stderr, "cannot open %s\n", a->past); return 2; }
    MosaicOptions o; mosaic_options_init(&o); o.message = on_message_out; o.message_user = out;
    MosaicCtx *m = mosaic_new(&o); if (!m) { fclose(in); return 3; }
    int rc = mosaic_parse_ast(m, in, out);
    mosaic_free(m); fclose(in);
    return rc ? 1 : 0;
}
static int run_parse_dump(const Args *a, FILE *out) {
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = a->file; o.ram_budget = a->ram ? a->ram : (uint64_t)256 << 20; o.threads = a->threads > 0 ? a->threads : 1; o.message = on_message_dump; o.message_user = out;
    MosaicCtx *m = mosaic_new(&o); if (!m) return 3;
    mosaic_set_test_options(m, &a->t);
    int rc = mosaic_parse_dump(m, out);
    mosaic_free(m);
    return rc;
}

/* ---- the candidates: one per line (mosaic_print_text) ---- */
typedef struct { FILE *out; uint64_t done, limit; MosaicComposer *k; } ListState;
static void on_candidate(void *user, const char *s, int len) {
    ListState *L = (ListState *)user;
    if (L->done >= L->limit) return;                         /* (the empty text is a candidate: an empty line) */
    mosaic_print_text(L->out, s, len); fputc('\n', L->out);
    if (++L->done >= L->limit) mosaic_composer_stop(L->k);       /* enough: the walk stops */
}
static void on_skip(void *user, uint64_t n) { (void)user; (void)n; }
typedef struct { MosaicComposer *k; FILE *out; } ListJob;
static void *list_thread(void *v) { ListJob *j = (ListJob *)v; flockfile(j->out); mosaic_compose_all(j->k); funlockfile(j->out); return NULL; }     /* (the lock once, not at every write) */

/* ---- one complete run on a context: options -> mosaic_new -> mosaic_build -> what was asked -> mosaic_free ---- */
static int run(const Args *a, FILE *out, FILE *err) {
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = a->file; o.ram_budget = a->ram; o.threads = a->threads; o.message = on_message; o.message_user = a->quiet ? (void *)a : NULL; o.only_set = a->only;
    MosaicCtx *m = mosaic_new(&o); if (!m) return 3;
    mosaic_set_test_options(m, &a->t);
    int rc = mosaic_build(m) ? 2 : 0;
    if (rc == 0 && a->dump && !a->list && !a->count && !a->outp) mosaic_dump(m, out, 1);   /* --count wins over --list and --out, the three over --dump */
    else if (rc == 0) {
        const MosaicView *v = mosaic_view(m);
        if (mosaic_prepare(m, a->quiet)) rc = 2;                               /* a set that is not in memory counted and cut into units; the plan of the assembly */
        else {
            if (!a->quiet && v->nsets > 0) {                                    /* the summary: one line per set; the memory plan and the assembly with --explain */
                mosaic_print_sets(m, err);
                if (a->explain) { mosaic_print_memory(m, err); mosaic_print_assembly(m, err); }
            }
            long double n = mosaic_count_candidates(m); int estimated = v->ncand_estimated || v->stream_varest, cest = estimated, shown = 0, bound = 0; char nm[64];
            if (a->count) {                                                     /* --count: the candidates that come out of the window and the conditions of the candidate (exact or estimated) */
                MosaicCountOptions co; mosaic_count_options_init(&co); co.force_exact = a->count_exact;
                if (a->count_limit > 0) co.exact_limit = a->count_limit;
                if (a->count_sample) co.sample = a->count_sample;
                MosaicCountResult cr; char num[96], rest[400];
                if (mosaic_count_after_filters(m, &co, &cr) == 0 && cr.filtered) {
                    mosaic_count_describe(&cr, num, sizeof num, rest, sizeof rest);
                    if (!a->quiet) fprintf(err, "%s candidate%s\n(%s)\n", num, cr.after == 1 && !cr.estimated ? "" : "s", rest);
                    n = cr.after; cest = cr.estimated; bound = cr.bound;
                    if (cr.estimated && !a->quiet) fprintf(err, "(exact: --count-exact, it composes every candidate and can take long)\n");
                    shown = 1;
                }
            }
            mosaic_format_count(n, 3, 1, nm, sizeof nm);
            if (a->quiet) shown = 1;                                             /* --quiet: only the result on stdout, the errors and the warnings */
            if (!shown) fprintf(err, "%s%s candidate%s\n", estimated ? "about " : "", nm, n == 1 ? "" : "s");
            if (!shown && (v->has_filter || v->has_window)) fprintf(err, "(before the %sconditions: --count tells how many pass)\n", v->has_functions ? "functions and the " : "");
            if (cest != estimated) { /* the number printed is the one after the filters: the notes about the count before them do not apply */ }
            else if (v->stream_gen == MOSAIC_STREAM_PICKS && v->ncand_estimated == 2) fprintf(err, "WARNING: the candidate count is an UNRELIABLE ESTIMATE (the rules cut late and few random paths reach a valid pick):\n"
                                                                       "  it can be off by a large factor. The list itself is complete and correct.\n");
            else if (v->stream_gen == MOSAIC_STREAM_PICKS && v->ncand_estimated && !a->quiet) fprintf(err, "(candidate count estimated by random sampling: error about %.0f%%)\n", 100.0 * v->ncand_relerr < 1.0 ? 1.0 : 100.0 * v->ncand_relerr);
            if (cest == estimated && v->stream_varest && !a->quiet) fprintf(err, "(the functions or the where lines of the streamed set were measured on a sample of its elements: the count is an estimate, error about %.0f%%)\n", 100.0 * v->ncand_relerr < 1.0 ? 1.0 : 100.0 * v->ncand_relerr);
            if (a->count) fprintf(out, "candidates: %s%s\n", bound ? "fewer than " : cest ? "about " : "", nm);     /* as the summary says it: exact, estimated or an upper bound */
            else if (!a->list) {                                                 /* every candidate (to stdout or --out), by --threads threads, in blocks */
                long long w = mosaic_compose_to_file(m, a->threads, out);
                if (w < 0) { fprintf(err, "cannot write %s\n", a->outp ? a->outp : "the standard output"); rc = 2; }
                else if (!a->quiet && a->outp) fprintf(err, "%lld candidate%s written to %s\n", w, w == 1 ? "" : "s", a->outp);
            } else {
                ListState L = { out, 0, a->limit, NULL };
                MosaicComposer *k = mosaic_composer_new(m, on_candidate, on_skip, &L, 0); L.k = k;
                ListJob job = { k, out }; Thread th;                                      /* the walk is recursive (one level per piece): a thread with the stack it needs */
                if (thread_start(&th, list_thread, &job, mosaic_compose_stack_bytes(m))) list_thread(&job); else thread_join(th);
                mosaic_composer_free(k);
            }
        }
    }
#ifndef FREE_AT_EXIT                                    /* (the build with the sanitizers: they look at it) */
    if (a->several)                                     /* a single run ends the process here: freeing millions of strings one by one took a fifth of the time of a big pick */
#endif
        mosaic_free(m);
    return rc;
}

/* ---- the test of the contexts: the same run in several contexts, their outputs compared ---- */
typedef struct { const Args *a; FILE *out; int rc; } Job;
static void *job_run(void *v) { Job *j = (Job *)v; j->rc = run(j->a, j->out, stderr); return NULL; }
static char *slurp(FILE *f, long *n) {
    fflush(f); *n = ftell(f); if (*n < 0) *n = 0; rewind(f);
    char *b = (char *)malloc((size_t)*n + 1); if (!b) return NULL; *n = (long)fread(b, 1, (size_t)*n, f); return b;
}

/* the number value of the option opt, read strictly (mosaic_read_number: kind MOSAIC_NUM_*, from lo to hi); otherwise an error (exit code 2) */
static long double num(const char *opt, const char *v, int kind, long double lo, long double hi) {
    long double x; char m[400]; if (!mosaic_read_number(opt, v, kind, lo, hi, &x, m, sizeof m)) return x;
    fprintf(stderr, "%s\n", m); exit(2);
}
/* the options, as --help lists them: the name, its value ("": none) and what it does (NULL: on the line of the next option; a NULL name is a heading). main reads every
 * argument through this table, so an unknown name and a missing value are the same two errors for every option */
typedef struct { const char *name, *arg, *help; } Opt;
static const Opt OPTS[] = {
    { "--list", "N", "only the first N candidates, in their order" },
    { "--out", "FILE", "the candidates into FILE instead of stdout (\"N candidates written to FILE\" on stderr)" },
    { "--count", "", "the summary on stderr and \"candidates: N\" on stdout: the candidates that pass the length window and the conditions" },
    { "--count-exact", "", "--count composing every candidate, however many (by default only up to --count-limit)" },
    { "--count-limit", "N", "with --count: the most candidates before the conditions that are counted exactly; above, an estimate (default 1e8)" },
    { "--count-sample", "N", "with --count: the candidates the estimate looks at (default 1e6)" },
    { "--explain", "", "the summary has also the memory plan and the assembly" },
    { "--quiet", "", "only the results, the errors and the warnings: no summary of the sets, no notes" },
    { "--dump", "", "instead of the candidates, every set with its role and its elements, one per line" },
    { "--set", "NAME", "one set alone (MosaicOptions.only_set): the candidates are its elements after its functions" },
    { "--sets", "FILE", "the sets file, also written alone" },
    { "--ram-budget", "MB", "the memory budget for the variants of the sets (also 0.5, 512k, 2g); default 80% of the free RAM" },
    { "--threads", "N", "the threads that write every candidate and do the module's own parallel work (default 0: all the CPUs)" },
    { "--version", "", NULL }, { "--help", "", "the version; this list" },
    { "--help-tests", "", "the options for the tests of the module" },
    { NULL, NULL, "the options for the tests of the module (stringmosaic_testing.h):" },
    { "--text-mode", "1|2", "the sorted index (1) or the positional mode (2) of text(...)" },
    { "--pick-budget", "N", NULL }, { "--pick-unit-size", "X", NULL }, { "--pick-stats", "", NULL }, { "--pick-strict", "", NULL }, { "--pick-no-prune", "", NULL },
    { "--pick-no-absorb", "", NULL }, { "--pick-seed", "N", "the knobs of the picks" },
    { "--twice", "", NULL }, { "--contexts", "N", "the whole run of --list, --count or --dump in two contexts one after the other, or in N contexts in N threads at once: the results must be the same (else exit code 3)" },
    { "--parse-dump", "", "what the readers built from the file and the messages, deterministically (one thread and 256 MB unless given)" },
    { "--parse-ast", "FILE", "every line START TEXT of FILE read by the parser of the syntax tree: the tree, its canonical text and the round trip, or the error" },
};
static void print_help(int tests) {                                          /* tests = 0: the options for who uses the tool (--help); 1: those for the tests (--help-tests) */
    if (!tests) printf("stringmosaic %s - the candidates of a sets file (the language: docs/LANGUAGE.md)\nusage: stringmosaic [OPTIONS] SETS_FILE\n"
                       "Every candidate on stdout, one per line (the UTF-8 characters as they are, \\\\ \\n \\r \\t and \\xHH for the other bytes), written by --threads threads\n"
                       "(the blocks of lines in the order they are finished; --threads 1: the order of --list); the summary of the sets and the count on stderr.\n", mosaic_version());
    char names[160] = ""; int part = 0;                                       /* the options of one line; part 1: after the heading of the tests */
    for (size_t k = 0; k < sizeof OPTS / sizeof *OPTS; k++) {
        const Opt *o = &OPTS[k]; size_t n = strlen(names);
        if (!o->name) { part = 1; if (tests) printf("stringmosaic %s - %s\n", mosaic_version(), o->help); continue; }
        if (part != tests) continue;
        snprintf(names + n, sizeof names - n, "%s%s%s%s", n ? ", " : "", o->name, *o->arg ? " " : "", o->arg);
        if (o->help) { if (strlen(names) > 20) printf("  %s\n%23s", names, ""); else printf("  %-21s", names); puts(o->help); names[0] = 0; }
    }
    if (!tests) printf("Exit code: 0 = ok, 2 = an error in the options, in the sets file or in writing the candidates (the message is on stderr), 3 = out of memory.\n");
}
int main(int argc, char **argv) {
    setvbuf(stderr, NULL, _IONBF, 0);                       /* the standard error without a buffer, as C wants it: on Windows it has one when it goes to a file, lost if the process dies */
#ifdef _WIN32
    win_utf8_args(&argc, &argv);
#endif
    Args a; memset(&a, 0, sizeof a); int twice = 0, nctx = 0;
    for (int i = 1; i < argc; i++) {
        const char *s = argv[i], *v = NULL; const Opt *o = NULL;
        for (size_t k = 0; k < sizeof OPTS / sizeof *OPTS && !o; k++) if (OPTS[k].name && !strcmp(OPTS[k].name, s)) o = &OPTS[k];
        if (!o && s[0] == '-' && s[1]) { fprintf(stderr, "unknown option %s (stringmosaic --help lists them)\n", s); return 2; }
        if (!o) { a.file = s; continue; }
        if (*o->arg) { if (i + 1 >= argc) { fprintf(stderr, "option %s is missing its value\n", s); return 2; } v = argv[++i]; }
        if (!strcmp(s, "--version")) { printf("stringmosaic %s\n", mosaic_version()); return 0; }
        else if (!strcmp(s, "--help") || !strcmp(s, "--help-tests")) { print_help(!strcmp(s, "--help-tests")); return 0; }
        else if (!strcmp(s, "--list")) { a.list = 1; a.limit = (uint64_t)num(s, v, MOSAIC_NUM_WHOLE, 1, 1e18L); }
        else if (!strcmp(s, "--count")) a.count = 1;
        else if (!strcmp(s, "--count-exact")) a.count = a.count_exact = 1;
        else if (!strcmp(s, "--count-limit")) a.count_limit = num(s, v, MOSAIC_NUM_REAL, 0, 1e30L);
        else if (!strcmp(s, "--count-sample")) a.count_sample = (uint64_t)num(s, v, MOSAIC_NUM_REAL, 1, 1e19L);
        else if (!strcmp(s, "--explain")) a.explain = 1;
        else if (!strcmp(s, "--quiet")) a.quiet = 1;
        else if (!strcmp(s, "--dump")) a.dump = 1;
        else if (!strcmp(s, "--parse-dump")) a.pdump = 1;
        else if (!strcmp(s, "--parse-ast")) a.past = v;
        else if (!strcmp(s, "--twice")) twice = 1;
        else if (!strcmp(s, "--contexts")) nctx = (int)num(s, v, MOSAIC_NUM_WHOLE, 0, 64);
        else if (!strcmp(s, "--threads")) a.threads = (int)num(s, v, MOSAIC_NUM_WHOLE, 0, INT_MAX);
        else if (!strcmp(s, "--text-mode")) a.t.text_index_mode = (int)num(s, v, MOSAIC_NUM_WHOLE, 0, 2);
        else if (!strcmp(s, "--pick-budget")) a.t.pick_budget = (long long)num(s, v, MOSAIC_NUM_WHOLE, 0, 1e18L);
        else if (!strcmp(s, "--pick-unit-size")) a.t.pick_unit_size = (double)num(s, v, MOSAIC_NUM_REAL, 0, 1e30L);
        else if (!strcmp(s, "--pick-stats")) a.t.pick_stats = 1;
        else if (!strcmp(s, "--pick-strict")) a.t.pick_strict = 1;
        else if (!strcmp(s, "--pick-no-prune")) a.t.pick_no_prune = 1;
        else if (!strcmp(s, "--pick-no-absorb")) a.t.pick_no_absorb = 1;
        else if (!strcmp(s, "--pick-seed")) a.t.pick_seed = (uint64_t)num(s, v, MOSAIC_NUM_WHOLE, 0, 1e18L);
        else if (!strcmp(s, "--sets")) a.file = v;
        else if (!strcmp(s, "--set")) a.only = v;
        else if (!strcmp(s, "--out")) a.outp = v;
        else if (!strcmp(s, "--ram-budget")) { a.ram = (uint64_t)(num(s, v, MOSAIC_NUM_MB, 0, 1e12L) * 1048576.0L); if (!a.ram) a.ram = 1; }   /* MB, or with k m g */
    }
    a.t.dump_corpus = getenv("MOSAIC_DUMP_CORPUS");                /* the corpus of the tests of the readers (tests/collect_corpus.py) */
    if (a.past) return run_parse_ast(&a, stdout);
    if (!a.file) { fprintf(stderr, "no sets file\nusage: stringmosaic [OPTIONS] SETS_FILE   (stringmosaic --help lists the options)\n"); return 2; }
    if (a.pdump) return run_parse_dump(&a, stdout);
    if ((twice || nctx) && (a.outp || !(a.list || a.count || a.dump))) { fprintf(stderr, "--twice and --contexts compare the output of --list, --count or --dump\n"); return 2; }
    if (a.outp && !a.count) {                                       /* (--count wins over --out, as over --list) */
        FILE *f = utf8_fopen(a.outp); if (!f) { fprintf(stderr, "cannot open %s\n", a.outp); return 2; }
        int rc = run(&a, f, stderr);
        if (fclose(f) && !rc) { fprintf(stderr, "cannot write %s\n", a.outp); rc = 2; }
        return rc;
    }
    if (!twice && !nctx) return run(&a, stdout, stderr);
    a.several = 1;
    int n = twice ? 2 : nctx; Job *J = (Job *)calloc((size_t)n, sizeof *J); Thread th[64];
    if (!J) return 3;
    for (int i = 0; i < n; i++) { J[i].a = &a; J[i].out = tmpfile(); if (!J[i].out) { fprintf(stderr, "stringmosaic: cannot create a temporary file\n"); return 3; } }
    if (twice) { for (int i = 0; i < n; i++) job_run(&J[i]); }          /* one after the other */
    else {
        for (int i = 0; i < n; i++) if (thread_start(&th[i], job_run, &J[i], (size_t)64 << 20)) { fprintf(stderr, "stringmosaic: cannot create a thread\n"); return 3; }
        for (int i = 0; i < n; i++) thread_join(th[i]);
    }
    long n0 = 0; char *b0 = slurp(J[0].out, &n0); int bad = !b0;
    for (int i = 1; i < n && !bad; i++) { long ni = 0; char *bi = slurp(J[i].out, &ni); if (!bi || J[i].rc != J[0].rc || ni != n0 || memcmp(bi, b0, (size_t)n0)) bad = 1; free(bi); }
    if (bad) { fprintf(stderr, "stringmosaic: the %d contexts give different results\n", n); return 3; }
    if (J[0].rc == 0) fwrite(b0, 1, (size_t)n0, stdout);
    int rc = J[0].rc;
    free(b0); for (int i = 0; i < n; i++) fclose(J[i].out);
    free(J);
    return rc;
}
