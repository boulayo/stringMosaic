# StringMosaic

[![test](https://github.com/boulayo/stringmosaic/actions/workflows/test.yml/badge.svg)](https://github.com/boulayo/stringmosaic/actions/workflows/test.yml)

*Versione italiana: [README.it.md](README.it.md).*

StringMosaic turns a short description of a list of strings into the strings themselves. You write a **sets file**: sets of words, the functions that
transform them (`capitalize`, `leet`, `replace`, `md5`…), how they are put together (`cross`, `permute`, picks from a pool, the substrings of a text) and
the conditions they must meet. StringMosaic produces every string the file describes, the **candidates**, already assembled, using all the cores of the machine.

It is a C library with no dependencies beyond the C library and threads (one source file to compile, `src/stringmosaic.c`) and a command-line tool,
`stringmosaic`. A program can use it to write every candidate into a text file, to count them, or to receive them one by one and do what it wants with them.

## An example

The sets file `examples/hello.txt`:

```sets
# hello.txt - a first sets file: two names, a year that may be missing, with or without a separator
[name] {anna, marco} capitalize
[year] {1990, 2024}
[candidate] cross(name, year?)
  sep {"", "-"}
  where len <= 9
```

```
$ stringmosaic --list 100 --quiet examples/hello.txt
anna
anna1990
anna-1990
anna2024
anna-2024
marco
marco1990
marco2024
Anna
Anna1990
Anna-1990
Anna2024
Anna-2024
Marco
Marco1990
Marco2024
```

`capitalize` adds `Anna` and `Marco` to the names, `year?` may be missing, `sep` puts `""` or `-` between the pieces, and `where len <= 9` leaves out
`marco-1990` and the other strings of ten characters: 16 candidates out of 20. [`docs/TOUR.md`](docs/TOUR.md) shows the language in ten short examples,
enough to write a first sets file; [`docs/LANGUAGE.md`](docs/LANGUAGE.md) is the whole guide, with an example for every rule (the tests run them all).

## Try it in a minute

```
git clone https://github.com/boulayo/stringmosaic
cd stringmosaic
make
build/stringmosaic examples/hello.txt
```

`make` needs a C compiler (GCC or Clang; MinGW-w64 on Windows) and builds `build/libstringmosaic.a` and `build/stringmosaic`. The tool:

```
stringmosaic my_sets.txt > all.txt                   every candidate, one per line, with all the cores (--threads N: N threads; --threads 1: in the order of --list)
stringmosaic --list 100 my_sets.txt                  the first 100 candidates (a newline in a candidate is written \n, a byte that is not UTF-8 \xHH)
stringmosaic --out all.txt my_sets.txt               every candidate into all.txt, and how many on stderr
stringmosaic --count my_sets.txt                     how many candidates pass the conditions ("candidates: N" on stdout, "about N" for an estimate; --count-exact, --count-limit N, --count-sample N)
stringmosaic --set word --list 10 my_sets.txt        the set word alone: its elements after its functions
stringmosaic --explain --count my_sets.txt           also the memory plan and how the candidates are assembled
stringmosaic --dump my_sets.txt                      every set with its role and its elements
```

Also `--quiet` (only the results, the errors and the warnings: no summary of the sets on stderr, no notes), `--sets FILE`, `--ram-budget MB` (the memory the sets may take; default 80% of the free RAM),
`--threads N` (0 = all the CPUs, the default), `--version` and `--help` (`--help-tests`: the options for the tests of the module).

## Use it in a program

The shortest way is to compile the module together with the program:

```
cc -I stringmosaic/include stringmosaic/src/stringmosaic.c app.c -lm -lpthread
```

With CMake, `add_subdirectory(stringmosaic)` (or `FetchContent`) and `target_link_libraries(app stringmosaic)`. This is the heart of
`examples/all_strings.c`, which writes every candidate of a sets file into a text file with all the cores:

```c
    MosaicOptions o; mosaic_options_init(&o);
    o.sets_path = argv[1];
    MosaicCtx *m = mosaic_new(&o);
    if (!m) return 3;
    if (mosaic_build(m) || mosaic_prepare(m, 1)) { mosaic_free(m); return 2; }
    FILE *out = fopen(argv[2], "wb");
    if (!out) { perror(argv[2]); mosaic_free(m); return 2; }
    long long n = mosaic_compose_to_file(m, argc == 4 ? atoi(argv[3]) : 0, out);   /* each thread writes whole blocks of lines, one fwrite per block */
```

[`docs/INTEGRATION.md`](docs/INTEGRATION.md) is the guide for a program: the life of a context, the candidates one by one or in blocks of lines, the threads,
the units of work (to share the work among threads or machines), the sets that do not fit in memory, the counts, the messages and the errors, resuming a
run. The examples in [`examples/`](examples) compile as they are: `minimal.c`, `all_strings.c`, `count.c`, `units.c`.

**Performance.** A normal build already uses the whole machine: every core, and the SHA instructions of the CPU when it has them; no special compiler
option is needed. Writing every candidate of a sets file into a file (`stringmosaic --out`, 123.6 million lines, 2.5 GB) on a machine with 4 virtual cores:

| threads | time | lines per second | MB per second |
|---|---|---|---|
| 1 | 2.94 s | 42 million | 840 |
| 2 | 1.57 s | 79 million | 1570 |
| 4 (all) | 0.88 s | 141 million | 2810 |

## Tests

`make test` runs the tests of the module in a few minutes (Python 3 needed); [`tests/README.md`](tests/README.md) describes them.

## License

StringMosaic is under the MIT License: see [`LICENSE`](LICENSE). The data of `src/mosaic_unicode.h` is generated from the Unicode Character Database and keeps
the Unicode license.
