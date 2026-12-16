# StringMosaic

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
`marco-1990` and the other strings of ten characters: 16 candidates out of 20. The language is described in [`docs/LANGUAGE.md`](docs/LANGUAGE.md), with
an example for every rule (the tests run them all).

## Try it in a minute

```
git clone https://github.com/boulayo/stringmosaic
cd stringmosaic
make
build/stringmosaic --list 100 examples/hello.txt
```

`make` needs a C compiler (GCC or Clang; MinGW-w64 on Windows) and builds `build/libstringmosaic.a` and `build/stringmosaic`. The tool:

```
stringmosaic --list 100 my_sets.txt                  the first 100 candidates, one per line (a newline in a candidate is written \n, a byte that is not UTF-8 \xHH)
stringmosaic --out all.txt my_sets.txt               every candidate into all.txt, with all the cores (--threads N: N threads; --threads 1: in the order of --list)
stringmosaic --count my_sets.txt                     how many candidates pass the conditions ("candidates: N" on stdout; --count-exact, --count-limit N, --count-sample N)
stringmosaic --set word --list 10 my_sets.txt        the set word alone: its elements after its functions
stringmosaic --explain --count my_sets.txt           also the memory plan and how the candidates are assembled
stringmosaic --dump my_sets.txt                      every set with its role and its elements
```

Also `--quiet` (no summary of the sets on stderr), `--sets FILE`, `--ram-budget MB` (the memory the sets may take; default 80% of the free RAM),
`--threads N` (0 = all the CPUs, the default), `--version` and `--help`, which lists the options for the tests of the module too.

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
    if (mosaic_build(m) || (mosaic_view(m)->streaming && mosaic_stream_prepare(m, 1)) || mosaic_compose_prepare(m)) { mosaic_free(m); return 2; }
    FILE *out = fopen(argv[2], "wb");
    if (!out) { perror(argv[2]); mosaic_free(m); return 2; }
    long long n = mosaic_compose_to_file(m, argc == 4 ? atoi(argv[3]) : 0, out);   /* each thread writes whole blocks of lines, one fwrite per block */
```

[`docs/INTEGRATION.md`](docs/INTEGRATION.md) is the guide for a program: the life of a context, the candidates one by one or in blocks of lines, the threads,
the units of work (to share the work among threads or machines), the sets that do not fit in memory, the counts, the messages and the errors, resuming a
run. The examples in [`examples/`](examples) compile as they are: `minimal.c`, `all_strings.c`, `count.c`, `units.c`.

**Performance.** A normal build already uses the whole machine: the parallel work takes every core (`--threads 0`), and the SHA instructions of the CPU are
used when it has them (checked at run time); `-march=native` gives nothing more. Measured on a machine with 4 virtual cores, writing every candidate of a sets
file into a file (`stringmosaic --out`, the product of three sets of about 300 words with tails: 123.6 million lines, 2.5 GB; best of 3):

| threads | time | lines per second | MB per second |
|---|---|---|---|
| 1 | 2.94 s | 42 million | 840 |
| 2 | 1.57 s | 79 million | 1570 |
| 4 (all) | 0.88 s | 141 million | 2810 |

## Tests

`make test` runs the quick tests of the module (a few minutes; `make test-full` all of them, `make SAN=asan test` with AddressSanitizer and UBSan). They compare
the module with independent references written in Python. [`tests/README.md`](tests/README.md) lists them, with the tools for who changes the language: the
mutations of the sources, the corpus of sets files and the measures.

## Versions

**Version 0.16.0.** It is also the version of the language of the sets file. It goes up at every change that is not compatible: a file that is read in another
way or is no longer read, or a change of the interface that a program must follow. Before 1.0 such a change raises the second number; the third one is for the
changes that leave every file and every program as they were. The interface is **not stable before 1.0**: compile the module from its sources together with
your program, as above.

## License

StringMosaic is under the MIT License: see [`LICENSE`](LICENSE). The data of `src/mosaic_unicode.h` is generated from the Unicode Character Database and keeps
the Unicode license.
