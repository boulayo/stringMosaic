# The StringMosaic language: guide to the sets file

A sets file describes a list of strings, the **candidates**: it declares sets of words, says how
each word is transformed (the **functions**) and how the words are put together. This guide describes all of it, as StringMosaic **0.18.0** reads it.
Nothing is added by default (no separator, tail or order), so what `--list` prints is exactly what the program that uses the module receives. The grammar of the file,
in EBNF, is the appendix (§ A). For a first look, [`TOUR.md`](TOUR.md) shows the language in ten short examples.

**To try an example**, copy the block into a file (for instance `test.txt`) and run

```
stringmosaic --list 1000 test.txt
```

`--list N` prints the first N candidates, one per line; `--count` prints their number (§ 9.1). A program that uses the module may have the same two options: its
documentation says so.

> **The examples are verified.** `tests/t_examples.py` runs every ```` ```sets ```` block that contains `#>` lines (comments, for the module) and compares the result with
> them: `#> elements: …` is the **complete** list of the candidates, in the order of `--list` (`""` is the empty text, an empty line of `--list`; `#> order: any` where the order is not part of the contract), `#> count: N`
> their number, `#> contains: x` / `#> not contains: x` a candidate that is / is not there. The files that some examples read are in `examples/` (§ 11).

---

## The map: how the module works

A set is written `[name] SOURCE step step …`, on one line or on many: the **source** gives the strings, and each **step** takes the strings that precede it. The
**candidates** are the elements of the **last set** of the file; the sets before it are its ingredients.

| what | what happens | what you write | § |
|---|---|---|---|
| **a set** | its name, a source, its steps, up to the next `[name]` | `[name] …` · `[name]! …` · `# comment` | § 1 |
| **the source** | gives the elements | `{a, b, c}` · `NAME` (a copy) · `a union b` · `(…)` · `distinct(…)` · `range(…)` `dates(…)` · `file(PATH)` · `text(PATH, …)` | § 2 |
| … a **composite** | the concatenations of its components, with the separators, the tail and the directions written right after it | `cross(a, b?, {-}, floating(c))` · `permute(…)` · `sep`, `sep … at`, `tail`, `directions both` | § 5 |
| … a **pick** | objects picked from a pool, joined by the separators written right after it | `pick N from POOL` · `with replacement`, `sep`, `sep … at` | § 6 |
| **a function** | adds its results to the strings (with `only` they take their place) | `uppercase` `lowercase` `capitalize` `swapcase` `deaccent` `trim` `reverse` `rotate` `leet` `md5` `sha1` `sha256` `sha512` `interleave` `pad` `remove` `swap` `change` `insert` `replace` `repeat` `mirror` `double` `substring` `left` `right`, their numbers also calculations (`pad(len + 2, 0)`) · the partitions `classes(…)` `units(…)` `extract(…)` `drop(…)` | § 3 |
| **`where`** | keeps the strings that satisfy it; after a composite it also sees its components, after a pick the objects picked | `where COND`: `len` · `count(in vowels)` · `like "x%"` · `matches "…"` · `in {a, b}` · `=` `<` … · `and` `or` `not` · `case … end` · `sum(…)`, `groups(…)`… | § 3.5, § 4, § 6 |
| **the candidates** | the elements of the last set | `[candidate] cross(name, year?, floating(symbol))` | § 7 |
| **the renders** | every candidate is tried in each form | `[@renders]` and a chain of functions per line: `raw`, `sha256 uppercase`… | § 8 |

A step takes what precedes it: `uppercase` adds `AB` to `ab`, and the `where`, which comes after it, keeps only `AB`; written before it, the `where` would keep nothing:

```sets
[a] {ab} uppercase where like "A%"

#> elements: AB
```

A composite: the ingredients first, then the concatenations, then its steps. `a` gives `x` and `X`; `c` concatenates `xy` and `Xy`, `reverse` adds `yx` and `yX`, and the
`where` keeps `xy`:

```sets
[a] {x} uppercase
[b] {y}
[c] cross(a, b) reverse
  where like "x%"

#> elements: xy
```

The parts of a composite (`sep`, `tail`, `directions both`) come right after it, before the steps: here the concatenation gives `anna-1990!` and `1990-anna!`, `uppercase`
adds `ANNA-1990!` and `1990-ANNA!`, and the `where` sees all four:

```sets
[name] {anna}
[year] {1990}

[candidate] cross(name, year)
  sep {-}
  tail {!}
  directions both
  uppercase
  where like "A%"

#> elements: ANNA-1990!
```

The renders come last: they do not change the candidates (`--list` prints them), they are the forms in which the program tries each one, here as it is and reversed (`ba`):

```sets
[a] {ab}

[@renders]
raw
reverse

#> elements: ab
```

---

## 1. Sets

### 1.1 A set and the candidates

A **set** is a list of words: its name between square brackets, then its words **in braces**, separated by commas.

```sets
[name] {diana, paul}

[year] {1990, 2000}

[candidate] cross(name?, year?)

#> elements: "" | 1990 | 2000 | diana | diana1990 | diana2000 | paul | paul1990 | paul2000
```

The **candidates** (the strings of the result) are the elements of the **last set** of the file (§ 7): usually a `cross`, which glues one element of each of its components.
A component written with **`?`** can be **missing**, so `diana`, `paul`, `1990` and `2000` also come out on their own; without `?` it is in every string. The name of the
last set is free: `candidate` is only a habit. The strings that a set gives, after its steps, are its **variants**: two equal variants count once, and the empty text is a
variant like the others (§ 1.3).

**Ingredients.** A set that another set **names** (as a copy, a part of a union, a component of `cross`, `permute` or `floating(…)`, the pool of a pick, in its conditions,
in `change` or `insert`, after `sep` or `tail`) is an **ingredient** of it: its steps are applied first, to its elements. A set that the candidates do not use, neither directly nor through
another set, changes nothing, and a note says so (`not used by the candidates: …`). The order of the sets in the file does not matter, except for the last one; a set that
contains itself, through other sets or through a condition of one of them (`[a] {x, y} where in b` with `[b] cross(a)`), is an error.

**`!`** right after the name (`[extra]! …`) switches a set off: it stays in the file but is not used, handy to try the file without its last set. What it says must still
follow the grammar, but the sets it names are not its ingredients, its pick is not made and its file is not opened. Another set cannot use it, and a file whose sets are all
switched off is an error, as a file without sets.

```sets
[base] {x}

[b] {y}

[candidate] cross(base, b?)

[extra]! cross(base, {QQQ})

#> elements: x | xy
```

### 1.2 A source, then its steps

| you write | meaning |
|---|---|
| `{a, b, c}` | the elements (§ 1.3) |
| `NAME`, `a union b`, `(…)`, `distinct(…)` | a copy of another set, the union of two sets, a set written in parentheses, a set without its copies (§ 2.1) |
| `range(…)`, `dates(…)` | generated numbers, letters or dates (§ 2.3) |
| `file(PATH)`, `text(PATH, …)` | the lines of a file (read as a stream, or into memory), the substrings of a text, read as a stream (§ 2.4, § 2.5) |
| `cross(…)`, `permute(…)` | a **composite**: the concatenations of other sets; right after it, in any order, its `sep`, `tail` and `directions both` (§ 5) |
| `pick N from POOL` | the picks of N objects from the set POOL; right after it, in any order, `with replacement` and its `sep` (§ 6) |
| a **function** | a step (§ 3, § 3.7) |
| `where COND` | a step: only the strings that satisfy the condition go on (§ 3.5) |

* **The source comes first**, and a set has one: one of the forms above, or several joined by `union` (`[w] {x} {y}` is an error: write `{x} union {y}`).
* **The steps follow, in the order in which they are applied**, and hold for the whole source: in `a union b reverse` the function reverses both, and to reverse only `a` you
  write `(a reverse) union b` (§ 2.1). The parentheses make of any set an operand like the others.
* **The end of a line is a space.** A set goes on until the next `[name]`, on as many lines as you like, with comments and empty lines between them; the indentation is free.
  Only a comment ends with its line, and in `[@renders]` every line is a chain (§ 8).
* **A condition ends at the first word that cannot go on with it**: `where len > 1 uppercase` is a condition and then a function. Parentheses around it are allowed and
  change nothing.
* A function without arguments can have empty parentheses (`capitalize()` = `capitalize`); one with arguments always has them in parentheses.
* **A word of the language** in its place (a function, a source, `where`, `union`) is always that word, whatever the file declares; a set of yours with that name is
  written in brackets: `[h] [reverse]` is a copy of the set `reverse`, and `cross(reverse, {-})` is an error at the word.

```sets
[reverse] {x}
[copy] [reverse]          # the set called reverse
[h] {ab} reverse          # the function

[candidate] cross(copy, h)

#> elements: xab | xba
```

### 1.3 The elements

* **The elements are written in braces**, separated by commas: `[vowels] {a, e, i, o, u}`, read as every list (§ 1.4): each element is a text in quotes or the text up to
  the comma, without the spaces and tabs at its ends (to keep them write the element in quotes, `{"a ", " "}`, or escape the space, `a\ `); an element with a comma, a
  bracket or a `"` is written in quotes (`{"a,b", "f(x)"}`) or with a backslash before the character (`5\"`). An apostrophe is a character like any other (`'tis`, `rock'n'roll`).
  A long list goes on as many lines as you like, with a comment after an element where it helps.
* The **escapes** are those of every text (§ 1.4); `\` followed by a letter or a digit that is not an escape (`\s`, `\q`, `\1`) is an **error**, and
  so is a `\` at the end of an element (write `\\` for a backslash). The lines of a `file(…)` and the texts of `text(…)` are **data**: there `#` is never a comment and `\`
  never an escape.
* An element written **twice** is one element, but the set remembers it: for a pool it is two copies of the same object (§ 6.3).
* **The empty text** is an element like the others, written in a set (`""` in a list, `{"", x}`) or given by a function (`remove(1)` of `a`, `left(len - 2)` of `ab`,
  `replace({a => ""})` of `a`: `[a] {a} remove(1)` is `a | ""`). It is a piece of the string, so the separator goes next to it; what can
  be missing is a component with `?`, and next to a missing piece no separator goes. A candidate that is the empty text is a candidate like the others: tried and counted,
  written `""` in the lists of this guide.

```sets
[a] {"", x}

[b] {aa}

[c] cross(a, b)
  sep {-}

#> elements: -aa | x-aa
```

```sets
[a] {x} remove(1)

[b] {aa}

[c] cross(a, b)
  sep {-}

#> elements: x-aa | -aa
```

```sets
[v] {
  a, e,      # the first two
  i, o, u,
  y
}

#> elements: a | e | i | o | u | y
```

```sets
[x] {ab, abc, abcd}
  uppercase
  where len > 2

#> elements: abc | abcd | ABC | ABCD
```

```sets
[a] {\#y, \[x}

#> elements: #y | [x
```

```sets
[year] {
  1990,  # birth year
  2000,	# a tab works too
  a#b,
  c\#d,
  "e #f",
  g \# h
}

#> elements: 1990 | 2000 | a#b | c#d | e #f | g # h
```

### 1.4 Texts, lists, names, comments

* **A text in quotes** is written in double quotes, `"hello"`: a `"` always opens or closes a text, and the character is `\"`. The **apostrophe is a character** like any other (`{'tis, rock'n'roll, don't}` has three elements, and
  `{'ab'}` is the text `'ab'`, apostrophes included). The escapes are `\\` `\"` `\'` `\n` (newline) `\r` (carriage return) `\t` (tab), `\uXXXX`
  (four hex digits: `\u2660` is `♠`), `\u{1F600}` (up to six), and `\` followed by a punctuation mark = that mark (`\#`, `\[`, `\,`, `\!`). Any other `\` followed by a
  letter or a digit is an **error**. The escapes work with or without quotes (`\r\n` and `"\r\n"` are the same text), in the lists too; only the **paths** (`file(…)`,
  `text(…)`), the lines of a data file (§ 2.4) and the pattern of `matches` (§ 4.3) are taken **as written**.
* **A list in braces** `{a, b, c d}` is data, read in the same way everywhere (a source, a condition, a `sep`, the size of a pick):
  each element is a text in quotes, or the text up to the comma
  without the spaces at its ends (`{dark blue, green, 2024}` has three elements). Quote an element (or put a backslash before the character) if it contains `,` `"` `{` `}`,
  has a `#` after a space or must keep spaces at its ends: `{" ", "a,b", don't, a#b}`. The empty text is `""`: `{}` is the empty set, `{""}` has
  one element, the empty text, and `{a, }` is a syntax error. A list keeps what is written: `{a, b, a}` has `a` twice (a copy, § 6.3). An element
  `range(A, B)` (also with a step, `range(A, B, N)`) stands for the numbers or the characters from A to B (§ 2.3), with one rule in every list: `cross({range(01, 31)},
  {-}, {range(a, z)})`, `sep {range(1, 5, 2)}`, `len in {range(2, 8, 2)}`. The bounds are two integers, also negative (`range(-1, 1)` is `-1`, `0`, `1`), or two characters, whose codes give
  the characters between them, also from a digit to a letter (`range(0, a)`); anything else is an error. In quotes,
  `"range(1, 3)"` is just that text.
* **Comments.** A `#` at the start of a line, or after a space or a tab, starts a comment that goes to the end of the line: the same rule everywhere, also inside
  parentheses and braces, never inside quotes. A `#` attached to a word is part of it (`reverse#x` is not
  a word of the language), and `\#` is a `#`.
* **Arguments with a name** are written `name = value` and go after those without a name: only `text(…)` has them (`text(lyrics.txt, max = 8)`, § 2.5;
  `range` and `dates` take their step and their format in their place, § 2.3), and the arguments of `classes(…)` are all named (§ 3.7). A name a function does not have is a
  syntax error, at the name (`rotate(step = 2)`). The text of `interleave` and `pad` is in quotes, `interleave(1, "-")`: without them it is a set, whose elements are tried
  one by one (§ 3.3). A text argument of `range`, `dates` and `units` is read as an element of a list.
* **Names.** A **bare** name is made of letters of any script (`Città`, `Σ`), digits and `_`, and a `#` attached to them is part of it (`reverse#x`, below). A name with any
  other character, a space or a hyphen included, is written in brackets everywhere, where it is declared and where it is cited: `[bad words]`, `in [bad words]`, `pick 2 from [bad-words]`, `[my set] union
  other`. A hyphen without brackets is always the minus, and quotes are always a text: `in "bad words"` is an error. A name in brackets **begins with a letter**;
  spaces around it do not matter (`[ a ]` = `[a]`), while `[1a]`, `[=value]` and `[#h]` are an error (an object such as `2c` is written in a list, `count(in {2c})`).
* **A name is defined once** and does **not** distinguish upper and lower case, also outside ASCII: `[Città]` is cited as `città` or `CITTÀ`, and `[a]` and `[A]` in one
  file are an error; the messages show a name as its set writes it. The same holds for every name you choose: the sets, the columns of a `cross`, the classes, the two
  items of a pair.
* **The words of the language** (keywords, functions, properties) do not distinguish case either, also inside the conditions (`LEN > 3 AND LIKE "x%"`). Nineteen of them are
  **reserved** in the conditions, as in SQL: `and`, `or`, `not`, `in`, `like`, `matches`, `case`, `when`, `then`, `else`, `end`, `where`, `distinct`, `union`, `true`,
  `false`, and three numbers: `len` and `bytes` (the length of the text, § 4.3) and `pieces` (the number of pieces: § 5.2, § 6.7). A name of yours spelled like one of
  them is written in brackets in a condition: `[like] = 1`, `[len] = 22`, `count([not] = "x")`. The functions of the conditions (`count`, `sum`, `min`, `max`, `groups`,
  `values`, `run`, `pattern`, `ascending`, `descending`, `disjoint`, `adjacent`, `abs`, `sqrt`…) are the function only when a `(` follows, also after spaces
  (`count (in vowels)`); otherwise they are a name: a column called `count` is compared with `count = 1`. The positions (`pos`, `idx`, `seg`…, § 6.7) are the position
  where there is one, in a pick, and there a column called so is written in brackets: `[pos] = 1`. Any other word is a name, in a condition.
* **Only the elements keep their case**: the strings of a set, the objects of a pool and the values of a column are compared as they are written (`in {Abc}` does not match
  `abc`; `like`, `matches`, `value = "K"` too).

```sets
[Names] {anna, Anna}

[hello] cross({hi-}, NAMES)          # NAMES is the set [Names], and so is the column names
  where names = "anna"              # anna is an element: Anna is another one

#> elements: hi-anna
```

The texts and the names of this section in one file: elements that keep an apostrophe and a `"`, a name with a space, one with a hyphen, a word of the language as a name, a
name with a `#` attached:

```sets
[bad words] {don't, 'tis, 5\"}       # three elements: the apostrophe is a character, a " takes a backslash
[bad-words] {x}
[like] {'tis}                       # a word of the language as a name
[reverse#x] {!}                     # a # attached to a word is part of it: a name, not the function reverse

[w] cross([bad words], [bad-words], reverse#x)
  where [bad words] not in [like]

#> elements: don'tx! | 5"x!
```

---

## 2. Sources

The **source** says where the elements of a set come from: the list in braces (§ 1.3), the generators `range` and `dates` (also as an element of a list: `{range(1, 3), x}`),
a copy or a union of other sets, a file, a text, a composite (§ 5), a pick (§ 6).

### 2.1 Copies, unions, sets in parentheses, `distinct`

* **A copy**: the **name of a set** gives the variants of that set (after its steps), and the steps written after it are applied to the copy (a set called like a word of the
  language is written in brackets: `[copy] [reverse]`, § 1.2). To use the same list twice in a condition that must tell the two places apart, write two copies of it (§ 5.3).
* **A union**: `a union b` gives the variants of `a` and then those of `b`. An element that is in both is kept twice: it matters only for the pools, where it is two copies
  (§ 6.3).
* **An operand** is a name, `[name]`, a list `{…}`, a call that gives a set (`cross(…)`, `permute(…)`, `range(…)`, `dates(…)`, `file(…)`, `text(…)`, `distinct(…)`) or any
  set in parentheses, with its steps: `(a uppercase)`, `(pick 2 from p)`. One operand goes after `in`, `from`, `sep` and `tail`.
* **A whole set**, sources joined by `union` and then the steps, goes in a declaration, in parentheses, in `distinct(…)`, as a component of `cross` and `permute` and as the set of
  `change` and `insert`. The steps hold for the whole of it.

  | written | read as |
  |---|---|
  | `[w] a union b uppercase` | the capitals of both |
  | `[w] (a uppercase) union b` | the capitals of `a` only |
  | `[w] a uppercase union b` | a syntax error, at `union` |
  | `cross(a uppercase, b)` | `a` and `a` in capitals, in a cross with `b` |
  | `cross(a union b, {-})`, `change(1, a union b)` | the union as a component, the characters of the union |
  | `[w] pick 2 from a union b` | the picks from `a`, and then `b`: for a pool of two sets write `pick 2 from (a union b)` |
  | `where in a and len > 1` | `in a`, and `len > 1` |
  | `where in (a union b)`, `where in (v uppercase only)` | a set of more words after `in`, in parentheses (without them it is an error) |

```sets
[a] {x, ae}
[b] {y, io}
[c] cross(a uppercase, b)

#> elements: xy | xio | aey | aeio | Xy | Xio | AEy | AEio
```

* **`distinct(…)`** is the set without the copies (an element written twice is one element; it matters for the pools): `distinct(urn union urn)`.

```sets
[name] {paul} capitalize

[first] name
[second] name reverse

[candidate] cross(first?, second?)

#> count: 13
#> contains: PaulluaP
#> contains: luap
```

### 2.2 Alternatives: a union in one place of the candidate

A union is **one** set, so as a component it takes **one** place: it gives a piece of `a` or a piece of `b` (or nothing, with `?`), never both. Two lists that are alternatives
are written as a union, in the place where the piece must go, each with its own steps if it needs them (`(a uppercase) union b`).

```sets
[color] {red}

[animal] {cat}

[number] {7}

[candidate] cross((color union animal)?, number?)

#> elements: "" | 7 | red | red7 | cat | cat7
```

The same with a name of its own for the union, and with `floating(choice?)`: the piece of `a` or of `b` can be missing or stand before or after `z`, and still `x` and `y`
never come out together.

```sets
[a] {x}

[b] {y}

[choice] a union b

[c] {z}

[candidate] cross(c?, floating(choice?))

#> elements: "" | x | y | z | xz | zx | yz | zy
```

### 2.3 Generated elements: `range` and `dates`

Instead of writing 76 years or 365 dates by hand, a set can generate its elements. Other elements are added in the same list
(`{range(1990, 2000), 2024}`: `range` is also an element of a list) or with a union (`dates(…) union {x}`, `range(1, 2) union range(5, 6)`, § 2.1).

| you write | elements |
|---|---|
| `range(1950, 2025)` | the numbers from 1950 to 2025 |
| `range(01, 31)` | `01` `02` … `31`: a FROM written with leading zeros keeps its number of digits (here and in the lists); `range(001, 120)` gives `001` … `120` |
| `range(-02, 01)` | `-02` `-01` `00` `01`: a negative FROM, the same rule on the digits after the minus |
| `range(1, 9, 2)` | `1` `3` `5` `7` `9`: the third number is the step |
| `range(-2, 2)` | `-2` `-1` `0` `1` `2`: two integers, also negative |
| `range(a, e)` | the letters from `a` to `e` (non-ASCII too: `range(à, ä)`); two characters give the characters between them by code, also from a digit to a letter (`range(0, a)`) |
| `dates(2024-02-28, 2024-03-01, DDMMYYYY)` | every day from the start to the end inclusive, written with the format (leap years are handled correctly) |
| `dates(…, {DDMM, D/M})` | every day in several formats |
| `dates(2024-02-01, 2024-03-01, DDMM, 7)` | every 7 days: the fourth argument is the step |

In a date format `YYYY` is the four-digit year, `YY` the two-digit one, `MM` and `DD` month and day with a leading zero, `M` and `D` without it, in either case
(`dd/mm` is `DD/MM`); the rest is text (`/` `.` `-` …), so the letters `d`, `m` and `y` are never text in a format; the format is the third argument and is always written. The bounds are written in order (`range(3, 2)` is an error). A generator with more than 50 million elements is an error
(for lists that long there is `file`).

```sets
[date] dates(2024-02-28, 2024-03-01, {"DDMM", "D/M"})

#> elements: 2802 | 28/2 | 2902 | 29/2 | 0103 | 1/3
```

```sets
[pin] range(008, 11) reverse

#> elements: 008 | 009 | 010 | 011 | 800 | 900 | 110
```

### 2.4 `file(PATH)`: the lines of a file

The words come from a text file, one per line: **a line of a data file is the element as written** (no escapes and no comments; only the end of the line and the BOM at the
start of the file are removed, and an empty line is skipped), read as a **stream**: the file does
not end up in memory, so lists of gigabytes are fine. The files are UTF-8 text, as the sets file: a path that is missing, a folder, a file saved as UTF-16 (PowerShell 5
with `>`, Notepad "Unicode") or one with a NUL byte (data that is no text) are one error, `text file not found`. An empty file is a set without elements, as `{}`: a warning
says so. The steps are applied line by line. As a component with `?` there are also the candidates without any line of the file (tried only once).

A relative path starts from the folder of the sets file, as `#include "x.h"` in C (not from the folder where you run the program; an absolute path is taken as it is), and the
path is taken **as it is**, with or without quotes: the Windows backslashes, `file(C:\my lists\names.txt)`, are not
escapes (quotes are needed only if the path contains a comma or a parenthesis).

**Several files.** Only one set is read as a stream: the last set of the file, or, when it is a `cross`, one of its components: the one with a `text` set (§ 2.5), if there is one; otherwise, of the components in their place
(not `floating(…)`) that read a file (a `file` set, or a union of them, § 2.6), the one with **the most bytes** (the first of them, when two are as big). Every other `file` set is read **into memory**, as a list written in the file: the components that read fewer bytes or are floating, and the `file` sets
that an ingredient uses, as a component of its `cross` or `permute` (§ 5), the pool of a pick (§ 6.3), the set of
`sep NAME`, `change(K, NAME)`, `insert(K, NAME)`, `interleave(K, NAME)` or `pad(N, NAME)`, a set named in a condition (§ 3.5). In memory a file is a list: a line written twice is one element (two copies, for a pool), the functions are applied
to all its lines together (§ 3.1), and its lines count in the memory limit (§ 9.2): a file that does not fit is an error, `sets: 'name': the file names.txt does not fit in the memory
limit (N MB)`. A `file` set switched off (`!`) is not opened. Here the years (10 bytes) are streamed and the names (8 bytes) are in memory, with their functions:

```sets
[name] file(examples/word_list.txt) capitalize
[year] file(examples/years.txt)

[candidate] cross(name, year)

#> elements: one1990 | one2001 | two1990 | two2001 | One1990 | One2001 | Two1990 | Two2001
```

The same file twice: one of the two is read into memory:

```sets
[word] file(examples/word_list.txt)
[pair] cross(word, {-}, word)

#> elements: one-one | one-two | two-one | two-two
```

```sets
[word] file(examples/word_list.txt) uppercase

#> elements: one | ONE | two | TWO
```

```sets
[word] file(examples/word_list.txt) lowercase uppercase

[number] {1}

[candidate] cross(word?, number?)

#> elements: one | one1 | ONE | ONE1 | two | two1 | TWO | TWO1 | "" | 1
```

(`examples/word_list.txt` contains `one` and `two`; the last candidate, `1`, is the one without the file.) The other pieces revolve around the current line, as around any
element. Here a word with `rotate(1)`, from 2 to 3 binary digits (`cross(c, c, c?)`, § 5), a name **or** a nickname (a union: never both), the words of the file in uppercase,
everything optional, in both directions (§ 7.1):

```sets
[word] {hello} rotate(1)

[triple] cross(c, c, c?)

[c] {0, 1}

[choice] name union nickname
[name] {diana}

[nickname] {di}

[word2] file(examples/word_list.txt) uppercase

[candidate] cross([word]?, triple?, choice?, word2?)
  directions both

#> contains: elloh
#> contains: 00
#> contains: 111
#> not contains: 0000
#> contains: dianahello
#> contains: dihello
#> not contains: dianadihello
#> contains: ONE
#> contains: hello00ONE
```

### 2.5 `text(FILE, …, max = N)`: the substrings of a text

The elements are **all the different substrings of a text**, from `min` to `max` characters long: a book, a song or a poem as a source of strings (every piece of
the lyrics). The set is **always streamed**: it is the last set of the file or a component of it, in its place (not `floating(…)`), and the `file` sets next to it are read into memory
(§ 2.4; a second `text` set is an error, `only one 'file' or 'text' set is allowed (streamed)`); no other set can use it (a component, a pool, a condition). The substrings, there can be hundreds of
millions, are produced one at a time, and the functions are applied to each of them.

| argument | meaning |
|---|---|
| `"file.txt", "other.txt"` | one or more files, in UTF-8 (bytes that are not valid UTF-8 are ignored, with a warning; a file in UTF-16, a folder or a file with a NUL byte is the error `text file not found`). At least one; the substrings of all of them are searched together. The paths are taken as written, as for `file` |
| `max = N` | **mandatory**: the longest substring, in characters of the view (at most 1000) |
| `min = M` | the shortest substring (default 1) |
| `max_words = K` | only the substrings that start where a word starts and end where a word ends, of at most K whole words (a big K: any number of them). Without it, every substring |
| `views = {…}` | in which forms the text is read: `flow` (default), `flow_accents`, `exact`; several views are searched together, and a substring that is the same in two views comes out once |

| view | what it is | `Don't stop, Zoë!` becomes |
|---|---|---|
| `flow` | lowercase, only letters and digits, accents removed (as `deaccent`: `è` → `e`, `ß` → `ss`, `æ` → `ae`) | `dontstopzoe` |
| `flow_accents` | the same, but the accents stay | `dontstopzoë` |
| `exact` | as written; every run of spaces, tabs and line breaks becomes **one space**, and no substring starts with a space | `Don't stop, Zoë!` |

A **word** is what is written between spaces (or line breaks, or long dashes `—`, or a double hyphen `--`): `stop,` is a word, and in the `flow` view it is `stop`. A word
that has no letters or digits (a lone `—`, a suit symbol) disappears from `flow`. The line breaks are not boundaries: a substring can go over from one line to the next. `max`
and `min` count characters of the view, so 30 characters of `flow` are more words than 30 characters of `exact`.

```sets
[key] text(examples/text_song.txt, max = 14, min = 8, max_words = 3) capitalize

#> contains: Littlestar
#> contains: littlestar
#> contains: Twinkletwinkle
#> contains: Worldsohigh
#> contains: Howiwonder
#> not contains: Twinkle twinkle
#> not contains: starhowiwonder
#> count: 112
```

A `file` set next to the text is read into memory (§ 2.4), and the text is the stream:

```sets
[key] text(examples/text_song.txt, max = 14, min = 8, max_words = 3)
[year] file(examples/years.txt)

[candidate] cross(key, year)

#> contains: littlestar1990
#> contains: littlestar2001
#> count: 112
```

(`examples/text_song.txt` is *Twinkle, twinkle, little star*. In the `flow` view `little star,` is `littlestar` and `Twinkle, twinkle,` is `twinkletwinkle`, and `capitalize`
adds `Twinkletwinkle`; `starhowiwonder` would be four words.) Two views together: the words of 7 or 8 characters, in `flow` and as written; `diamond` is the same in both and
comes out once, `Twinkle,` and `twinkle,` keep their comma and their capital only in `exact`:

```sets
[key] text(examples/text_song.txt, min = 7, max = 8, max_words = 1, views = {flow, exact})

#> order: any
#> elements: Twinkle, | blazing | diamond | nothing | twinkle, | twinkle
```

**A text of playing cards.** Eight cards dealt in this order, written with the Unicode suits, `A♠ K♥ Q♠ J♥ K♠ A♥ J♠ Q♥` (`examples/text_cards_unicode.txt`), and with
letters, `As Kh Qs Jh Ks Ah Js Qh` (`examples/text_cards_alnum.txt`). The keys are the hands of three consecutive cards: `views = exact`, because `flow` keeps only letters
and digits (`AKQJ…`); `max_words = 3`, because a card is a word; `min = max = 8`, three cards of two characters and two spaces.
`replace({♠ => s, ♥ => h}) only` writes the hands of the first file with letters, so the two blocks give the same six hands:

```sets
[hand] text("examples/text_cards_unicode.txt", max = 8, min = 8, max_words = 3, views = exact) replace({♠ => s, ♥ => h}) only

#> order: any
#> elements: As Kh Qs | Kh Qs Jh | Qs Jh Ks | Jh Ks Ah | Ks Ah Js | Ah Js Qh
```

```sets
[hand] text("examples/text_cards_alnum.txt", max = 8, min = 8, max_words = 3, views = exact)

#> order: any
#> elements: As Kh Qs | Kh Qs Jh | Qs Jh Ks | Jh Ks Ah | Ks Ah Js | Ah Js Qh
```

**Memory.** For the **different** substrings the program sorts the starting positions of the text (about 5 bytes per character of the views): a text of 10 MB with `max = 30`
becomes 125 million different substrings in about 3 seconds, and `--count` is exact. If the memory budget (§ 9.2) is not enough for that index, the module says so and goes on
in **text order**, without removing the repeated substrings: `--count` is then a maximum and the same substring can be tried more than once; the mode is part of the memory
plan, so a resumed run does the same. The order of the substrings is never part of the contract; the units of work, the split over several machines and
the resume work as for every streamed set.

### 2.6 Files and texts in a union: read part after part

The sets of a union can be `file` or `text` sets, and ordinary sets: the union reads its files one after the other,
and its bytes are those of all of them (§ 2.4). When it is the streamed set its sets are **read one after the other**, each with its own steps, and then the steps
of the union on every element (`(a union b) f` is `(a f) union (b f)`); otherwise its `file` sets are read into memory, as those of any other set. A candidate takes its
piece from one set of the union, so there is nothing to multiply; the same string written by two sets is tried twice. Such a union can contain unions in parentheses and the same
set more than once; `idx` (which needs the whole union in memory) is not allowed. A union that another set uses, one with a set that is used elsewhere too, or one written in `distinct(…)`, is built in memory: its `file`
sets are read into memory (a `text` set cannot be). A copy of a `file` set is read the same way: `[y] file(words.txt)` and `[x] y reverse`.

```sets
[a] file("first.txt") capitalize
[b] file("second.txt")
[c] text("lyrics.txt", min = 4, max = 12, max_words = 1000)
[d] {special, words}
[words] a union b union c union d
```

---

## 3. Functions

### 3.1 The rule: they are applied in the order in which you write them

Every function works on **everything that precedes it** (the source and the steps written before it) and **adds** its own variants: the original is not lost. If `S` is the
set of strings at that point, the function `f` turns it into `S ∪ f(S)`. That is why **the order matters**. With the element `ab`:

```sets
[word] {ab} lowercase uppercase change(1, {x})
#> elements: ab | AB | ax | xb | Ax | xB
```

`lowercase uppercase` first: `ab`, `AB`; then `change(1, {x})` changes **one** character of each of them to `x`: `ax`, `xb`, `Ax`, `xB`. Written the other way round:

```sets
[word] {ab} change(1, {x}) lowercase uppercase
#> elements: ab | ax | xb | AB | AX | XB
```

first `ab`, `ax`, `xb`; then `lowercase uppercase` add the lowercase and UPPERCASE versions of all of them: the `x` becomes `X` (`AX`, `XB`). The order can also change
**which** strings come out: with `abc`, `remove(1)` followed by `replace({ab => X})` also tries `Xc` and `X`; the other way round it also tries `c`.

```sets
[a] {abc} remove(1) replace({ab => X})
#> elements: abc | ab | ac | bc | Xc | X
```

```sets
[a] {abc} replace({ab => X}) remove(1)
#> elements: abc | Xc | ab | ac | bc | X | c
```

With several strings, the results of a function come after all of them, in their order: first the strings, then the results of the first one, then those of the second one.

```sets
[w] {abc, de} remove(1)
#> elements: abc | de | ab | ac | bc | d | e
```

The functions are written one after the other, separated by spaces (`reverse leet`); the same function can appear several times (`reverse leet reverse`).

### 3.2 `only`; the counts

Every function **adds** its results to the strings it works on (`S` becomes `S ∪ f(S)`), also the ones that take a part of the string (`substring`, `left`, `right`,
`extract` and `drop`). **`only`**, written right after a function, puts the results **in the place** of the strings (`S` becomes `f(S)`): a string stays only if the
function itself gives it. `where` (§ 3.5) takes no `only`: it keeps some of the strings.

```sets
[a] {1990} right(2)
#> elements: 1990 | 90
```

```sets
[a] {1990} right(2) only
#> elements: 90
```

```sets
[a] {ab, Cd} uppercase only
#> elements: AB | CD
```

```sets
[a] {abc} sha256 only uppercase only
#> elements: BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD
```

**The numbers.** A single number is always exact, and `(min, max)` is an interval: `remove(2)` gives the strings with 2 characters removed, `remove(1, 2)` those with 1 or 2,
`substring(3)` the substrings of 3 characters, `repeat(2, 4)` the word written 2, 3 and 4 times. The string itself is there too, as after every function, until you write
`only`; zero changes is the string itself, so `remove(0, 2) only` keeps it. For "as many as there are" write a big maximum, `remove(0, 1000)`, `substring(1, 1000)`: the
functions stop by themselves where there is nothing left to change. A change must change the string: replacing a character with itself does not count.

```sets
[a] {abc} remove(1)
#> elements: abc | ab | ac | bc
```

```sets
[a] {abc} remove(1) only
#> elements: ab | ac | bc
```

```sets
[a] {abc} remove(2) only
#> elements: a | b | c
```

**Without a number** `replace`, `leet` and `swapcase` change **everything at once**, one result for each string (`leet` of `sat` is `547`); with a number they change that many letters, whichever
they are, and `(0, 1000)` gives every combination.

### 3.3 The functions

The functions work on whole **characters**, UTF-8 too (`è`, `♠`); the case functions use the simple case
mapping of Unicode (one character becomes one character: `ß` stays `ß`, `İ` becomes `i`, `ᾀ` becomes `ᾈ`, `ǅ` becomes `Ǆ` or `ǆ`; the tables are generated from Python's `unicodedata` by
`tools/gen_unicode.py`, and the Unicode version is written at the top of `src/mosaic_unicode.h`).

| function | adds |
|---|---|
| `uppercase`, `lowercase` | the version in all UPPERCASE / all lowercase |
| `capitalize` | the first **character** uppercase, the others lowercase (`1hello` stays `1hello`) |
| `swapcase` | uppercase and lowercase swapped (`aBc` → `AbC`) |
| `swapcase(K)`, `swapcase(min, max)` | K letters (from min to max) changed in case, whichever they are |
| `deaccent` | the letters without accents: `è` → `e`, `ü` → `u`, `ñ` → `n`, `ß` → `ss`, `æ` → `ae`, `Æ` → `AE`; a combining accent alone disappears, the letters without an accented form stay (it is what the `flow` view of `text(…)` does, § 2.5) |
| `trim` | the spaces and the tabs cleaned: none at the ends, and every group of them inside reduced to one space (`" anna  maria "` → `anna maria`) |
| `reverse` | the characters in reverse order (`abc` → `cba`) |
| `rotate(K)`, `rotate(min, max)` | the characters slid in a circle by K places: K > 0 to the left (`hello` → `elloh`), K < 0 to the right (`hello` → `ohell`); beyond the length it goes on round (`rotate(6)` of `hello` is `rotate(1)`), so `rotate(1, 1000)` gives all the rotations |
| `leet` | the leet letters `a→4 e→3 i→1 o→0 s→5 t→7` (uppercase included), all replaced: `replace({a => 4, A => 4, e => 3, E => 3, i => 1, I => 1, o => 0, O => 0, s => 5, S => 5, t => 7, T => 7})` |
| `leet(K)`, `leet(min, max)` | K letters (from min to max) replaced: `replace(K, …)`, `replace(min, max, …)` with the same table; `leet(0, 1000)` gives every combination |
| `md5`, `sha1`, `sha256`, `sha512` | the lowercase hexadecimal digest of the element (32, 40, 64, 128 characters); the digest of the **whole candidate** is a render (§ 8) |
| `interleave(K, "TEXT")`, `interleave(K, SET)` | the text after every K characters, never at the end: `interleave(1, " ")` turns `abc` into `a b c`; with a set, one string for each of its elements |
| `pad(N, "CHAR")`, `pad(N, SET)` | the element filled with a character (exactly one), or with each of the characters of a set, up to \|N\| characters: on the **right** if N > 0, on the **left** if N < 0; an element that is long enough stays as it is |
| `remove(K)`, `remove(min, max)` | the strings with K characters (from min to max) **removed**, from any position |
| `swap(K)`, `swap(min, max)`, `swap(min, max, maxdistance)` | K swaps (from min to max) of two **arbitrary** characters, or of two characters at a distance of at most `maxdistance` (`swap(1, 1, 1)` swaps two **adjacent** ones: the typical typing mistake); the count of a string is the minimum number of swaps that produces it |
| `change(K, SET)`, `change(min, max, SET)` | K characters (from min to max) replaced with one element of the set |
| `insert(K, SET)`, `insert(min, max, SET)` | K elements of the set (from min to max) **inserted** in any position, also at the ends and next to each other (`hello` → `hel!lo`); at most 8 |
| `replace({what => with what, …})` | the string with **all** the occurrences replaced, in a single pass (the result is not replaced again) |
| `replace(K, {…})`, `replace(min, max, {…})` | K occurrences (from min to max) replaced, whichever they are |
| `repeat(n)`, `repeat(min, max)` | the word repeated n times (at most 100) |
| `mirror` | the word followed by its reverse (`abc` → `abccba`) |
| `double` | every character twice (`abc` → `aabbcc`) |
| `substring(n)`, `substring(min, max)` | the substrings of n (min to max) characters, in every position |
| `left(n)`, `left(min, max)` | the first n (min to max) characters: the prefixes; `left(-2)` is everything but the last 2 |
| `right(n)`, `right(min, max)` | the last n (min to max) characters: the suffixes; `right(-2)` is everything but the first 2 |
| `left(len / 2)`, `right(len - len / 2)` | the first / the second half of the characters (§ 3.4); on an odd number of characters the middle one goes to the second half (`abcde` → `ab`, `cde`) |
| `where COND` | **keeps** the strings that satisfy the condition (§ 3.5): it adds nothing |
| `classes(…)`, `units(…)`, `extract(…)`, `drop(…)` | the pieces of a word (§ 3.7, § 3.8, § 3.9) |

`mirror`, `double` and every repetition of `repeat` add one variant for each string. `left` and `right` longer than the element give the whole element, as `LEFT('anna', 5)`
in SQL and `'anna'[:5]` in Python (`left(3)` of `ab` is `ab`); `substring` gives nothing for an element that is too short for it. With `only` the element itself goes away.

**Case, digests, rotations:**

```sets
[a] {Hello} lowercase uppercase
#> elements: Hello | hello | HELLO
```

```sets
[a] {ab} swapcase(1)
#> elements: ab | aB | Ab
```

```sets
[a] {hello} capitalize
#> elements: hello | Hello
```

```sets
[a] {Café, naïve, plain} deaccent
#> elements: Café | naïve | plain | Cafe | naive
```

```sets
[a] {"anna  maria ", paul} trim
#> elements: anna  maria  | paul | anna maria
```

(`paul` has no space to clean: its `trim` is `paul` itself, which is already there. The candidates are never cleaned by themselves: § 7.1.)

```sets
[a] {abc} reverse
#> elements: abc | cba
```

```sets
[a] {hello} rotate(1)
#> elements: hello | elloh
```

```sets
[a] {abc} rotate(1, 1000)
#> elements: abc | bca | cab
```

```sets
[a] {abc} sha1 only
#> elements: a9993e364706816aba3e25717850c26c9cd0d89d
```

With `only` the element is replaced by its digest; with `uppercase` or `reverse` after it you get the other forms.

**Leet, interleave, pad:**

```sets
[a] {sat} leet
#> elements: sat | 547
```

```sets
[a] {sat} leet(0, 1000)
#> elements: sat | sa7 | s4t | s47 | 5at | 5a7 | 54t | 547
```

```sets
[a] {sat} leet(1)
#> elements: sat | sa7 | s4t | 5at
```

```sets
[a] {abcde} interleave(2, "-") only
#> elements: ab-cd-e
```

The set of `interleave` and `pad`, as that of `change` and `insert`, is one operand (§ 2.1): a list, a name, a set in parentheses.

```sets
[sign] {-, +}
[a] {casa} interleave(1, sign) only
#> elements: c-a-s-a | c+a+s+a
```

```sets
[a] {casa} pad(6, {0, x}) only
#> elements: casa00 | casaxx
```

```sets
[a] {7, ab} pad(-5, "0") only
#> elements: 00007 | 000ab
```

**Remove, swap, change, insert:**

```sets
[a] {abc} remove(1, 2) only
#> elements: ab | ac | a | bc | b | c
```

```sets
[a] {abc} swap(1, 1, 1)
#> elements: abc | bac | acb
```

```sets
[a] {abc} swap(1)
#> elements: abc | bac | cba | acb
```

```sets
[a] {ab} change(1, {0, 1})
#> elements: ab | a0 | a1 | 0b | 1b
```

```sets
[a] {ab} insert(1, {!, 1})
#> elements: ab | ab! | ab1 | a!b | a1b | !ab | 1ab
```

The set of `change` and `insert` is a list in braces (UTF-8 too), a set of the file (`change(1, symbols)` uses the 32 signs of the predefined set, § 4.3), or any set with its steps. They explode quickly: `change(0, K, …)` gives about C(n, 0..K) · |set|^K variants for each element, `insert` grows like (length)^K.

```sets
[s] {y}

[a] {ab} change(1, s union {0})
#> elements: ab | ay | a0 | yb | 0b
```

**Replace.** The sides of a rule can have several characters and the right one can be empty; if several rules match at the same point, the one with the longest left side wins,
and of two rules with the same left side the last one (`replace({a => 0, a => 1})` turns `sea` into `se1`), with or without a count.
Without a count `replace` replaces every occurrence; `replace(1, …)` one occurrence, whichever it is; with
`(0, 1000)` each one is replaced or not, independently:

```sets
[a] {baobab} replace({a => pi, b => ci})
#> elements: baobab | cipiocipici
```

```sets
[a] {data} replace(1, {a => pi})
#> elements: data | datpi | dpita
```

```sets
[a] {data} replace(0, 1000, {a => pi})
#> elements: data | datpi | dpita | dpitpi
```

**Repeat, mirror, double:**

```sets
[a] {ab} repeat(2, 3) mirror
#> elements: ab | abab | ababab | abba | ababbaba | abababbababa
```

(`repeat(2, 3)` adds `abab` and `ababab`; `mirror`, written after, adds the mirror of all three.)

```sets
[a] {abc} double
#> elements: abc | aabbcc
```

**Substring, left, right:**

```sets
[a] {diana} substring(3) only
#> elements: dia | ian | ana
```

```sets
[a] {diana} substring(2, 3)
#> elements: diana | di | dia | ia | ian | an | ana | na
```

```sets
[a] {diana} left(1, 3)
#> elements: diana | d | di | dia
```

```sets
[a] {diana} right(1, 3) only
#> elements: a | na | ana
```

```sets
[a] {diana, ab} left(2) only
#> elements: ab | di
```

### 3.4 A number can be a calculation on the element

Wherever a function takes a whole number you can write a calculation instead: numbers, `len` (the characters of the element at that point of the
chain, after the steps written before), `bytes`, `count(in vowels)`, `count(in {a, e})`, `count(in digits)`… with `+ - * / %` and brackets: the expressions of the conditions
(§ 4.2; `/` keeps the integer part). It is made for each element. The same holds wherever a number is written: the size of a pick (`pick 1 + 1 from POOL`), the ends and the
step of `range` (`range(1, 1 + 2, 1 + 1)`), the counts of `extract` and `drop` (§ 3.8), the numbers of `groups`, `values` and `run`. A calculation that is a condition (`len > 2`) is an error: it must
be a number.

```sets
[a] {ab, abcd} pad(len + 2, "x") only
#> elements: abxx | abcdxx
```

```sets
[a] {ab12, x9} left(len - count(in digits)) only
#> elements: ab | x
```

```sets
[a] {abc, ab} left(len - 2)

#> elements: abc | ab | a | ""
```

```sets
[a] {abcd, abcde} rotate(len / 2) only
#> elements: cdab | cdeab
```

The two halves of a string are `left(len / 2)` and `right(len - len / 2)`; on an odd number of characters the middle one goes to the second half:

```sets
[w] {abcde, abcdef}
[h] (w left(len / 2) only) union (w right(len - len / 2) only)

#> elements: ab | abc | cde | def
```

**Every number has its natural value**, the same whether it is written or calculated, and no element is an error:

| number | result |
|---|---|
| 0 characters (`left(0)`, `right(0)`, `substring(0)`), 0 times (`repeat(0)`) | the empty text, as `LEFT('anna', 0)` and `REPEAT('anna', 0)` in SQL |
| 0 changes, `rotate(0)`, `interleave(0, …)`, a `pad` shorter than the element, `repeat(1)` | the element as it is |
| a negative number | `rotate` goes to the right, `pad` fills on the left, `left(-2)` and `right(-2)` leave out 2 characters, as in PostgreSQL; elsewhere it is 0 |
| more than there is | `left` and `right` give the whole element; `substring`, `remove` and the other changes give nothing for that element |

So `left(len - 2) only` gives the empty text for `ab`, `rotate(len / 2) only` leaves `a` as it is, and `remove(5) only` drops every element with fewer than 5 characters. Two
things are an error when they are written with numbers: `min > max` (`remove(3, 2)`) and more than a function can do (`insert`: at most 8, `repeat`: 100, `pad`: 4096). When
they are calculated, `min > max` and more than 8 insertions give nothing for that element, while `repeat` and `pad` stop at their limit.

### 3.5 `where`: keeping some of the variants

**`where COND`** keeps only the strings produced up to that point that satisfy the condition (§ 4); the steps written after it work on those. The length limits are written
like this: `where len >= 6`, `where len <= 12`, `where len >= 6 and len <= 12`. The condition ends at the first word that cannot go on with it, so nothing closes it; the
parentheses, `where(len >= 6)`, are allowed. Several `where` one after the other must all hold.

```sets
[a] {diana, sun} uppercase where like "D%"
#> elements: DIANA
```

```sets
[a] {abcd} where len > 3 remove(1, 2) where len >= 2
#> elements: abcd | abc | abd | ab | acd | ac | ad | bcd | bc | bd | cd
```

**Removing (or keeping) the words of another list** is a `where` with `in`: `where not in tried` removes the variants that are elements of the set `tried`, `where in tried`
keeps only those. `tried` is any set (its **variants** are compared); a `file(…)` set is in this case read into
memory. The comparison is exact (case included) and uses a hash table, so a list of millions of lines is fine.

```sets
[tried] {moon}

[words] {rose, moon, sun} where not in tried

#> elements: rose | sun
```

**A `where` right after a generator is used while the strings are generated.** After `substring(…)` or `cross(…)` (§ 5) the program reads from the condition its certain
bounds (a comparison of `len`, `bytes` or `count(in SET)` with a number, `in {…}`, the fixed start of a `like "ab%"`, joined with `and`) and does not build the strings that cannot
pass: of `substring(1, 1000) where count(in M) = 7 and count(in F) = 20` it produces only the windows with those counts (a text of thousands of characters takes milliseconds,
§ 3.8), of `cross(l, l, l, l, l, l) where like "ab%" and len <= 8` only the concatenations that start with `ab`. The result is the same as filtering afterwards; it is only much
cheaper, and a composite that would not fit in memory before the filter is built in memory after it, with an exact count. So write the `where` **right after** the generator,
before the other functions, when you can.

### 3.6 Different functions for some of the words: unions of parts

To give different functions to different words of the same list, take the parts you need with a `where` and join them with `union`: each part is a set in parentheses, a copy
of the list with its own `where` and its own functions. In a `where` before every function `idx` is the place of the word in
the list, from 1. The parts can overlap (a word in two parts gets the functions of both, separately); a `where` after the union filters what the parts produced.

```sets
[word] {sofa, lake, sea, island}

[w] (word where len <= 4 leet(0, 1000)) union (word where len > 4 lowercase uppercase)

#> elements: sofa | lake | sea | sof4 | s0fa | s0f4 | 5ofa | 5of4 | 50fa | 50f4 | lak3 | l4ke | l4k3 | se4
#>+ s3a | s34 | 5ea | 5e4 | 53a | 534 | island | ISLAND
```

(The short words get `leet`; `island` gets `lowercase uppercase`: `island` and `ISLAND`, because it was already lowercase.) Only the first word of the list gets `capitalize`:

```sets
[word] {sofa, lake, island}

[w] (word where idx = 1 capitalize) union (word where idx > 1)

#> elements: sofa | Sofa | lake | island
```

A `where` before the functions chooses the words, one after them the variants; here there are two conditions and no function:

```sets
[word] {sofa, lake, x9, island}

[w] word where not like "x%" and len > 3 where like "%a" or like "%e"

#> elements: sofa | lake
```

### 3.7 The pieces of a word: `classes`

`extract` and `drop` (§ 3.8) choose some **pieces** of a word. The pieces are its characters, or the parts between separators (`units`, § 3.9); which ones to choose is said by a
condition on each piece, the same as in `count(P)` (§ 4.3). They are useful when what matters is *how many* pieces of a kind there are, or *where* they are, rather than which
ones they are: for example "a string with exactly 7 letters of alphabet A and 20 of alphabet B".

| condition | meaning |
|---|---|
| `in {a, e, i}` | the piece is in a set of pieces: a character (UTF-8 too, `{♠, ♣}`) or a **string** of several characters, which counts as **one** piece (if two elements match at the same point the longest wins); an element with spaces or special characters is written in quotes (`{"a b"}`) |
| `in range(a, d)` | as in every list (§ 1.4): between two characters those between them by code (`range(A, Z)`, `range(0, z)`), between two integers the numbers (`range(1, 12)`) |
| `in vowels`, `in consonants`, `in letters`, `in digits`, `in symbols`, `in spaces`, `in lettersExt`…, `in (letters uppercase only)` | the predefined sets (§ 4.3), also with functions |
| `in kinds` | a set declared in the file |
| `pos = 1`, `pos % 2 = 0`, `pos = pieces`, `pos <= 3`, `pos > pieces - 2` | the **position** of the piece, counted **from 1**; `pieces` is the number of pieces of the word, given by the program for every word (so `pos = pieces` is the last piece of any word, `pos = pieces - 1` the last but one) |
| `len > 3`, `like "a%"`, `matches "^[0-9]+$"` | the text of the piece (with `units`, § 3.9, a piece can be long) |
| `in V` | the pieces of the class `V` |
| `pos - 1 in B`, `pos + 1 in B` | the piece that comes right **after** (or right **before**) a piece of the class `B` |
| `in A and in B`, `in A or pos = 1`, `not in A`, `( … )` | the combinations: `not` binds tighter than `and`, and `and` tighter than `or` |

**`classes(NAME = CONDITION, …)`** gives a name to a condition, a **class**, to write it once and use it in `extract`, in `drop`, in `count(…)` and in the classes after it:
`classes(V = in vowels, N = not in V)`. A piece can belong to several classes at once, or to none. A set alone is not a condition (§ 4.3): a class is `V = in vowels`. The name
of a class does not distinguish upper and lower case (`count(in v)` is the class `V`).

The strings of several characters written in a class are pieces for all the steps of the set (`substring` and `count(…)` too); those written directly in `extract` or `drop`
only there.

### 3.8 Choosing the pieces: `extract` and `drop`

**`extract(CONDITIONS)`** keeps some pieces of the word, in their order, and throws away **all the others**. **`drop(CONDITIONS)`** throws those pieces away and keeps all the others.
The conditions are joined by `and`, and are of two kinds:

| condition | the pieces it takes |
|---|---|
| on a piece: `in vowels`, `not in V`, `pos > 2`, `in A or in B` | **all** the pieces where it is true; when there are several of them, all the pieces where they are all true |
| on how many: `count(in V) = 2` | **two** of the pieces where `in V` is true, in every possible way |

Like every function they **add** their results, and with `only` the results take the place of the word (§ 3.2):

```sets
[s] {palace} extract(in vowels)
#> elements: palace | aae
```

```sets
[s] {palace, island} extract(in vowels) only
#> elements: aae | ia
```

```sets
[s] {palace, island} drop(in vowels) only
#> elements: plc | slnd
```

```sets
[s] {palace} extract(count(in vowels) = 2) only
#> elements: aa | ae
```

```sets
[s] {palace} drop(count(in vowels) = 1) only
#> elements: palac | palce | place
```

**How many.** `count(…) = K` is exactly K, `>= K`, `> K`, `<= K`, `< K` at least and at most, `count(…) in {2, 3, 4}` one of some consecutive numbers; between brackets goes any
condition on a piece, and `count(*)` is any piece. A word that has not that many pieces gives nothing.

```sets
[s] {palace} extract(count(in vowels) in {0, 1}) only
#> elements: a | e | ""
```

```sets
[s] {palace} extract(count(in vowels) >= 2 and count(in vowels) < 3) only
#> elements: aa | ae
```

**K can be a calculation on the word** (§ 3.4): with `len` the number depends on how long the word is, with `count(…)` on what it is made of. Below: as many letters as half of
the word; as many vowels as half of the word; as many vowels as the other letters.

```sets
[s] {abcd, xyz} extract(count(*) = len / 2) only
#> elements: ab | ac | ad | bc | bd | cd | x | y | z
```

```sets
[s] {idea, sofa} extract(count(in vowels) = len / 2) only
#> elements: ie | ia | ea | oa
```

```sets
[s] {idea, sofa} extract(count(in vowels) = count(not in vowels)) only
#> elements: i | e | a | oa
```

**Pieces of more than one kind.** Every condition adds its pieces to the choice; a piece that satisfies two of them counts for both. On `abef`, where `a` and `b` are the
pieces of M and `e` and `f` those of F, `extract` keeps both pieces of M and one of F, `drop` throws them away and keeps the other piece of F:

```sets
[s] {abef} classes(M = in range(a, d), F = in range(e, i)) extract(count(in M) = 2 and count(in F) = 1) only
#> elements: abe | abf
```

```sets
[s] {abef} classes(M = in range(a, d), F = in range(e, i)) drop(count(in M) = 2 and count(in F) = 1) only
#> elements: e | f
```

All the vowels and one of the other letters; the vowels and the digits:

```sets
[s] {palace} extract(in vowels and count(not in vowels) = 1) only
#> elements: paae | alae | aace
```

```sets
[s] {route66b} extract(in vowels or in digits) only
#> elements: oue66
```

The pieces can be any UTF-8 character: here the classes are the two colours of the suits of playing cards, and `extract` keeps one red suit and one black one, in the order of the
string.

```sets
[hand] {♠♣♥♦} classes(red = in {♥, ♦}, black = in {♠, ♣}) extract(count(in red) = 1 and count(in black) = 1) only
#> elements: ♠♥ | ♠♦ | ♣♥ | ♣♦
```

**The positions**, even and odd, `and` and `not`, one per block:

```sets
[s] {palace} drop(pos = 1) only
#> elements: alace
```

```sets
[s] {abcdef} extract(pos % 2 = 0) only
#> elements: bdf
```

```sets
[s] {abcdefnop} extract(in range(a, m) and pos % 2 = 1) only
#> elements: ace
```

```sets
[s] {palace} extract(not in vowels and pos > 1) only
#> elements: lc
```

**Classes that overlap.** In `abcde` let `V` be the vowels (`a`, `e`) and `O` the odd positions (`a`, `c`, `e`): the pieces in `V` **or** in `O` are `a`, `c`, `e`, and in the
second block the single piece `a` is at the same time one piece of `V` and one of `O`, so it satisfies both counts (`ac` would have 1 piece of V but 2 of O):

```sets
[s] {abcde} classes(V = in {a, e}, O = pos % 2 = 1) extract(in V or in O) only
#> elements: ace
```

```sets
[s] {abcde} classes(V = in {a, e}, O = pos % 2 = 1) extract(count(in V) = 1 and count(in O) = 1) only
#> elements: a | e
```

**The pieces next to a class**: `pos - 1 in B` is true for the piece whose predecessor is in `B`, `pos + 1 in B` for the piece whose successor is in `B`. In `abcbd` the
pieces after a `b` are `c` and `d`, the pieces before a `b` are `a` and `c`:

```sets
[s] {abcbd} classes(B = in {b}) extract(pos - 1 in B) only
#> elements: cd
```

```sets
[s] {abcbd} classes(B = in {b}) extract(pos + 1 in B) only
#> elements: ac
```

**Windows and filters**: a window (a contiguous substring with certain counts) is `substring` followed by `where` with `count(in CLASS)`, and a filter (the whole string, only
if it has certain counts) is a `where`. Here `a`…`d` are the "males" and `e`…`i` the "females": the string contains a single substring with 7 M
and 20 F. `substring(1, 1000)` makes every contiguous substring and `where` keeps those with the counts (the `where` is used while the substrings are generated, § 3.5).
`substring` follows the pieces, so it also works with the classes of several characters and with `units` (§ 3.9).

```sets
[s] {difhccgihaeeihggegebgehhehhfafdhffcdbfcccgfeggecdcifffgigeeae} classes(M = in range(a, d), F = in range(e, i)) substring(1, 1000) where count(in M) = 7 and count(in F) = 20
#> elements: ihggegebgehhehhfafdhffcdbfc
```

Of the words below, the ones with one or two vowels and at most one piece that is not a vowel:

```sets
[s] {abc, ace, aab, xaa, eee} classes(V = in {a, e}) where count(in V) in {1, 2} and count(not in V) <= 1
#> elements: ace | aab | xaa
```

`where` takes any condition (§ 4), not only counts: `where like "a%"` keeps the strings that start with `a`, and `where count(pos = 1 and in {a}) = 1` says the same through
the position. After `substring` the positions count **inside the window**, not in the original string: of `xaab`, the windows of two pieces that start with `a`.

```sets
[s] {abc, bac, aaa} where count(pos = 1 and in {a}) = 1
#> elements: abc | aaa
```

```sets
[s] {xaab} classes(A = in {a}) substring(2) where count(pos = 1 and in A) = 1
#> elements: aa | ab
```

### 3.9 An ordered set of elements, even repeated ones: `units("-")`

Normally the pieces of a word are its **characters**. With `units("-")` the pieces are those separated by the given text: `alpha-beta-alpha-gamma` has 4 pieces (with `alpha`
repeated). In the result the pieces that are kept are joined again with the same separator. The conditions recognize the pieces by their text or by their position.

```sets
[list] {alpha-beta-alpha-gamma} units("-") drop(count(in {alpha}) = 1) only
#> elements: alpha-beta-gamma | beta-alpha-gamma
```

A piece is a text like the others: of the lists below, those with two parts longer than three characters, and of their parts those that do not start with `b`.

```sets
[list] {anna-bob-carla, al-bo, bruno-elena-bob} units("-") where count(len > 3) = 2 extract(not like "b%") only
#> elements: anna-carla | elena
```

### 3.10 `extract`, `drop` and the other steps

* `extract` and `drop` are **functions like the others**: they are applied in the written order. Positions (`pos = 3`, …) count on the text *as it is at that moment*, so
  `reverse extract(…)` and `extract(…) reverse` are different things.
* `classes` and `units` are **definitions**: they hold for the whole set wherever you write them among its steps.
* The pools of the picks (§ 6.3) accept them like the other functions: the pieces after them are the objects.
* The choices can be very many: the program **warns** when the search exceeds about 2·10⁸ steps.

```sets
[s] {abc} classes(V = in vowels) substring(1, 1000) where count(in V) = 1 lowercase uppercase
#> elements: abc | a | ab | ABC | A | AB
```

```sets
[s] {abc} reverse extract(pos = 1) only
#> elements: a | c
```

`reverse` comes first, so `extract` takes the first piece of `abc` and of `cba`; written the other way round (`extract(pos = 1) only reverse`) the result is `a` only.

After a composite, `where count(…)` keeps only the concatenations that follow a rule: all the strings of 4 letters among `a`, `b`, `c` with exactly two `a`, 24 out of 81 (6
ways of placing the two `a` × 2 × 2 choices for the other two letters). Other counts are written the same way: `count(in A) in {1, 2}`, `count(in A) <= 1`, `count(in A) = len` (all the
letters are `a`).

```sets
[letter] {a, b, c}

[string] cross(letter, letter, letter, letter) classes(A = in {a}) where count(in A) = 2

#> elements: aabb | aabc | aacb | aacc | abab | abac | abba | abca | acab | acac | acba | acca
#>+ baab | baac | baba | baca | bbaa | bcaa | caab | caac | caba | caca | cbaa | ccaa
```

---

## 4. Conditions

A **condition** is true or false. The same language is used everywhere; what changes is **what** it looks at. A set is like a **table of SQL with one column**: you do not
write `select col from`, and the column is implied (`where like "K%"`, `where in {a, b}`), unless the condition talks about a **property** of the value (`len > 3`,
`count(in vowels)`) or about a **part** of it (the columns of a `cross`, the pieces of a candidate, the objects of a pick, the pieces of the classes).

### 4.1 Where conditions are written, and what they look at

| where you write it | what the condition looks at |
|---|---|
| `where COND` as a step of a set (§ 3.5) | every string produced by what precedes it; before every function `idx` is its place in the list, from 1 |
| … after `cross(…)` / `permute(…)` (§ 5.2) | also the names of the components, which are **columns** (§ 4.4), and `pieces` = the components present |
| … after `pick N from POOL` (§ 6.7) | with `count`, `sum`… the objects picked (`count(P)` is how many satisfy `P`, and `P` speaks of one object); without them, the string |
| `sep SET at COND` of a composite or a pick (§ 5.2, § 6.4) | every joint: `pos` = the components (objects) before it, `pieces` = all of them |
| `classes(NAME = COND, …)`, `extract(COND)`, `drop(COND)`, `count(COND)` (§ 3.7, § 3.8) | every piece of the word, with its position `pos`; `pieces` is how many they are |

The columns and the objects can be named in every `where` of the chain, also after functions: `cross(name, year) uppercase where year > 1990` looks at the year as it was
picked.

The numbers of the functions (§ 3.4) and the counts of `extract` and `drop` (§ 3.8) are written in the same language.

### 4.2 The expression language

| | |
|---|---|
| numbers | `3`, `-2`; `true` and `false`, which are 1 and 0 |
| arithmetic | `+ - * / % ^`, on the integers as in SQL: `/` and `%` truncate toward zero (`-7 / 2` is `-3`, `-7 % 2` is `-1`, the remainder has the sign of the dividend) and dividing by 0 gives 0; `^` is the power (`2 ^ 3` is 8; a negative power is its integer part: 0, unless the base is 1 or -1). A result beyond ±10^15 is ±10^15. A condition is worth 1 if true and 0 if false: `(len > 3) * 5` |
| numeric functions | `abs(x)`, `sqrt(x)` (the integer part of the square root; 0 for a negative number). The larger of two numbers is `case when x > y then x else y end` (`max` and `min` are the functions of a pick, § 6.8) |
| comparisons | `= != < <= > >=` (the equality is written `=`: `==` is a syntax error) |
| membership | `in {a, b, c}`, `in {range(2, 5)}`, `not in {…}`, `in NAME` (a declared set), `in vowels` (a predefined set, § 4.3), `in cross({A}, {h})`; a set of more words goes in parentheses (§ 2.1): `in (a union {x})`, `in (a uppercase)`; after a number the same sets, whose elements are numbers: `len in {1, 3}` |
| logic | `and`, `or`, `not` |
| choice | `case X when V then R … else R end`, `case when C then R … else R end` (the SQL forms); R is a number, a text in quotes or a condition (1 if it is true, 0 if it is false) |
| brackets | `( )` |

**In a comparison** (`=`, `!=`, `<`…) a text is written in quotes, a number as it is, and a bare word is a name: after `cross(first, second)` `first = "moon"` compares the column
with the text `moon`, `first = second` compares two columns, and `first = moon` is an error, «'moon' is not a value» (the membership in a set `moon` is `first in moon`). What
you write says how the two are compared:

| written | compared |
|---|---|
| with a **number**: `year >= 1990`, `value = 10` | as numbers, so `7` and `007` are equal and `10` is more than `9`; a text that is not a number is equal to no number, nor more nor less (in a calculation it is 0: `year + 1`) |
| with a **text**: `value = "K"`, `name < "m"` | as texts, in alphabetical order (by their bytes, as in SQL with the C collation): `"10"` comes before `"9"` |
| **two columns**: `first < second` | as numbers when both are numbers, otherwise as texts; the numbers come before the texts |

Where a number goes (`len`, `count(…)`, a calculation), a text in quotes that writes an integer is that number (`len = "2"` is `len = 2`, as in PHP 8). The text of the element itself is
compared with a list: `in {moon}`, `not in {moon}`.

The precedence is that of PostgreSQL:

| precedence (low to high) | operators | |
|---|---|---|
| 1 | `or` | left to right |
| 2 | `and` | left to right |
| 3 | `not` (before a condition) | |
| 4 | `= != < <= > >=`, `in`, `like`, `matches` and their negations `not in`, `not like`, `not matches` | **one per operand**: `a = b = c` is an error, `(a = b) = c` is not |
| 5 | `+ -` | left to right |
| 6 | `* / %` | left to right |
| 7 | `^` | left to right |
| 8 | `-` `+` (before a number) | |

So `-2 ^ 2` is 4, `2 * 3 ^ 2` is 18 and `2 ^ 3 ^ 2` is 64:

```sets
[word] {x} where -2 ^ 2 = 4 and 2 * 3 ^ 2 = 18 and 2 ^ 3 ^ 2 = 64
#> elements: x
```

`not` goes before a condition, never after an operator of a higher level (`a = not b` is an error); `&&`, `||` and `!` are not operators, and `!=` is «different from».
There is no `if … then`: **«if A then B»** is written `not A or B`, true when A is false and, when A is true, worth B; for a number that depends on a condition write
`case when`.

```sets
[word] {abcd, bcde, bc} where not len > 3 or like "a%"
#> elements: abcd | bc
```

The numbers are integers, as in SQL: `(len - 4) / 2` is `-1` for a word of one character (`-3 / 2` truncated toward zero), and `abs(len - 4) = 1` holds for three or five:

```sets
[word] {a, abc, abcde, abcdefg} where abs(len - 4) = 1 or (len - 4) / 2 = -1
#> elements: a | abc | abcde
```

### 4.3 The text of a word

* **Numbers of the text**: `len` (characters: Unicode code points, so a multi-byte UTF-8 character counts as one), `bytes`, and `idx` (the place of the element in its list,
  from 1: only in a `where` written before every function), compared with numbers or in calculations (`len * 2 > 5`).
* **`count(P)`** is the number of **pieces** of the text that satisfy the condition P, a number like `len`: `count(in {a, e, i, o, u}) >= 2`. A piece is the longest
  element of the sets that matches at that point (an element can have several characters: `count(in {b, be})` on `abe` is 1, the piece is `be`), otherwise one character
  (with `units`, § 3.9, the part between two separators); a character that is in no set is still a piece, so `count(not in {a, e})` counts all the others. P is a condition
  like the others (§ 4.2) on **one piece**, as on an object of a pick (§ 6.7): the piece is in a set with `in`, a list (`in {a, e}`, `in range(0, 9)`), a predefined set
  (below), a **declared set** (`[vowel] {a, e, i, o, u, y}`, then `count(in vowel)`), or any set in parentheses; its text has `len`, `bytes`, `like` and `matches`; `pos` is its place (from 1) and `pieces` the number of pieces; `true`, `case`,
  `and`, `or`, `not` and the brackets are those of every condition: `count(in {a, e} or in range(0, 9))`, `count(not in vowels)`, `count(in letters) - count(in vowels)`,
  `count(pos % 2 = 1 and in vowels)`. A piece has no pieces of its own and is not a pick: `count`, `sum` and the other functions of a pick, and `idx`, `seg` and the
  positions of a pick, are not about a piece. (In a pick `count(P)` counts the **objects**: § 6.7.)
* **The predefined sets** are sets like the others that the file does not declare: they go wherever a set goes (after `in`, in `cross`, `pick`, `change`, `sep`, a copy).
  The simple ones are ASCII, the extended ones (`…Ext`) take the characters of every script; the letters are **not capitals** (in lower case, and in `lettersExt` also
  those of the scripts without case: `日本`, the Arabic and the Hebrew letters), the capitals come with the function: `(letters uppercase)` is the 52 letters, `(letters
  uppercase only)` the 26 capitals, `(lettersExt uppercase only)` the capitals of every script, with the letters that have none (`ß`, `日`: `only` keeps what does not change).

  | set | its elements | | set | its elements |
  |---|---|---|---|---|
  | `vowels` | `a e i o u` | | `vowelsExt` | the vowels of the Latin script with or without diacritics: `a`, `à`, `é`, `ï`, `ö`, `ǖ`… (138) |
  | `consonants` | the other 21 letters from `a` to `z` | | `consonantsExt` | the other letters in lower case: `b`, `ç`, `ñ`, `ß`, `λ`, `ж`… (2095) |
  | `letters` | `a` … `z`, as `{range(a, z)}` | | `lettersExt` | the letters of every script that are not capitals: in lower case, or of a script without case (`日`, `ع`, `ש`) (134895) |
  | `digits` | `0` … `9`, as `{range(0, 9)}` | | `digitsExt` | the decimal digits of every script: `0`, `٣`, `३`… (680) |
  | `symbols` | the 32 signs of ASCII, `!` … `~` without letters and digits | | `symbolsExt` | punctuation and symbols (`€`, `♠`, `«`) and the control characters (8850) |
  | `spaces` | the space and the tab | | `spacesExt` | also the other space characters, as the no-break space (20) |

  A predefined set is made only when a name cites it (`count(in vowels)`; `cross(digits, digits)`
  is the hundred numbers from `00` to `99`, `pick 2 from vowels`, `change(1, symbols)`). A set of the file with the same name replaces it, wherever it is declared
  (`[vowels] {a, e, i, o, u, y}`); the names do not distinguish case, as every name (`VOWELS`). `uppercase` and `lowercase` are only functions, never sets. A combining accent (a decomposed `é` is `e` followed by U+0301) counts for `len` and is in no set. A byte that is not valid UTF-8
  counts as one character (for `len`, `like`, `matches` and the functions) and is in no set.
* **`like "PATTERN"`** is true if the **whole** text matches the pattern: `%` stands for any sequence of characters (also none), `_` for exactly one character, `\%` and `\_`
  for a real `%` and `_`; upper and lower case are different. So `like "c%"` is "starts with c", `like "%o"` "ends with o", `like "%a%"` "contains a", `like "_%b%"` "at
  least two characters and a b after the first", `like "a_c"` "exactly three characters, an a first and a c last".
* **`matches "REGEX"`** is true if the pattern appears in the text (anywhere; `^` and `$` for the start and the end). The pattern knows `.` `[a-z]` `[^0-9]` `\d` `\w` `\s`
  `|` `( )` `*` `+` `?` `{m,n}` and, at the start, `(?i)` to ignore case. It is written **raw**: a backslash belongs to the pattern (`matches "\d{2}"`). After it go a sign, which
  is that sign (`\.` is a dot, `\"` a quote, `\\` a backslash), the classes `\d` `\w` `\s` and their opposites `\D` `\W` `\S` (outside `[ ]`), and the escapes of every text
  (§ 1.4), `\n` `\r` `\t` `\uXXXX` `\u{X…}`: `matches "^[\u4e00-\u9fff]+$"` is a word of Chinese characters. Any other letter or digit is an error (`matches "\bhome\b"`:
  `wrong escape \b`). The pattern ends where every text in quotes ends. The engine is hand-made: always linear time, even with odd patterns; for this reason it has no
  back-references (`\1` … `\9`, «the same text the first group found»): they are an error that says so.
* **`in {home, sun}`**: the text is one of those (the elements of the list are written as in § 1.4; numbers too: `{2, 5, range(7, 9)}`); **`in NAME`**: one of the **variants**
  of the declared set NAME, also a `file` set (§ 3.5); `not in …`. After `in` goes one operand (§ 2.1): `in cross({A, K}, {h})`, and in parentheses `in (tried union {x, y})`,
  `in (tried uppercase)`. Written without them, `in tried uppercase` is the condition `in tried` followed by the function. **A set alone is never a
  condition**: membership is always written with `in` (`where {a}` and `count(vowels)` are errors).

```sets
[a] {diana, ab, a1b, sun} where (len < 3 or len > 4) and count(in letters) = len
#> elements: diana | ab
```

The predefined sets: `vowels` is `a e i o u`, so `Città` has one vowel (`à` and the capitals are not in it):

```sets
[w] {Città, ABE, aiuola, ÀÉ, xyz} where count(in vowels) >= 1

#> elements: Città | aiuola
```

With the extended set and the capitals (`vowelsExt uppercase`: the vowels with their capitals) the words with at least two vowels are four:

```sets
[w] {Città, ABE, aiuola, ÀÉ, xyz} where count(in (vowelsExt uppercase)) >= 2

#> elements: Città | ABE | aiuola | ÀÉ
```

A predefined set is also a piece: the numbers of two digits that begin with `0` or have two `7`.

```sets
[pin] cross(digits, digits) where count(in {7}) = 2 or like "0%"

#> elements: 00 | 01 | 02 | 03 | 04 | 05 | 06 | 07 | 08 | 09 | 77
```

A regular expression: one or more letters among `a`, `b`, `c` and then one digit, nothing before and nothing after. `xb1` starts with an `x`, `a12` has two digits:

```sets
[word] {ab1, abc, xb1, ccc9, a12} where matches "^[a-c]+[0-9]$"
#> elements: ab1 | ccc9
```

A `cross` after `in`: the cards that are an ace or a king of hearts or diamonds, without declaring the cross.

```sets
[card] {Ah, Kd, Qs, As} where in cross({A, K}, {h, d})

#> elements: Ah | Kd
```

### 4.4 Names in a condition: the columns and the pieces

After a `cross` (§ 5.2; also a `cross` written in a pick, § 6.6), in every `where` of its chain, the name of a component is its **column**: the part of the string that it
gave (written in any case: `NAME` is the same column). A column

* is compared with a number, a text in quotes or another column (§ 4.2): `year >= 1990`, `name = "anna"`, `name != surname`;
* takes the predicates of a text: `name in {anna, clara}`, `name in tried` (after `in` a name is a set), `name like "a%"`, `name matches "…"`, and their negations
  `name not in …`, `name not like "a%"`, `name not matches "…"`;
* has a length, `len(name)` and `bytes(name)`, and `count(name, P)`, the number of its characters that satisfy P (the conditions of `count(…)`, § 4.3:
  `count(name, in vowels) >= 2`).

The columns of a `cross` are the components written as a **name**, once (`cross(a, a)` has no column `a`: write two copies of the set, § 5.3). A value that no element of the
column has is not an error.

A condition about one column is checked as soon as that part is chosen (on the elements of that component, before the concatenations are built: nothing useless is
generated and the estimate of the count is exact); one about several columns (`name != surname`, `len(name) + len(year) > 6`) as soon as they are all chosen. One condition
can mix a column with the whole string (`len`, `count(…)`, a `like` without a name): `year > 1990 or len > 10` is checked on the whole string. `len` is always the length: a
component called `len` is the column `[len]`, and its length is `len([len])` (§ 1.4).

```sets
[name] {anna, bo}
[year] {7, 10, 9}

[candidate] cross(name, year)
  uppercase only
  where year >= 9 and name < "b" or len = 3

#> elements: ANNA10 | ANNA9 | BO7 | BO9
```

---

## 5. Composite sets: `cross`, `permute`, `sep`

`cross(…)` is a source whose elements are the concatenations of other sets: the steps written after it are applied **to the
whole string** (separators and tail included), not to the single pieces. As the last set of the file it gives the candidates (§ 7).

### 5.1 `cross(…)`: product in the written order

`cross(a, b, c)` takes one element from each argument, in the written order. The arguments are **sets**, also with their steps (§ 2.1); a list in braces with one element,
`{"-"}`, is a fixed text. Every component is **mandatory** unless it has `?`:

| argument | meaning |
|---|---|
| `name` | an element of that set |
| `name?` | optional (present or not); when every component is missing the concatenation is the empty text (with the tail, if any), as in the candidate (§ 1.3): `where pieces >= 1` leaves it out |
| `name, name` | a component repeated is written several times: `name, name, name` is three elements in a row; `name, name?, name?` is from one to three |
| `{"a", "b"}` | a set written right there (also with `?`) |
| `floating(name)` | a component that can stand in **any position** among the others, which stay in the written order (§ 5.3) |

```sets
[name] {diana, paul}

[year] {1990}

[account] cross(name, {-}, year?)

#> elements: diana- | diana-1990 | paul- | paul-1990
```

All the strings of three letters, 26 × 26 × 26 = 17 576:

```sets
[az] {range(a, z)}

[three_letters] cross(az, az, az)

#> count: 17576
#> contains: abc
#> contains: zzz
#> not contains: ab
#> not contains: abcd
```

To repeat a component, write it as many times as it is wanted; an optional one gives strings of different lengths in one go. All the
strings of 3 or 4 binary digits:

```sets
[bit] {0, 1}

[code] cross(bit, bit, bit, bit?)

#> elements: 000 | 0000 | 0001 | 001 | 0010 | 0011 | 010 | 0100 | 0101 | 011 | 0110 | 0111 | 100 | 1000
#>+ 1001 | 101 | 1010 | 1011 | 110 | 1100 | 1101 | 111 | 1110 | 1111
```

### 5.2 The parts of a composite: `sep`, `tail`, `directions`

Right after `cross(…)` or `permute(…)`, in any order, go its parts. They belong to the concatenation, so they come before the steps: after the first function or `where` a
`sep` is a syntax error. A pick has `sep` too (§ 6.4), in the same way.

| part | meaning |
|---|---|
| `sep SET` | the separators between the components, a set as everywhere: `sep {-}`, or `sep {"", "-", "/"}` (each one is tried, **the same at all the joints**; `""` is the joint without separator). Several `sep` add up. Without a `sep` the components are glued; `sep {}`, the empty set as everywhere (also a set with no elements, `sep s` with `[s] {}`), gives no separator: when every `sep` gives none, only the concatenations of one component remain (with a warning) |
| `sep SET at CONDITION` | another separator **instead of** the one of `sep` at the joints where the condition holds: `pos` = how many components come before the joint, `pieces` = how many components in all (`pieces - pos` after it): `sep {/} at pos in {2, 4}`, `sep {/} at pos % 2 = 0` (every two components), `sep {/} at pieces = 6 and pos = 3` (only with six). Every `sep … at` gives the same separators, in the same order, and is an **alternative layout** of the cuts, tried for every concatenation where it cuts somewhere (one that cuts nowhere is no layout; where none cuts, the joints take the separator of `sep`), and a list tries each of its separators. It reaches the first 63 joints (a condition that holds at a later one is an error) |
| `tail SET` | a text after the last component, without a separator: `tail {!}`, or `tail {"", "!"}` (each one is tried; `""` is no tail). Several `tail` add up. Without a `tail` there is no tail; when every `tail` is the empty set, nothing is left (with a warning) |
| `directions both` | the components that are not floating also in the reverse order (`cross(a, b)`: `ab` and `ba`); without it only the written order is tried |

The **`where`** written after a composite knows its components (**columns**, below) and `pieces`, the number of components present in the concatenation, as in `sep … at`. It is used while the
strings are generated (§ 3.5). A condition on `pieces` names nothing else; a component called `pieces` is written in brackets, `[pieces] = 2`.

Two of three optional letters, in every order: `pieces` counts the components present.

```sets
[a] {a}
[b] {b}
[c] {c}

[p] permute(a?, b?, c?)
  where pieces = 2

#> elements: cb | bc | ca | ac | ba | ab
```

An optional component that is absent has no joint of its own, and the separator is the same at every joint:

```sets
[a] {1}
[b] {2}

[c] {3}

[t] cross(a, b?, c)
  sep {"", -}

#> elements: 13 | 1-3 | 123 | 1-2-3
```

Two `sep … at` are two layouts, each with the separators of its list; one that holds at no joint of a concatenation is no layout for it:

```sets
[a] {x}

[w] cross(a, a, a?, a)
  sep {-}
  sep {"/", "+"} at pos = 1
  sep {"/", "+"} at pieces = 4 and pos = 3

#> elements: x/x-x | x+x-x | x/x-x-x | x+x-x-x | x-x-x/x | x-x-x+x
```

**The separators are a set.** After `sep` and `tail` comes a set, one operand (§ 2.1): a list, read as every list (§ 1.4), the name of a set (`sep s`: its **elements**, after
its steps, as if they were written in braces), `range(1, 3)` (it tries `1`, `2` and `3`), or a set in parentheses (`sep (s union {"."})`). A bare word is always a name, and **a
text is written in a list**: `sep {-}`, `sep {" "}` for a space (`sep "-"` is a syntax
error). The set is a **list of values**, as the pool of a pick and the set of `change(K, NAME)`: any set in memory, also a `cross` or a `permute` (its strings) and a `file(…)`
set (read into memory, § 2.4); a `text(…)` set, a set generated on the fly or a pick (made after the file is read) is an error, with the same message in the three places.

```sets
[s] {"-", "_"}
[l] {a, b}
[w] cross(l, l)
  sep s
  sep {s}

#> elements: a-a | a_a | asa | a-b | a_b | asb | b-a | b_a | bsa | b-b | b_b | bsb
```

A separator at a given joint, and a condition on the whole string:

```sets
[w] {sun, sea, wind}

[t] cross(w, w, w)
  sep {-}
  sep {/} at pos = 2
  where like "sun-%/wind"

#> elements: sun-sun/wind | sun-sea/wind | sun-wind/wind
```

A tail and the two directions of a cross that is a component of another one: the tail goes after the last component of the cross, `directions both` reverses its components,
and the other cross adds `.com`:

```sets
[name] {anna}
[year] {1990, 2000}

[account] cross(name, year)
  sep {-}
  tail {"", "!"}
  directions both

[candidate] cross(account, {.com})

#> elements: anna-1990.com | anna-1990!.com | anna-2000.com | anna-2000!.com | 1990-anna.com | 1990-anna!.com | 2000-anna.com
#>+ 2000-anna!.com
```

**Different separators chosen joint by joint**: interleave an optional set between the components, `cross(a, s?, b, s?, c)`. A date with `/`, `-` or nothing at each joint,
each joint for itself (36 strings):

```sets
[day] {01, 02}

[month] {11, 12}

[year] {1990}

[date] cross(day, {/, -}?, month, {/, -}?, year)

#> count: 36
#> contains: 01-11/1990
#> contains: 02121990
```

Three letters with nothing, a space or a slash at each joint (`a b/p`); `change(1, {0})`, written after the cross, works on the whole string and can turn **any** character
into `0`, a separator too (`a b0p`). With `cross(az, az, az) sep {"", " ", /}` the separator would instead be the same at both joints.

```sets
[az] {range(a, z)}

[s] {" ", /}         # a space (in quotes, otherwise the spaces at the ends of an element do not count) and a slash

[three] cross(az, s?, az, s?, az) change(1, {0})

#> count: 281892
#> contains: a b0p
#> contains: a b/p
#> contains: a0c
#> contains: abc
#> not contains: a b00
```

**Columns.** In a `where` after a cross, wherever it is in the chain, the name of a component is its **column** (§ 4.4): the element that the component gave, before the
functions of the cross. The whole string is `len`, `bytes`, `count(P)`, as everywhere, and it is the string as it is at that point: in `cross(a, b) uppercase where b = "x" and
like "A%"` `b` is the element of `b` and the `like` looks at the capitals. An optional component is a column too, and its text is `""` when it is absent
(`cross(a, y?) where y = ""` keeps the concatenations without `y`), and so is a `floating` one; a component written twice (`cross(y, y)`) has no column, and naming it is an
error that says why. The words `sep` and `tail` are the separator and the tail of the concatenation: `where sep = "-"` (§ 7.2).

```sets
[name] {anna, bob, clara}

[year] {1985, 1990, 2001, x99}

[c] cross(name, {"-"}, year)
  where year >= 1990 and name != "bob" and len <= 10

#> elements: anna-1990 | anna-2001 | clara-1990 | clara-2001
```

Everything together: a word, a number from 1 to 12 and a letter, written `word.N-x` or `wordN-x` (`sep {"", "."}` at every joint, `-` at the last one, `pos = pieces - 1`), at
least 8 characters, and never `star` followed by an even number (a `where` with a regular expression on the whole string):

```sets
[word] {star, moon}

[num] range(1, 12)

[letter] {a, b}

[code] cross(word, num, letter)
  sep {"", "."}
  sep {-} at pos = pieces - 1
  where len >= 8
  where not matches "^star\.?\d*[02468]-"

#> count: 44
#> contains: moon.1-a
#> contains: moon12-b
#> contains: star.11-b
#> not contains: star.12-a
#> not contains: star.2-a
#> not contains: moon1-a
```

### 5.3 `floating(…)`, `permute(…)`; the same set twice

`floating(name)` as an argument of `cross` slides that component into every position among the others, which stay in the written order: with n fixed components and f floating
ones the arrangements are (n+f)!/n!. `permute(a, b, c)` tries **all the orders**: it is `cross` with all the components floating (here too, `?` for the optional ones).

```sets
[name] {paul, anna}

[year] {1990, 2001}

[symbol] {!}

[t] cross(name, year, floating(symbol))

#> count: 12
#> contains: !paul1990
#> contains: anna!2001
#> contains: paul2001!
```

```sets
[a] {sun, moon}

[b] {sea, hill}

[c] {wind}

[t] permute(a, b, c)

#> count: 24
#> contains: windseasun
#> contains: moonwindhill
```

A `cross` (and a `permute`) **repeats** its sets: `cross(word, {" "}, word)` also gives `rose rose`. To name the two places in a condition write two copies:

```sets
[first] {rose, moon}
[second] first

[pair] cross(first, second)
  sep {" "}
  where first <= second

#> elements: rose rose | moon rose | moon moon
```

Two **different** elements of the same set, in every order,
are a **pick** (§ 6): `pick 2 from p`, with `sep {" "}` for a space between them; it is generated on the fly when it does not fit in memory, and an element written twice
(§ 1.3) is two objects, so `[p] {a, b, a}` gives `aa` too (§ 6.3).

```sets
[p] {rose, moon, sun}

[f] pick 2 from p

#> elements: rosemoon | rosesun | moonrose | moonsun | sunrose | sunmoon
```

With a `where not in` (§ 3.5) first: two different words of a list, without the words of another list.

```sets
[all_words] {rose, moon, sun}

[bad_words] {moon}

[good_words] all_words where not in bad_words

[pair] pick 2 from good_words
  sep {" "}

#> elements: rose sun | sun rose
```

### 5.4 Functions, ingredients and size

The steps written after `cross(…)` / `permute(…)` work on the whole concatenations, in the written order: `capitalize` makes the first letter of the **string** uppercase
(`Diana-1990`), not that of every piece. The steps of the components are applied first, to their elements.

```sets
[name] {diana, paul}

[year] {1990, 2000}

[account] cross(name, {-}, year?) capitalize

#> elements: diana- | Diana- | diana-1990 | Diana-1990 | diana-2000 | Diana-2000 | paul- | Paul-
#>+ paul-1990 | Paul-1990 | paul-2000 | Paul-2000
```

A composite can be an ingredient of another one, at any depth. Here each level has its own functions: `word` is two syllables (9 words), `phrase` two words joined by `_`
(81 phrases) and, with `reverse`, their reverses too.

```sets
[syllable] {ba, be, bi}

[word] cross(syllable, syllable)

[phrase] cross(word, {_}, word) reverse

#> count: 162
#> contains: baba_bebi
#> contains: ibeb_abab
```

**Size.** A composite that fits in the memory limit (§ 9.2) is built in RAM, without duplicates. The program first **estimates** how many strings there will be: if they do not
fit (or are more than about 2·10⁹) it **generates them on the fly**, one element at a time, as for a `file` set: the steps are applied element by element, the
summary says `generated on the fly` and `--count` becomes an estimate (the same string can come out of two templates, and a `where` is measured on a sample of the
elements). This holds only for a component of the last set in its place (neither `floating(…)`, nor a part of a union); in the other cases the program
stops and says why. If the different **shapes** (orders × repetitions × separators, for instance `permute(a, a, a, a, a, a, a, a, a, a, a, a)` = 12! orders) are more than
2·10⁷, the program stops at once, before enumerating them: even on the fly they are all enumerated once, for the signature of the content.

---

## 6. Picks: `pick N from POOL`

A **pick** is a source of elements: a number of **objects** is picked from a **pool** (an ordinary set: a deck of cards, but also words, syllables, numbers, symbols) and
glued together with **separators**; the resulting string is an element. The **allowed** picks are described with **conditions**, and the program **does not even generate**
the picks they exclude. It reads like a query: `[hand] pick 10 from deck sep {" "} where …`. The set of the picks is a set like the
others: it has its steps and it combines with the other sets.

### 6.1 In 30 seconds

An urn with 4 blue and 5 red balls (an object written twice is two copies of it); 5 draws without putting the balls back, with a hyphen between them. The order of the draws
matters (`B-R` and `R-B` are different candidates): the 2⁵ = 32 sequences of blue and red, except `B-B-B-B-B` (there are only 4 blue balls).

```sets
[urn] {B, B, B, B, R, R, R, R, R}

[draws] pick 5 from urn
  sep {-}

#> count: 31
#> contains: B-R-R-B-R
#> contains: R-R-R-R-R
#> not contains: B-B-B-B-B
```

A deck of 52 cards written as a `cross` of its **columns** inside the pick (§ 6.6), with points given by `case` (in the names of the cards `A K Q J` are ace, king, queen,
jack and `c d h s` are clubs, diamonds, hearts, spades: `As` is the ace of spades):

```sets
[value] {range(2, 10), J, Q, K, A}
[suit] {c, d, h, s}

[hand] pick range(3, 4) from cross(value, suit)   # 52 objects: 2c, 2d, ... As; 3 or 4 of them
  sep {"", "-"}                                   # no separator, or a hyphen between the objects
  where count(in {As}) >= 1                       # the ace of spades is there...
  where count(value in {J, Q, K}) >= 1            # ...at least one face card...
  where groups(value, 2) >= 1                     # ...at least one pair of the same value
  where sum(case when value in {J, Q, K} then 10 when value = "A" then 11 else value end) <= 30

#> contains: As2s2hJs
```

### 6.2 The parts of a pick

```
[NAME] pick SIZE from POOL
  with replacement                         an object can come out again
  sep SET                                  the separators between the objects
  sep SET at CONDITION                     another separator at the points where the condition holds
  where CONDITION                          and the other steps, as after every source
```

`SIZE` is a number (`10`), `range(3, 5)` or a list (`{4, 6}`, `{2, range(5, 9, 2)}`: read as every list, § 1.4). Without `with replacement` an object comes out at most as
many times as it is in the pool; with it the object goes back every time. `with replacement` and `sep`, in any order, come right after the pool, before the steps.

`from` takes **one** operand (§ 2.1): a name, a list (`pick 2 from {a, b, a}`: a list keeps what is written, two copies of `a`), `cross(value, suit)`, `range(1, 9)`, or any set
in parentheses. So `pick 2 from a union b` is the union of the picks from `a` and of
the elements of `b`; a pick from the union is written `pick 2 from (a union b)`, and one from a pool with steps `pick 2 from (deck where like "K%")`: without the parentheses the `where` is
about the pick.

```sets
[u] pick 2 from {a, b, a}

#> elements: aa | ab | ba
```

### 6.3 The pool is a set

**The elements of the pool are the objects**, and **their order is the order of the pool** (what `ascending(idx)` follows, § 6.5). An object written **twice is two copies** (the
urn above).

The steps of the pool make the objects: with `[deck] {Kh, Qs} uppercase` the pool has four objects, `Kh`, `Qs`, `KH`, `QS`, and `KH` is
another object than `Kh` (both can come out in the same pick: to forbid it write a condition, or put the function on the pick, `pick 2 from deck uppercase`, so it acts on the
strings it produces); a `where` in the pool, `(deck where like "K%")`, keeps only the objects that start with `K`. An
object in two parts of a union is two copies (`urn union urn` is two urns; `distinct(urn union urn)` one).

The pool cannot be a `text(…)` or another pick (a list of values is in memory, and a `file(…)` set is
read into memory, § 2.4: the same check and the same message as for `sep NAME` and `change(K, NAME)`, § 5.2).

### 6.4 `sep`: the separators

`sep` and `sep … at` are those of a composite (§ 5.2), with the **objects** in the place of the components: `sep {" "}` puts a space between the objects, `sep {"", "-"}`
tries both, and at a joint `pos` is how many objects come before it and `pieces` how many in all (with `pick {4, 6}` `pieces` is 4 or 6, § 6.7): `sep {" / "} at pos in {3, 7}` cuts
after the 3rd and the 7th object. The stretches between the cuts are the **segments**, which the conditions can name (§ 6.5, § 6.7).

```sets
[s] {"-", "_"}
[l] {a, b}
[w] pick 2 from l
  sep s

#> elements: a-b | a_b | b-a | b_a
```

### 6.5 The order of the objects: `where ascending(…)`

Without a condition on the order, the order is free (in the urn `B-R` and `R-B` are different candidates). `where ascending(idx)` (`idx` is the place of an object in the pool)
keeps the objects in the order of the pool, the copies of an object side by side; `where descending(idx)` is the opposite order; with `segment` the order holds **inside each
segment** only. When the pool is a `cross` the keys can be its columns (§ 6.6): `where ascending(suit)`, `where ascending(value, suit)` (several keys: lexicographic order).
It is a condition like the others (§ 6.7): `strict`, `where P`, inside `not` and `or`. The place of an object is its place among the strings of the pool, in the order
in which its functions give them (§ 3.1: first every element, then the variants of each function), so a variant comes after all the elements:

```sets
[pool] {ab, c} uppercase
[hand] pick 2 from pool
  sep {-}
  where ascending(idx, strict)

#> elements: ab-c | ab-AB | ab-C | c-AB | c-C | AB-C
```

A hand of 5 cards out of the 16 aces, kings, queens and jacks: the queen of diamonds, at least 2 kings, a jack and a spade; a slash after the 2nd card, and the order of the
deck inside each group but not between them: `K♥ K♦ / K♠ Q♦ J♠` is there, `K♦ K♥ / …` is not (`K♦` before `K♥` inside a group), nor `… / Q♦ J♠ K♠`.

```sets
[deck] {A♥, A♦, A♣, A♠, K♥, K♦, K♣, K♠, Q♥, Q♦, Q♣, Q♠, J♥, J♦, J♣, J♠}

[hand] pick 5 from deck
  sep {" "}
  sep {" / "} at pos in {2}
  where count(in {Q♦}) = 1
  where count(like "K%") >= 2
  where count(like "J%") >= 1
  where count(like "%♠") >= 1
  where ascending(idx, segment)

#> count: 1630
#> contains: A♠ J♠ / K♣ K♠ Q♦
#> contains: K♥ K♦ / K♠ Q♦ J♠
#> not contains: K♦ K♥ / K♠ Q♦ J♠
#> not contains: K♥ K♦ / K♠ Q♥ J♠
#> not contains: K♥ K♦ / Q♦ J♠ K♠
```

### 6.6 Columns: a pool made with `cross`

When the pool is a `cross`, every object knows its parts: its **columns**, named after the components, as in a `where` of the cross itself (§ 5.2). It is the same whether the
cross is written in the pick or has a name of its own: with `[deck] cross(value, suit)`, `pick 2 from deck` and `pick 2 from cross(value, suit)` are the same pick, and in both
an object has its `value` and its `suit`. The first set varies slowest, so the deck is in the order of `value`:

```sets
[value] {A, K, Q}
[suit]  {♥, ♦, ♣}

[hand] pick 4 from cross(value, suit)          # 9 cards: A♥ A♦ A♣ K♥ ... Q♣
  sep {" "}
  sep {" / "} at pos % 2 = 0
  where count(*) in {0, 2, 4} per value
  where ascending(idx)

#> count: 27
#> contains: A♥ A♦ / K♦ K♣
#> not contains: A♥ K♦ / A♦ K♣
#> not contains: K♦ K♣ / A♥ A♦
```

`count(*) in {0, 2, 4} per value` repeats the condition for every value (§ 6.7): each of `A`, `K`, `Q` is in the hand 0, 2 or 4 times, so with 4 cards out of 3 suits the hand
is two pairs of different values: 3 choices of the two values × 3 × 3 choices of the suits = 27. `sep {" / "} at pos % 2 = 0` puts a slash after every two cards and
`where ascending(idx)` keeps the order of the deck.

**The steps of the pool keep the columns**: `[deck] cross(value, suit) uppercase where suit != "c"` still knows which value and which suit made each object. **The name of a column** is that of the component, written
as every name (§ 1.4), also with its steps: in `cross((x where not in {a}), u)` the columns are `x` and `u`. A component without a name (`{-}`, a set in parentheses that cites no
declared set, or several) is part of the object like the others, but no condition can name it. A component can be any list in memory, also a `file(…)` set, a `cross` or a `permute`.

**The pool has no columns** when its `cross` has `sep`, `tail`, `directions`, a component that is optional, `floating(…)` or written twice, or when two parts of a union are
crosses: then its objects are strings and nothing more, and the error of a condition that names a column says which of these it is.

```sets
[x] {a, b, c}
[y] {p, q}
[u] x union y

[k] pick 2 from cross((x where not in {a}), u)
  sep {-}
  where count(x = "b") >= 1 and count(u = "q") >= 1

#> order: any
#> count: 26
#> contains: bq-cp
#> not contains: cp-cq
```

To leave some objects out, write a `where` right after the `cross`, in the pool, with the columns or with the whole object; the order stays that of the cross:

```sets
[value] {A, K, Q}
[suit] {h, s}
[deck] cross(value, suit) where value != "K" and not in {Qs}     # Ah As Qh

[hand] pick 2 from deck
  where count(value = "A") = 1

#> elements: AhQh | AsQh | QhAh | QhAs
```

A pool can be a union with a `cross` among its parts: `pick 5 from (cross(value, suit) union {J1, J2})` has the 52 cards (with their columns) and the two jokers (without
columns); the name of a set is a condition on the object (`count(in jokers) <= 1` after `[jokers] {J1, J2}`). An item of another part that names a card of the cross is a copy
of that card, with its columns (`cross(value, suit) union {Ah}` has two aces of hearts).

```sets
[value] {A, K}
[suit] {h}
[jokers] {J1, J2}

[hand] pick 2 from (cross(value, suit) union jokers)
  where count(in jokers) <= 1

#> count: 10
#> contains: AhJ1
#> not contains: J1J2
```

### 6.7 `where`: the conditions on the pick

A `where` after a pick is a condition (§ 4.2) on the **objects picked** or on the **string** they make; several `where` must all hold. There are **two levels**:

* the **pick level**, the condition itself: all the objects together, through the **functions** of § 6.8 (`count(P) >= 1`, `sum(E) <= 40`, `count(distinct A) = 1`,
  `groups(A, 2) = 1`, `ascending(idx)`, `pattern(…)`) and the numbers `pieces` (the objects of the pick) and `nseg` (its segments). A condition that uses none of them talks about the
  **whole string**: `where len <= 12`, `where like "A%"`. The two kinds can be mixed (`count(value = "A") = 1 or len > 5`); after a function of the pick, which changes the string,
  they are joined only with `and`;
* the **object level**, inside the brackets of the functions: `P` is a condition on **one** object, `E` a number computed from one object. They can use
  * **the object itself**, with `in`: the object is one of a list, compared with the **whole object** (`count(in {Q♦}) = 1` "the queen of diamonds is there",
    `count(in {K♥, K♦, K♣, K♠}) >= 3` "at least three kings", `first(in {K♥, K♦})`, `sum(E, in {As})`), or one of a declared set (`count(in kings) >= 3` after
    `[kings] {K♥, K♦, K♣, K♠}`, also `count(in (kings union {A♠}))`; an element that the pool does not have is never there: `count(in vowels)` counts the `a` and the `e` of the pool
    `{a, b, e}`; a pick cannot be named here, because the picks are made after their conditions);
  * the **columns** of a pool made with `cross` (§ 6.6): `value in {J, Q, K}`, `value in faces` (a declared set of values), `value = "K"`, `suit != "♠"`, `value >= 9`. They are
    compared as everywhere (§ 4.2): with a number as numbers, with a text in alphabetical order. The place in the list does not count here, so "a jack or higher" is written
    `value in {J, Q, K, A}`; it counts for `ascending`, `descending`, `run` and `groups` (§ 6.8);
  * the **text** of the object: `like "K%"`, `like "%♠"`, `matches "regex"`, `len > 2`, `bytes`, `count(in digits) > 0`, `count(in vowels)`;
  * the **position**: `pos` (1 = the first object; the last one is `pos = pieces`, from the end `pieces - pos + 1`), `pieces`, and with segments `seg`, `spos`, `sn` and `nseg`
    (the table below); `idx` is the place of the object in the pool (1, 2, …);
  * **`case`**, to give each object a number, `sum(case value when "A" then 11 when "K" then 4 when "Q" then 3 when "J" then 2 else 0 end) <= 40` (the points of the cards; `else value` gives
    the number written on the card; a condition gives 1 if it is true and 0 if it is false), or a text in quotes: `count(distinct case suit when {♥, ♦} then "red" else "black" end) = 1` (all the cards of one colour); also `case when CONDITION then … end`.
    The text is compared as the value of a column is: `count(case suit when {♥, ♦} then "red" else "black" end = "red") = 2` (two red cards), `… end != "black"`, `… end in {red, black}`. It has no
    order (`<`, `>`) and cannot be summed or used in a calculation; a text that writes a number is that number. `true` and `false` are the numbers 1 and 0:
    `sum(case when value = "A" then true else false end) = 1` (exactly one ace).

After a pick `count(…)` always counts **objects**: with the pool `{H, S, Hx}`, `pick 2` and `count(in {H, S}) = 2` give `HS` and `SH`, not `HxS`. To count the characters of the string
put the pick in parentheses, which make it a set like the others: `(pick 2 from p) where count(in vowels) = 2`.

**`pieces` is a word of the language, not a number you write**: it is the number of objects of the pick **that is being built**. With `pick 7 from …` it is always 7; with
`pick {4, 6} from …` it is 4 while a hand of 4 objects is built and 6 while a hand of 6 is built, so `count(pos = pieces and P) >= 1` is "the **last** object satisfies P" for both
sizes and `where (pieces = 4 and …) or (pieces != 4 and …)` gives the two sizes different rules. (Under a cross `pieces` is the number of components, § 5.2; in a condition on the pieces of a
word the number of its pieces, § 3.7.) Here the last object must be `A`: for the pairs `pieces` is 2, for the triples 3.

```sets
[l] {A, B, C}

[w] pick {2, 3} from l
  sep {" "}
  where count(pos = pieces and in {A}) >= 1

#> elements: B A | C A | B C A | C B A
```

**The segments** are the stretches that `sep … at` cuts (§ 6.4). In a pick of five objects cut after the second one, `AB/CDE`:

| word | what it is | `A` | `B` | `C` | `D` | `E` |
|---|---|---|---|---|---|---|
| `pos` | the place of the object in the pick | 1 | 2 | 3 | 4 | 5 |
| `seg` | the segment where it is | 1 | 1 | 2 | 2 | 2 |
| `spos` | its place in that segment | 1 | 2 | 1 | 2 | 3 |
| `sn` | how many objects that segment has | 2 | 2 | 3 | 3 | 3 |

`nseg` is how many segments there are, here 2. So `spos = 1` is the first object of a segment, `spos = sn` the last one, `seg = nseg` an object of the last segment. Here `A` is the
first of its segment:

```sets
[p] {A, B, C}

[k] pick 3 from p
  sep {/} at pos = 2
  where count(spos = 1 and in {A}) = 1

#> elements: AB/C | AC/B | BC/A | CB/A
```

**`COND per COLUMN`** at the end of a `where` repeats the condition for **every value** of a column (the `GROUP BY … HAVING` of SQL): `where count(*) in {0, 2, 4} per value` is
`count(value = "A") in {0, 2, 4} and count(value = "K") in {0, 2, 4} and …` for all the values of the set of the column, **also those that are not in the pick** (for them `count(*)` is 0: that is why the
list has the 0). In `COND`, `count(*)` is the number of objects with the value V, `count(P)` becomes `count(value = V and P)` and `sum(E)` or `sum(E, P)` count only the objects
with the value V; the other functions cannot be repeated this way. Without `per`, `count(*)` is the number of all the objects, `pieces`.

### 6.8 The functions on the pick

In the table `P` is a condition on one object, `E` a number computed from one object (a column of numbers, a `case`, `idx`, `len`, a calculation), `A` a **column** of the pool
(or a property of the text, `len`).

| function | in a few words |
|---|---|
| `count(P)` | how many objects satisfy P |
| `count(distinct X[, P])` | how many different values X takes (X: a column, a `case`) |
| `sum(E[, P])`, `max(E[, P])`, `min(E[, P])` | the total, the largest, the smallest value of E over the objects (that satisfy P) |
| `groups(A, k[, P])` | how many groups of k objects with the same value of A can be made, each object in one group at most |
| `values(A, k[, P])` | how many values of A are there at least k times |
| `run(A, L[, circular][, P])` | true if L values of A that follow each other in the set of A are all there |
| `disjoint(P1, P2, P3, …)` | true if **different** objects can be found, one for each condition: one for P1, another one for P2, another one for P3… |
| `first(P)`, `last(P)`, `adjacent(P, Q)` | the first object satisfies P / the last one does / an object P is **immediately** followed by an object Q |
| `ascending(keys[, segment][, strict][, where P])`, `descending(…)` | the objects are in order by the keys (columns, `idx`) |
| `pattern(element element …)` | the whole sequence of objects has this shape (like a regular expression) |
| `count(a, b, C)` | how many pairs of objects, `a` before `b`, satisfy C (`pos(b) = pos(a) + 1`: only the objects side by side) |
| `COND per A` | COND holds for every value of A (§ 6.7) |

The explanations use one **example hand**, seven cards in this order: `K♥ K♦ K♣ K♠ 5♥ 5♦ 7♣` (`pieces` is 7; `value` is `K` four times, `5` twice, `7` once). Its numbers are
checked by the block at the end of this section; the small blocks show each function at work on a small deck.

**`count(P)`**: in the hand `count(value = "K")` = 4, `count(suit = "♥")` = 2 (`K♥`, `5♥`), `count(value = 5 and suit = "♦")` = 1, `count(suit = "♠" and value != "K")` = 0. The
usual forms: `count(P) >= 1` "there is at least one", `count(P) = 0` "there is none", `count(not P) = 0` "they all satisfy P".

**`count(distinct X[, P])`**: in the hand `count(distinct value)` = 3, `count(distinct suit)` = 4, `count(distinct value, suit = "♥")` = 2 (`K♥` and `5♥`).
`count(distinct suit) = 1` is a flush. X cannot depend on the position (`pos`, `seg`…) nor on `pieces`. Of the 6 cards `A K Q` of hearts and diamonds, the hands of three cards of
one suit:

```sets
[value] {A, K, Q}
[suit] {h, d}

[w] pick 3 from cross(value, suit)
  where count(distinct suit) = 1
  where ascending(idx)

#> elements: AhKhQh | AdKdQd
```

**`sum(E[, P])`, `max(E[, P])`, `min(E[, P])`**: E is computed for every object (that satisfies P); a value that is not a number counts 0 for `sum` and is ignored by `max` and
`min`, and they give 0 if there is none. With the points
`case value when "K" then 10 when 5 then 5 when 7 then 7 end` the hand has `sum` = 4 × 10 + 2 × 5 + 7 = 57, `max` = 10, `min` = 5, and `sum(…, suit = "♥")` = 10 + 5 = 15. Two cards worth at
least 15 points out of the hearts `A K Q` (ace 11, king 4, queen 3): only the ace with the king, in both orders.

```sets
[value] {A, K, Q}
[suit] {h}

[w] pick 2 from cross(value, suit)
  where sum(case value when "A" then 11 when "K" then 4 else 3 end) >= 15

#> elements: AhKh | KhAh
```

**`groups(A, k[, P])` and `values(A, k[, P])`** both look at **how many times each value of A** is in the pick, but they count different things:

* `groups(A, k)` counts **groups of objects**: for every value, (how many times it is there) ÷ k rounded down, added up. In the hand `groups(value, 2)` = 3 (the four `K`
  make 2 pairs, the two `5` one), `groups(value, 3)` = 1, `groups(value, 4)` = 1.
* `values(A, k)` counts **values**: how many values of A are there at least k times. In the hand `values(value, 2)` = 2 (`K` and `5`), `values(value, 3)` = 1 (`K`),
  `values(value, 1)` = 3 (the same as `count(distinct value)`).

So four equal cards are 2 for `groups(value, 2)` (two pairs) and 1 for `values(value, 2)` (one value). "Two pairs of different values" is `values(value, 2) >= 2`; "two pairs,
also four of a kind" is `groups(value, 2) >= 2`; a full house is `values(value, 3) = 1 and values(value, 2) = 2`. With P they look only at the objects that satisfy P
(`groups(value, 2, suit in {♥, ♦})`: the pairs among the red cards). An object without a value of A (a part of a union outside the `cross`) does not count. Four cards out of
the 12 `A K Q` of the four suits: two pairs, also four of a kind (111 hands, `AhAdAcAs` among them), and then only two pairs of different values (108):

```sets
[value] {A, K, Q}
[suit] {h, d, c, s}

[w] pick 4 from cross(value, suit)
  where groups(value, 2) = 2
  where ascending(idx)

#> count: 111
#> contains: AhAdKhKd
#> contains: AhAdAcAs
```

```sets
[value] {A, K, Q}
[suit] {h, d, c, s}

[w] pick 4 from cross(value, suit)
  where values(value, 2) = 2
  where ascending(idx)

#> count: 108
#> contains: AhAdKhKd
#> not contains: AhAdAcAs
```

**`run(A, L[, circular][, P])`** is true if L values of A that **follow each other in the set of A** are all in the pick, each at least once, in any order and wherever they
are. The order is the one in which you write the set, not that of the numbers or of the alphabet. With `[value] {A, K, Q, J}` the runs of 3 are `A K Q` and `K Q J`; with `circular` the list goes round after its last value, so `Q J A` and `J A K` are runs too. A
straight of the usual deck is `run(value, 5)` with `[value] {range(2, 10), J, Q, K, A}` (and `circular` for the straight from the ace to the 5). Three of those four hearts, in the
order of the deck (with `run(value, 3, circular)` all the four triples: `AhKhJh` is `J A K`, `AhQhJh` is `Q J A`):

```sets
[value] {A, K, Q, J}
[suit] {h}

[w] pick 3 from cross(value, suit)
  where run(value, 3)
  where ascending(idx)

#> elements: AhKhQh | KhQhJh
```

**`disjoint(P1, P2, P3, …)`**: `count(P1) >= 1 and count(P2) >= 1` is also satisfied by **one** object that satisfies both; `disjoint(P1, P2)` needs two different
objects. Every condition is one object: two objects that satisfy P are written repeating it, `disjoint(P, P)` (at most 12 objects). In the hand `disjoint(value = 7, suit = "♣")` is
true (`7♣` for the first, `K♣` for the second), `disjoint(value = 7, suit = "♣", suit = "♣")` is false (after `7♣` only one club is left). Two cards out of
`Ah Ad Kh Kd`: a heart **and a different** ace (`AhKd` would satisfy the two counts with the ace of hearts alone):

```sets
[value] {A, K}
[suit] {h, d}

[w] pick 2 from cross(value, suit)
  where disjoint(suit = "h", value = "A")
  where ascending(idx)

#> elements: AhAd | AhKh | AdKh
```

**`first(P)`, `last(P)`, `adjacent(P, Q)`** are short ways of writing three conditions: `first(P)` is `count(pos = 1 and P) >= 1` (the **first** object satisfies P); `last(P)` is
`count(pos = pieces and P) >= 1`; `adjacent(P, Q)` is `count(a, b, pos(b) = pos(a) + 1 and P said of a and Q said of b) >= 1` (with columns:
`count(a, b, pos(b) = pos(a) + 1 and value(a) = "K" and value(b) = 5) >= 1`): somewhere an object that satisfies P is **immediately followed** by one that satisfies Q, and the order counts. In the hand `first(value = "K")` and `last(value = 7)`
are true, `adjacent(value = "K", value = 5)` is true (`K♠ 5♥`), `adjacent(value = 5, value = "K")` is false. Three letters out of `A B C`, with an `A` immediately followed by a
`B`:

```sets
[l] {A, B, C}

[w] pick 3 from l
  where adjacent(in {A}, in {B})

#> elements: ABC | CAB
```

**`ascending(keys[, segment][, strict][, where P])`, `descending(…)`**: the keys are the columns, in the order of their sets, or `idx`, the order of the pool. Equal values
side by side are allowed (`K♥ K♦` is in order by value); with `strict` they are not. Several keys are compared one
after the other, like the words of a dictionary: `ascending(value, suit)`. `segment` asks for the order **inside every segment** only; `where P` orders only the objects that
satisfy P (the others go anywhere). In the hand `ascending(value)` is true if the set is written `[value] {K, 5, 7}`, `ascending(value, strict)` is false (four K in a row),
`ascending(idx, strict)` is true. `ascending(idx)` asks for the order of the pool (§ 6.5), and `ascending(idx, strict)` takes every set of objects once only.
Three cards out of `Ah Ad Kh Kd`, in ascending order of value (A before K, as in the set): the order of two aces between themselves is free.

```sets
[value] {A, K}
[suit] {h, d}

[w] pick 3 from cross(value, suit)
  where ascending(value)

#> elements: AhAdKh | AhAdKd | AhKhKd | AhKdKh | AdAhKh | AdAhKd | AdKhKd | AdKdKh
```

**`count(a, b, C)`** looks at the objects **two at a time**: it counts the pairs of objects, `a` before `b`, that satisfy C (three arguments: the two names and the
condition; `count(P)` with one argument counts the objects).

* **`a` and `b`** are the two objects of a pair, `a` the one that comes **first** in the pick: every pair, the 1st with the 2nd, with the 3rd…, the 2nd with the 3rd… (n · (n − 1) / 2
  pairs). They are names of yours (`count(x, y, value(x) = value(y))` is the same thing). A name that is also an object of the pool, a column or a declared set would be read
  as the pair (with the objects `A`, `B`, `C`, in `count(a, b, a = A)` the `A` would be read as `a`, names do not care about case): the program refuses it with an error that
  says which name it is. The values of a column are never a problem, because they are texts in quotes: `value(a) = "A"` compares with the value `A` even when the pair is
  called `a`.
* **C** speaks of the two objects: a property of an object is written `PROPERTY(NAME)`, as `len(name)` is the length of a column of a cross: `value(a)`, `suit(b)` (the
  columns), `pos(a)`, `seg(b)`, `idx(a)` (its positions), `len(a)` (the length of its text); the object itself is its name: `a = b` is true when the two are **the same object**
  (the same card twice: only `with replacement` or with copies in the pool, § 6.3), `a = "As"` when `a` is the ace of spades (the object is a text: in quotes), `a in {As, Kc}`.
  `PROPERTY(NAME)` with the name of the pair is always the property, also when the column is called like a function (`count`, `sum`, `abs`…): with a column `count`,
  `count(a)` is its value (the function `count` needs a condition, `count(P)`). A column called like a position or a length, or with a space in its name, is written in
  brackets: `[pos](a)`, `[len](a)`, `[my suit](a)`.

```sets
[count] {A, K}
[suit] {h, d}
[hand] pick 2 from cross(count, suit)
  where count(x, y, count(x) = count(y)) = 0

#> elements: AhKh | AhKd | AdKh | AdKd | KhAh | KhAd | KdAh | KdAd
```

* **Side by side**: `pos(b) = pos(a) + 1` (also written `pos(a) = pos(b) - 1`, `pos(b) - pos(a) = 1`…) among the conditions joined by `and` keeps only the objects
  **side by side**, the 1st with the 2nd, the 2nd with the 3rd, … (n − 1 pairs), and the program then looks only at those pairs, as fast as with `adjacent`.
* **The result is a number**: `count(a, b, C) = 0`, **no** pair satisfies C (`count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b)) = 0`: never two equal values side
  by side); `count(a, b, C) >= 1`, **at least one** does; `= 3` (or `>= 3`…), exactly (at least) that many. "Every pair satisfies C" is `count(a, b, not C) = 0`.

A short hand of three cards, `K♥ 5♦ K♣`, with its pairs written out:

| the pair `a`, `b` | side by side? | `value(a) = value(b)` | `suit(a) = suit(b)` |
|---|---|---|---|
| `K♥`, `5♦` (1st and 2nd) | yes | no | no |
| `K♥`, `K♣` (1st and 3rd) | no | **yes** | no |
| `5♦`, `K♣` (2nd and 3rd) | yes | no | no |

so `count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b))` = 0 (the two kings are not side by side) and `count(a, b, value(a) = value(b))` = 1. In the 7-card hand
`count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b))` = 4 (`K♥ K♦`, `K♦ K♣`, `K♣ K♠`, `5♥ 5♦`), `count(a, b, value(a) = value(b))` = 7 (6 pairs among the four kings, 1
between the two 5) and `count(a, b, suit(a) = suit(b))` = 3 (`K♥ 5♥`, `K♦ 5♦`, `K♣ 7♣`). Compare `groups(value, 2)` = 3: it makes pairs that share no card, `count(a, b, …)`
counts every pair. Three letters out of `X Y Z`, with replacement: never the same letter twice **side by side** (`XYX` is allowed), and then never the same letter twice
**anywhere**:

```sets
[l] {X, Y, Z}

[w] pick 3 from l with replacement
  where count(a, b, pos(b) = pos(a) + 1 and a = b) = 0

#> count: 12
#> contains: XYX
#> not contains: XXY
```

```sets
[l] {X, Y, Z}

[w] pick 3 from l with replacement
  where count(a, b, a = b) = 0

#> elements: XYZ | XZY | YXZ | YZX | ZXY | ZYX
```

**`COND per A`** (§ 6.7): in the hand, with `[value] {K, 5, 7}`, `count(*) in {1, 2, 4} per value` is true (4 `K`, 2 `5`, 1 `7`) and `count(*) >= 2 per value` is false (one `7`).

**All the numbers of the example hand, checked.** The pool is the seven cards of the hand, `where ascending(idx)` keeps them in the order of the deck, and every `where` line states the
values written above: the hand comes out only if they are all true.

```sets
[value] {K, 5, 7}
[suit] {♥, ♦, ♣, ♠}

[hand] pick 7 from (cross(value, suit) where in {K♥, K♦, K♣, K♠, 5♥, 5♦, 7♣})
  sep {" "}
  where ascending(idx)
  where pieces = 7
  where count(value = "K") = 4 and count(suit = "♥") = 2 and count(value = 5 and suit = "♦") = 1 and count(suit = "♠" and value != "K") = 0
  where count(distinct value) = 3 and count(distinct suit) = 4 and count(distinct value, suit = "♥") = 2
  where sum(case value when "K" then 10 when 5 then 5 when 7 then 7 end) = 57
  where max(case value when "K" then 10 when 5 then 5 when 7 then 7 end) = 10
  where min(case value when "K" then 10 when 5 then 5 when 7 then 7 end) = 5
  where sum(case value when "K" then 10 when 5 then 5 when 7 then 7 end, suit = "♥") = 15
  where groups(value, 2) = 3 and groups(value, 3) = 1 and groups(value, 4) = 1
  where values(value, 2) = 2 and values(value, 3) = 1 and values(value, 1) = 3
  where disjoint(value = 7, suit = "♣") and not disjoint(value = 7, suit = "♣", suit = "♣")
  where first(value = "K") and last(value = 7)
  where adjacent(value = "K", value = 5) and not adjacent(value = 5, value = "K")
  where ascending(value) and not ascending(value, strict) and ascending(idx, strict)
  where count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b)) = 4
  where count(a, b, value(a) = value(b)) = 7
  where count(a, b, suit(a) = suit(b)) = 3
  where count(*) in {1, 2, 4} per value

#> elements: K♥ K♦ K♣ K♠ 5♥ 5♦ 7♣
```

**`pattern(…)`: the shape of the sequence.** `pattern(e1 e2 e3 …)` says that the sequence of objects, from the first to the last, can be split into consecutive pieces: the
first ones satisfy `e1`, the following ones `e2`… Every element is the **name of an object** (an element of the pattern, not a condition: in a condition the object
is `in {B}`), a dot `.` (any object) or a **condition on the object in brackets** (`(value >= 5)`), followed by a repetition: nothing (exactly one), `?` (0 or 1), `*` (0
or more), `+` (1 or more), `{n}`, `{n,m}`, `{n,}`. At most 8 elements. It combines with everything
else (`not pattern(…)`, `pattern(…) or …`) and is pruned during the exploration: the sequences that can no longer fit the pattern are not generated. Four balls out of an urn of
blue and red ones, put back every time: one or more blue and then only red (`B+ R*`), so the colours never go back from red to blue:

```sets
[urn] {B, R}

[w] pick 4 from urn with replacement
  where pattern(B+ R*)

#> elements: BBBB | BBBR | BBRR | BRRR
```

On the deck of § 6.9: a face card, two cards and maybe an ace; one or more hearts and then no heart; no face card at all and an ace; two low cards, one card and one or two
high ones.

```where
# each line below is an example on its own (alternatives, not to be used all together)
[hand] pick 4 from cross(value, suit)
  where pattern((value in {J, Q, K}) . . (value = "A")?)
  where pattern((suit = "h")+ (suit != "h")*)
  where not pattern(.* (value in {J, Q, K}) .*) and count(value = "A") >= 1
  where pattern((value in {range(2, 5)}){2} . (value in {10, J, Q, K, A}){1,2})
```

### 6.9 Examples

All tested. The pool is the deck of § 6.1 (`[value] {range(2, 10), J, Q, K, A}`, `[suit] {c, d, h, s}`, `pick N from cross(value, suit)`); a block whose
first line says so has one example per line.

**Requiring and excluding**

```where
# each line below is an example on its own (alternatives, not to be used all together)
[hand] pick 4 from cross(value, suit)
  where count(in {As}) >= 1                              # a certain object is there
  where count(value in {J, Q, K}) >= 1                   # at least one face card
  where count(suit = "h") >= 1 and count(value = "A") >= 1   # one heart and one ace: perhaps the same card
  where disjoint(suit = "h", value = "A")              # as above but with TWO different cards
  where not count(in {2c}) >= 1                          # never that object
  where count(value in {2, 3, 4}) = 0                   # no low values
  where not (count(in {As}) >= 1) or count(in {Kc}) >= 1 # if the ace of spades is there, the king of clubs is there too (not A or B)
  where not (pieces >= 4) or count(value = "A") >= 1         # with at least 4 objects there is an ace
```

The implication in a runnable example: the ace is never there without the king.

```sets
[x] {A, K, Q}
[hand] pick 2 from x
  where not (count(in {A}) >= 1) or count(in {K}) >= 1
#> order: any
#> elements: AK | KA | KQ | QK
```

The combined "query" (a 3 and a 4, or a 3 and a 5 and a diamond that is neither 3 nor 5):

```where
[hand] pick range(2, 3) from cross(value, suit)
  sep {"", "-"}
  where ((count(value = 3) >= 1 and count(value = 4) >= 1)
         or (count(value = 3) >= 1 and count(value = 5) >= 1 and count(suit = "d" and value not in {3, 5}) >= 1))
```

**Pairs, order, positions**

```where
# each line below is an example on its own (alternatives, not to be used all together)
[hand] pick 5 from cross(value, suit)
  where groups(value, 2) >= 2                            # at least two pairs of the same value
  where groups(suit, 2) >= 2                             # ...or of any column
  where ascending(value)                                 # ascending order of value (equal ones allowed)
  where descending(value, strict)                        # strictly decreasing
  where first(value in {J, Q, K}) and last(value = "A")
  where adjacent(value in {J, Q, K}, value = "A")       # a face card immediately before an ace
  where count(a, b, pos(b) = pos(a) + 1 and value(a) = "A" and value(b) = "A") = 0 # two aces never next to each other
  where count(a, b, pos(b) = pos(a) + 1 and (suit(a) in {d, h}) = (suit(b) in {d, h})) = 0 # alternating colours
  where count(a, b, pos(b) = pos(a) + 1 and value(b) != value(a) + 1) = 0 # consecutive numbers, in order
  where count((pos = 1 or pos = 3 or pos = 5) and suit in {c, s}) = 0  # positions 1, 3 and 5 red
```

**Segments**

```where
[hand] pick 6 from cross(value, suit)
  sep {"|"} at pieces = 6 and pos in {2, 4}
  where ascending(value, segment)                        # ascending inside every segment
  where descending(value, where seg = 2)                # only segment 2 descending
  where count(spos = 1 and value not in {J, Q, K}) = 0 # the first object of every segment is a face card
```

```where
[hand] pick {4, 6} from cross(value, suit)
  sep {"|"} at pieces = 4 and pos = 2
  sep {"|"} at pieces = 6 and pos = 3
  where (pieces = 4 and count(value in {J, Q, K}) >= 1) or (pieces != 4 and count(value in {J, Q, K}) >= 2)
  where nseg = 2
```

**Poker-like hands, sums, extremes**

```where
# each line below is an example on its own (alternatives, not to be used all together)
[hand] pick 5 from cross(value, suit)
  where count(distinct suit) = 1                        # flush (same suit)
  where run(value, 5)                                    # straight of 5 consecutive values (in any order)
  where values(value, 3) = 1 and values(value, 2) = 2  # full house (three of one value and two of another)
  where sum(case value when "J" then 10 when "Q" then 10 when "K" then 10 when "A" then 11 else 0 end) in {range(18, 21)}
  where count(suit in {d, h}) > count(suit in {c, s})    # more red than black
  where count(distinct value) >= 4
  where count(a, b, value(a) = value(b)) >= 3           # all the possible pairs (4 equal = 6)
```

**With replacement and symmetries**

```where
# each line below is an example on its own (alternatives, not to be used all together)
[hand] pick 5 from cross(value, suit) with replacement
  where count(a, b, pos(a) + pos(b) = pieces + 1 and a != b) = 0            # palindrome: the 1st and the last, the 2nd and the last but one... are the same card
  where count(a, b, a = b) = 0                         # no repetition (as without 'with replacement')
  where count(in {As}) <= 2                              # the ace at most twice
```

**Words instead of cards**: the ordered pairs of two different colours, glued or with a hyphen; `capitalize`, a function of the set, works on the strings of the pick
(`Blue-red`) as on any other element.

```sets
[colors] {red, green, blue}

[pair] pick 2 from colors
  sep {"", "-"}
  capitalize

#> elements: redgreen | red-green | redblue | red-blue | greenred | green-red
#>+ greenblue | green-blue | bluered | blue-red | bluegreen | blue-green
#>+ Redgreen | Red-green | Redblue | Red-blue | Greenred | Green-red
#>+ Greenblue | Green-blue | Bluered | Blue-red | Bluegreen | Blue-green
```

**A reduced deck, the suits written as symbols or as letters.** The 8 aces, kings, queens and jacks of spades and hearts; three cards, each at most once, with a space between
them: at least two spades, the ace of spades, at least 17 points (ace 11, king 4, queen 3, jack 2), in the order of the deck (`where ascending(idx)`), so every set of cards is tried once
(combinations, not arrangements):

```sets
[value] {A, K, Q, J}
[suit] {♠, ♥}

[hand] pick 3 from cross(value, suit)
  sep {" "}
  where count(suit = "♠") >= 2
  where count(in {A♠}) >= 1 and sum(case value when "A" then 11 when "K" then 4 when "Q" then 3 when "J" then 2 else 0 end) >= 17
  where ascending(idx)

#> count: 11
#> elements: A♠ A♥ K♠ | A♠ A♥ Q♠ | A♠ A♥ J♠ | A♠ K♠ K♥ | A♠ K♠ Q♠ | A♠ K♠ Q♥ | A♠ K♠ J♠ | A♠ K♠ J♥
#>+ A♠ K♥ Q♠ | A♠ K♥ J♠ | A♠ Q♠ Q♥
```

The same deck written with letters (`[suit] {s, h}`, `count(suit = "s")`, `count(in {As})`) gives the same 11 hands, `As Ah Ks` … `As Qs Qh`: the two ways are equivalent,
and the symbols can also be turned into letters afterwards, with `replace({♠ => s, ♥ => h})` on the set of the pick, as for the text of cards of § 2.5.

Several picks add up with `union`: `[x] two union three` (with `[two] pick 2 from p` and `[three] pick 3 from p`, each with its conditions): the engine reads them as one source,
also on the fly.

### 6.10 How it works: counts, pruning, memory, limits

**Counting.** The program counts the candidates exactly when the search is small; otherwise it **estimates** them and says so (`about N candidates, … error about 3%`):
partial picks are sampled level by level (the paths that weigh most more often), the last levels are counted exactly, and 8 independent repetitions, side by side on the
cores, give the mean and the error. The error is measured also on the logarithms of the repetitions, so that one rare big repetition does not decide it, and grows when
the rounds of repetitions disagree: on hard picks the exact number is farther than twice the error about once in thirty estimates, farther than three times about once in a
hundred. The seeds are fixed and the sampling stops after a fixed amount of work or at an error of 2%, not after a time, so the same file always gives the same number and
the same error, alone or on a loaded PC, with any number of threads (a slower PC takes longer). A set of picks that clearly fits in memory is
estimated only roughly (it only decides memory or on the fly): there the picks are then collected and counted exactly. For conditions like `count(P) in {…}` on disjoint kinds of objects (one per value) with an order of the pool, the search drops
a partial pick as soon as the objects still needed are more than the places or the objects that can still come (7 pairs out of 52 cards: within a few percent of the exact
563 228 952). When the rules cut only at the very end few random paths reach a valid pick, or the few that weigh most decide the number, and the program says so
(`WARNING: the candidate count is an UNRELIABLE ESTIMATE`): the percentage and the ETA suffer from it, **the candidates tried do not**, the run is always complete and correct.

**Pruning.** The picks are explored **object by object**; after every object each function of the rules is evaluated on an **interval**, the minimum and the maximum it can
still take in *all* the ways of completing the pick, and a branch is discarded only when it is **proved** that no completion can satisfy the rules. The conditions that only say
"these objects cannot be here" (`count(P) = 0`, `count(not P) = 0`, `count(pos = 1 and not P) = 0`, …) become a list of the objects allowed in each position; the
`ascending`/`descending` chain looks ahead; `sum(…) = K` and `!= K` use the set of sums still reachable; `pattern(…)` becomes an automaton. So write simple "positive"
conditions (`count(P) >= k`, `groups`, `sum`) and `count(not P) = 0` (with `pos` for the positions); `disjoint(A, B)` reasons about different objects during the exploration,
while `count(A) >= 1 and count(B) >= 1` is checked only at the end. `stringmosaic --explain --count FILE` says, for each plan (number of objects and layout of the cuts), which
objects are allowed in each position and how many conditions are left to check.

**In memory or on the fly.** The candidates of a pick are kept **in memory** (each string once, built by all the cores) when they fit in the memory budget (§ 9.2). If they do
not, or when the count is only a guess, the set is **generated on the fly**: the exploration is divided into **units** (prefixes of objects of each plan, a few thousand) on
which the threads, a GPU, several machines and a resume work, and every candidate goes to the program as soon as it is produced. As for every set on the fly (§ 9.2), the same
string produced by different picks is tried more than once and the number of candidates is the number of picks, which can be an estimate. The plan is part of the saved memory
plan and a resume respects it; an interrupted unit is redone from the start.

**Limits.** Up to 65536 objects per pool and 127 picked objects; no limit on the length of a candidate. A name can have at most 1023 characters and a value of a
column written in quotes in a condition 511 (beyond that a clear error, never a silent cut); the other texts in quotes of a condition (`like`, `matches`, `in {…}`) have no limit.
Objects with characters other than letters, digits and `_` are written in quotes (`in {"ok go"}`, `in {"a-b", "ok!"}`) or collected in a declared set
(`[odd] {"ok go", "a-b"}`, then `count(in odd)`). A pick without replacement of more objects than the pool has is a clear error.

### 6.11 Frequent errors

The messages start with `sets: line N, column M:` and, when they have a place, end with the line and a `^` under it.

* `'value' is a column of the pick: a condition without count(), sum()... is about the whole string` → `where value = "K"` alone makes no sense for a pick: write
  `where count(value = "K") >= 1`.
* `'value' is not a value (the pool has no columns: its cross has sep, tail or directions)` → the pool is a list of strings (§ 6.6).
* `'where' needs a condition (true or false)` → `where count(value = "K")` is a number: add a comparison, `count(value = "K") >= 1`.
* `'K' is not a value` → in a comparison a bare word is a name: write the text in quotes, `count(value = "K")`,
  `a = "As"` (in a list they stay as they are: `value in {J, Q, K}`).
* `after a function, a condition on the string and one on the objects of the pick (count, sum...) are joined only with 'and'` → write the condition before the function, or
  split it (§ 6.7).
* a syntax error at a `#` in a list (`{!, @, #}`) → a bare `#` starts a comment: write it as `"#"`.
* `'range': the end is before the start` → write the bounds in order: `range(2, 3)`.

---

## 7. The candidates: the last set

The candidates are the elements of the **last set** of the file (the last one that is not switched off with `!`), whatever its source is: a list, a file, a pick, a union, a `cross`. Its name is free
(`[candidate]` in this guide).

Usually it is a **`cross`** (or a `permute`), and there is one thing to know about it: it is the same set as everywhere (§ 5), with the same parts and the same conditions, but it is never
built in memory: the module composes its strings one by one, also when they are billions. In this section its components are called the **pieces** of the candidate.

```sets
[name] {diana, paul}

[year] {1990, 2000}

[candidate] cross(name, year)

#> elements: diana1990 | diana2000 | paul1990 | paul2000
```

**The order** of the candidates is not part of the language: `--list` prints them in the order of a walk with one thread, which varies the last component first, like an odometer
(`diana1990 | diana2000 | paul1990 …` above; a set read as a stream goes by blocks of 64 elements, § 9.1). **The duplicates** stay: the last `cross` keeps every way of making
a string, so a text that two of them give is tried twice (`cross(floating(s1), floating(s2)?) sep {"", "-"}`, with `[s1] {ab}` and `[s2] {ab, Oste}`, gives `abab` and `ab-ab` twice),
while a cross that another set uses has each text once. A set written in it more than once floating, or optional more than once, would give **every** candidate more times: such
a cross is built as every other set.

### 7.1 Assembly: separators, tails, directions, functions

The parts of the last cross are those of every cross (§ 5.2): `sep` between the pieces (`pos` counts the
pieces before the joint, `pieces` the pieces present; a single piece has no separator), `tail` after the last one, `directions both`. Its steps come after them; nothing else is
added (below: the spaces).

```sets
[name] {diana, paul}

[year] {1990, 2000}

[candidate] cross(name?, year?)
  sep {"", "-"}
#> elements: "" | 1990 | 2000 | diana | diana1990 | diana-1990 | diana2000 | diana-2000 | paul | paul1990 | paul-1990 | paul2000 | paul-2000
```

(The file of § 1.1 with `sep {"", "-"}`: every candidate of two pieces comes out glued and with the `-`.)

A separator at some joints only, the tail `!` or none, and three pieces: the `/` goes before the last piece, whatever their number.

```sets
[d] {01}
[m] {03}
[y] {1990}

[candidate] cross(d, m?, y)
  sep {-}
  sep {/} at pos = pieces - 1
  tail {"", "!"}
#> elements: 01/1990 | 01/1990! | 01-03/1990 | 01-03/1990!
```

**`directions both`** tries the written order and the reverse one. A candidate of two or more
pieces comes out once per direction, one of a single piece only once (`diana` below); if at most one component is **not floating** the reverse is not tried: the
summary printed by `--explain` says `directions: 1`.

```sets
[name] {diana}

[year] {1990}

[candidate] cross(name, year?)
  sep {"", "-"}
  directions both
#> elements: diana | diana1990 | diana-1990 | 1990diana | 1990-diana
```

**The spaces.** No space of a candidate is removed or added: the program tries the string that the pieces, the separators and the tail make. The spaces come from what is
written: an element without quotes loses the spaces at its ends (§ 1.3, § 1.4), one in quotes keeps them, and a separator `" "` next to an empty element (`""`) leaves a space at an
end of the candidate, or two in a row; the empty text is a candidate too. To clean the spaces write `trim` (§ 3.3) on a set, on the candidate (below) or in
`[@renders]`. Below, `paul` keeps the space written in quotes, and every candidate with it starts with a space:

```sets
[name] {   diana   , " paul"}
[year] {1990}

[candidate] cross(name, year?)
  sep {" "}
#> elements: diana | diana 1990 |  paul |  paul 1990
```

**The functions of the candidate.** The functions written after the cross (§ 3) are applied to **each candidate**, after its separators and its tail, with the rule of every
set: `uppercase` adds its result, `uppercase only` puts it in the place of the candidate, a function of several strings (`remove(1)`) adds them all; each variant of a
candidate is tried once.

```sets
[name] {diana}
[year] {1990}

[candidate] cross(name, year?)
  sep {"", "-"}
  capitalize
#> elements: diana | Diana | diana1990 | Diana1990 | diana-1990 | Diana-1990
```

```sets
[name] {diana}
[year] {1990}

[candidate] cross(name, year?) uppercase only
  where like "%9%"
#> elements: DIANA1990
```

They work on the whole string. To change **every piece by itself** there are two ways. A function on each component changes its pieces one by one, so the candidates also mix
changed and unchanged pieces (`Diana rossi`): with k sets changed, up to 2^k times the candidates. A union of two crosses gives only the candidate as it is and the one with every
piece changed, but a union is built in memory, so it is for candidates that fit there (§ 9.2):

```sets
[name] {diana, paul}

[surname] {rossi}

[candidate] cross(name, {" "}, surname) union cross((name capitalize only), {" "}, (surname capitalize only))
#> elements: diana rossi | paul rossi | Diana Rossi | Paul Rossi
```

The candidates with functions are composed on the CPU, not on a GPU, and `--count` composes them to count their variants, as it does for the conditions.

### 7.2 `where`: conditions on the whole candidate and on its pieces

A `where` after the last cross is about the **whole candidate**, after the separators, the tail, the reverse order and the functions written before it, and about its pieces
(§ 5.2). The candidates that fail are left out: they are not tried and `--count` does not count them (a run reports them apart, as left out by the conditions, so its
numbers still add up to what the sets compose). `len` counts **characters** here too.

* **The length.** The bounds on `len` (`where len >= 8 and len <= 20`) are the fast check: a comparison between integers, which a program that composes the candidates on a GPU
  applies there too (with text that is only ASCII a character is a byte; with other text the module counts the characters of each candidate).
* **Any other condition** (`count(in digits) >= 2`, `like "%2024"`, `not in tried`) is checked on every candidate by the module, on the CPU: with such a condition the candidates
  cannot be composed on a GPU (the plan of the device says so).
* **While composing.** As in a `cross` followed by `where` (the end of § 3.5), the certain bounds of the conditions are checked on every prefix of the candidate being
  composed: a prefix that no candidate can make pass is not completed, and its candidates are counted as left out. The result is the same, only cheaper. The start of a `like` is not used with floating components (they can come first) nor with `sep … at`;
  with functions of the candidate nothing is cut.
* **The pieces.** The name of a component is its **piece**: the element that the set gave to the candidate (after its functions, before the functions
  of the candidate), without the separators, read as § 4.4 says. A
  condition on pieces is checked as soon as all the pieces it names are chosen, while the candidate is being composed: a choice that cannot pass is not completed. A candidate
  that you give by hand (`--candidate`) was not composed from the sets: the conditions on pieces do not apply to it.
* **The number of pieces.** `pieces` is how many pieces are present in the candidate, as in `sep … at` (§ 7.1): `where pieces = 2` keeps the candidates of two pieces. A condition
  on `pieces` names nothing else; a prefix that can no longer have that many pieces is not completed (its candidates are left out), and the candidates are composed on the CPU.
* **The separator and the tail.** The words `sep` and `tail` are the separator and the tail of the candidate, texts like a piece: `where tail = "" or sep = "-"` keeps the tail `!` only with the separator `-`. With `sep … at` (§ 7.1) `sep` is the separator of the `sep` without `at`, not the one of
  `at` (`""` when every joint takes that of `at`); a candidate of fewer than two pieces has no separator (`""`). They are always the words: a component called `sep` is written `[sep]` here. They are checked on the
  finished candidate.

```sets
[name] {anna, bob}

[year] {1990}

[candidate] cross(name, year)
  sep {"", "-", "."}
  tail {"", "!"}
  where tail = "" or sep = "-"
#> elements: anna1990 | anna-1990 | anna-1990! | anna.1990 | bob1990 | bob-1990 | bob-1990! | bob.1990
```

```sets
[a] {x}

[b] {y}

[c] {z}

[candidate] cross(a?, b?, c?)
  sep {-}
  where pieces = 2
#> elements: y-z | x-z | x-y
```

Below, the candidates in which `name` and `surname` are not the same word (the optional `name` that is absent is the empty text, so it is not `surname`):

```sets
[name] {anna, bob}

[surname] {anna, smith}

[candidate] cross(name?, surname)
  where name != surname
#> elements: anna | smith | annasmith | bobanna | bobsmith
```

What the piece of a set is:

* an optional set (`?`) that is absent has the **empty text** as its piece (`len` and `count` give 0): `where name != ""` means that `name` is in the candidate;
* a floating component has its piece wherever it is; with `directions both` the piece stays the piece of its set, in the written order and in the reverse one;
* a union of alternatives (§ 2.2) is one set: its piece is the alternative that was chosen; the line of a `file(…)` set, the substring of a `text(…)` set and the element of a
  set generated on the fly are the piece of that set.

```sets
[name] {anna, bob}

[surname] {anna, smith}

[candidate] cross(name?, surname)
  where name != ""
#> elements: annaanna | annasmith | bobanna | bobsmith
```

The names with at least two vowels, and a year without the digit `0` (`year` is optional: when it is absent its piece is empty, and it has no `0`):

```sets
[name] {anna, bob, ivo}

[year] {1990, 1991}

[candidate] cross(name, year?)
  where count(name, in vowels) >= 2 and count(year, in {0}) = 0
#> elements: anna | anna1991 | ivo | ivo1991
```

With `directions both`, `a` is the first letter of the pair in one order and the second in the other, and `b` is the other one, so `a != b` holds for both:

```sets
[a] {x, y}

[b] {x, z}

[candidate] cross(a, b)
  directions both
  where a != b and len(b) = 1
#> elements: xz | yx | yz | xy | zx | zy
```

A condition can talk about pieces and about the whole string at the same time (`name = "anna" or len > 5`): it is checked when the candidate is finished, as one on the
separator or the tail; each `where`, or each part of it joined with `and` at the top, is checked as early as what it names allows:

```sets
[name] {anna, bob}

[year] {1990}

[candidate] cross(name, year?)
  sep {"", "-"}
  where year != ""
  where len >= 8
#> elements: anna1990 | anna-1990 | bob-1990
```

```sets
[name] {anna, bob}

[surname] {anna, smith}

[candidate] cross(name, surname)
  where name = "anna" or len > 7
#> elements: annaanna | annasmith | bobsmith
```

---

## 8. `[@renders]`: the forms in which a candidate is tried

A **render** is a chain of functions applied to the **whole candidate** (after the separators and the tail), one render per line of the `[@renders]` section. The
program that uses the module tries every candidate once per render. A chain is made of the functions that give one
string, `uppercase` `lowercase` `capitalize` `swapcase` `reverse` `deaccent` `trim` `mirror` `double` `rotate(K)` `pad(N, "CHAR")` `interleave(K, "TEXT")` `left(n)` `right(n)`
`repeat(n)` `replace({…})` `leet` `md5` `sha1` `sha256` `sha512`, or of the word `raw` alone: nothing, the candidate as it is. The functions are those of the sets (§ 3.3), with the same meaning
and the same code, but in a chain each function **replaces** the string, as `only`
does in a set, so a chain is applied step by step: `sha256 left(32)` (or `sha256 left(len / 2)`) is the first 32 of the 64 hexadecimal digits, `sha256 uppercase` the uppercase
hexadecimal digest. A function that gives several strings (`rotate(1, 3)`, `left(1, 3)`, `swapcase(1)`,
`remove(1)`, `replace(1, {a => b})`...) is an error that says so (`'remove(1)' gives several strings, and here a function gives one`), and so are `only` and `where`. The numbers can be calculations on the
string and have their natural values, as in a set (§ 3.4). A set named in a render (`pad(count(in v) + 3, "0")`) is read as a set, as in the conditions.

```
[@renders]
raw
sha256 uppercase          # the sha256 of the candidate, in uppercase hexadecimal
sha256 uppercase reverse  # the same, written backwards
interleave(1, " ")        # the candidate with a space between every character
interleave(1, " ") sha256 # the sha256 of the spaced candidate
```

A chain written twice is an error. A chain ends with its line (or at a comma: `raw, reverse`), the only place where the end of a line counts. The section can go anywhere among
the sets, also more than once: its chains add up, in the order of the file. Without the section the program chooses its
own default (the module's tool: `raw`). The renders are not shown by `--list` and do not change the number of candidates. A program may compute some chains in a faster
way of its own and leaves the others to the module. Below, two renders: every candidate is tried as it is and with a space between every character (`a b`); the candidates are still two.

```sets
[a] {ab, c}

[@renders]
raw
interleave(1, " ")

#> elements: ab | c
```

Below, `v` is only read by `pad`: `ab` has one letter of `v`, so it is tried as `ab` (`raw`) and as `ab000`.

```sets
[a] {ab}
[v] {a, e}
[c] cross(a)

[@renders]
raw
pad(count(in v) + 4, "0")

#> elements: ab
```

---

## 9. Seeing what is generated, memory, messages

### 9.1 `--count` and `--list`

* **`--count`** prints the summary (on stderr) and, on the standard output, `candidates: N` (`candidates: about N` when N is an estimate, `candidates: fewer than N` when it
  is an upper bound; beyond 2^64 N is written as `1.2e25`, because its other digits would not be true). The summary
  lists every set that the candidates use with its number of elements and its role (`optional`, `floating`, `ingredient of X`). `--explain` adds the memory plan (and, for a set with functions, the
  number of variants after the functions), the assembly and the two signatures of the file. N is the number of candidates that come out of the length window and the conditions of the candidate, the ones that a program will really try; the note
  under the first line gives the number before them (`after the conditions; 12 before`; with functions of the candidate `after the functions and the conditions; 2 before`:
  the number of its concatenations, before the variants). When that number is at most `--count-limit` (default 1e8) the candidates are composed, in parallel, and counted: N is
  **exact**, and it takes a few seconds at most. Beyond it N is an **estimate** from a sample of the candidates (a fixed seed: the same file gives the same number), printed as
  `about 1.2e9` with the sample and the error (`error about 3%`, with the error of the number before them when that is an estimate too); the sample of a set generated on
  the fly is spread over all of it, and when no candidate of the sample passes N is an upper bound (`fewer than 1.8e6`). When the estimate is rough (an error above 5%, or
  an upper bound) the candidates are composed and counted once more, with the work of 16 samples: the conditions often leave out whole parts of the candidates, and then the
  exact number is cheap however many come before them. When the sample decides most of the candidates through the parts left out whole, but what passes is in units composed
  only at their start, the note says that the error cannot be measured. `--count-exact` asks for the exact number however long it takes, `--count-sample N` changes the size
  of the sample (default 1e6).
  Without a window, without conditions and without functions of the candidate nothing is composed: the count is a closed form, as fast as ever; when that is an estimate too (the functions or the conditions
  of a streamed set, measured on a sample of its elements spread over all of it: a file of more than 4000 lines, or a set generated on the fly; the sample is an estimate also
  when every element of it gives exactly one variant, as with `capitalize only`), the note says it with the error of the sample (`the count is an estimate, error about 2%`), and
  `--count-exact` composes the candidates and counts them.
* **`--list N`** prints the first N candidates, one per line: all the directions, separators, tails and the variants of the functions
  of the candidate, filtered by its conditions. The number of the summary is the one before the window and the conditions, and a note says so
  (`before the conditions: --count tells how many pass`; with functions of the candidate `before the functions and the conditions: …`). It
  does not apply the renders (§ 8). The UTF-8 characters are written as they are (`A♥`); a backslash, `\n \r \t`, the other control characters and
  the bytes that are not UTF-8 are written with escapes: `\\ \n \r \t` and `\xHH`. The order is that of a walk with one
  thread, the units of work one after the other: it is how the module works, not a rule of the language. The set that is streamed from a file (§ 2.4; or generated on the fly, or a union read part by part) is read **once**, 64 elements at a time:
  the candidates of each block (its elements walked as those of a set in memory, with every direction, separator and combination of the other sets) come out before those of the next one, and the
  candidates without an optional streamed set come last. For `cross(a?, f)` with the elements `x`, `y` in `a` and `[f] file(…)` with the lines `p1`, `p2`: `p1 p2 xp1 xp2 yp1 yp2`; if `f` is
  optional too, the empty text, `x` and `y` come after them.
* **The sets file** is the one on the command line (`stringmosaic … FILE`, or `--sets FILE`). Without `--list`, `--count`, `--out` and `--dump` the tool writes every
  candidate on the standard output, one per line as `--list` writes them, with all the cores (`--threads 1`: in the order of `--list`).

### 9.2 Memory: in memory or on the fly

The functions *multiply* the variants, and the following ones work on all those produced before. The program does not limit anything (memory is the limit) and **warns** when a
search becomes huge; `--count` tells the number of candidates without listing them.

The variants of the sets are kept in memory, which is the fastest way. The module fixes a **limit**: by default **80% of the free RAM**, `--ram-budget MB` to choose it (also
`0.5`, `512k`, `2g`), a fixed one when several machines must cut the work in the same way. If the variants of a set do not fit, that set **generates its variants on the fly**,
one element at a time (the summary says `generated on the fly`): it costs little (1–5%), but equal variants coming from different elements are tried more than once and `--count`
becomes an estimate. The same happens to a composite that is too large (§ 5.4) and to a pick (§ 6.10), a `text` set is always read this way, and so is, without a text, the
component in its place that reads the most bytes from files (§ 2.4): the other `file` sets are read into memory and count in the limit. **Only one set at a time** can be on the fly or streamed (one union read
part after part counts as one): the last set of the file or a component of it, in its place (not `floating(…)`).

A **union** whose parts do not fit is read **part after part**, each part generated on the fly from its elements (the summary says
`read part after part, each one generated on the fly`): its parts must be plain sets or unions in parentheses that no other set uses, and the union must be the last set or a component of it in its place, without
`distinct` or `idx` (§ 2.6).

The memory plan can be saved and given back by the program that uses the module, so that a resumed run makes the same choices.

Two rare cases give the same candidate twice, on purpose (avoiding them would cost more than the few repeated candidates): a candidate made of one floating piece and at most one
piece that is not floating, which comes out in both directions (`Jx`, `xJ`); and `permute(a, a, a)` generated on the fly, which repeats the same orders.

### 9.3 Messages

There are two kinds of errors, and the messages never say how to write the file (this guide does).

* **A syntax error**: the text does not follow the grammar (§ A). It has one message, `sets: line N, column C: syntax error`, then the line with a `^` under the column where the
  reading stops; when a bracket or a quote is never closed, the column is where it opens. A set that is not finished (`where len <` at the end of a line) goes on in the next line,
  so its error can be there.
* **An error of meaning**: the text follows the grammar and asks for what cannot be done (a name that does not exist, a set where it cannot be, a limit, a file that cannot
  be read, a cycle). It has one short sentence that says what is wrong, with the line and, when it has a place, the column and the `^`; in the
  renders the text begins with `[@renders]:`.

```
sets: line 1, column 19: syntax error
  [a] {x} where len between 2 and 3
                    ^
sets: line 2, column 21: unknown name 'year'
  [b] {ab, abc} where year > 3
                      ^
sets: line 2: 'b': there is no set named "c"
```

The warnings (`WARNING: …`) and the notes (`note: …`) are not errors: the file is accepted.

| message | what it means |
|---|---|
| `note: not used by the candidates: X, Y` | nothing of the last set uses them, neither directly nor through other sets (§ 1.1): often the last set is not the one you meant |
| `WARNING: set 'X' has no element left after its functions and conditions: …` | the steps removed everything: there is no candidate to try, or, for a component with `?`, it is as if the set were not there |
| `sets: line N: 'Y': there is no set named "Z"` | a component written wrongly |
| `sets: line N: 'X' contains itself` | `X` uses itself, directly or through other sets (`[a] {x} where in a`, `change(1, a)` in `a`, `[a] cross(b)` with `[b] cross(a)`, two sets that name each other in a condition): a set cannot contain itself |
| `note: 'X' (union): its parts do not fit in the memory limit of N MB: read part after part, each one generated on the fly` | a note, not an error: the union is generated on the fly (§ 9.2) |
| `note: 'X' (cross/permute): about N concatenations (~N MB in memory against a limit of N MB): not built, generated on the fly` | a note, not an error: the composite is generated on the fly (§ 5.4, § 9.2) |
| `sets: line N, column C: syntax error` under `["bad words"]` or `[=value]` | a name in brackets has no quotes and begins with a letter of any script, where it is declared and where it is cited (§ 1.4) |
| `sets: line N, column C: syntax error` at the name of the next set | the set before it is not finished: a `where` without its condition, a bracket never closed |
| `sets: line N, column C: syntax error` under `\q` | after `\` you can write only `n r t u \` or a punctuation mark |
| `matches "\bcasa\b": wrong escape \b` | in a pattern a letter after `\` is one of `d w s D W S n r t u` (§ 4.3); for a whole word write the ends, `(^\|[^a-z])casa([^a-z]\|$)` |
| `'anna' is not a value` | after a comparison a bare word is a name (a column, a piece, the other object of a pair): a text is written in quotes, `name = "anna"`, `value = "K"` (§ 4.2); the membership in a set is written `name in anna` |
| `sets: the variants of 'X' do not fit in the memory limit (…)` | a second set (or a floating component, or an ingredient of an ingredient) beyond the limit: prune, switch off, or raise `--ram-budget` |
| `sets: 'X': the file F does not fit in the memory limit (N MB)` | a `file` set read into memory (§ 2.4) whose lines do not fit in the limit |
| `sets: line N: 'X' (cross/permute) would give about N concatenations: too many to fit in memory` | the composite does not fit in memory: reduce the components, the repetitions or the separators |

The messages of the picks are in § 6.11.

---

## 10. Recipes: how the pieces fit together

Each recipe solves a concrete problem and says **why** it is written that way; they go from the simple to the composite. A step works on what precedes it, so the same rule can be written on the
elements of a set, on some of them only (the parts of a union), on a concatenation or on the whole candidate.

### 10.1 Short ones

**Two words, with a space or an underscore, the first letter uppercase:**

```sets
[word] {rose, moon}

[phrase] cross(word, {" ", _}?, word) capitalize

#> count: 24
#> contains: Rose moon
#> contains: moon_rose
#> contains: Moonrose
```

**Leet only on `a` and `e`, each occurrence at will:**

```sets
[p] {table} replace(0, 1000, {a => 4, e => 3})
#> elements: table | tabl3 | t4ble | t4bl3
```

**Typing slips** (a missing letter or two adjacent letters swapped):

```sets
[p] {hello} remove(1) swap(1, 1, 1)
#> not contains: olleh
```

**The words of a sentence in any order**: `permute(…)` of many sets with one element each gives exactly the n! permutations.

```sets
[a] {sun}

[b] {sea}

[c] {wind}

[candidate] permute(a, b, c)

#> count: 6
#> contains: windseasun
```

### 10.2 A name and a year, with one separator chosen among three, at least 9 characters

```sets
[name] {diana, paul} capitalize

[year] range(1990, 1991)

[account] cross(name, year)
  sep {"", ".", "_"}
  where len >= 9

#> count: 20
#> contains: diana1990
#> contains: Paul_1991
#> not contains: paul1990
```

`name` has 4 variants (`diana`, `Diana`, `paul`, `Paul`: `capitalize` adds, it does not replace), `year` 2. The cross glues one variant of each, and `sep` tries the
three separators (`""` = attached). `where len >= 9` looks at the **whole** concatenation, separator included: `paul1990` (8 characters) goes, `paul.1990` (9) stays. A `where len >= 9` in the set `name` would look at the names alone.

### 10.3 A date with different separators at different points

```sets
[d] {01, 15}
[m] {03}
[y] {1990, 2001}

[date] cross(d, m, y)
  sep {/}
  sep {-} at pos = 2

#> elements: 01/03-1990 | 01/03-2001 | 15/03-1990 | 15/03-2001
```

`sep {/}` is the separator of every joint; `sep {-} at pos = 2` replaces it at the joint that has **2 components before it** (between the month and the year). `at pos = pieces - 1`
is "the last joint" whatever the number of components; `at pos in {1, 3}` the joints after the 1st and the 3rd.

### 10.4 Two different pieces of a composite

```sets
[word] {sun, sea}

[num] {range(1, 3)}
[token] cross(word, num)

[pair] (pick 2 from token sep {"-", "+"} where first(like "sun%"))
  where count(in {1, 2}) = 2

#> count: 12
#> contains: sun1-sea2
#> contains: sun2+sun1
#> not contains: sun1-sun1
#> not contains: sun3-sea1
```

`token` is a composite (`sun1` … `sea3`, 6 strings) and the pool of `pair`: a pick takes two **different** tokens (`sun1-sun1` never, `sun1-sun2` yes), where a
`cross(token, token)` would repeat them (§ 5.3). Inside the parentheses the `where` is about the **objects** of the pick: the first one starts with `sun`. Outside them the pick is a
set of strings like the others, and `count(in {1, 2})` counts the pieces of the text that are `1` or `2`: two of them, so no `3` (§ 6.7).

### 10.5 Different functions for different words, and a filter on the final variants

```sets
[word_src] {Sofa, LAKE, island, x9}

[short] word_src where not like "%9" and len <= 4
  lowercase only
  replace(1, {a => 4, e => 3, o => 0}) only

[long] word_src where not like "%9" and len > 4
  lowercase only
  substring(5) only
  capitalize

[word] short union long
  where count(in digits) >= 1 or count(in (letters uppercase only)) >= 1

#> elements: sof4 | s0fa | lak3 | l4ke | Islan | Sland
```

Each part of the union is a copy of `word_src` with its own `where` and its own functions (§ 3.6). The `where` comes first, so it looks at the **original** words: `not like "%9"`
removes `x9`, `len <= 4` and `len > 4` choose the short and the long words. Both parts begin with `lowercase only` (`sofa`, `lake`, `island`). The short words get **exactly one**
replacement (`replace(1, …) only`: with `only` the original is not kept): `sof4`, `s0fa`, `lak3`, `l4ke`. `island` gets its substrings of 5 characters
(`islan`, `sland`: with `only` the whole word goes) and `capitalize`, which **adds** `Islan` and `Sland`. Last, the `where` after the union
keeps only the variants with a digit or a capital letter: `islan` and `sland` go.

### 10.6 An abbreviation: the word without its vowels, except the first letter

```sets
[word] {island, palace} drop(in vowels and pos > 1) only uppercase
#> elements: islnd | plc | ISLND | PLC
```

The condition says "a vowel that is not the first piece" (`pos` counts from 1); `drop` throws away all of them and, with `only`, the result takes the place of `island`. `uppercase`, written after, works on what `drop` left.

### 10.7 A digit inside a word, never at its ends

```sets
[w] {ab} insert(1, {1, 2}) where matches "^[a-z]+\d[a-z]+$"
#> elements: a1b | a2b
```

`insert(1, {1, 2})` inserts one of the characters `1`, `2` in every position (`1ab`, `a1b`, `ab1`…, and `ab` stays: a function adds its results); the regular
expression keeps the strings that have letters, one digit and letters again. The pattern is written as it is: `\d` is "a digit", without doubling the backslash.

### 10.8 A choice between alternatives and a symbol that can go anywhere

```sets
[name] {anna} capitalize

[year] {1990}
[day] dates(2024-12-24, 2024-12-25, DDMM)
[date] year union day

[symbol] {!}

[candidate] cross(name, date?, floating(symbol?))

#> count: 30
#> contains: !Anna1990
#> contains: anna!2512
#> contains: Anna!
#> not contains: anna19902412
```

`name` is in every candidate; `year` and `day` are **alternatives** (the union `date`, optional in the candidate): a candidate has a year, or a date, or neither, never both.
`floating(symbol?)`: the symbol can be missing or stand before, between or after the other pieces. Per spelling of the name: without year or date 3 candidates (`anna`, `!anna`,
`anna!`), with one of the 3 values 4 each: (3 + 3 · 4) · 2 = 30.

### 10.9 A PIN: three different digits in ascending order, exactly one of them even, no zero

```sets
[digit] {range(0, 9)}

[pin] pick 3 from digit
  where count(in {0, 2, 4, 6, 8}) = 1
  where count(in {0}) = 0
  where ascending(idx)

#> count: 40
#> contains: 129
#> not contains: 921
#> not contains: 135
```

`pick 3 from digit` takes 3 **different** objects of the set `digit` (with `with replacement` they could repeat); `where ascending(idx)` keeps them in the order of the set, so every
choice comes out once (`129`, never `921`). In the `where` of a pick, `count(…)` counts the **objects** picked that are in the set: one even digit, no `0`. 4 even digits × 10
pairs of odd ones = 40 (§ 6).

### 10.10 Two cards of the same value from a small deck without the queen of spades

```sets
[value] {A, K, Q}
[suit] {♥, ♠}

[deck] cross(value, suit) where not in {Q♠}

[hand] pick 2 from deck
  sep {" "}
  where count(*) in {0, 2} per value
  where ascending(idx)

#> elements: A♥ A♠ | K♥ K♠
```

The pool is a `cross`, so its objects have the **columns** `value` and `suit`; its `where` leaves out `Q♠` (to leave out both queens: `where value != "Q"`). `count(*) in {0, 2} per value`
repeats the condition for each value: every value appears 0 or 2 times, i.e. a pair. Without `Q♠` there is no pair of queens.

### 10.11 A big composite with a selective filter: generated already filtered

```sets
[l] {range(a, z)}

[w] cross(l, l, l, l, l)
  where like "ab%"
  where count(in vowels) = 2

#> count: 6615
#> contains: abeyz
#> not contains: abezu
```

The cross would make 26⁵ = 11 881 376 strings; the `where` are used **while** they are generated (§ 3.5): only the strings that start with `ab` are built, and among them
only those with two vowels (the `a` plus exactly one more among the last three letters: 3 positions × 5 vowels × 21 · 21 consonants = 6615). The count is exact and immediate.

### 10.12 A name, a hyphen, an optional year, and then capitals, `4` for `a` and leet

```sets
[name] {diana, paul}

[year] {1990}

[credential] cross(name, {-}, year?)
  capitalize
  replace({a => 4})
  leet(0, 1000)
  where len >= 6 and len <= 12

#> elements: diana- | Diana- | di4n4- | Di4n4- | dian4- | di4na- | d1ana- | d1an4- | d14na-
#>+ d14n4- | Dian4- | Di4na- | D1ana- | D1an4- | D14na- | D14n4- | diana-1990 | Diana-1990
#>+ di4n4-1990 | Di4n4-1990 | dian4-1990 | di4na-1990 | d1ana-1990 | d1an4-1990 | d14na-1990 | d14n4-1990 | Dian4-1990
#>+ Di4na-1990 | D1ana-1990 | D1an4-1990 | D14na-1990 | D14n4-1990 | paul-1990 | Paul-1990 | p4ul-1990 | P4ul-1990
```

The functions work in the written order on the whole strings: `capitalize` adds `Diana-1990`; `replace({a => 4})` adds the versions with **every** `a` replaced (`di4n4-1990`,
not `dian4-1990`); `leet(0, 1000)`, last, replaces every leet letter or not, one by one (`a→4 i→1`…), so it adds `dian4-1990`, `d1ana-1990` and the others. The `where`, on the
whole string, throws away `paul-` (5 characters). The digits of the year are not letters: `leet` leaves them alone.

---

## 11. The files of `examples/`

The `examples/` folder holds the **data files** that some blocks of this guide read: `word_list.txt` (`one` and `two`, the words of the `file` examples), `years.txt` (`1990`
and `2001`, § 2.4) and `text_song.txt`,
`text_cards_unicode.txt`, `text_cards_alnum.txt` (the texts of the `text` examples), all in § 2. The paths in the blocks start from the folder that contains `examples/`,
so a block that reads one of them is a sets file saved there (`tests/t_examples.py` saves it in a folder with a copy of `examples/`). In the module the folder also has `hello.txt`, the first example of its `README.md`,
and the programs in C of its `docs/INTEGRATION.md`: `minimal.c`, the shortest complete program that uses the module, `all_strings.c`, `count.c`, `units.c`.

---

## A. The grammar

The lexicon, the expressions, the sets and the file, in EBNF. The grammar never depends on the names declared in the file: a word is a *name*,
and what it is (a set, a column, a class, an object) and its type are decided when the whole file is read; the arguments of a call are read
as its word says (§ A.4).

Notation: `a b` sequence, `a | b` choice, `[ a ]` optional, `{ a }` zero or more times, `( … )` grouping, `"word"` a word of the language (in any case), `'c'` a symbol,
CAPITALS a token, `(* … *)` the meaning of the rule. The comment of every rule ends with an example after `e.g.`, written as it is in a checked block of this guide
(`tests/t_guide.py` checks that it is there).

### A.1 The lexicon

The tokens are separated by spaces, tabs and ends of line, which are all the same. A comment starts with `#` at the start of a line or after a space, never inside quotes
(§ 1.4), and ends with its line.

```ebnf
WORD      = name_char { name_char | '#' } ;                       (* a word, not only digits; a '#' attached to it is part of it: e.g. reverse#x *)
name_char = letter | digit | '_' | byte >= 0x80 ;                 (* any script: e.g. Città *)
NUMBER    = digit { digit } ;                                     (* written as it is, its zeros kept: e.g. range(008, 11) *)
TEXT      = '"' { char | '\' char } '"' ;                         (* an apostrophe opens no text: e.g. "e #f" *)
BRACKETS  = '[' { char - ']' } ']' ;                              (* a name, whatever its characters but quotes, beginning with a letter: e.g. [bad words] *)
SYMBOL    = '==' | '!=' | '<=' | '>=' | '=>' | any other single character ;  (* e.g. => *)
```

The escapes of a text (§ 1.4) are decoded wherever a text is; those in the pattern of `matches` are read with the pattern (§ 4.3), and the paths (§ 2.4) are taken as written.

**The words of the language** are found in any case (`CASE` = `case`). The reserved ones have a place in the grammar and are never a value (§ 1.4); `len`, `bytes` and
`pieces`, reserved too, are read as a name and always are that number; every other word of the language is that word only where a rule writes it, and a name elsewhere: the next token decides, never the declared names (`count(x)` is a call, `count = 1` compares the name
`count`).

```ebnf
reserved  = "and" | "or" | "not" | "in" | "like" | "matches" | "case" | "when" | "then" | "else" | "end"
          | "where" | "distinct" | "union" | "true" | "false" ;   (* a name spelled like one of them is written in brackets: e.g. [like] *)
name      = WORD | BRACKETS ;                                     (* e.g. [copy] [reverse] *)
```

### A.2 Expressions

The conditions, the numbers and the texts are one language, with one rule wherever they are written (§ 4.1); what an expression is (a condition, a number, a text, a set)
and what it looks at are decided when the file is read. The precedence of the operators is the table of § 4.2.

```ebnf
expr      = or_expr ;                                             (* e.g. where len > 2 *)
or_expr   = and_expr { "or" and_expr } ;                          (* e.g. len < 3 or len > 4 *)
and_expr  = not_expr { "and" not_expr } ;                         (* e.g. len >= 6 and len <= 12 *)
not_expr  = "not" not_expr | test ;                               (* e.g. not like "x%" *)
test      = sum [ compare sum | [ "not" ] ( "in" operand | ( "like" | "matches" ) TEXT ) ]  (* one test per operand: e.g. year >= 1990 *)
          | "in" operand | ( "like" | "matches" ) TEXT ;              (* without a subject, the text or the object: e.g. count(in {Q♦}) = 1 *)
compare   = '=' | '!=' | '<' | '<=' | '>' | '>=' ;                (* '==' is a syntax error: e.g. name != surname *)
sum       = product { ( '+' | '-' ) product } ;                   (* e.g. len + 2 *)
product   = power { ( '*' | '/' | '%' ) power } ;                 (* e.g. len / 2 *)
power     = unary { '^' unary } ;                                 (* left associative: e.g. 2 ^ 3 ^ 2 = 64 *)
unary     = ( '-' | '+' ) unary | primary ;                       (* +1 is 1: e.g. -2 ^ 2 = 4 *)
primary   = NUMBER | TEXT | "true" | "false" | name | call | "range" args | list | '(' expr ')' | case ;  (* e.g. (len - 4) / 2 *)
case      = "case" [ expr ] when { when } [ "else" expr ] "end" ;  (* e.g. case value when "A" then 11 when "K" then 4 else 3 end *)
when      = "when" expr "then" expr ;                             (* e.g. when "K" then 4 *)
call      = name '(' [ arg { ',' arg } ] ')'                      (* a space before '(' is allowed: e.g. groups(value, 2) *)
          | "count" '(' '*' ')' ;                                 (* count() is an error: e.g. count(*) in {0, 2} per value *)
arg       = ( "distinct" | "where" ) expr | expr ;                (* e.g. count(distinct suit) *)
pattern   = "pattern" '(' { element [ ',' ] } ')' ;               (* e.g. pattern(B+ R*) *)
element   = ( '.' | primary ) [ repeat ] ;                        (* the repetition is attached, B (x = 1) are two elements: e.g. B+ R* *)
repeat    = '?' | '*' | '+' | '{' NUMBER [ ',' [ NUMBER ] ] '}' ;  (* e.g. R* *)
```

One rule for every function of the conditions; which function takes which arguments is decided when the file is read (`disjoint(P, Q, Q)`: one object for each condition;
the numeric functions `abs` and `sqrt` take a number at the level of the call, as the operand of an operator). `pattern` has
arguments of its own, a name in brackets with an argument is a column of an object of a pair (`[len](a)`, § 6.8), and `range(…)` is read as the source is (§ A.4: `range(01, 31, 2)`, `range(a, z)`, `range(!, ~)`).

### A.3 Sets

An **operand** goes after `in`, `from`, `sep` and `tail`; a whole **set** in a declaration, in parentheses, as a component of `cross` and `permute`, as the set of `change` and `insert` and
inside `distinct(…)` (§ 2.1). After `per` only a name goes.

```ebnf
set       = source { "union" source } { step } ;                  (* the steps hold for the whole set: e.g. (cross(value, suit) union jokers) *)
source    = ( "cross" | "permute" ) args { part }                 (* e.g. cross(name, year?) *)
          | "pick" expr "from" operand { pick_part }              (* the size, the pool: e.g. pick 3 from l with replacement *)
          | operand ;                                             (* e.g. (w left(len / 2) only) union (w right(len - len / 2) only) *)
operand   = name | list | call_set | '(' set ')' ;                (* e.g. (word where idx = 1 capitalize) *)
call_set  = ( "cross" | "permute" | "range" | "dates" | "file" | "text" | "distinct" ) args ;  (* e.g. range(1990, 1991) *)
part      = sep | "tail" operand | "directions" "both" ;          (* in any order: e.g. tail {"", "!"} *)
pick_part = sep | "with" "replacement" ;                          (* in any order: e.g. with replacement *)
sep       = "sep" operand [ "at" expr ] ;                         (* e.g. sep {-} at pos = pieces - 1 *)
step      = "where" expr [ "per" name ]                           (* per only after a pick: e.g. where count(*) in {0, 2, 4} per value *)
          | WORD [ args ] ;                                       (* a function, or only after a function: e.g. right(2) only *)
list      = '{' [ entry { ',' entry } ] '}' ;                     (* e.g. {"", x} *)
entry     = TEXT | bare | ( "range" | "dates" ) args ;            (* e.g. {range(a, z)} *)
table     = '{' rule { ',' rule } '}' ;                           (* the argument of replace: e.g. {a => pi, b => ci} *)
rule      = ( TEXT | bare ) '=>' ( TEXT | bare ) ;                (* e.g. ab => X *)
bare      = { char } ;                                            (* up to the ',' or '}' (or '=>'), without the spaces at its ends: e.g. a#b *)
```

The parentheses around a condition are those of an expression: `where(len > 3)` is `where len > 3`. The condition of a `where` and that of an `at` go on as long as the next token can continue them (§ A.2).
A word of the header (a function, a source, `where`, `union`) is never the bare name of a set: `[h] reverse` is a syntax error, `[h] [reverse]` a copy.

### A.4 The arguments of a call

```ebnf
args      = '(' [ arg_set { ',' arg_set } ] ')' ;                 (* e.g. text(examples/text_song.txt, max = 14, min = 8, max_words = 3) *)
arg_set   = [ name '=' ] ( component | set | raw | table | list | expr | bare ) ;  (* e.g. cross(name, {-}, year?) *)
component = ( set | "floating" '(' component ')' ) [ '?' ] ;      (* e.g. floating(symbol?) *)
raw       = { char } ;                                            (* a path or a date, up to the ',' or ')' outside quotes and brackets: e.g. dates(2024-02-28, 2024-03-01, {"DDMM", "D/M"}) *)
```

They are read as the word of the call says, never by a name of the file: a component of `cross` and `permute` (also inside `floating(…)`) is a `component`; the set of `change` and `insert` and the argument
of `distinct` a `set`; what `interleave` and `pad` add a text in quotes or a `set`; the paths of `file` and `text` and the dates of `dates` are `raw`; the rules
of `replace` a `table`; the classes of `classes(…)` are all named (`classes(V = in vowels, N = not in V)`) and their value is a condition; the inside of `extract(…)` and `drop(…)` is a condition; the others are an expression
when the whole argument is one, otherwise its text as an element of a list (`units(-)`). `NAME = value` is read in every call except `extract` and `drop` (`extract(pos = 1)`), and a name that the
word does not have is a syntax error at the name (`rotate(step = 2)`, § 1.4).

### A.5 The file

A set ends where the next `[name]` begins. Only in `[@renders]` the end of a line counts: it ends a chain, as a comma does.

```ebnf
file      = { declaration | renders } ;                           (* the candidates are those of the last set: e.g. [name] {diana, paul} *)
declaration = '[' name ']' [ '!' ] set ;                          (* '!': switched off: e.g. [extra]! cross(base, {QQQ}) *)
renders   = '[' '@' "renders" ']' { chain } ;                     (* e.g. [@renders] *)
chain     = step { step } ;                                       (* the functions that give one string, or raw (§ 8): e.g. pad(count(in v) + 4, "0") *)
```
