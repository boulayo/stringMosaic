/* stringmosaic.h - the PUBLIC interface of StringMosaic, the module that combines sets of strings.
 *
 * The module reads the sets file (function language, cross/permute composites, picks from a pool, texts, the candidate), plans the memory (RAM or on-the-fly
 * generation), ASSEMBLES THE CANDIDATES (sets in order, floating sets, separators, tails, the length window, the conditions) and hands them to the host one by one, by units of
 * work. The host sees a small READ-ONLY VIEW (how many sets, units, renders, whether a set is streamed, how good the count is) and nothing of how the sets are put together. The module
 * owns everything else: the context is OPAQUE and its inside can change without recompiling the host.
 * Typical use:   MosaicOptions o; mosaic_options_init(&o); o.sets_path = "sets.txt";
 *                MosaicCtx *m = mosaic_new(&o);  mosaic_build(m);  mosaic_prepare(m, 1);
 *                MosaicComposer *k = mosaic_composer_new(m, cand, skip, user, 0);  mosaic_compose_all(k);
 * Several contexts in one process are independent. Link with  libstringmosaic.a -lm -lpthread . How a program uses it: docs/INTEGRATION.md of the module.
 * Three headers complete this one: stringmosaic_hash.h (the hash library: a component of its own, which needs nothing of the module), stringmosaic_device.h (the
 * candidates composed by a GPU kernel) and stringmosaic_testing.h (the knobs of the tests).
 *
 * The interface is NOT STABLE before version 1.0: compile the module from its sources together with the host rather than linking a library built apart. */
#ifndef STRINGMOSAIC_H
#define STRINGMOSAIC_H
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* ---- the version: of the header (these macros) and of the library (mosaic_version); the two must be the same. It is also the version of the language of the
 * sets file ---- */
#define STRINGMOSAIC_VERSION_MAJOR 0
#define STRINGMOSAIC_VERSION_MINOR 17
#define STRINGMOSAIC_VERSION_PATCH 1
#define STRINGMOSAIC_VERSION "0.17.1"
const char *mosaic_version(void);                 /* the version of the library, "MAJOR.MINOR.PATCH" */

typedef struct MosaicCtx MosaicCtx;               /* opaque: everything the module keeps */

/* ---- the messages: one call per line; a message is a first line and the lines that continue it ---- */
enum { MOSAIC_LEVEL_ERROR = 1, MOSAIC_LEVEL_WARNING, MOSAIC_LEVEL_NOTE, MOSAIC_LEVEL_INFO };
enum { MOSAIC_MSG_GENERIC = 0,          /* no specific code: the text says it all */
       MOSAIC_MSG_NO_SETS,              /* neither sets_path nor sets_text was given */
       MOSAIC_MSG_CANNOT_OPEN,          /* the sets file cannot be opened */
       MOSAIC_MSG_MEMORY_LIMIT,         /* the variants of a set do not fit in the memory budget (the host may say how to raise it) */
       MOSAIC_MSG_SAVED_PLAN,           /* about the saved memory plan (the host may say how to start without it) */
       MOSAIC_MSG_OUT_OF_MEMORY };      /* the memory is exhausted: the process is about to end (MosaicOptions.on_oom) */
typedef struct MosaicMessage {
    int level;                          /* MOSAIC_LEVEL_* */
    int code;                           /* MOSAIC_MSG_*: what the message is about, so that the host can add its own advice */
    int line;                           /* the line of the sets file the message is about (0: none) */
    int first;                          /* 1: the first line of a message; 0: a line that continues it */
    const char *text;                   /* the line, without the newline */
} MosaicMessage;
typedef void (*MosaicMessageFn)(void *user, const MosaicMessage *m);
typedef struct MosaicStream MosaicStream;         /* the cursor of ONE thread on the streamed set */

/* ---- the options: everything the host can tell the module (nothing about how strings are composed: that is in the sets file).
 * Always start from mosaic_options_init: it fills the defaults and the size of the structure, which mosaic_new checks (a host built with another header is refused). ---- */
typedef struct MosaicOptions {
    size_t      size;             /* sizeof(MosaicOptions) as the host was compiled: written by mosaic_options_init */
    const char *sets_path;        /* the sets file ... */
    const char *sets_text;        /* ... or the sets as a text (copied by mosaic_new): one of the two is required */
    const char *renders;          /* the renders, one per line, instead of the [@renders] section of the file (NULL: the section) */
    const char *default_renders;  /* the renders when the file has no [@renders] section (NULL: "raw") */
    const char *base_dir;         /* the folder that the relative paths of file(...) and text(...) start from; NULL: the folder of sets_path (with sets_text, or a sets_path without a folder: the current one) */
    uint64_t    ram_budget;       /* bytes the variants of the sets may take in memory; 0 = automatic (80% of the free RAM). Give a fixed value when several machines must take the same choices */
    const char *saved_plan;       /* the memory plan of an earlier run (the text of mosaic_plan_save): honoured if it belongs to the same sets file; NULL = a new plan */
    const volatile int *stop;     /* the host's stop flag, only READ (NULL: none): long computations end when it becomes non-zero (a walk: mosaic_composer_stop) */
    MosaicMessageFn message;      /* every message of the module (errors, warnings, notes, reports), one line at a time; NULL: the text on stderr */
    void       *message_user;     /* passed to message */
    void      (*on_oom)(void *user);   /* memory exhausted: called (after the message) just before the process ends, so that the host can save what it must; NULL: nothing */
    void       *on_oom_user;      /* passed to on_oom */
    int         threads;          /* threads the module may use for its own parallel work (the index of a text, the picks, the exact count); 0 = all the CPUs */
    int         trace;            /* MOSAIC_TRACE_HASHES: the variants made by the hash functions of the sets (md5, sha1, ...) keep the string they were computed from, so that mosaic_explain can say it (memory: one more string per such variant) */
    const char *only_set;         /* the name of a set (NULL: none): the candidates are its elements alone, after its functions, without the other sets and without the lines and
                                     the functions of the candidate (stringmosaic --set NAME); the name of the candidate written as a cross: the candidates */
    int         cpu_portable;     /* 1: the hash functions use no special instruction of the CPU (for a CPU or a virtual machine that stops with "illegal instruction"); 0: the SHA instructions when the CPU has them (checked once, by mosaic_new) */
} MosaicOptions;
enum { MOSAIC_TRACE_HASHES = 1 };
void mosaic_options_init(MosaicOptions *o);       /* every field to its default (zero, NULL) and o->size */

/* ---- the candidates (mosaic_compose_*): assembled by the module, tried by the host ---- */
typedef struct MosaicComposer MosaicComposer;                                           /* one per thread */
typedef void (*MosaicCandFn)(void *user, const char *s, int len);                      /* a final candidate (NUL-terminated): in the window, through the conditions of the candidate */
typedef void (*MosaicSkipFn)(void *user, uint64_t n);                                  /* n candidates counted but left out (window, the conditions) */
/* ---- what the host asks about the assembly (no composing) ---- */
size_t mosaic_compose_stack_bytes(const MosaicCtx *c);    /* the stack a thread needs to run mosaic_compose_all (the recursion is as deep as the number of slots) */
int    mosaic_sample_units(const MosaicCtx *c, long out[7]);   /* representative units of work: the start, the next separator, the middle and the end of each direction (for tests and measures) */
int    mosaic_candidate_ok(MosaicCtx *c, const char *s, int len);   /* a candidate that the host has: does it pass the conditions of the candidate (its conditions on the whole string and the length window)? The conditions on pieces do not apply: the sets did not make it (thread-safe) */
void   mosaic_print_assembly(MosaicCtx *c, FILE *out);    /* directions, separators, tails, renders, the plans of the picks and the length window, one line each */

/* ---- the renders: the forms in which a program tries every candidate ([@renders]: one chain of functions per line, applied to the whole candidate in the written order).
 * The module says what each render is (its steps) and computes it; a program that computes some chains faster recognizes them from their steps. ---- */
enum { MOSAIC_HASH_SHA256 = 1, MOSAIC_HASH_MD5 = 2, MOSAIC_HASH_SHA1 = 3, MOSAIC_HASH_SHA512 = 4 };
enum { MOSAIC_RS_HASH = 1,          /* a = MOSAIC_HASH_*: the hexadecimal digest, lowercase */
       MOSAIC_RS_UPPER, MOSAIC_RS_LOWER, MOSAIC_RS_REVERSE,   /* on whole characters */
       MOSAIC_RS_INTERLEAVE,        /* text after every a characters (never at the end) */
       /* the other functions of the list shared by [@renders] and the sets (each gives ONE string, the same as the function of the sets): */
       MOSAIC_RS_CAPITALIZE, MOSAIC_RS_SWAPCASE, MOSAIC_RS_DEACCENT, MOSAIC_RS_MIRROR, MOSAIC_RS_DOUBLE,
       MOSAIC_RS_ROTATE,            /* a = K: K > 0 to the left, K < 0 to the right (K is never 0) */
       MOSAIC_RS_PAD,               /* a = N: up to |N| characters with the character in text; N > 0 on the right, N < 0 on the left */
       MOSAIC_RS_LEFT, MOSAIC_RS_RIGHT,     /* a = n: the first / the last n characters (a string with fewer stays as it is) */
       MOSAIC_RS_REPEAT,            /* a = n: the string n times (from 2 to 100) */
       MOSAIC_RS_TRIM,              /* no space at the ends, one between the words */
       MOSAIC_RS_REPLACE };         /* text = the table, as {"a" => "4", ...}: every occurrence replaced in one pass (the longest left side wins) */
/* a: the number of the step; expr / code: if expr is not NULL, the number is a calculation on the string the step is applied to (len, bytes, count(...); the text of the calculation, and its compiled form for the module) instead of a
 * (rotate, pad, interleave, left, right, repeat); a value outside the field of the function leaves the string as it is. code of a replace: its table compiled for the module */
typedef struct MosaicRenderStep { int op, a; const char *text; const char *expr; const void *code; } MosaicRenderStep;
int mosaic_render_count(const MosaicCtx *c);                                    /* after mosaic_build: at least 1 */
const char *mosaic_render_name(const MosaicCtx *c, int id);                     /* the canonical text of render id (0 <= id < count): "raw", "sha256 uppercase", ... */
int mosaic_render_steps(const MosaicCtx *c, int id, const MosaicRenderStep **steps);   /* its steps, in order; 0 steps = raw */
int mosaic_render_maxlen(const MosaicCtx *c, int id, int len);                  /* the bytes a buffer needs for the render of a candidate of len bytes (NUL included) */
int mosaic_render(const MosaicCtx *c, int id, const char *s, int len, char *out, int cap);   /* the render of s into out (NUL-terminated): its length; -1 if cap < mosaic_render_maxlen. Thread-safe */
int mosaic_render_step(const MosaicCtx *c, const MosaicRenderStep *st, const char *s, int len, char *out, int cap);   /* one step of a chain (mosaic_render_steps) on s into out, as mosaic_render applies it: its length; -1 if cap could be too small. Thread-safe */
/* ---- how many candidates ---- */
long double mosaic_count_candidates(MosaicCtx *c);        /* the candidates: exact for the sets in memory (closed form, no enumeration), by the mean variants per line for a streamed set, an estimate for picks; after mosaic_prepare */
/* How many candidates come out of the length window and the conditions of the candidate (the number the host will really try). Call it after mosaic_prepare. Without a window and without conditions nothing is left out and the answer is mosaic_count_candidates. With them:
 * - EXACT when the number before the filters is at most exact_limit (or force_exact is 1): the units of work are composed, in parallel, with the module's composer, and the candidates that pass are
 *   counted (nothing is printed or kept). Pushed-down conditions leave out whole parts without composing them, so this is often much faster than the count before the filters suggests.
 * - ESTIMATED otherwise: a sample of the units, chosen by a fixed seed (the same file always gives the same answer), is composed (only the beginning of a long unit); the fraction of the
 *   decided candidates that passed (with functions of the candidate: the variants that passed per candidate), times the count before the filters, is the estimate; relerr is its
 *   relative standard error (0.03 = 3 %). If the sample happens to cover every unit entirely the answer is exact and says so. */
typedef struct MosaicCountOptions {
    size_t   size;            /* sizeof(MosaicCountOptions): written by mosaic_count_options_init */
    long double exact_limit;  /* count exactly when the candidates before the filters are at most this many (default 1e8: about a second with several threads) */
    int      force_exact;     /* 1: count exactly whatever the number (it can take very long) */
    uint64_t sample;          /* the estimate stops after this many candidates were decided by the composer (each variant of the functions of the candidate counts; default 1000000) */
    uint64_t seed;            /* the seed of the sample (default fixed) */
} MosaicCountOptions;
typedef struct MosaicCountResult {
    long double before;       /* the candidates before the window and the filters (mosaic_count_candidates) */
    long double after;        /* the candidates that come out of them: exact unless estimated is 1 */
    int      filtered;        /* 1: there is a window or a condition, so after can be less than before (or counted is 1); 0: after == before */
    int      functions;       /* 1: the candidate has functions: after counts their variants, and can be more than before */
    int      estimated;       /* 1: after is an estimate with relative standard error relerr */
    double   relerr;          /* relative standard error of after (0 when exact; 1e9 when it cannot be measured) */
    uint64_t sample;          /* an estimate: the candidates the sample decided (passed or left out; before the functions of the candidate) ... */
    long     sample_units;    /* ... in this many units of work */
    int      before_estimated;/* 1: before is itself an estimate (picks, a streamed set measured on a sample); relerr already includes its error */
    double   before_relerr;
    int      stopped;         /* 1: a stop was requested, the answer is incomplete */
    int      bound;           /* 1 (estimated): no candidate of the sample passed, after is an upper bound (95 %) */
    int      counted;         /* 1: no window and no condition, but before was an estimate: after is the count, composed one by one (force_exact) */
} MosaicCountResult;
void mosaic_count_options_init(MosaicCountOptions *o);
int  mosaic_count_after_filters(MosaicCtx *c, const MosaicCountOptions *o, MosaicCountResult *r);   /* 0 = ok (o may be NULL: the defaults); -1: o was not prepared by mosaic_count_options_init */
/* The words for it, the same in every program: num = the number ("2", "about 1.2e9"); rest = the note to print (in brackets, on a line of its own) after "N candidates": empty without
 * filters, "after the conditions; 6 before" when exact, "after the conditions, estimated on a sample of 1.0e6 candidates (3.6e12 before), error about 3%" when estimated (num "fewer than 1.8e6"
 * and "after the conditions: none passed in a sample of ..." when none of the sample passed; "composed one by one; about 1007 before" when counted); with functions of the candidate
 * "after the functions and the conditions" instead of "after the conditions". Both are NUL-terminated. */
void mosaic_format_count(long double x, int digits, int whole, char *out, size_t cap);   /* x as a person reads it: whole (whole = 1 below 2^64, or below a million) or with `digits` significant digits (1.2e9) */
/* A number written for an option, read strictly and with the same message in every program (the tool reads its options with it): all of the text, a number with decimals and
 * an exponent (MOSAIC_NUM_REAL: 0.5, 1e8; not 0x10, inf or nan), a whole number (MOSAIC_NUM_WHOLE: digits only) or a number of MB above 0 (MOSAIC_NUM_MB, with k, m or g after
 * it: 512k, 2g), from lo to hi, with a minus only when lo is below 0. 0 and *value, or -1 and the message in msg, which says the lowest and the highest value: "--list expects a whole number from 1 to 1e18 (found "abc")" */
enum { MOSAIC_NUM_REAL, MOSAIC_NUM_WHOLE, MOSAIC_NUM_MB };
int  mosaic_read_number(const char *opt, const char *text, int kind, long double lo, long double hi, long double *value, char *msg, size_t cap);
void mosaic_count_describe(const MosaicCountResult *r, char *num, size_t ncap, char *rest, size_t rcap);
/* ---- the read-only view: what the host needs to walk the candidates; how the sets are put together stays in the module ---- */
enum { MOSAIC_STREAM_LINES = 0,     /* a file, or the elements of a set whose variants are generated on the fly */
       MOSAIC_STREAM_COMPOSITE,     /* a composite (cross, permute) rebuilt from its index */
       MOSAIC_STREAM_TEXT,          /* the substrings of a text */
       MOSAIC_STREAM_PICKS };       /* the picks of a pool */
typedef struct MosaicView {
    int nsets;                                  /* sets of the file (0: nothing to report) */
    int has_filter;                             /* the candidate has conditions beyond the length (on the whole string, or on the pieces that the sets gave to it) or functions: the composer checks them on the CPU (a device cannot apply them; mosaic_device_prepare says why) */
    int has_window;                             /* the length window of the candidate is set (len >= N, len <= N): candidates can be left out by it even when has_filter is 0 */
    int has_functions;                          /* the candidate has functions: each candidate gives its variants, so the count before the conditions is also the count before them */
    long nunits;                                /* the units of work (mosaic_compose_unit; for a streamed set: its chunks, plus the one without it if it is optional) */
    int streaming;                              /* 1: a set is streamed (read from a file, generated on the fly, a text, picks): the units are chunks of it (mosaic_stream_*) */
    int stream_gen;                             /* what the streamed set is made of: MOSAIC_STREAM_* */
    int stream_opt;                             /* 1: the streamed set is optional: one more unit tries the candidates WITHOUT it */
    long stream_nch;                            /* units of work of the streamed set (after mosaic_prepare) */
    long long stream_lines;                     /* its elements (estimated for picks; capped at 4e18) */
    long double stream_total;                   /* the same number as a long double (picks: the estimate as it is, not capped) */
    long double stream_varmean;                 /* mean number of variants per element */
    int stream_varest;                          /* 1 = the total is an estimate: the mean was measured on a sample (the functions of the streamed set filter or multiply) or the where lines of the picks were */
    int ncand_estimated;                        /* 0 exact, 1 estimated, 2 very unreliable estimate (picks) */
    double ncand_relerr;                        /* the relative standard error of the estimate (0.03 = 3 %): of the picks, and of the sample of the streamed set (stream_varest) */
    const char *sets_file;                      /* the sets file that was read */
} MosaicView;

/* ---- life ---- */
MosaicCtx *mosaic_new(const MosaicOptions *opt);          /* NULL if out of memory, or if opt was not prepared by mosaic_options_init of this version (the reason goes to opt->message or stderr) */
void mosaic_free(MosaicCtx *c);
/* Reads the file, checks it, plans the memory, builds the picks and the composites, expands the functions, joins the unions read part after part, fixes separators and tails, prepares the pieces.
 * 0 = ok; other = error (the message has already gone to MosaicOptions.message or stderr; the suggested exit code is 2). */
int mosaic_build(MosaicCtx *c);
/* Prepares the counts and the composition, after mosaic_build: a set that is not in memory (the view says streaming) is counted, cut into units of work and its variants
 * estimated (a report goes to the messages unless quiet is 1), then the plan of the assembly is made (directions, separators, the units of work). 0 = ok; -2 = error
 * (the message is already out). */
int mosaic_prepare(MosaicCtx *c, int quiet);
const MosaicView *mosaic_view(const MosaicCtx *c);        /* valid until mosaic_free; the same pointer, updated by mosaic_build and mosaic_prepare */

/* ---- the streamed set ---- */
typedef void (*MosaicPieceFn)(void *user, const char *piece);
MosaicStream *mosaic_stream_open(MosaicCtx *c, int expand);   /* the cursor of one thread (expand = 1: the pieces are the variants after the functions of the set) */
void mosaic_stream_close(MosaicStream *st);
int  mosaic_stream_owner(const MosaicCtx *c, long unit);  /* the part of the union the unit belongs to (for a lone streamed set: that set): the set the pieces of the unit come from */
void mosaic_stream_run(MosaicStream *st, long unit, MosaicPieceFn fn, void *user);   /* calls fn for every piece of the unit (0 <= unit < stream_nch); stops early if a stop is requested */
void mosaic_stream_stop(MosaicStream *st);                /* the unit being walked ends as soon as possible (from inside fn: when the composer it feeds has stopped) */
int  mosaic_stream_sample(MosaicCtx *c, char **out, int max); /* up to max pieces (malloc'd strings, out[0..return)) spread over the stream: tests and measures */

/* ---- signatures and the memory plan: the module tells what it knows, the host mixes it with its own settings and keeps the plan where it wants ---- */
uint64_t mosaic_signature(MosaicCtx *c);                  /* the configuration: which sets, which functions, how the stream is cut (not the elements) */
uint64_t mosaic_content_signature(MosaicCtx *c);          /* the content: the elements, or a sample of the streamed file / the texts / the picks */
/* The memory plan as text (malloc'd, the caller frees it): lines that start with "PLAN " or "TEXT ", with a hash of the sets file. Give it back in MosaicOptions.saved_plan to resume
 * with the same choices (RAM or on the fly, index of the texts), so that a resumed run, or another machine, cuts the work into the same units. NULL if out of memory. */
char *mosaic_plan_save(MosaicCtx *c);

/* ---- reports ---- */
enum { MOSAIC_C_NOFILTER = 1 };                             /* a flag of mosaic_composer_new: no window and no conditions (to measure the generation alone) */
MosaicComposer *mosaic_composer_new(MosaicCtx *c, MosaicCandFn cand, MosaicSkipFn skip, void *user, int flags);   /* skip may be NULL; flags: 0 or MOSAIC_C_NOFILTER (stringmosaic_testing.h has one more) */
void mosaic_composer_free(MosaicComposer *k);
void mosaic_compose_unit(MosaicComposer *k, long u);        /* the candidates of unit u (sets in memory; 0 <= u < view.nunits) */
void mosaic_compose_piece(MosaicComposer *k, const char *piece, int own);   /* the candidates around one piece of the streamed set (own: the set it comes from) */
void mosaic_compose_skip(MosaicComposer *k);                /* the candidates without the streamed set (the last unit, if the set is optional) */
void mosaic_compose_all(MosaicComposer *k);                 /* every candidate (--list): a streamed set is read once, a piece at a time, and the candidates of each piece come out before those of the next one (the order of a walk with one thread; the candidates without an optional streamed set come last); the sets in memory: the units of work in the order of their number */
void mosaic_composer_stop(MosaicComposer *k);               /* the walk of this composer ends as soon as possible (also from inside its callback) */
/* EVERY CANDIDATE WITH ALL THE CORES: the candidates as lines of text, each written as mosaic_print_text writes it and ended by '\n', composed by `threads` threads (0 = all the CPUs).
 * Each thread composes whole units of work into a block of its own (about 1 MB) and hands it to fn when it is full and at the end: fn gets whole lines only, one call at a time
 * (no lock needed in fn). With 1 thread the lines come in the order of mosaic_compose_all; with more, the blocks come in the order in which they are finished, every candidate
 * once. fn returns 0 to go on, anything else to stop (a write error, enough lines). Call it after mosaic_prepare.
 * Returns the lines handed to fn. */
typedef int (*MosaicBlockFn)(void *user, const char *lines, size_t bytes, uint64_t nlines);
uint64_t mosaic_compose_parallel(MosaicCtx *c, int threads, MosaicBlockFn fn, void *user);
long long mosaic_compose_to_file(MosaicCtx *c, int threads, FILE *out);   /* the same into a file, one fwrite per block: the lines written, or -1 if a write failed */
/* How the candidate being handed out was made: its pieces with their sets (a set in parentheses by its text, as mosaic_print_sets: "(word uppercase) = \"X\""; a list
 * in braces as it is written: "{x, y} = \"y\""; for a piece made by a traced hash function, the string hashed: "word = sha1(\"abc\")"),
 * the separator, the tail, the direction. Only inside the candidate callback of k; st = the stream cursor the piece of a streamed set came from (NULL if none).
 * Writes a line into out (cap bytes), returns its length (-1: nothing to explain). A host that tries the candidates in batches, or on a device, learns which candidate
 * it wanted only later: it composes that unit again with a composer whose callback compares the strings and calls this on the match (then mosaic_composer_stop, and mosaic_stream_stop). */
int mosaic_explain(const MosaicComposer *k, const MosaicStream *st, char *out, int cap);
void mosaic_print_sets(MosaicCtx *c, FILE *out);          /* one line per set: name, elements, roles */
void mosaic_print_memory(MosaicCtx *c, FILE *out);        /* the memory plan: budget, bytes per set */
void mosaic_dump(MosaicCtx *c, FILE *out, int with_elements);   /* diagnostics: every set with its role and, if asked, its elements one per line */
void mosaic_print_text(FILE *f, const char *s, int len);   /* a candidate as the programs print it: the UTF-8 characters as they are, \\ \n \r \t and \xHH for the rest (len < 0: up to the NUL) */

#ifdef __cplusplus
}
#endif
#endif
