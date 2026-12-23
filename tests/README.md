# The tests of StringMosaic

Run them from the folder of the module (they need Python 3 and a C compiler):

```
make test                 the quick tier, a few minutes
make test-full            the quick tier, then the slow and random suites
make SAN=asan test        the quick tier on the tool built with AddressSanitizer and UBSan
ctest --test-dir build    with CMake (cmake -B build && cmake --build build): the quick tier on the tool that CMake built
python3 tests/run_tests.py [quick|full|slow|mut] [--only NAME,NAME] [--tool STRINGMOSAIC]
```

The last line is what the others run; `slow` (the error of the estimates) and `mut` (the mutations) are described at the end. Every test can also be run alone:
its first lines say how. The catalog, with the tier and the kind of every test, is at the top of `run_tests.py`.

**Python 3.13.** `t_unicode` compares the Unicode tables of the module (Unicode 15.1.0) with Python's `unicodedata`, which has that Unicode in Python 3.13: with
another Python the test is skipped, and says so.

**How the tests check.** Almost every test compares the module with an independent reference written in Python (the candidates of a set, of a composite, of a pick, of a
text: `ref_text.py`), or with Python's `re`, `hashlib` and `unicodedata`.

**The language suites** (kind `lang`) take as their first argument a program that reads a sets file with the options of the tool they use (`--sets`, `--list N`,
`--count`, `--count-exact`, `--count-limit`, `--count-sample`, `--quiet`, `--explain`, `--ram-budget`, `--threads`, the knobs of the picks `--pick-*`). A program
that uses the module can run them on itself through a small script that translates the options it reads differently. The tests of kind `tool` need the tool itself
(`--dump`, `--set`, `--out`, `--contexts`, `--text-mode`, `--help`); those of kind `none` read the sources and build the module, its
examples or `api_check.c` with the compiler (`$CC`, or `cc`).

## quick

| test | what it covers |
|---|---|
| `t_syntax` | the syntax: lists, the sources with their parts, the functions and the `where` after them, escapes, counts, names, every error message |
| `t_functions_random` | the functions of the sets written by hand (case, leet, remove, swap, change, insert, replace, substring, where, cross / permute / floating / sep, tails and separators, ranges), against Python references (random cases) |
| `t_onefn` | the one list of functions that give one string (`ref_onefn.py`, the same in `[@renders]`): each with `only` in a set against a Python model; the halves, the errors |
| `t_lenargs` | the numbers of the functions as calculations on the element (`len`, `bytes`, `count(…)`), against the same function written with the number; `--count` and `--list` agree, in memory and streamed |
| `t_alt_stream` | files, texts and ordinary members as alternatives in a union read part after part; which file is streamed and which read into memory |
| `t_functions9` | `substring` with START, `interleave`, `pad`, `md5`/`sha1`/`sha512`, against a Python reference |
| `t_unicode` | `len`, the length window, the predefined sets of characters (the simple and the extended ones) and the functions of case on whole UTF-8 characters, against Python's `unicodedata` (Python 3.13) |
| `t_examples` | every checked block of `docs/LANGUAGE.md` and of `docs/TOUR.md` (`#> elements:` in the order of `--list`, …; the files it names on the command line too) |
| `t_regex` | `matches("…")` against Python's `re` |
| `t_list`, `t_list_stream` | `--list` against a Python model of the composition (directions, separators, tails, floating sets, the length window, the conditions), a big set walked by the units in pieces; a streamed set read once, piece by piece |
| `t_robust` | robustness of the reader |
| `t_win` | numbers beyond 2^31 (`long` is 32 bits on Windows), paths outside ASCII |
| `t_pick_guess` | a pick whose count is only a guess: generated on the fly, not collected in memory |
| `t_like`, `t_count`, `t_cond`, `t_classes` | `like`, `count(SET)`, the language of the conditions, the classes of the partitions, against Python models |
| `t_count_filters` | `--count` after the length window and the conditions of the candidate (exact, estimated beyond `--count-limit`, `--count-exact`), the note of `--list` |
| `t_estimate` | the estimate of the number of candidates of a pick, against exact counts |
| `t_filters_pieces` | the conditions of the candidate on its pieces (the name of a component is the piece it gave to the candidate): random configurations against a Python model that composes and filters, the errors, `--count` |
| `t_names` | the names chosen by the user (sets, columns, classes) in any case, also outside ASCII; a name defined twice in two cases; the elements keep their case |
| `t_pickset` | the picks (`pick N from POOL`, copies, `with replacement`, `where`, `sep`, `sep … at`, `ascending`, `cross` pools, `per`) against a Python model |
| `t_pushdown` | a `where` right after `substring(…)` or a `cross` used during the generation |
| `fuzz_picks` | random pick files that must work or give a clean error |
| `fuzz_cross` | random crosses (optional, repeated and floating components, sep, `sep … at`, tail, directions, functions, where lines on the columns, sep, tail, pieces and the text), each as the candidate, as a set that another set uses and as that set generated on the fly: the same strings three ways |
| `t_stringmosaic` | the tool: the examples of the guide with `--dump` and in 4 contexts at once (`--contexts`: with the tool built `tsan`, no race; built `asan`, the memory of the module), `--set`, `--dump`, `--help` (and `README.md` names its options, and no other); `--out` (with `--threads 1` the lines of `--list` in their order, with more threads the same lines, on every block of the guide, a streamed set, a full disk) |
| `fuzz_text` | `text(…)` on random texts against `ref_text.py`, in its three modes (`--text-mode`) |
| `t_readers` | the readers of the sets file as a table form × place: how a thing is written (a list with `range`, a set in parentheses, a quoted name…) and where (`in`, `sep`, `change`, an argument…); it also checks that the word table of the lexicon (`mosaic_lex.h`) is in alphabetical order |
| `t_expr` | the grammar of `docs/LANGUAGE.md` § A by its results: random conditions on the text of an element, written with random spaces, capitals and parentheses, must keep the words that a Python model of the same expression keeps (the precedence of the operators, the signs, the arithmetic, `case`, `in`, `like`, `count`); the syntax errors with their line, their column and the `^` |
| `t_bind` | the binder of the conditions (`mosaic_bind.h`) and the builder of the sources (`mosaic_header.h`): hand-written sets files with every function of the table of the conditions, every level and every kind of text; every row of the table of the words of a header, the sets of their own and the checks of a header. A case accepted must give the candidates and the summary of its sets recorded in `t_bind.golden`; a case refused must give its message at its line, with the `^` under the place |
| `t_canon` | the two signatures of a file (`mosaic_sig.h`, what a host keeps to resume a walk), as `--explain` prints them: the comments, the empty lines, the places where the lines are broken and the folder of the file do not change them; what changes the candidates, their order or the units does |
| `t_nostate` | on Linux: no writable data (one per-thread pointer allowed by name), no variable of the environment, only `mosaic_` symbols exported, `stringmosaic_hash.h` compiles alone; the module builds alone with its `Makefile` from a copy of its folder under another name (`StringMosaic-main`), with a relative `BUILD` where `make` runs; `examples/minimal.c` links with the library alone; the tool and `api_check.c` call every function of the public headers, the hash library included; the generated files are up to date |
| `t_api` | on Linux: `api_check.c`, the public interface from a program: the messages, the saved plan, the memory that runs out, and every function of the public headers that the tool does not call, with what the header and `docs/INTEGRATION.md` say it gives (the units, `mosaic_explain`, the renders, `mosaic_compose_parallel`, the signatures, the stream, the device, the hash library); `alloc_check.c`: no function and no condition asks for memory at every word or candidate, which would make the threads wait for each other |
| `t_integration` | how a program uses the module: every example of `examples/` builds the shortest way with `-Wall -Wextra` and no warning and gives the candidates of the tool (in a file with all the cores, counted, by units as two machines would); every block of C code of `README.md` and of `docs/INTEGRATION.md` is a piece of an example; with `cmake`, the module, the examples with `add_subdirectory` and a program with `FetchContent` |
| `t_module_docs` | the documents describe the public interface as it is: the tables of `MosaicOptions` and of `MosaicView` in `docs/INTEGRATION.md` have exactly their fields, its section on the device names only fields of `MosaicDevicePlan`, and every `mosaic_*`, `Mosaic*`, `MOSAIC_*` name and `Struct.field` that a document or a comment writes exists; the guide names the version of `stringmosaic.h`, and no document tells what the module was |
| `t_guide` | the guide read as text: its sections numbered in order, every `§` it cites (and every one the other files cite right after its name) is one of its sections, every link to one of its sections (`LANGUAGE.md#…`, the tour) finds its heading, every rule of the grammar (its appendix) has an example written as it is in a checked block |

## full (adds the slow and random suites)

| test | what it covers |
|---|---|
| `t_utf8`, `t_bridge`, `t_replace` | UTF-8 elements, the bridge picks → sets, `replace` |
| `t_partitions` | the classes of the pieces of an element (`classes`, `units`, `extract`, `drop`, `substring … where`), by hand and against a Python reference, in memory and streamed |
| `t_picks_random`, `t_pick_words`, `fuzz_pickrules` | thousands of random pools and rules against a brute-force reference; pools of words with functions |
| `t_picks_doc` | every pick example of the guide (§ 6) |

## The tools for who changes the language

The language must not change by accident: a sets file must give the same candidates, the same counts and the same messages, except
where a change says otherwise. The suites check it, and these tools check the suites, the estimates and the speed; `make test` runs none of them.

**The mutations** (the tests of the tests). `mut_sets.py` (the functions of the sets, the composites, the candidate, the readers, `--list`),
`mut_pickset.py` (the picks as written, the error of their estimate), `mut_picks.py` (the bounds of the engine of the picks) and `mut_partitions.py` (the classes and the partitions)
each break one line of the sources at a time, in a copy of the module, rebuild the tool and run the suites that must notice it: every mutation must be found by at
least one failing suite. `mutlib.py` is their machinery: it first runs the suites on the unchanged module (they must pass), then the mutants side by side, one
every two cores. `python3 tests/run_tests.py mut` runs the four (about an hour), `python3 tests/mut_sets.py NAME` one mutation. A mutation that survives is a hole
in the tests, or a mutation that changes nothing (then it is commented out with the reason); a text that is no longer in the sources is reported as STALE and the
script must be updated with the code.

**The error of the estimates.** `t_estimate_seeds.py STRINGMOSAIC [SEEDS]` estimates hard picks whose exact count is known (the 10 cards and the 7 pairs of the
guide, rules that cut only at the end, two picks collected in memory) with SEEDS seeds each (`--pick-seed`, default 50) and counts how often the estimate is farther from
the exact count than 1, 2 and 3 times the error it declares: for an honest error about 32 %, 5 % and less than 1 %. `python3 tests/run_tests.py slow` runs it (about 20
minutes).

**The measures.** `bench.py STRINGMOSAIC` times the tool on fixed inputs (generated once, with a fixed seed): reading and expanding big sets, chains of functions,
composites in memory, streamed files, texts, picks, conditions, and every candidate written into a file with `--out` with one thread and with all of them. It keeps
a fingerprint of every output: a faster module that gives other candidates is reported as DIFFERENT. `--out FILE.json` saves a run, `--compare FILE.json` compares
with it (more than 10% slower: REGRESSION).
