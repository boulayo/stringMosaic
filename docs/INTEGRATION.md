# StringMosaic in a program

This guide is for who writes a program that uses StringMosaic: how to build it in, the life of a context, the candidates one by one or in blocks of lines, the
threads, the units of work, the sets that do not fit in memory, the counts, the messages and the errors, resuming a run. The language of the sets file is in
[`LANGUAGE.md`](LANGUAGE.md). Every block of C code below is a piece of a program of [`../examples/`](../examples), which the tests compile and run
(`tests/t_integration.py`); the header `include/stringmosaic.h` has a comment on every function. The appendix (§ A) is a map of the sources, for who changes
the module.

## 1. Building it in

The module is one C file, `src/stringmosaic.c`, which includes all the others, and the headers of `include/`. It needs the C library and threads
(POSIX threads, or those of Windows), and compiles with GCC and Clang (`-std=gnu11`), also MinGW-w64 for Windows; MSVC is not supported (the module uses
`__int128`, `__attribute__` and `__builtin_*`).

- **The shortest way**: compile it together with the program, `cc -O2 -I stringmosaic/include stringmosaic/src/stringmosaic.c app.c -lm -lpthread`. The
  program writes `#include "stringmosaic.h"`.
- **make**: `make` in the folder of the module builds `build/libstringmosaic.a` (and the tool); the program links it with `-lm -lpthread`.
- **CMake**: the `CMakeLists.txt` of the module defines the library `stringmosaic`, which carries its include folder with it. A program adds the folder of the
  module, or downloads it:

  ```cmake
  add_subdirectory(stringmosaic)                     # the module as a folder of the project
  # or:
  include(FetchContent)
  FetchContent_Declare(stringmosaic GIT_REPOSITORY https://github.com/boulayo/stringmosaic GIT_TAG v0.18.0)
  FetchContent_MakeAvailable(stringmosaic)

  target_link_libraries(app stringmosaic)
  ```

  Pin a version with its tag (`v0.18.0`; every version has one), not a branch: a tag always gives the same sources. `examples/CMakeLists.txt` builds the
  examples with `add_subdirectory`. The tool and the tests are built only when the module is the main project (`STRINGMOSAIC_TOOL`, `STRINGMOSAIC_TESTS`).

**The compiler options.** `-O2` is enough. No `-march` is needed: the SHA instructions of the CPU are chosen at run time, and `-march=native` gives no gain. The
`Makefile` and CMake add `-falign-functions=64` (every function starts on 64 bytes): without it the speed of the composition changes with where the rest of the
code falls, by up to 19% for one thread. Add it also when you compile the module the shortest way.

**The version.** The interface can still change before version 1.0: compile the module from its sources together with the program. `STRINGMOSAIC_VERSION` (with
`STRINGMOSAIC_VERSION_MAJOR`, `_MINOR` and `_PATCH`) is the version of the header and `mosaic_version()` that of the library the program is linked with: the two
must be the same.

## 2. The life of a context

Everything lives in a context, `MosaicCtx`: the module has no global state, so several contexts in one process are independent, also in different threads at
the same time. `examples/minimal.c` is the whole life:

```c
    MosaicOptions o; mosaic_options_init(&o);                 /* 1. the options: always from mosaic_options_init */
    o.sets_path = argv[1];
    MosaicCtx *m = mosaic_new(&o);                            /* 2. the context */
    if (!m) return 3;
    if (mosaic_build(m)                                       /* 3. read the sets file and build the sets (on an error the message is already on stderr) */
        || mosaic_prepare(m, 1)) { mosaic_free(m); return 2; }   /* 4. prepare the composition */
    MosaicComposer *k = mosaic_composer_new(m, on_candidate, NULL, NULL, 0);   /* 5. a composer (one per thread) */
    mosaic_compose_all(k);                                    /* 6. every candidate, in order */
    mosaic_composer_free(k);
    mosaic_free(m);                                           /* 7. free */
```

1. **The options** always start from `mosaic_options_init`, which writes the defaults and the size of the structure: `mosaic_new` refuses a structure of
   another size (a program compiled with the header of another version).
2. **`mosaic_new`** copies the texts of the options (`sets_text`, `base_dir`, `saved_plan`, …) except `sets_path`, which must stay valid until `mosaic_build`
   has read the file; the callbacks, their `user` pointers and the `stop` flag must live as long as the context. It returns `NULL` only when the memory is short
   or the options were not prepared.
3. **`mosaic_build`** reads the sets file, checks it, plans the memory and expands the functions of the sets. 0 is success; otherwise the message is already
   out (§ 8) and the program usually ends with exit code 2.
4. **`mosaic_prepare(m, quiet)`** prepares the counts and the composition, which come after it: it cuts the work into **units of work** (§ 5), after counting
   the set that is not kept in memory, if there is one (§ 6; its report goes among the messages unless `quiet` is 1). 0 is success; otherwise the message is
   already out.
5. A **composer** walks the candidates for one thread: `mosaic_composer_new(m, cand, skip, user, flags)`. `cand(user, s, len)`, a `MosaicCandFn`, gets each
   candidate (`s` ends with a NUL; a candidate can contain any byte but NUL); `skip(user, n)`, a `MosaicSkipFn` or `NULL`, gets the number of candidates left
   out by the length window and the conditions; `flags` is 0, or `MOSAIC_C_NOFILTER` to measure the composition without the conditions.
   `mosaic_composer_free(k)` frees it.
6. **`mosaic_compose_all`** gives every candidate in a fixed order (§ 3); `mosaic_composer_stop(k)`, also from inside the callback, ends the walk.
7. **`mosaic_free`** releases everything the context made (§ 9).

### The options (`MosaicOptions`)

| field | meaning |
|---|---|
| `size` | written by `mosaic_options_init`; a structure of another size is refused by `mosaic_new` |
| `sets_path`, `sets_text` | the sets file, or the sets as a text (copied by `mosaic_new`; with both, the text is read): one of the two is required (without either, `mosaic_build` fails with `MOSAIC_MSG_NO_SETS`) |
| `base_dir` | the folder that the relative paths of `file(…)` and `text(…)` start from (`NULL`: the folder of `sets_path`, as `#include "x.h"` in C; with `sets_text`, or a `sets_path` without a folder, the current folder of the process) |
| `ram_budget` | bytes the variants of the sets may take; 0 = 80% of the free RAM. Give a fixed value when several machines must take the same choices (§ 5) |
| `saved_plan` | the memory plan of an earlier run (the text of `mosaic_plan_save`): honoured if it belongs to the same sets file (§ 10) |
| `stop` | the program's stop flag, only read: long computations and walks end when it becomes non-zero |
| `message`, `message_user` | every message of the module (errors, warnings, notes) goes to this callback; `NULL`: standard error. The module writes nothing else (§ 8) |
| `on_oom`, `on_oom_user` | memory exhausted: called after the message, just before the process ends (§ 9) |
| `threads` | threads for the module's own parallel work (the index of a text, the collection of the picks, the exact count of `mosaic_count_after_filters`); 0 = all the CPUs |
| `cpu_portable` | 1 = the hash functions use no special instruction of the CPU (for a CPU or a virtual machine that stops with "illegal instruction"); 0 = the SHA instructions when the CPU has them, checked once by `mosaic_new` |
| `renders`, `default_renders` | the renders as a text (one per line) instead of the `[@renders]` section, and those of a file that has no section (`NULL`: `raw`; § 11) |
| `only_set` | the name of a set: the candidates are its elements, as if it were the last set of the file (`stringmosaic --set NAME`); a name that is no set is an error |
| `trace` | `MOSAIC_TRACE_HASHES`: the variants made by the hash functions of the sets keep the string they were computed from, for `mosaic_explain` (one more string per such variant) |

### The view (`MosaicView`)

`mosaic_view(m)` is a small read-only structure, the same pointer until `mosaic_free`, refreshed by `mosaic_build` and `mosaic_prepare`:

| field | meaning |
|---|---|
| `nsets`, `sets_file` | the number of sets of the file, and the sets file that was read |
| `nunits` | the units of work (§ 5) |
| `has_window` | the candidate has a length window (`where len <= 9`) |
| `has_filter` | the candidate has conditions beyond the length, or functions |
| `has_functions` | the candidate has functions: each candidate gives its variants, and `mosaic_count_candidates` counts the candidates before them |
| `streaming` | 1: a set is not kept in memory (§ 6); the fields below describe it |
| `stream_gen` | what that set is: `MOSAIC_STREAM_LINES` (the lines of a file, or elements whose variants are generated on the fly), `MOSAIC_STREAM_COMPOSITE` (a `cross(…)` or a `permute(…)`), `MOSAIC_STREAM_TEXT` (the substrings of a text), `MOSAIC_STREAM_PICKS` (the picks of a pool) |
| `stream_opt` | 1: it is optional, and one more unit has the candidates without it |
| `stream_nch` | its units of work |
| `stream_lines`, `stream_total` | the number of its elements (an estimate for picks): as a whole number, at most 4e18, and as a `long double`, without that limit |
| `stream_varmean`, `stream_varest` | the mean number of variants per element; 1: that mean was measured on a sample, so the count is an estimate |
| `ncand_estimated`, `ncand_relerr` | the count of `mosaic_count_candidates`: 0 exact, 1 estimated, 2 a rough estimate (picks); the relative error of the estimate (0.03 is 3%) |

## 3. The candidates one by one

`mosaic_compose_all(k)` gives the candidates in the order of a walk with one thread: the units of work in the order of their number; with a set that is not in
memory, read once, each of its pieces with every combination of the other sets, and last the candidates without it if it is optional. This is the order of
`stringmosaic --list`.

- **The text of a candidate.** A candidate is bytes. `mosaic_print_text(f, s, len)` writes it as every program should print it: the UTF-8 characters as they
  are, and `\\`, `\n`, `\r`, `\t`, `\xHH` for a backslash, the control characters and the bytes that are not UTF-8, so that a candidate stays on one line
  (`len` below 0: up to the NUL).
- **A string of the program's own.** `mosaic_candidate_ok(m, s, len)` says whether it passes the length window and the conditions on the whole candidate (the
  conditions on its pieces do not apply: the sets did not make it). It is thread-safe.
- **How a candidate was made.** `mosaic_explain(k, st, out, cap)`, only inside the candidate callback, writes one line into `out` and returns its length:

  ```
  pieces: word = sha1("abc"), year = "1990"; separator "-"; tail "!"; direction: reverse
  ```

  A set written in parentheses is shown by its text (`(word uppercase) = "X"`), a list in braces as it is written (`{x, y} = "y"`). A piece made by a hash
  function shows the string it was computed from when the context was created with `trace = MOSAIC_TRACE_HASHES`. `st` is `NULL`, or the cursor of a program
  that reads the pieces of a set itself (§ 6). A program that learns only later which candidate it wanted composes that unit again (§ 5) with a callback that
  compares the strings, calls `mosaic_explain` on the match and then `mosaic_composer_stop`.
- **The assembly in words.** `mosaic_print_sets(m, f)`, `mosaic_print_memory(m, f)` and `mosaic_print_assembly(m, f)` print the summary of
  `stringmosaic --count --explain`: one line per set, the memory plan, how the candidates are assembled. `mosaic_dump(m, f, 1)` prints what `--dump` prints,
  every set with its elements (0: without the elements).

## 4. All the cores: the candidates in blocks of lines

`mosaic_compose_parallel(m, threads, fn, user)` composes every candidate with `threads` threads (0 = all the CPUs; at most 64) and hands the program **blocks
of lines**: each line is a candidate as `mosaic_print_text` writes it, ended by `\n`. Every thread composes whole units of work (§ 5) into a block of its own,
about 1 MB, and hands it out when it is full and at the end, so the program gets big blocks and few calls:

- `fn(user, lines, bytes, nlines)`, a `MosaicBlockFn`, gets whole lines only, and one call at a time (the module holds a lock around it: `fn` needs none). It
  returns 0 to go on, anything else to stop: no block comes after it.
- With 1 thread the lines come in the order of `mosaic_compose_all`. With more, the blocks come in the order in which the threads finish them, and every
  candidate comes once.
- It returns the number of lines handed to `fn`.

`mosaic_compose_to_file(m, threads, out)` is the common case, every candidate into a file with one `fwrite` per block; it returns the lines written, or -1 if a
write failed. `examples/all_strings.c` uses it:

```c
    FILE *out = fopen(argv[2], "wb");
    if (!out) { perror(argv[2]); mosaic_free(m); return 2; }
    long long n = mosaic_compose_to_file(m, argc == 4 ? atoi(argv[3]) : 0, out);   /* each thread writes whole blocks of lines, one fwrite per block */
    if (fclose(out) || n < 0) { fprintf(stderr, "%s: cannot write\n", argv[2]); mosaic_free(m); return 2; }
```

`stringmosaic --out FILE` does the same, with `--threads N`. The threads are made by the module with the stack the composition needs, so the program calls it
from any thread.

## 5. Threads and units of work

The work is cut into **units of work**: `view->nunits` of them, numbered from 0. Their number and their size depend only on the sets file and on the memory
plan, never on the threads, so another run, or another machine, cuts the work in the same way. For the sets in memory they are cut on the fixed components of
the candidate, or on the floating ones when no component is fixed (a `permute`).

- **One composer per thread.** A context is shared by the threads that compose (after `mosaic_prepare` it is only read); each thread has its own composer.
  `mosaic_build` and `mosaic_prepare` must not run on the same context at the same time as anything else.
- **The stack.** The walk is recursive, one level per piece of a candidate: a thread that composes needs `mosaic_compose_stack_bytes(m)` bytes of stack (about
  8 MB). `mosaic_compose_parallel` and the exact count make their threads with it; a program that makes its own threads gives them that stack (the main thread of
  Linux has 8 MB, that of Windows 1 MB).
- **A unit by hand.** `mosaic_compose_unit(k, u)` gives the candidates of unit `u`, also when a set is not in memory (the composer has its own cursor on it, § 6).
  `examples/units.c` composes a range of units, as one of several machines would:

```c
    MosaicComposer *k = mosaic_composer_new(m, on_candidate, NULL, NULL, 0);
    for (long u = first; u < last; u++) mosaic_compose_unit(k, u);
```

- **Several machines.** Each machine reads the same sets file with the same `ram_budget` (a number, not 0: 80% of the free memory differs from machine to
  machine) and composes its share of the units; `mosaic_signature` and `mosaic_content_signature` (§ 10) say that the machines read the same file. Together
  the units give every candidate once, as `mosaic_compose_all`.
- **A sample.** `mosaic_sample_units(m, out)` writes into `out` seven units spread over the work (the start, the middle, the end of each direction), for the
  tests and the measures.

## 6. Sets that do not fit in memory

At most one set is not kept in memory: a `file(…)` of any size (of several, the one that reads the most bytes; the other `file` sets are read into memory), a
set whose variants do not fit in the budget, a `cross` or `permute` too big to be built, a `text(…)`, big picks, or one union of them read part after part. The
view says `streaming`. The elements of that set are read or generated a few at a time, and `mosaic_prepare` cuts it into `view->stream_nch` chunks, which are
the units of work; when the set is optional one more unit, the last, has the candidates without it. `mosaic_compose_unit`, `mosaic_compose_all`,
`mosaic_compose_parallel` and the counts do all of this by themselves.

A program that wants the elements themselves (to load them on a device, § 12) reads them with a cursor, a `MosaicStream`:

- `mosaic_stream_open(m, expand)` makes the cursor of one thread (`expand` 1: the pieces are the variants after the functions of the set; 0: its elements as
  they are) and `mosaic_stream_close(st)` frees it.
- `mosaic_stream_run(st, u, piece, user)` walks the chunk `u` and calls `piece(user, p)`, a `MosaicPieceFn`, for each of its pieces; `mosaic_stream_stop(st)`,
  from inside `piece`, ends the walk (when the composer that the pieces feed has stopped).
- `mosaic_compose_piece(k, p, owner)` gives the candidates around one piece, where `owner = mosaic_stream_owner(m, u)` is the set the pieces of the chunk come
  from, and `mosaic_compose_skip(k)` those without the set.
- `mosaic_stream_sample(m, out, max)` writes into `out` up to `max` pieces spread over the whole set, as strings that the program frees, and returns how many
  (for the tests and the measures).

**The memory budget.** For each set that has functions the module computes the variants within `ram_budget`: if they fit the set is in memory; if not, and
the set can be streamed, only its starting elements are kept and the variants are made on the fly, one element at a time (the summary of the tool says
`generated on the fly`). Otherwise `mosaic_build` fails with a message of code `MOSAIC_MSG_MEMORY_LIMIT`, and the program can say how to raise its budget.
`mosaic_print_memory` prints the plan.

## 7. How many candidates

- `mosaic_count_candidates(m)` is the number of candidates **before** the length window and the conditions of the candidate: a closed form for the sets in
  memory, no enumeration; by the mean variants per element for a set that is not in memory; an estimate for big picks (`view->ncand_estimated`).
- `mosaic_count_after_filters(m, opts, result)` is the number **after** them, the candidates a program will really get: **exact** when the number before them
  is at most `exact_limit` (or `force_exact` is 1), composed and counted by all the threads of `MosaicOptions.threads`; otherwise **estimated** on a sample of
  the units (`sample` candidates, a fixed `seed`, so the same file always gives the same answer), with its relative error. `opts` is `NULL` for the defaults
  (`exact_limit` 1e8, `sample` 1e6), or a `MosaicCountOptions` from `mosaic_count_options_init`; the function returns 0, or -1 for options that did not come
  from it.
- `mosaic_count_describe(result, num, ncap, rest, rcap)` gives the words, the same in every program: the number (`2`, `about 1.2e9`) and the note
  (`after the conditions; 6 before`, `estimated on a sample of …, error about 3%`).
- `mosaic_format_count(x, digits, whole, out, cap)` writes a number as a person reads it: whole below a million, and below 2^64 when `whole` is 1, otherwise
  with `digits` significant digits (`1.2e9`).

`examples/count.c`:

```c
    MosaicCountOptions co; mosaic_count_options_init(&co);
    co.exact_limit = 1e9L;                                           /* compose and count exactly up to a billion candidates before the conditions, otherwise estimate */
    MosaicCountResult r; mosaic_count_after_filters(m, &co, &r);
    char num[96], rest[400]; mosaic_count_describe(&r, num, sizeof num, rest, sizeof rest);
    printf("before the conditions: %s%.0Lf\n", r.before_estimated ? "about " : "", r.before);
    printf("candidates: %s%s%s%s\n", num, *rest ? " (" : "", rest, *rest ? ")" : "");
```

The result, a `MosaicCountResult`, has the two numbers, `before` and `after`, and says how good they are: `filtered` (there is a window or a condition),
`functions` (the candidate has functions: the words say `after the functions and the conditions`), `estimated` and `relerr` (`after` is an estimate, with this
relative error), `before_estimated` and `before_relerr` (the same for `before`), `sample` and `sample_units` (the candidates and the units of the sample), `bound`
(none of the sample passed: `after` is an upper bound), `stopped` (a stop was requested: the answer is incomplete), `counted` (no window and no condition, but
`before` was an estimate and `force_exact` had the candidates composed and counted).

## 8. Messages and errors

The module never writes on its own: every message (errors, warnings, notes, reports) goes to `MosaicOptions.message`, a `MosaicMessageFn`, one call per line, or
to standard error when it is `NULL`. A `MosaicMessage` has:

- the `level`: `MOSAIC_LEVEL_ERROR`, `_WARNING`, `_NOTE`, and `_INFO` for the reports;
- a `code` for the messages a program may want to complete with its own advice: `MOSAIC_MSG_NO_SETS`, `MOSAIC_MSG_CANNOT_OPEN`, `MOSAIC_MSG_MEMORY_LIMIT`,
  `MOSAIC_MSG_SAVED_PLAN`, `MOSAIC_MSG_OUT_OF_MEMORY`, and `MOSAIC_MSG_GENERIC` for all the others;
- the `line` of the sets file that the message is about (0: none);
- `first`: 1 for the first line of a message, 0 for a line that goes on with it;
- the `text` of the line, without the newline.

An error in the sets file says where, with a mark under the place:

```
sets: line 3, column 20: syntax error
  [b] bogus_function {y}
                     ^
```

`examples/count.c` keeps the errors and the warnings, leaves out the notes, and adds its own advice to one code:

```c
typedef struct { int errors, warnings; } Seen;
static void on_message(void *user, const MosaicMessage *msg) {      /* every message of the module comes here, one line at a time */
    Seen *seen = (Seen *)user;
    if (msg->first && msg->level == MOSAIC_LEVEL_ERROR) seen->errors++;
    if (msg->first && msg->level == MOSAIC_LEVEL_WARNING) seen->warnings++;
    if (msg->level > MOSAIC_LEVEL_WARNING) return;                   /* the notes and the reports are left out */
    fprintf(stderr, "%s\n", msg->text);
    if (msg->first && msg->code == MOSAIC_MSG_MEMORY_LIMIT) fprintf(stderr, "(this program has no option for a bigger budget: give it more free memory)\n");
}
```

The functions that can fail return an error code and have already sent the message: `mosaic_build` and `mosaic_prepare` (0 or not), `mosaic_new`
(`NULL`). The tool `stringmosaic` ends with exit code 2 for an error in the options, in the sets file or in writing the candidates, 3 when it cannot make a
context, 1 when the memory runs out (§ 9).

A program that reads numbers for its own options can read them as the tool does, with the same messages.
`mosaic_read_number(opt, text, kind, lo, hi, &value, msg, cap)` reads the whole `text` as a number from `lo` to `hi` and returns 0, or -1 with the message in
`msg` (`--list expects a whole number from 1 to 1e18 (found "abc")`). `kind` is `MOSAIC_NUM_WHOLE` (digits only), `MOSAIC_NUM_REAL` (also `0.5`, `1e8`) or
`MOSAIC_NUM_MB` (megabytes above 0, also `512k`, `2g`).

## 9. Memory and stopping

- **Out of memory** is the one fatal error: the module sends the message (code `MOSAIC_MSG_OUT_OF_MEMORY`) to the context that was working, calls its
  `on_oom(on_oom_user)`, where the program can save what it must, and ends the process with exit code 1. Every other error is a return code.
- **`mosaic_free`** releases everything the context made, also the composers, the cursors and the device plans still open: close them before it, or not at all.
  The module keeps nothing outside its contexts, so a callback of one context can make, use and free another one.
- **Stopping.** `MosaicOptions.stop` points to a flag of the program, only read: the build, the counts and every walk end soon after it becomes non-zero.
  `mosaic_composer_stop(k)` ends the walk of one composer, also from inside its callback; `mosaic_stream_stop(st)` the chunk being read.

## 10. Resuming a run

A program that composes a long run in units can save which units are done and resume later, on the same machine or on another one, as long as the work is cut
in the same way:

- `mosaic_signature(m)` is the signature of the **configuration**: which sets, which functions, how the work is cut. It is computed on the text of the file
  without its comments, its empty lines and the spaces at the ends of the lines (a file with its lines broken elsewhere has the same signature; one with other
  words has another, even when they mean the same).
- `mosaic_content_signature(m)` is the signature of the **content**: the elements, or a sample of a streamed file, of the texts, of the picks. A program saves
  both signatures with the units done, and resumes only when both are the same.
- `mosaic_plan_save(m)` gives the memory plan as a text that the program frees (lines that start with `PLAN ` or `TEXT `, with a hash of the sets file): which
  sets are in memory and which are made on the fly. Given back in `MosaicOptions.saved_plan`, it is honoured if it belongs to the same file (otherwise a note of
  code `MOSAIC_MSG_SAVED_PLAN` says that a new plan is made), so the run cuts the same units even if the free memory has changed.

## 11. The renders

`[@renders]` (`LANGUAGE.md` § 8) lists the forms in which a program uses every candidate: one chain of functions per line (`raw`, `sha256 uppercase`,
`reverse`…), applied to the whole candidate. The module reads them (or the text of `MosaicOptions.renders`, which replaces the section; `default_renders` when
the file has none) and numbers them from 0. The composer gives each candidate as it is; the program asks for its renders, from any thread:

- `mosaic_render_count(m)` is the number of renders (at least 1) and `mosaic_render_name(m, id)` the canonical text of one (`sha256 uppercase`).
- `mosaic_render(m, id, s, len, out, cap)` writes the render of the candidate `s` into `out` and returns its length, or -1 when `cap` is less than
  `mosaic_render_maxlen(m, id, len)`, the bytes that `out` needs for a candidate of `len` bytes.
- `mosaic_render_steps(m, id, &steps)` gives the steps of a render and returns their number (0: `raw`), for a program that recognizes some chains and computes
  them in a faster way of its own. A `MosaicRenderStep` has `op`, the function (`MOSAIC_RS_HASH`, `MOSAIC_RS_UPPER`, … one `MOSAIC_RS_*` for each); `a`, its
  number (of a `MOSAIC_RS_HASH` the digest: `MOSAIC_HASH_MD5`, `MOSAIC_HASH_SHA1`, `MOSAIC_HASH_SHA256`, `MOSAIC_HASH_SHA512`); `text`, its text (the character
  of a `pad`, the table of a `replace`); `expr`, when it is not `NULL`, the calculation on the string that takes the place of `a` (`len + 2`); `code` is the
  module's. `mosaic_render_step(m, step, s, len, out, cap)` applies one step, as `mosaic_render` applies all of them.

## 12. A device: `stringmosaic_device.h`

A GPU kernel can compose the candidates by itself, so that only tables and tasks cross the bus. The module gives the program a **plan** with the strings and
the tables, the **tasks** that say which candidates to compose, and the **decoder**, the code that builds a candidate on the device. How the sets are put
together stays in the module.

**The plan.** `mosaic_device_prepare(m, &limits)`, after `mosaic_prepare`, always returns a `MosaicDevicePlan`, which `mosaic_device_free` frees. The
`MosaicDeviceLimits` say what the kernel supports: `MosaicDeviceLimits.max_backbone` pieces in a task (at most `MOSAIC_DEVICE_MAX_TASK_IDS`),
`MosaicDeviceLimits.max_pieces` pieces in a candidate (at most `MOSAIC_DEVICE_MAX_PIECES`) and `MosaicDeviceLimits.max_len` bytes in a candidate (the decoder
builds it in a buffer of `MOSAIC_DEV_BUF` bytes). The fields of the plan:

| field | meaning |
|---|---|
| `why` | empty when the assembly can go to a device; otherwise the reason why not (functions of the candidate, conditions beyond the length, the limits of the kernel), and the other fields are not to be used |
| `nstrings`, `blob`, `blobn`, `eoff` | the strings (the elements of the sets, the separators, the tails), numbered from 0, all in `blob`, of `blobn` bytes: the string *i* is at the offset `eoff[2 * i]` and has `eoff[2 * i + 1]` bytes |
| `idstr` | `idstr[i]` is the string *i* itself, for the program |
| `maxlen` | the bytes of the longest candidate |
| `stream_cap` | with a set that is not in memory (§ 6), the bytes of the longest of its pieces that fits on the device (the longer ones are composed on the CPU); 0 without such a set |
| `meta`, `nmeta`, `cnt`, `ncnt` | the two tables of the decoder and their numbers of words: the program copies them to the device as they are. The decoder never reads `meta[MOSAIC_DEVICE_META_HOST0]` and `meta[MOSAIC_DEVICE_META_HOST1]`: the program may use them |
| `completions` | `completions[np]` is the number of candidates that *np* pieces give, with the floating sets and the tails that the decoder puts around them |
| `priv` | the module's |

**The tasks.** A task names a separator and the pieces of the sets in their place, those that are not `floating(…)`; the decoder puts the floating sets and
the tails around them. A task fixes the pieces of all those sets but one, the largest of those that the unit of work leaves free, and the device goes over the
elements of that one by itself. With `cross(colours, numbers)`, 3 colours and 100000 numbers, there is one task for each colour and separator (more than one,
when the numbers are cut into units of work): it names the colour, the first number and how many numbers follow each other from there.

- `mosaic_device_unit(m, plan, unit, fn, user)` calls `fn(user, ids, np, sep_id, first, run, m)`, a `MosaicTaskFn`, for each task of a unit of work. The ids
  are those of the strings of the plan: the *np* pieces, in `ids[0 .. np - 1]`, and the separator. The device goes over the *m* strings from `ids[run]` to
  `ids[run] + m - 1`, so the task has `m * completions[np]` candidates. *first* is 1 for the first direction and separator of the candidate, the only ones that
  give the candidates of fewer than two pieces. The callback returns 1 to stop, and `mosaic_device_unit` returns 1 when the callback or a stop request ended it.
- `mosaic_device_stream(m, plan, base, n, fn, user)` gives in the same way the tasks of *n* pieces of a set that is not in memory, which the program has loaded
  on the device after the strings of the plan, with the ids `base .. base + n - 1`.
- `mosaic_device_task(t, base, ids, np, sep_id, first, run, m, r0, n)` writes the `MOSAIC_DEVICE_TASK_WORDS` words of a task as the decoder reads them (their
  places are `MOSAIC_DT_BASE`, `MOSAIC_DT_NP`, `MOSAIC_DT_SEP`, `MOSAIC_DT_FIRST`, `MOSAIC_DT_R0`, `MOSAIC_DT_N`, `MOSAIC_DT_RUN`, `MOSAIC_DT_M` and, for the
  ids, `MOSAIC_DT_IDS`). The device numbers the candidates of all the tasks with one index: the candidates `r0 .. r0 + n - 1` of this task get the indexes
  `base .. base + n - 1`, so the program can also cut a task into several.

**The decoder.** `mosaic_device_source()` is its text in OpenCL C, which also compiles as CUDA C++ through a header that maps the OpenCL words. The program
pastes it before its kernel, which calls `mosaic_dev_build` with an index, the tasks and the tables and gets the candidate of that index, if there is one and the
length window keeps it (the comments of the decoder say the rest).

**On the CPU.** A candidate that the device found is composed again by a composer, for `mosaic_explain`:
`mosaic_compose_prefix(k, p, l, n, sep, seplen, first_cell)` gives the candidates around *n* pieces, `p[0 .. n - 1]` (their lengths in `l[0 .. n - 1]`, or
`NULL`), with a separator: the pieces of a task are the strings `idstr[…]` of its ids. `mosaic_composer_hook(k, hook)` is for checking the tasks:
`mosaic_compose_unit` then calls `hook(user, p, l, n, sep, seplen, first_cell)`, a `MosaicPrefixFn`, with the pieces that the tasks of the unit name, instead of
composing the candidates (`NULL`: the candidates again).

## 13. The other headers

- **`stringmosaic_hash.h`**, the hash library, a component of its own that needs only the C library: MD5, SHA-1, SHA-256, SHA-512 of a block or of a text,
  with no allocation; SHA-1 and SHA-256 also on the SHA instructions of the CPU, chosen once (`mh_cpu`). A program that wants the same digests as the module
  includes it (its functions are static).
- **`stringmosaic_testing.h`**, the knobs of the tests (`mosaic_set_test_options`: the mode of the index of a text, the budget and the units of the
  picks): not part of the stable interface.

## 14. Known limits

- **Compilers and systems.** GCC and Clang on Linux, Clang on macOS and MinGW-w64 on Windows: the workflow of the repository builds and tests them. MSVC is
  not supported (§ 1).
- **The paths on Windows** are UTF-8 for the module, which opens the files with `_wfopen` in UTF-16.
- **At most one set** is not kept in memory (§ 6), and a candidate cannot contain a NUL byte (§ 2).

## A. Inside the module

The public headers are in `include/`, the rest in `src/`. `src/stringmosaic.c` includes every part in the order of the pipeline (no part includes
another one): the base and the types; the lexicon and the syntax tree; the expressions and their evaluation; the functions of the sets; the header, the binder
and the readers of the file; the build; the composition and what the program reads. All the functions except the public ones are `static`: the library exports
only names that start with `mosaic_`.

| file | content |
|---|---|
| `stringmosaic.h` | **the public interface**: the opaque context, `MosaicOptions`, the read-only `MosaicView`, the composer, the parallel composition, the streamed set, the memory plan, the counts, the renders |
| `stringmosaic_device.h`, `stringmosaic_testing.h`, `stringmosaic_hash.h` | the device, the knobs of the tests, the hash library (§ 12, § 13) |
| `stringmosaic.c` | the module: one C file that includes every part below, in this order |
| `stringmosaic_cli.c` | the command-line tool `stringmosaic`, the complete example of a program (only the public interface) |
| `mosaic_sys.h`, `mosaic_unicode.h`, `mosaic_mem.h`, `mosaic_util.h` | **the base**: threads, CPUs, free RAM, readahead; the Unicode tables (generated by `tools/gen_unicode.py`); the memory of a context, which `mosaic_free` gives back; allocations, UTF-8, the text of a candidate on one line, lines of files |
| `mosaic_types.h`, `mosaic_picktypes.h` | internal data types (sets, steps, composites, partitions; pools, plans, pick expressions) |
| `mosaic_ctx.h`, `mosaic_state.h` | **the context** `MosaicCtx`: all the state in one structure; the state of the sets as short names (`SET`, `NEL`, `STEPS`, … macros on the context `sx` of the function) |
| `mosaic_internal.h` | what the files share: the messages, the prototypes of the few calls that go back to a later file, the small hot-path helpers, the context in use by a thread |
| `mosaic_lex.h` | **the lexicon**: the characters of a name, the words of the language (one table), the quotes and the escapes, the comments, the brackets, the tokens, the lines of the file, the messages with line, column and a mark |
| `mosaic_ast.h` | **the syntax tree**: the parser of the grammar (`LANGUAGE.md` § A; recursive descent and precedence climbing; no name resolved), one arena per tree |
| `mosaic_regex.h` | the regular expressions of `matches` (linear time) |
| `mosaic_pickcond.h`, `mosaic_pieceexpr.h` | **the expressions** of the conditions and their evaluation, on an object of a pick, on the text of an element, on a piece of a text |
| `mosaic_onefn.h`, `mosaic_steps.h` | the functions that give one string (one code for the sets and the renders); the steps of the functions of a set |
| `mosaic_strings.h`, `mosaic_sets.h`, `mosaic_text.h` | a table of strings, each once; **the sets in memory**; the `text(…)` source |
| `mosaic_plan.h`, `mosaic_expand.h`, `mosaic_pushdown.h`, `mosaic_functions.h`, `mosaic_pipeline.h` | the memory plan; the variants of the elements and the partitions; a `where` used while the strings are made; the functions; the pipeline of a set |
| `mosaic_pickpool.h`, `mosaic_header.h`, `mosaic_bind.h`, `mosaic_render.h`, `mosaic_pickset.h`, `mosaic_combread.h`, `mosaic_reader.h` | the pools and the picks; the header of a set; **the binder** (the names resolved, the types checked, the tree lowered to what the evaluators read); the renders; the picks as written and the `sep` lines; the lines under a composite and those of the candidate; **the reading of the file** |
| `mosaic_build.h`, `mosaic_pickplan.h`, `mosaic_composite.h`, `mosaic_pickengine.h` | the build of the sets; the plans of a pick; the composites, in memory or on the fly; the engine of the picks |
| `mosaic_sig.h`, `mosaic_stream.h` | the view, the signatures, the saved plan, the reports; the streamed set |
| `mosaic_count.h`, `mosaic_compose.h`, `mosaic_countf.h` | the count in closed form; **the composer** (the candidates of a unit, of a piece of the stream, of the whole run, and in blocks of lines by several threads); the count after the conditions |
| `mosaic_device.h`, `mosaic_device.cl`, `mosaic_device_cl.h` | the assembly for a device: the tables, the tasks, the decoder in OpenCL C and the same text as a C string (generated by `tools/gen_device_cl.py`) |
| `mosaic_api.h` | `mosaic_new`, `mosaic_build`, `mosaic_free` and the options |

**The prefixes of the names**, in the order of the files: `mosaic_` the public interface and the top-level functions; `sys_`, `mem_`, `u8_`, `sb_`, `mh_` the base
(the system, the memory of a context, UTF-8, the buffers of text, the hash functions); `lx_` the lexicon; `ast_`, `ap_` the syntax tree and its parser; `rx_` the
regular expressions; `pe_` the expressions and the engine of the picks; `px_` the pieces of a text; `nx_` the numeric arguments of the functions; `fn_` the functions that give one string;
`set_`, `si_` the sets in memory; `tx_` the texts; `plan_`, `ram_` the memory plan; `exp_`, `part_` the expansion and the partitions; `wb_`, `comb_prune_` the
pushdown of a `where`; `fx_` the functions; `hc_`, `bh_`, `ls_` the header and the reader of the lists; `bd_` the binder; `rn_`, `ch_` the renders and their
chains; `pk_` the picks as written; `comb_`, `union_`, `filt_` the lines under a composite and the conditions of the candidate; `hdr_`, `asm_` the reader of the
file; `lz_` the composites generated on the fly; `src_`, `stream_`, `st_` the streamed set; `cm_`, `cn_`, `cf_`, `dv_` the composer, the count, the count after
the conditions, the device; `sg_` the signatures.
