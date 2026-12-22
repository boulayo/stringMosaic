# A tour of the language

Ten short examples, from one set to a whole sets file. Each block is a sets file: copy it into a file (for instance `test.txt`) and run `stringmosaic test.txt`,
which writes every candidate, one per line. The `#>` lines are comments that say what the file gives (`#> elements:` all the candidates, in their order); the
tests check every one of them. Each example ends with the section of the guide, [`LANGUAGE.md`](LANGUAGE.md), that tells the rest.

## 1. A set and its functions

A set is a name in brackets and its elements in braces. The functions after them, applied in the written order, add **variants**: `capitalize` adds `Anna` and
`Marco`. The candidates are the strings of the last set of the file, here the only one.

```sets
[name] {anna, marco} capitalize

#> elements: anna | marco | Anna | Marco
```

`capitalize only` keeps only the new variants (`Anna`, `Marco`); the other functions (`uppercase`, `leet`, `reverse`, `replace(…)`, `md5`…) are in
[guide § 3.3](LANGUAGE.md#33-the-functions).

## 2. Several sets: `cross` and `sep`

`cross(…)` glues one element of each set, in the written order. `sep`, right after it, lists the separators to put between the pieces: here none (`""`) or a
hyphen. A set can go on over many lines: it ends where the next `[name]` begins.

```sets
[name] {anna, marco}
[year] {1990, 2024}
[candidate] cross(name, year)
  sep {"", "-"}

#> elements: anna1990 | anna-1990 | anna2024 | anna-2024 | marco1990 | marco-1990 | marco2024 | marco-2024
```

The last set gives **the candidates**: its name does not matter. More: [guide § 5.1](LANGUAGE.md#51-cross-product-in-the-written-order) and
[guide § 7.1](LANGUAGE.md#71-assembly-separators-tails-directions-functions).

## 3. A piece that may be missing: `?`

```sets
[name] {anna, marco}
[year] {1990}
[candidate] cross(name, year?)

#> elements: anna | anna1990 | marco | marco1990
```

`year?` gives the candidates with a year and those without. More: [guide § 5.1](LANGUAGE.md#51-cross-product-in-the-written-order).

## 4. Conditions: `where`

`where` keeps the strings that satisfy the condition: `len` is the length of the whole string, and the name of a component is the piece it gave. It is a step like
the functions, so it takes what precedes it; several `where` must all hold.

```sets
[name] {anna, marco}
[year] {1990, 2024}
[candidate] cross(name, year)
  where len <= 8
  where name = "anna" or year > 2000

#> elements: anna1990 | anna2024
```

`like "A%"`, `matches "…"`, `in SET`, `count(in vowels)` and the rest of the language of the conditions are in [guide § 4](LANGUAGE.md#4-conditions) and
[guide § 7.2](LANGUAGE.md#72-where-conditions-on-the-whole-candidate-and-on-its-pieces).

## 5. The lines of a file: `file(PATH)`

The elements can come from a text file, one per line; the path starts from the folder of the sets file. A big file is read a piece at a time, never all in memory.

```sets
[name] {anna, marco}
[year] file(examples/years.txt)          # the lines 1990 and 2001
[candidate] cross(name, year)

#> elements: anna1990 | marco1990 | anna2001 | marco2001
```

The file is read once, so its lines are the outer loop of the candidates. More: [guide § 2.4](LANGUAGE.md#24-filepath-the-lines-of-a-file).

## 6. Generated elements: `range` and `dates`

```sets
[day] dates(2024-12-30, 2025-01-02, DDMM)
[n] {range(1, 3)}
[candidate] cross(day, n)
  sep {"", "."}

#> elements: 30121 | 3012.1 | 30122 | 3012.2 | 30123 | 3012.3 | 31121 | 3112.1 | 31122 | 3112.2 | 31123 | 3112.3
#>+ 01011 | 0101.1 | 01012 | 0101.2 | 01013 | 0101.3 | 02011 | 0201.1 | 02012 | 0201.2 | 02013 | 0201.3
```

`range(1, 3)` gives `1 2 3` (also `range(01, 31)`, `range(a, z)`); `dates` writes every day between two dates with a format (`DD` `MM` `YYYY` `YY`, `D` and `M`
without the zero). More: [guide § 2.3](LANGUAGE.md#23-generated-elements-range-and-dates).

## 7. The pieces of a text: `text(…)`

The elements are the substrings of a text, here of one or two whole words and from 10 to 12 characters, in the `flow` view (lowercase, letters and digits
only).

```sets
[key] text(examples/text_song.txt, max = 12, min = 10, max_words = 2) capitalize only

#> order: any
#> elements: Blazingsun | Lighttwinkle | Littlelight | Littlestar | Shinesupon | Theblazing | Twinkleall | Wonderwhat | Yourlittle
```

The other views (`exact`, `flow_accents`) and the options of `text` are in [guide § 2.5](LANGUAGE.md#25-textfile--max--n-the-substrings-of-a-text).

## 8. Draws from a pool: `pick`

`pick N from POOL` gives every sequence of N different objects of the pool: here the ordered pairs of three digits.

```sets
[digit] {1, 2, 3}
[pin] pick 2 from digit

#> elements: 12 | 13 | 21 | 23 | 31 | 32
```

Repetitions (`with replacement`), the order (`where ascending(…)`), the separators and the conditions on the draws are in
[guide § 6](LANGUAGE.md#6-picks-pick-n-from-pool).

## 9. The end of the candidate: `tail`

`tail` lists what can come after the last piece: here nothing or a `!`.

```sets
[name] {anna}
[year] {1990, 2024}
[candidate] cross(name, year?)
  tail {"", "!"}

#> elements: anna | anna! | anna1990 | anna1990! | anna2024 | anna2024!
```

`directions both` (the pieces also in the reverse order), `floating(…)` (a piece in any position) and the functions of the whole candidate are in
[guide § 7.1](LANGUAGE.md#71-assembly-separators-tails-directions-functions).

## 10. Seeing the result

```sets
[word] {sun, star}
[n] {range(1, 3)}
[candidate] cross(word, n)
  sep {"", "_"}
  tail {"", "!"}
  where len <= 6

#> count: 21
```

```
stringmosaic test.txt > all.txt        every candidate into all.txt, with all the cores; the summary of the sets on stderr
stringmosaic --list 3 test.txt         the first 3 candidates, in their order: sun1, sun1!, sun_1
stringmosaic --count test.txt          how many pass the conditions: "candidates: 21" (and "after the conditions; 24 before" on stderr)
```

The summary on stderr lists every set with its number of elements (`--quiet` leaves it out, with the notes: only the results, the errors and the warnings); `--dump` shows every set with its elements, `--explain` the memory
plan and how the candidates are assembled. More: [guide § 9](LANGUAGE.md#9-seeing-what-is-generated-memory-messages).
