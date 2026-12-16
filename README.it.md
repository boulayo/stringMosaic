# StringMosaic

*English version: [README.md](README.md).*

StringMosaic trasforma una descrizione breve di un elenco di stringhe nelle stringhe stesse. Si scrive un **file degli insiemi**: insiemi di parole, le funzioni
che le trasformano (`capitalize`, `leet`, `replace`, `md5`…), il modo di metterle insieme (`cross`, `permute`, le scelte da un mazzo, le sottostringhe di un
testo) e le condizioni che devono rispettare. StringMosaic produce ogni stringa che il file descrive, le **candidate**, già composte, usando tutti i core della
macchina.

È una libreria C senza dipendenze oltre alla libreria C e ai thread (un solo file sorgente da compilare, `src/stringmosaic.c`) con uno strumento a riga di
comando, `stringmosaic`. Un programma può usarla per scrivere tutte le candidate in un file di testo, per contarle, o per riceverle una per una e farne ciò che
vuole.

## Un esempio

Il file degli insiemi `examples/hello.txt`:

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

`capitalize` aggiunge `Anna` e `Marco` ai nomi, `year?` può mancare, `sep` mette `""` o `-` fra i pezzi, e `where len <= 9` lascia fuori `marco-1990` e le
altre stringhe di dieci caratteri: 16 candidate su 20. Il linguaggio è descritto in [`docs/LANGUAGE.md`](docs/LANGUAGE.md) (in inglese), con un esempio per
ogni regola (le prove li eseguono tutti).

## Provarlo in un minuto

```
git clone https://github.com/boulayo/stringmosaic
cd stringmosaic
make
build/stringmosaic --list 100 examples/hello.txt
```

`make` vuole un compilatore C (GCC o Clang; MinGW-w64 su Windows) e costruisce `build/libstringmosaic.a` e `build/stringmosaic`. Lo strumento:

```
stringmosaic --list 100 my_sets.txt                  le prime 100 candidate, una per riga (un a capo in una candidata è scritto \n, un byte che non è UTF-8 \xHH)
stringmosaic --out all.txt my_sets.txt               tutte le candidate in all.txt, con tutti i core (--threads N: N thread; --threads 1: nell'ordine di --list)
stringmosaic --count my_sets.txt                     quante candidate passano le condizioni ("candidates: N" su stdout; --count-exact, --count-limit N, --count-sample N)
stringmosaic --set word --list 10 my_sets.txt        l'insieme word da solo: i suoi elementi dopo le sue funzioni
stringmosaic --explain --count my_sets.txt           anche il piano della memoria e come sono composte le candidate
stringmosaic --dump my_sets.txt                      ogni insieme con il suo ruolo e i suoi elementi
```

Inoltre `--quiet` (niente riepilogo degli insiemi su stderr), `--sets FILE`, `--ram-budget MB` (la memoria che gli insiemi possono occupare; di norma l'80%
della RAM libera), `--threads N` (0 = tutte le CPU, il valore di partenza), `--version` e `--help`, che elenca anche le opzioni per le prove del modulo.

## Usarlo in un programma

La via più corta è compilare il modulo insieme al programma:

```
cc -I stringmosaic/include stringmosaic/src/stringmosaic.c app.c -lm -lpthread
```

Con CMake, `add_subdirectory(stringmosaic)` (o `FetchContent`) e `target_link_libraries(app stringmosaic)`. Questo è il cuore di `examples/all_strings.c`,
che scrive tutte le candidate di un file degli insiemi in un file di testo con tutti i core:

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

[`docs/INTEGRATION.md`](docs/INTEGRATION.md) (in inglese) è la guida per un programma: la vita di un contesto, le candidate una per una o a blocchi di righe,
i thread, le unità di lavoro (per dividere il lavoro fra thread o macchine), gli insiemi che non stanno in memoria, i conteggi, i messaggi e gli errori, la
ripresa di un lavoro. Gli esempi di [`examples/`](examples) si compilano così come sono: `minimal.c`, `all_strings.c`, `count.c`, `units.c`.

**Prestazioni.** Una build normale usa già tutta la macchina: il lavoro in parallelo prende tutti i core (`--threads 0`), e le istruzioni SHA della CPU sono
usate quando ci sono (lo controlla mentre gira); `-march=native` non dà di più. Misurato su una macchina con 4 core virtuali, scrivendo tutte le candidate di un
file degli insiemi in un file (`stringmosaic --out`, il prodotto di tre insiemi di circa 300 parole con le code: 123,6 milioni di righe, 2,5 GB; il migliore di 3):

| thread | tempo | righe al secondo | MB al secondo |
|---|---|---|---|
| 1 | 2,94 s | 42 milioni | 840 |
| 2 | 1,57 s | 79 milioni | 1570 |
| 4 (tutti) | 0,88 s | 141 milioni | 2810 |

## Prove

`make test` esegue le prove veloci del modulo (pochi minuti; `make test-full` tutte, `make SAN=asan test` con AddressSanitizer e UBSan). Confrontano il modulo
con riferimenti indipendenti scritti in Python. [`tests/README.md`](tests/README.md) (in inglese) le elenca, con gli strumenti per chi cambia il linguaggio: le
mutazioni dei sorgenti, il corpus dei file degli insiemi e le misure.

## Versioni

**Versione 0.16.0.** È anche la versione del linguaggio del file degli insiemi. Sale a ogni cambio non compatibile: un file che si legge in un altro modo o
che non si legge più, o un cambio dell'interfaccia che un programma deve seguire. Prima della 1.0 un cambio così fa salire il secondo numero; il terzo è per i
cambi che lasciano com'erano ogni file e ogni programma. L'interfaccia **non è stabile prima della 1.0**: compila il modulo dai sorgenti insieme al tuo
programma, come sopra.

## Licenza

StringMosaic è sotto la licenza MIT: vedi [`LICENSE`](LICENSE). I dati di `src/mosaic_unicode.h` sono generati dallo Unicode Character Database e ne
mantengono la licenza.
