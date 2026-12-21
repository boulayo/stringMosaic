# The StringMosaic language: guide to the sets file

A sets file describes a list of strings, the **candidates**: it declares sets of words, says how
each word is transformed (the **functions**) and how the words are put together. This guide describes all of it, as StringMosaic **0.17.1** reads it (the version of the
module is also the version of the language).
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

The module reads the file once and then works in this order; each step is a section of this guide, in the same order.

| step | what happens | what you write | § |
|---|---|---|---|
| **the file** | every `[NAME]` declares a set, up to the next declaration: its signs, its header (on one line or on several), then its clause lines | `[NAME]?!` · `# comment` · the lines `where`, `sep`, `tail`, `directions` | § 1 |
| **a set**, its ingredients first | the **source** gives the elements | `{a, b, c}` · `NAME` (a copy) · `a union b` · `(…)` · `distinct(…)` · `range(…)` `dates(…)` · `file(PATH)` · `text(PATH, …)` | § 2 |
| | the **functions**, in the written order: each one adds its results to the strings (with `only` they take their place) | `uppercase` `lowercase` `capitalize` `swapcase` `deaccent` `trim` `reverse` `rotate` `leet` `md5` `sha1` `sha256` `sha512` `interleave` `pad` `remove` `swap` `change` `insert` `replace` `repeat` `mirror` `double` `substring` `left` `right` `where(…)`, their numbers also calculations (`pad(len + 2, 0)`) · the partitions `classes(…)` `units(…)` `extract(…)` `drop(…)` | § 3 |
| | the **`where` lines** under it keep the strings that satisfy them, after the functions | `where COND`: `len` · `count(in vowels)` · `like "x%"` · `matches "…"` · `in {a, b}` · `=` `<` … · `and` `or` `not` · `case … end` | § 3.5, § 4 |
| **a composite** | the concatenations of its components, with the separators and the tail; its functions, and **then** its `where` lines, also on the components | `cross(a, b?, {-}, floating(c))` · `permute(…)` · `sep`, `sep … at`, `tail`, `directions both` | § 5 |
| **a pick** | objects picked from a pool, joined by the separators; its `where` lines hold on the picks, before its functions | `pick N from POOL [with replacement]` · `count(…)`, `sum(…)`, `groups(…)`… | § 6 |
| **the candidate** | one element of every set that nothing uses, in the order of the file; written as the `cross` that nothing uses: its pieces, the separators, the tail, the directions, its functions, and **then** its `where` lines, also on the pieces | `[candidate] cross(name, year?, floating(symbol))` with its lines | § 7 |
| **the renders** | every candidate is tried in each form | `[@renders]` and a chain per line: `raw`, `sha256 uppercase`… | § 8 |

A set: the source, then the functions, then its `where` lines. `uppercase` adds `AB` to `ab`, and the line, which holds after it, keeps only `AB`:

```sets
[a] {ab} uppercase
  where like "A%"

#> elements: AB
```

A composite: the ingredients first, then the concatenations, its functions, its `where` lines, as under a set. `a` gives `x` and `X`; `c` concatenates `xy` and `Xy`,
`reverse` adds `yx` and `yX`, and the line keeps `xy` (`d` uses `c`, so `c` is a composite and not the candidate, which works in the same order):

```sets
[a] {x} uppercase
[b] {y}
[c] cross(a, b) reverse
  where like "x%"
[d] c

#> elements: xy
```

The candidate: the pieces, the separator, the tail, the other direction (`anna-1990!`, `1990-anna!`), then its functions (`uppercase` adds `ANNA-1990!` and `1990-ANNA!`),
then its `where` lines, which see what the functions made:

```sets
[name] {anna}
[year] {1990}

[candidate] cross(name, year) uppercase
  sep {-}
  tail {!}
  directions both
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

A **set** is a list of words: its name between square brackets (the **header**), then its words **in braces**, separated by commas.

```sets
[name] ? {diana, paul}

[year] ? {1990, 2000}

#> elements: "" | 1990 | 2000 | diana | diana1990 | diana2000 | paul | paul1990 | paul2000
```

A **candidate** (one string of the result) glues **one element of each set** that no other set uses, in the order of the file (§ 7). A set written with **`?`** can be **skipped** (its piece is missing), so `diana`, `paul`, `1990` and `2000` also come out on their own;
without `?` the set is in every candidate. Separators, tails, the reverse order and the other ways of placing a piece are in § 7. The strings that a set gives, after its functions (§ 3), are its
**variants**: two equal variants count once, and the empty text is a variant like the others, also when a function gives it (§ 1.3).

### 1.2 The header

Right after the name come the signs `?` and `!` (§ 1.5), then, separated by spaces, the **source** of the elements and the **functions**, on the same line or on the next
ones, up to the next declaration or the first clause line (§ 1.3).

| you write | meaning |
|---|---|
| (nothing) | if nothing uses the set, it is in **every** candidate, in the order of the file (§ 7) |
| `?` right after the name: `[a]?` | the set is **optional** (§ 1.5) |
| `!` right after the name: `[a]!` | the set is **switched off**: it stays in the file but is **not used** (§ 1.5) |
| `{a, b, c}` | the elements (§ 1.3) |
| `NAME`, `a union b`, `(…)`, `distinct(…)` | a copy of another set, the union of two sets, a set written in parentheses, a set without its copies (§ 2.1) |
| `range(…)`, `dates(…)` | generated numbers, letters or dates (§ 2.3) |
| `file(PATH)`, `text(PATH, …)` | the lines of a file (read as a stream, or into memory), the substrings of a text, read as a stream (§ 2.4, § 2.5) |
| `cross(…)`, `permute(…)` | a **composite**: the concatenations of other sets, with the lines `where`, `sep` under the header (§ 5) |
| `pick N from POOL` | the picks of N objects from the set POOL, with the lines `where` and `sep` under the header (§ 6) |
| a **function** | § 3, § 3.7 |

A set has **one source**: one of the forms above, or several joined by `union` (`[w] {x} {y}` and two `cross(…)` are an error that says to join them with `union`). The
source can be written **anywhere** in the header, before or after the functions: `file(names.txt) remove(1)` and `remove(1) file(names.txt)` are the same set (the
functions are applied to every line), and the functions always hold for the whole source, so a function between two operands of a union is an error (`[w] a reverse union b`:
write `a union b reverse`, or `(a reverse) union b`, § 2.1). A word without arguments can have empty parentheses
(`capitalize()` = `capitalize`); a word with arguments always has them in parentheses. **A word of the header** (a function or a source: `reverse`, `cross`…) is always that word, wherever it is written and whatever the file declares, and **never the bare name of a set**, wherever a set goes (after `in`, `from`, `sep`,
in `cross(…)`, in `change(…)`, around `union`); a set of yours with that name is written in brackets, as in a condition: `[h] [reverse]` is a copy of the set `reverse`,
`[h] reverse` the function, and `reverse union a`, `cross(reverse, {-})`, `where in reverse` are errors that say to write `[reverse]`.

```sets
[reverse] {x}
[copy] [reverse]          # the set called reverse
[h] reverse {ab}          # the function

#> elements: xab | xba
```

**Ingredients.** A set that another set **names** (as a copy, a part of a union, a component of `cross`, `permute` or `floating(…)`, the pool of a pick, in its conditions, in
`change` or `insert`, after `sep`) is an **ingredient**: it gives its variants to that set and does not enter the candidates on its own (the summary marks it
`ingredient of X`, a pool `off`, and a note says `'X' uses … as ingredient`). Its functions are applied first, to its elements. An ingredient cannot be optional (`?`)
nor switched off (`!`): the program refuses it and says which set it is an ingredient of. To have the same list also as a piece, write a copy, `[copy] NAME`
(§ 2.1). The order of the sets in the file does not matter; a set that contains itself, through other sets or through a condition of one of them (`[a] {x, y} where in b`
with `[b] cross(a)`), is an error.

### 1.3 The elements, and a declaration over several lines

* **The elements are written in braces**, separated by commas: `[vowels] {a, e, i, o, u}`, read as every list (§ 1.4): each element is a text in quotes or the text up to
  the comma, without the spaces and tabs at its ends (to keep them write the element in quotes, `{"a ", " "}`, or escape the space, `a\ `); an element with a comma, a
  bracket or a quote that would open a text is written in quotes (`{"a,b", "f(x)"}`). An apostrophe is a character like any other (`'tis`, `rock'n'roll`).
* **A declaration goes from `[NAME]` to the next declaration.** The lines after the header are a part of it, an end of line being a space: the list and the functions are
  written in any order, on one line or on several, with `#` comments and empty lines between them (`[a] uppercase` with the list on the next lines, or `[a]`, then
  `{ciao, pizza}`, then `uppercase`: the same set). A long list goes on one element per line, with a comment after an element where it helps.
* **The clauses are lines.** A line that starts with `where`, `sep`, `tail` or `directions` is that clause (§ 3.5, § 5.2): the word can be followed by a space or by what
  it takes (`where(len > 3)` is `where len > 3`, `sep{"-"}` is `sep {"-"}`), and the clause ends with its line, or later while a bracket is open; the lines can be indented
  or not, in any order. After the first clause only the clauses of the place come (the table): any other line, and a clause word with nothing after it, is a syntax error,
  with a `^` under it.

  | place | the clauses |
  |---|---|
  | a set with a list, `range`, `dates` or no source, a `file(…)` or `text(…)` set, a copy or a union (§ 2) | `where` |
  | `cross(…)`, `permute(…)` (§ 5.2, § 7.1) | `where`, `sep`, `tail`, `directions` |
  | a pick (§ 6.2) | `where`, `sep` |
  | `[@renders]` (§ 8) | — (every line is a chain of functions) |

* **A `where` line** under a set keeps the strings that satisfy it **after the functions** of the header, as `where(…)` written at the end of the header would
  (`[a] {ab, Abcd} lowercase` with the line `where like "A%"` gives `Abcd`); several `where` lines must all hold. To filter the elements before the functions, write
  `where(…)` before them in the header. Under a `cross`, also the cross of the candidate, the line holds after the functions too (§ 5.2); under a pick it holds on the
  picks, before the functions (§ 6.7): the map at the start of this guide shows the two.
* The **escapes** are those of every text (§ 1.4); `\` followed by a letter or a digit that is not an escape (`\s`, `\q`, `\1`) is an **error**, with the line number, and
  so is a `\` at the end of an element (write `\\` for a backslash). The lines of a `file(…)` and the texts of `text(…)` are **data**: there `#` is never a comment and `\`
  never an escape.
* An element written **twice** is one element, but the set remembers it: for a pool it is two copies of the same object (§ 6.3).
* **The empty text** is an element like the others, written in a set (`""` in a list, `{"", x}`) or given by a function (`remove(1)` of `a`, `left(len - 2)` of `ab`,
  `replace({a => ""})` of `a`: `[a] {a} remove(1)` is `a | ""`). It is a piece of the candidate, so the separator goes next to it; what can
  be missing is a set with `?` (§ 1.5), and next to a missing piece no separator goes. A candidate that is the empty text (only empty pieces, or every piece missing, with no
  separator and no tail) is a candidate like the others: tried and counted, written `""` in the lists of this guide (a string can be empty).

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
[x] {ab, abc, abcd} uppercase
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

* **A text in quotes** is written in double quotes, `"hello"`; the **apostrophe is a character** like any other (`{'tis, rock'n'roll, don't}` has three elements, and
  `{'ab'}` is the text `'ab'`, apostrophes included). A `"` attached after a letter or a digit is a character too (`5"`). The escapes are `\\` `\"` `\'` `\n` (newline) `\r` (carriage return) `\t` (tab), `\uXXXX`
  (four hex digits: `\u2660` is `♠`), `\u{1F600}` (up to six), and `\` followed by a punctuation mark = that mark (`\#`, `\[`, `\,`, `\!`). Any other `\` followed by a
  letter or a digit is an **error**. The escapes work with or without quotes (`\r\n` and `"\r\n"` are the same text), in the lists too; only the **paths** (`file(…)`,
  `text(…)`), the lines of a data file (§ 2.4) and the pattern of `matches` (§ 4.3) are taken **as written**.
* **A list in braces** `{a, b, c d}` is data, read in the same way everywhere (the header, the conditions, the `sep` lines, the size of a pick):
  each element is a text in quotes, or the text up to the comma
  without the spaces at its ends (`{dark blue, green, 2024}` has three elements). Quote an element (or put a backslash before the character) if it contains `,` `{` `}`,
  starts with a quote, has a `#` after a space or must keep spaces at its ends: `{" ", "a,b", don't, a#b}`. The empty text is `""`: `{}` is the empty set, `{""}` has
  one element, the empty text, and `{a, }` is a syntax error. A list keeps what is written: `{a, b, a}` has `a` twice (a copy, § 6.3). An element
  `range(A, B)` (also with a step, `range(A, B, N)`) stands for the numbers or the characters from A to B (§ 2.3), with one rule in every list: `cross({range(01, 31)},
  {-}, {range(a, z)})`, `sep {range(1, 5, 2)}`, `len in {range(2, 8, 2)}`. The bounds are two integers, also negative (`range(-1, 1)` is `-1`, `0`, `1`), or two characters, whose codes give
  the characters between them, also from a digit to a letter (`range(0, a)`); anything else is an error; after
  a column of a pool they are texts that must be values of the column (`value in {range(2, 5)}`; the order of the column is followed by `value >= 10`). In quotes,
  `"range(1, 3)"` is just that text.
* **Comments.** A `#` at the start of a line, or after a space or a tab, starts a comment that goes to the end of the line: the same rule everywhere (a header and the
  lines it goes on with, a list, the lines under a `cross` or a pick, the sections), also inside parentheses and braces, never inside quotes. A `#` attached to a word is part of it (`reverse#x` is not
  a word of the language), and `\#` is a `#`. A header goes on in the next lines, whatever the comment (§ 1.3).
* **Arguments with a name** are written `name = value` and go after those without a name: only `text(…)` has them (`text(lyrics.txt, max = 8)`, § 2.5;
  `range` and `dates` take their step and their format in their place, § 2.3). A name a function does not have is a syntax error, at the name (`rotate(step = 2)`), and the arguments of `classes(…)` are all named (§ 3.7). A text **argument** (`interleave`, `pad`, `range`,
  `dates`, `units`) is read as an element of a list: `interleave(1, don't)` and `interleave(1, a#b)` are written as `{don't}` and `{a#b}`.
* **Names.** A name is defined once and does **not** distinguish upper and lower case, also outside ASCII: `[Città]` is cited as `città` or `CITTÀ`, and `[a]` and `[A]` in one
  file are an error; the messages show a name as its header writes it. The same holds for every name you choose: the sets, the columns of a `cross`, the classes, the labels of
  `case`, the two items of a pair. A name in brackets **begins with a letter**, of any script; spaces around it do not matter (`[ a ]` = `[a]`), while `[1a]`, `[=value]`
  and `[#h]` are an error, wherever they are written: where a set is declared, where it is cited (`cross(a, [1a])`), and for a column or an object (`count(in [2c])`; an
  object such as `2c` is written in a list, `count(in {2c})`). A bare word that is not a declared set is not one (`cross(a, 1a)`: there is no set named `1a`). A **bare** name is made of letters of any script (`Città`, `Σ`), digits and `_`, and a `#` attached to them is part of it (`reverse#x`, below). A name with any other character is declared in brackets, without
  quotes (`[bad words]`: `["bad words"]` is an error, also where the name is cited), and it is cited in brackets everywhere, in a condition
  and in the header: `in [bad words]`, `pick 2 from [bad words]`, `[my set] union other`, because a text in quotes is always a text:
  `in "bad words"` and `pick 2 from "bad words"` are an error that shows the two ways to write it (`[bad words]` for the set, `{"bad words"}` for the text).
  The hyphen: where a calculation goes it is the minus (`len-1` is `len - 1`, `count(bad-words)` is an error); where a set goes a name with a hyphen is written bare
  (`in bad-words`, `pick 2 from bad-words`), or in brackets anywhere in a condition (`count(in [bad-words])`).
* **The words of the language** (keywords, functions, properties) do not distinguish case either, also inside the conditions (`LEN > 3 AND LIKE "x%"`). Sixteen of them are
  **reserved** in the conditions, as in SQL: `and`, `or`, `not`, `in`, `like`, `matches`, `case`, `when`, `then`, `else`, `end`, `where`, `distinct`, `union`, `true`,
  `false`. A name of yours spelled like one of them is written in brackets in a condition: `[like] = 1`, `count([not] = "x")`. The functions of the conditions (`count`, `sum`,
  `min`, `max`, `groups`, `values`, `run`, `pattern`, `ascending`, `descending`, `disjoint`, `adjacent`, `abs`, `sqrt`…) are the function only when a `(` follows, also after
  spaces (`count (in vowels)`); otherwise they are a name: a column called `count` is compared with `count = 1`. Any other name of yours written like a word of the language
  wins, in a condition (§ 4.4), and so does an object of a pool (after `in`, an object `N` is the object, not the count `n`).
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
[bad words] {don't, 'tis, 5"}       # three elements: the apostrophe, and a " after a digit, are characters
[bad-words] {x}                     # one name, also where it is cited
[like] {'tis}                       # a word of the language as a name: in brackets
[reverse#x] {!}                     # a # attached to a word is part of it: a name, not the function reverse

[w] cross([bad words], bad-words, reverse#x)
  where [bad words] not in [like]

#> elements: don'tx! | 5"x!
```

### 1.5 The signs `?` and `!`

By default a set that nothing uses is in **every** candidate, in its place in the order of the file (§ 7). **`?`** written right after the name (`[b]?`, also `[b] ?`) makes it optional: its piece can be
missing, so the candidates without it are tried too (in a `cross` it is the same rule, `?` after a name: `cross(a, b?)`, § 5.1). Next to a missing piece no separator goes; an
element `""` is a piece instead (§ 1.3). **`!`** right after the name (`[extra]!`) switches the set off: it stays in the file but is not used, handy to switch it on and off
without deleting the lines. Its lines are read and must follow the grammar, and then they are as if they were not there: the sets they name are not its ingredients (`[c]! {z}
where in a` leaves `a` a piece of the candidates), its pick is not made and its file is not opened. Another set cannot use it (the conditions of the candidate can name it, as a list to compare
with), and a file whose sets are all switched off is an error, as a file without sets. Both are written `[b]?!` (or `[b]!?`), each sign once. A sign goes only right after the name: written elsewhere in the header (`[b] {y} ?`) it is an
error, and a sign before the name (`![b]`) is not one (a line that starts with `!` is an element).

```sets
[base] {x}

[b] ? {y}

[extra]! {QQQ}

#> elements: x | xy
```

The signs combine with all the functions and the sources; a union takes one place with the signs written on it (§ 2.2). The other ways of placing a piece (in every position,
with `floating(…)`; in every order, with `permute(…)`), the separators and the tails are written in the cross of the candidate (§ 7.1): the same file, with `j` in every
position:

```sets
[a] {x}

[b] {y}

[j] {Z}

[candidate] cross(a?, b?, floating(j?))
#> elements: "" | Z | y | Zy | yZ | x | Zx | xZ | xy | Zxy | xZy | xyZ
```

---

## 2. Sources

The **source** says where the elements of a set come from: the list in braces (§ 1.3), the generators `range` and `dates` (also as an element of a list: `{range(1, 3), x}`),
or **one** of the others: a copy or a union of other sets, a file, a text, a composite (§ 5), a pick (§ 6). Under a set whose elements come from other sets only
`where` lines can be written.

### 2.1 Copies, unions, sets in parentheses, `distinct`

* **A copy**: a header that starts with the **name of a set** gives the variants of that set (after its functions), and the functions written after it are applied to the
  copy (a set called like a word of the header is written in brackets: `[copy] [reverse]`, § 1.2). The set that is copied becomes an ingredient (§ 1.2), so to use the same
  list in two places write two copies of it.
* **A union**: `a union b` gives the variants of `a` and then those of `b`. An element that is in both is kept twice: it matters only for the pools, where it is two copies
  (§ 6.3). Under a union you can write lines `where COND`, about every element of the union.
* **A set is written in one way wherever a set goes**: after `in` (in the conditions, in the counts of a text, in `classes`, `extract` and `drop`), after `from`, as a
  component of `cross` and `permute`, as the set of `change` and `insert`, after `sep`, in a union, inside `distinct(…)`. An **operand** is a name, `[name]`, a list `{…}`, a
  call that gives a set (`cross(…)`, `permute(…)`, `range(…)`, `dates(…)`, `file(…)`, `text(…)`, `distinct(…)`, `pick N from OPERAND`) or any set in parentheses; a **set** is
  operands joined by `union`, followed by its steps (the functions and `where`), which hold for the **whole** set: `(a uppercase) union b`, `cross(value where not in {K},
  suit)`, `in tried union {x, y}`, `in cross({A}, {h})`, `pick 2 from range(1, 3)`, `change(1, range(0, 9))`. Where only the **name** of a set goes (after `per`)
  only a name goes. A set of its own has no signs (`?` and `!` go right after the name of a declared set; `(a ?)` is an error): what places it is written in the set
  that uses it.
* **Where a set reaches.** A set goes on to the end of what contains it: the `)` or the `,` that closes it, the end of a `where` written without parentheses (which takes the
  rest of the line), or a word that cannot go on with a set (`and`, `or`, a comparison, `then`, `at` …). A function written after a union holds for the whole union; between
  two operands it is an error (`cross(a uppercase union b, c)`: write `a union b uppercase`, or `(a uppercase) union b`).

  | written | read as |
  |---|---|
  | `cross(a uppercase, b)` | `a` and `a` in capitals, in a cross with `b` |
  | `cross(a union b, {-})`, `change(1, a union b)` | the union as a component, the characters of the union |
  | `count(in v uppercase only) >= 2` | `count(in (v uppercase only)) >= 2` |
  | `where in a union b and len = 1`, `where(in a union b)` | `in (a union b)` |
  | `[w] {…} where in v uppercase` | `where in (v uppercase)` |
  | `[w] a union b uppercase`, `[w] a union b where in c`, `[w] pick 2 from p where len > 1` | the steps hold for the declared set `w` (in a header the container is the set) |
  | `[w] a reverse union b` | a syntax error, at `union` |
  | `[w] a where in c union b` | `where in (c union b)`: the `where` takes the rest of the line (the trap: for `(a where in c) union b` write the parentheses) |

```sets
[a] {x, ae}
[b] {y, io}
[c] cross(a uppercase, b)

#> elements: xy | xio | aey | aeio | Xy | Xio | AEy | AEio
```

* **`distinct(…)`** is the set without the copies (an element written twice is one element; it matters for the pools): `distinct(urn union urn)`.

```sets
[name] capitalize {paul}

[first] ? name
[second] ? name reverse

#> count: 13
#> contains: PaulluaP
#> contains: luap
```

### 2.2 Alternatives: a union in one place of the candidate

A union is **one** set, so it takes **one** place in the candidate: it gives a piece of `a` or a piece of `b` (or nothing, if the union is written with `?`), never both. Two
lists that are alternatives are written as a union, in the place where the piece must go; the two lists become ingredients and keep their own functions
(`(a uppercase) union b`). The signs go on the union.

```sets
[color] {red}

[animal] {cat}

[choice] ? color union animal

[number] ? {7}

#> elements: "" | 7 | red | red7 | cat | cat7
```

```sets
[a] {x}

[b] {y}

[g] a union b

[z] ? {z}

#> elements: x | xz | y | yz
```

The union takes one place, as a component of the candidate too: with `floating(choice?)` the piece of `a` or of `b` can be missing or stand before or after `z`, and still
`x` and `y` never come out together.

```sets
[a] {x}

[b] {y}

[choice] a union b

[c] {z}

[candidate] cross(c?, floating(choice?))
#> elements: "" | x | y | z | xz | zx | yz | zy
```

### 2.3 Generated elements: `range` and `dates`

Instead of writing 76 years or 365 dates by hand, the header can generate the elements; the functions are written after. Other elements are added in the same list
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
(for lists that long there is `file`); `range` and `dates` cannot be combined with `cross`, `permute`, `file`, `text` or `pick`.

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
says so. The functions, before or after `file`, are applied line by line. With `?` there are also the candidates without any line
of the file (tried only once). No elements are written under a `file(…)` set; a line `where COND` under it keeps the lines that satisfy it (§ 1.3).

A relative path starts from the folder of the sets file, as `#include "x.h"` in C (not from the folder where you run the program; an absolute path is taken as it is), and the
path is taken **as it is**, with or without quotes: the Windows backslashes, `file(C:\my lists\names.txt)`, are not
escapes (quotes are needed only if the path contains a comma or a parenthesis).

**Several files.** Only one piece of the candidates is read as a stream: the piece with a `text` set (§ 2.5), if there is one; otherwise, of the pieces in their place
(not `floating(…)`) that read a file (a `file` set, or a union of them, § 2.6), the one with **the most bytes** (the first of them, when two are as big); it is the outer loop
of the candidates (§ 9.1). Every other `file` set is read **into memory**, as a list written in the file: the pieces that read fewer bytes or are floating, and the `file` sets
that another set uses, as a component of a `cross` or a `permute` (§ 5), the pool of a pick (§ 6.3), the set of
`sep NAME`, `change(K, NAME)` or `insert(K, NAME)`, a set named in a condition (§ 3.5). In memory a file is a list: a line written twice is one element (two copies, for a pool), the functions are applied
to all its lines together (§ 3.1), and its lines count in the memory limit (§ 9.2): a file that does not fit is an error, `sets: 'name': the file names.txt does not fit in the memory
limit (N MB)`. A `file` set switched off (`!`) is not opened. Here the years (10 bytes) are streamed and the names (8 bytes) are in memory, with their functions:

```sets
[name] file(examples/word_list.txt) capitalize
[year] file(examples/years.txt)

#> elements: one1990 | two1990 | One1990 | Two1990 | one2001 | two2001 | One2001 | Two2001
```

A `file` set as a component of a `cross`, read into memory:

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
[word] ? lowercase uppercase file(examples/word_list.txt)

[number] ? {1}

#> elements: one | one1 | ONE | ONE1 | two | two1 | TWO | TWO1 | "" | 1
```

(`examples/word_list.txt` contains `one` and `two`; the last candidate, `1`, is the one without the file.) The other pieces revolve around the current line, as around any
element. Here a word with `rotate(1)`, from 2 to 3 binary digits (`cross(c, c, c?)`, § 5), a name **or** a nickname (a union: never both), the words of the file in uppercase,
everything optional, in both directions (§ 7.1):

```sets
[word] rotate(1) {hello}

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
the lyrics). The set is **always streamed**: it is the piece read as a stream, and the `file` sets next to it are read into memory (§ 2.4; a second `text` set is an error,
`only one 'file' or 'text' set is allowed (streamed)`), it stays in its place (not `floating(…)`) and no other set can use it (a component, a pool, a condition). The substrings, there can be hundreds of
millions, are produced one at a time, and the functions are applied to each of them.

| argument | meaning |
|---|---|
| `"file.txt", "other.txt"` | one or more files, in UTF-8 (bytes that are not valid UTF-8 are ignored, with a warning; a file in UTF-16, a folder or a file with a NUL byte is the error `text file not found`). At least one; the substrings of all of them are searched together. The paths are taken as written, as for `file` |
| `max = N` | **mandatory**: the longest substring, in characters of the view (at most 1000) |
| `min = M` | the shortest substring (default 1) |
| `max_words = K` / `all` | only the substrings that start where a word starts and end where a word ends, of at most K whole words (`all`: any number of them). Without it, every substring |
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

A `file` set next to the text is read into memory (§ 2.4), and the text is the outer loop of the candidates:

```sets
[key] text(examples/text_song.txt, max = 14, min = 8, max_words = 3)
[year] file(examples/years.txt)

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
plan, so a resumed run does the same. The order of the substrings is never part of the contract (`words` can change it); the units of work, the split over several machines and
the resume work as for every streamed set.

### 2.6 Files and texts in a union: read part after part

A union takes one place in the candidate (§ 2.2), so its sets can be `file` or `text` sets, and ordinary sets: the union is a piece that reads its files one after the other,
and its bytes are those of all of them (§ 2.4). When it is the streamed set its sets are **read one after the other**, each with its own functions, and then the functions and
the `where` of the union on every piece (`(a union b) f` is `(a f) union (b f)`); otherwise its `file` sets are read into memory, as those of any other set. A candidate takes its
piece from one set of the union, so there is nothing to multiply; the same string written by two sets is tried twice. Such a union can contain unions in parentheses and the same
set more than once; `idx` (which needs the whole union in memory) is not allowed. A union that another set uses, or one written in `distinct(…)`, is built in memory: its `file`
sets are read into memory (a `text` set cannot be). A copy of a `file` set is read the same way: `[y] file(words.txt)` and `[x] y reverse`.

```sets
[words] a union b union c union d
[a] file("first.txt") capitalize
[b] file("second.txt")
[c] text("lyrics.txt", min = 4, max = 12, max_words = all)
[d] {special, words}
```

---

## 3. Functions

### 3.1 The rule: they are applied in the order in which you write them

Every function of the header works on **everything produced by the functions written before it** and **adds** its own variants: the original is not lost. If `S` is the
set of strings at that point, the function `f` turns it into `S ∪ f(S)`. That is why **the order matters**. With the element `ab`:

```sets
[word] lowercase uppercase change(1, {x}) {ab}

#> elements: ab | AB | ax | xb | Ax | xB
```

`lowercase uppercase` first: `ab`, `AB`; then `change(1, {x})` changes **one** character of each of them to `x`: `ax`, `xb`, `Ax`, `xB`. Written the other way round:

```sets
[word] change(1, {x}) lowercase uppercase {ab}

#> elements: ab | ax | xb | AB | AX | XB
```

first `ab`, `ax`, `xb`; then `lowercase uppercase` add the lowercase and UPPERCASE versions of all of them: the `x` becomes `X` (`AX`, `XB`). The order can also change
**which** strings come out: with `abc`, `remove(1)` followed by `replace({ab => X})` also tries `Xc` and `X`; the other way round it also tries `c`.

```sets
[a] remove(1) replace({ab => X}) {abc}

#> elements: abc | ab | ac | bc | Xc | X
```

```sets
[a] replace({ab => X}) remove(1) {abc}

#> elements: abc | Xc | ab | ac | bc | X | c
```

With several strings, the results of a function come after all of them, in their order: first the strings, then the results of the first one, then those of the second one.

```sets
[w] remove(1) {abc, de}

#> elements: abc | de | ab | ac | bc | d | e
```

The functions are written one after the other, separated by spaces (`reverse leet`); the same function can appear several times (`reverse leet reverse`).

### 3.2 `only`; the counts

Every function **adds** its results to the strings it works on (`S` becomes `S ∪ f(S)`), also the ones that take a part of the string (`substring`, `left`, `right`, the
partitions `extract` and `drop`). **`only`**, written right after a function, puts the results **in the place** of the strings (`S` becomes `f(S)`): a string stays only if the
function itself gives it. `where` (§ 3.5) takes no `only`: it keeps some of the strings.

```sets
[a] right(2) {1990}

#> elements: 1990 | 90
```

```sets
[a] right(2) only {1990}

#> elements: 90
```

```sets
[a] uppercase only {ab, Cd}

#> elements: AB | CD
```

```sets
[a] sha256 only uppercase only {abc}

#> elements: BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD
```

**The counts.** The functions that make a number of changes (`remove`, `swap`, `change`, `insert`, `leet`, `swapcase`, `replace`) take the count as `(K)` or as `(min, max)`:
`f(K)` gives the strings with from 0 to K changes, `f(min, max)` those with from min to max changes; zero changes is the string itself, so with `only` the string stays when
the minimum is 0 and goes away when it is at least 1. The maximum is at least 1; `all` as the maximum means "no limit" (`remove(all)`, `swap(2, all)`, `leet(all)`; not for
`insert`, at most 8). A change must change the string: replacing a character with itself does not count.

```sets
[a] remove(1, 1) {abc}

#> elements: abc | ab | ac | bc
```

```sets
[a] remove(1, 1) only {abc}

#> elements: ab | ac | bc
```

In those functions a single number is a *maximum of changes* (`remove(2)` = 0, 1 or 2 characters removed). In the functions that *measure* something it is an exact size:
`substring(n)` (n characters), `repeat(n)` (n times), `rotate(K)` (K places), `pick n from POOL` (n objects). Both kinds also take `(min, max)`.

### 3.3 The functions

In the examples `[a]` is the set and its element is written in braces. The functions work on whole **characters**, UTF-8 too (`è`, `♠`); the case functions use the simple case
mapping of Unicode (one character becomes one character: `ß` stays `ß`, `İ` becomes `i`, `ᾀ` becomes `ᾈ`, `ǅ` becomes `Ǆ` or `ǆ`; the tables are generated from Python's `unicodedata` by
`tools/gen_unicode.py`, and the Unicode version is written at the top of `src/mosaic_unicode.h`).

| function | adds |
|---|---|
| `uppercase`, `lowercase` | the version in all UPPERCASE / all lowercase |
| `capitalize` | the first **character** uppercase, the others lowercase (`1hello` stays `1hello`) |
| `swapcase` | uppercase and lowercase swapped (`aBc` → `AbC`) |
| `swapcase(K)`, `swapcase(min, max)` | from min to max letters changed in case, whichever they are (`swapcase(all)`: every combination) |
| `deaccent` | the letters without accents: `è` → `e`, `ü` → `u`, `ñ` → `n`, `ß` → `ss`, `æ` → `ae`, `Æ` → `AE`; a combining accent alone disappears, the letters without an accented form stay (it is what the `flow` view of `text(…)` does, § 2.5) |
| `trim` | the spaces cleaned: none at the ends, and every group of spaces inside reduced to one (`" anna  maria "` → `anna maria`); only the space character, not the tab |
| `reverse` | the characters in reverse order (`abc` → `cba`) |
| `rotate(K)` | the characters slid in a circle by K places: K > 0 to the left (`hello` → `elloh`), K < 0 to the right (`hello` → `ohell`); 0 does not exist |
| `rotate(all)` | all the rotations |
| `leet` | every combination of the leet letters `a→4 e→3 i→1 o→0 s→5 t→7` (uppercase included), each one replaced or not: `replace(all, {a => 4, A => 4, e => 3, E => 3, i => 1, I => 1, o => 0, O => 0, s => 5, S => 5, t => 7, T => 7})` |
| `leet(K)`, `leet(min, max)` | from min to max letters replaced (`leet(all)` = `leet`): `replace(K, …)`, `replace(min, max, …)` with the same table |
| `md5`, `sha1`, `sha256`, `sha512` | the lowercase hexadecimal digest of the element (32, 40, 64, 128 characters); the digest of the **whole candidate** is a render (§ 8) |
| `interleave(K, TEXT)` | TEXT after every K characters, never at the end: `interleave(1, " ")` turns `abc` into `a b c` |
| `pad(N, CHAR)` | the element filled with CHAR (exactly one character) up to \|N\| characters: on the **right** if N > 0, on the **left** if N < 0; an element that is long enough stays as it is |
| `remove(K)`, `remove(min, max)` | the strings with from min to max characters **removed**, from any position; never the empty string |
| `swap(K)`, `swap(min, max)`, `swap(min, max, maxdistance)` | from min to max swaps of two **arbitrary** characters, or of two characters at a distance of at most `maxdistance` (`swap(0, 1, 1)` swaps two **adjacent** ones: the typical typing mistake); the count of a string is the minimum number of swaps that produces it |
| `change(K, SET)`, `change(min, max, SET)` | from min to max characters replaced with one element of the set |
| `insert(K, SET)`, `insert(min, max, SET)` | from min to max elements of the set **inserted** in any position, also at the ends and next to each other (`hello` → `hel!lo`); K is at most 8 |
| `replace({what => with what, …})` | the string with **all** the occurrences replaced, in a single pass (the result is not replaced again) |
| `replace(K, {…})`, `replace(min, max, {…})`, `replace(all, {…})` | from min to max occurrences replaced, chosen one by one; with `all` every occurrence is replaced or not, independently |
| `repeat(n)`, `repeat(min, max)` | the word repeated n times (n from 2 to 100) |
| `mirror` | the word followed by its reverse (`abc` → `abccba`) |
| `double` | every character twice (`abc` → `aabbcc`) |
| `substring(n)`, `substring(min, max)` | the substrings of n (min to max) characters, in every position; `all` as max: up to the end of the element |
| `left(n)`, `left(min, max)` | the first n (min to max) characters: the prefixes |
| `right(n)`, `right(min, max)` | the last n (min to max) characters: the suffixes |
| `left(len / 2)`, `right(len - len / 2)` | the first / the second half of the characters (§ 3.4); on an odd number of characters the middle one goes to the second half (`abcde` → `ab`, `cde`) |
| `where(COND)` | **keeps** the strings that satisfy the condition (§ 3.5): it adds nothing |
| `classes(…)`, `units(…)`, `extract(…)`, `drop(…)` | the partitions (§ 3.7) |

`mirror`, `double` and every repetition of `repeat` add one variant for each string. `left` and `right` longer than the element give the whole element, as `LEFT('anna', 5)`
in SQL and `'anna'[:5]` in Python (`left(3)` of `ab` is `ab`); `substring` gives nothing for an element that is too short for it. With `only` the element itself goes away.

**Case, digests, rotations:**

```sets
[a] lowercase uppercase {Hello}

#> elements: Hello | hello | HELLO
```

```sets
[a] swapcase(1) {ab}

#> elements: ab | aB | Ab
```

```sets
[a] capitalize {hello}

#> elements: hello | Hello
```

```sets
[a] deaccent {Café, naïve, plain}

#> elements: Café | naïve | plain | Cafe | naive
```

```sets
[a] trim {"anna  maria ", paul}

#> elements: anna  maria  | paul | anna maria
```

(`paul` has no space to clean: its `trim` is `paul` itself, which is already there. The candidates are never cleaned by themselves: § 7.1.)

```sets
[a] reverse {abc}

#> elements: abc | cba
```

```sets
[a] rotate(1) {hello}

#> elements: hello | elloh
```

```sets
[a] rotate(all) {abc}

#> elements: abc | bca | cab
```

```sets
[a] sha1 only {abc}

#> elements: a9993e364706816aba3e25717850c26c9cd0d89d
```

With `only` the element is replaced by its digest; with `uppercase` or `reverse` after it you get the other forms.

**Leet, interleave, pad:**

```sets
[a] leet {sat}

#> elements: sat | sa7 | s4t | s47 | 5at | 5a7 | 54t | 547
```

```sets
[a] leet(1) {sat}

#> elements: sat | sa7 | s4t | 5at
```

```sets
[a] interleave(2, "-") only {abcde}

#> elements: ab-cd-e
```

```sets
[a] pad(-5, 0) only {7, ab}

#> elements: 00007 | 000ab
```

**Remove, swap, change, insert:**

```sets
[a] remove(1) {abc}

#> elements: abc | ab | ac | bc
```

```sets
[a] swap(0, 1, 1) {abc}

#> elements: abc | bac | acb
```

```sets
[a] swap(1) {abc}

#> elements: abc | bac | cba | acb
```

```sets
[a] change(1, {0, 1}) {ab}

#> elements: ab | a0 | a1 | 0b | 1b
```

```sets
[a] insert(1, {!, 1}) {ab}

#> elements: ab | ab! | ab1 | a!b | a1b | !ab | 1ab
```

The set of `change` and `insert` is a list in braces (UTF-8 too), the name of a set (`change(1, symbols)` uses the 32 signs of the predefined set, § 4.3; `change(1, [my
signs])` the variants of a set of the file, which becomes an ingredient) or a set in parentheses. They explode quickly: `change` gives about C(n, 0..K) · |set|^K variants for each element, `insert` grows like (length)^K.

```sets
[s] {y}

[a] change(1, (s union {0})) {ab}

#> elements: ab | ay | a0 | yb | 0b
```

**Replace.** The sides of a rule can have several characters and the right one can be empty; if several rules match at the same point, the one with the longest left side wins,
and of two rules with the same left side the last one (`replace({a => 0, a => 1})` turns `sea` into `se1`), with or without a count.
Without a count `replace` tries **both** the string as it is **and** the one with every occurrence replaced; `replace(1, …)` replaces at most one occurrence, either one; with
`all` each one is replaced or not, independently (also both, `dpitpi`):

```sets
[a] replace({a => pi, b => ci}) {baobab}

#> elements: baobab | cipiocipici
```

```sets
[a] replace(1, {a => pi}) {data}

#> elements: data | datpi | dpita
```

```sets
[a] replace(all, {a => pi}) {data}

#> elements: data | datpi | dpita | dpitpi
```

**Repeat, mirror, double:**

```sets
[a] repeat(2, 3) mirror {ab}

#> elements: ab | abab | ababab | abba | ababbaba | abababbababa
```

(`repeat(2, 3)` adds `abab` and `ababab`; `mirror`, written after, adds the mirror of all three.)

```sets
[a] double {abc}

#> elements: abc | aabbcc
```

**Substring, left, right:**

```sets
[a] substring(3) only {diana}

#> elements: dia | ian | ana
```

```sets
[a] substring(2, 3) {diana}

#> elements: diana | di | dia | ia | ian | an | ana | na
```

```sets
[a] left(1, 3) {diana}

#> elements: diana | d | di | dia
```

```sets
[a] right(1, 3) only {diana}

#> elements: a | na | ana
```

```sets
[a] left(2) only {diana, ab}

#> elements: ab | di
```

### 3.4 A number can be a calculation on the element

Wherever a function takes a whole number (`rotate(K)`, `repeat(n)`, `pad(N, CHAR)`, `interleave(K, TEXT)`, `substring`, `left`, `right`, the counts and the maximum distance of
`remove`, `swap`, `change`, `insert`, `leet`, `swapcase`, `replace`) you can write a calculation instead: numbers, `len` (the characters of the element at that point of the
chain, after the functions written before), `bytes`, `count(in vowels)`, `count(in {a, e})`, `count(in digits)`… with `+ - * / %` and brackets: the expressions of the conditions
(§ 4.2; `/` keeps the integer part). `all` stays what it was. A calculation made only of numbers is the number it gives, read with the header (`rotate(2 - 2)` is `rotate(0)`, with its
message); the others are made for each element. The same holds wherever a number is written: the size of a pick (`pick 1 + 1 from POOL`), the ends and the step of `range`
(`range(1, 1 + 2, 1 + 1)`), the numbers of `extract`, `drop`, `groups`, `values` and `run`.

```sets
[a] pad(len + 2, x) only {ab, abcd}

#> elements: abxx | abcdxx
```

```sets
[a] left(len - count(in digits)) only {ab12, x9}

#> elements: ab | x
```

```sets
[a] {abc, ab} left(len - 2)

#> elements: abc | ab | a | ""
```

```sets
[a] rotate(len / 2) only {abcd, abcde}

#> elements: cdab | cdeab
```

The two halves of a string are `left(len / 2)` and `right(len - len / 2)`; on an odd number of characters the middle one goes to the second half:

```sets
[w] {abcde, abcdef}
[h] (w left(len / 2) only) union (w right(len - len / 2) only)

#> elements: ab | abc | cde | def
```

A length computed to 0 (`left(len - 2)` on `ab`, `substring(len - 3)` on `abc`) is the empty text: `[a] {abc, ab} left(len - 2)` is `abc | ab | a | ""`; so is a `repeat`
computed to 0 times, as `REPEAT('abc', 0)` in SQL (`[a] {abc, abcd} repeat(len - 3) only` is `"" | abcd`).
When the value computed for an element is **outside what the function accepts** (`rotate(len / 2)` on one character gives 0, `left(len - 5)` on a short element a number
below 0) it is not an error. `rotate`, `pad` and `interleave` then give the element as it is, also with `only` (as in `[@renders]`), and so do a count of
changes below 1 (`remove(len - 3)` on `ab`: zero changes) and a `repeat` computed to 1 (the element once); the other functions give nothing for that element, which stays as it
is (with `only` it goes away). A number written in the text (or a calculation made only of numbers) that is outside the field is an error, as always. A calculation that is a
condition (`len > 2`) is an error: it must be a number.

### 3.5 `where(…)`: keeping some of the variants

**`where(COND)`** keeps only the variants produced up to that point that satisfy the condition (§ 4). The length limits are written like this: `where(len >= 6)`,
`where(len <= 12)`, `where(len >= 6 and len <= 12)`. At the end of the header the parentheses can be left out: `where COND` goes to the end of the line. A line `where COND` under the header is `where(COND)` written at the end
of the header, after the functions (§ 1.3).

```sets
[a] uppercase where(like "D%") {diana, sun}

#> elements: DIANA
```

```sets
[a] remove(2) where(len >= 2) {abcd}

#> elements: abcd | abc | abd | ab | acd | ac | ad | bcd | bc | bd | cd
```

**Removing (or keeping) the words of another list** is a `where` with `in`: `where(not in tried)` removes the variants that are elements of the set `tried`, `where(in tried)`
keeps only those. `tried` is a declared set: a list, a union, a copy with its functions (its **variants** are compared), or a `file(…)` set, which in this case is read into
memory (one entry per line, without comments). The comparison is exact (case included) and uses a hash table, so a list of millions of lines is fine. `tried` becomes an
ingredient.

```sets
[tried] {moon}

[words] {rose, moon, sun} where not in tried

#> elements: rose | sun
```

**A `where` right after a generator is used while the strings are generated.** After `substring(…)` or `cross(…)` (§ 5) the program reads from the condition its certain
bounds (a comparison of `len`, `bytes` or `count(in SET)` with a number, `in {…}`, the fixed start of a `like "ab%"`, joined with `and`) and does not build the strings that cannot
pass: of `substring(1, all) where(count(in M) = 7 and count(in F) = 20)` it produces only the windows with those counts (a text of thousands of characters takes milliseconds,
§ 3.8), of `cross(l, l, l, l, l, l) where(like "ab%" and len <= 8)` only the concatenations that start with `ab`. The result is the same as filtering afterwards; it is only much
cheaper, and a composite that would not fit in memory before the filter is built in memory after it, with an exact count. So write the `where` **right after** the generator,
before the other functions, when you can.

### 3.6 Different functions for some of the words: unions of parts

To give different functions to different words of the same list, take the parts you need with a `where` and join them with `union`: each part is a set in parentheses, a copy
of the list with its own `where` and its own functions. The `where` written **first** in a part looks at the words as they are listed (there `idx` is the place of the word in
the list, from 1); the parts can overlap (a word in two parts gets the functions of both, separately); a `where` at the end of the whole header filters what the parts produced.

```sets
[word] {sofa, lake, sea, island}

[w] (word where(len <= 4) leet) union (word where(len > 4) lowercase uppercase)

#> elements: sofa | lake | sea | sof4 | s0fa | s0f4 | 5ofa | 5of4 | 50fa | 50f4 | lak3 | l4ke | l4k3 | se4
#>+ s3a | s34 | 5ea | 5e4 | 53a | 534 | island | ISLAND
```

(The short words get `leet`; `island` gets `lowercase uppercase`: `island` and `ISLAND`, because it was already lowercase.) Only the first word of the list gets `capitalize`:

```sets
[word] {sofa, lake, island}

[w] (word where(idx = 1) capitalize) union (word where idx > 1)

#> elements: sofa | Sofa | lake | island
```

Filters on the words and on the variants are just `where`, before or after the functions:

```sets
[word] {sofa, lake, x9, island}

[w] word where(not like "x%" and len > 3) where like "%a" or like "%e"

#> elements: sofa | lake
```

### 3.7 Partitions: working "by class" on the pieces of a word

Partitions name **subsets** of the **pieces** of each word (the *classes*) and then work per class. They are useful when what matters is *how many* pieces of a kind there are,
or *where* they are, rather than which ones they are: for example "a string with exactly 7 letters of alphabet A and 20 of alphabet B". A piece can belong to several classes at
once, or to none: the classes are subsets, not a partition in the strict sense.

A class is `NAME = expression`, an argument with a name (§ 1.4), and the classes are separated by `,` (`classes(V == in {a})` is a syntax error). The expression is a
condition (§ 4) on each piece, the same as in `count(P)` (§ 4.3): the piece belongs to the class when it is true.

| expression | meaning |
|---|---|
| `in {a, e, i}` | the piece is in a set of pieces: a character (UTF-8 too, `{♠, ♣}`) or a **string** of several characters, which counts as **one** piece (if two elements match at the same point the longest wins); an element with spaces or special characters is written in quotes (`{"a b"}`) |
| `in range(a, d)` | as in every list (§ 1.4): between two characters those between them by code (`range(A, Z)`, `range(0, z)`), between two integers the numbers (`range(1, 12)`) |
| `in vowels`, `in consonants`, `in letters`, `in digits`, `in symbols`, `in spaces`, `in lettersExt`…, `in (letters uppercase only)` | the predefined sets (§ 4.3), also with functions |
| `in kinds` | a set declared in the file |
| `pos = 1`, `pos % 2 = 0`, `pos = n`, `pos <= 3`, `pos > n - 2` | the **position** of the piece, counted **from 1**; `n` is the number of pieces of the word, given by the program for every word (so `pos = n` is the last piece of any word, `pos = n - 1` the last but one) |
| `len > 3`, `like "a%"`, `matches "^[0-9]+$"` | the text of the piece (with `units`, § 3.9, a piece can be long) |
| `in V` | a class defined before in the same `classes(…)` |
| `pos - 1 in B`, `pos + 1 in B` | the piece that comes right **after** (or right **before**) a piece of the class `B` (defined before) |
| `in A and in B`, `in A or pos = 1`, `not in A`, `( … )` | the combinations: `not` binds tighter than `and`, and `and` tighter than `or` |

A set alone is not a condition (§ 4.3): a class is `V = in vowels`, not `V = vowels`. The name of a class does not distinguish upper and lower case (`count(in v)` is
the class `V`). There is no reserved class "other": the pieces that are in no class are `not (in A or in B)`, a class like any other: `classes(V = in vowels, N = not in V)`.

### 3.8 The functions per class: `extract` and `drop`

After `classes(…)` these functions take the **counts** per class between brackets, conditions `count(in CLASS) = K` joined by `and`:

| function | what it does |
|---|---|
| `extract(count(in M) = 2 and count(in F) = 1)` | **keeps** 2 pieces of M and 1 of F (any, in the original order) and throws away **all the others** (those that are in none of the named classes included) |
| `drop(count(in M) = 2 and count(in F) = 1)` | **throws away** 2 pieces of M and 1 of F (any) and keeps all the others |

The **counts**: `count(in C) = K` is exactly K, `count(in C) >= A` / `<=` / `>` / `<` at least / at most, `count(in C) in {2, 3, 4}` one of consecutive
numbers, `count(in C) = all` all those that are there; two limits on the same class are joined with `and` (`count(in C) >= 2 and count(in C) <= 4`). They count the pieces that are kept
(`extract`) or thrown away (`drop`); a piece that is in two of the named classes counts for both. `extract` and `drop` **add** their results, like every function, and with
`only` the results take the place of the element (§ 3.2): the examples below have it. On `abef`, where `a` and `b` are the pieces of M and `e` and `f` those of F, `extract`
keeps both pieces of M and one of F, `drop` throws them away and keeps the other piece of F:

```sets
[s] classes(M = in range(a, d), F = in range(e, i)) extract(count(in M) = 2 and count(in F) = 1) {abef}

#> elements: abef | abe | abf
```

```sets
[s] classes(M = in range(a, d), F = in range(e, i)) extract(count(in M) = 2 and count(in F) = 1) only {abef}

#> elements: abe | abf
```

```sets
[s] classes(M = in range(a, d), F = in range(e, i)) drop(count(in M) = 2 and count(in F) = 1) only {abef}

#> elements: e | f
```

```sets
[s] classes(V = in {a, e, i, o, u}) extract(count(in V) = 2) only {palace}

#> elements: aa | ae
```

```sets
[s] classes(V = in vowels) drop(count(in V) = 1) only {palace}

#> elements: palac | palce | place
```

```sets
[s] classes(V = in vowels) extract(count(in V) in {0, 1}) only {palace}

#> elements: a | e | ""
```

The pieces can be any UTF-8 character: here the classes are the two colours of the suits of playing cards, and `extract` keeps one red suit and one black one, in the order of the
string.

```sets
[hand] classes(red = in {♥, ♦}, black = in {♠, ♣}) extract(count(in red) = 1 and count(in black) = 1) only {♠♣♥♦}

#> elements: ♠♥ | ♠♦ | ♣♥ | ♣♦
```

**The positions**, even/odd, `and` and `not`, one per block:

```sets
[s] classes(P = pos = 1) drop(count(in P) = 1) only {palace}

#> elements: alace
```

```sets
[s] classes(P = pos % 2 = 0) extract(count(in P) = all) only {abcdef}

#> elements: bdf
```

```sets
[s] classes(m = in range(a, m) and pos % 2 = 1) extract(count(in m) = all) only {abcdefnop}

#> elements: ace
```

```sets
[s] classes(V = in vowels, N = not in V) extract(count(in N) = all) only {palace}

#> elements: plc
```

**Classes that overlap.** In `abcde` let `V` be the vowels (`a`, `e`) and `O` the odd positions (`a`, `c`, `e`): the pieces in `V` **or** in `O` are `a`, `c`, `e`, and in the
second block the single piece `a` is at the same time one piece of `V` and one of `O`, so it satisfies both counts (`ac` would have 1 piece of V but 2 of O):

```sets
[s] classes(V = in {a, e}, O = pos % 2 = 1, U = in V or in O) extract(count(in U) = all) only {abcde}

#> elements: ace
```

```sets
[s] classes(V = in {a, e}, O = pos % 2 = 1) extract(count(in V) = 1 and count(in O) = 1) only {abcde}

#> elements: a | e
```

**The pieces next to another class**: `pos - 1 in B` is true for the piece whose predecessor is in `B`, `pos + 1 in B` for the piece whose successor is in `B`. In `abcbd` the
pieces after a `b` are `c` and `d`, the pieces before a `b` are `a` and `c`:

```sets
[s] classes(B = in {b}, A = pos - 1 in B) extract(count(in A) = all) only {abcbd}

#> elements: cd
```

```sets
[s] classes(B = in {b}, A = pos + 1 in B) extract(count(in A) = all) only {abcbd}

#> elements: ac
```

**Windows and filters need no function of their own**: a window (a contiguous substring with certain counts) is `substring` followed by `where` with `count(in CLASS)`, and a
filter (the whole string, only if it has certain counts) is a `where`. Here `a`…`d` are the "males" and `e`…`i` the "females": the string contains a single substring with 7 M
and 20 F. `substring(1, all)` makes every contiguous substring and `where` keeps those with the counts (the `where` is used while the substrings are generated, § 3.5).
`substring` follows the pieces, so it also works with the classes of several characters and with `units` (§ 3.9).

```sets
[s] classes(M = in range(a, d), F = in range(e, i)) substring(1, all) where(count(in M) = 7 and count(in F) = 20) {difhccgihaeeihggegebgehhehhfafdhffcdbfcccgfeggecdcifffgigeeae}

#> elements: ihggegebgehhehhfafdhffcdbfc
```

Of the words below, the ones with one or two vowels and at most one piece that is not a vowel:

```sets
[s] classes(V = in {a, e}) where(count(in V) in {1, 2} and count(not in V) <= 1) {abc, ace, aab, xaa, eee}

#> elements: ace | aab | xaa
```

`where` takes any condition (§ 4), not only counts: `where(like "a%")` keeps the strings that start with `a`, and `where(count(pos = 1 and in {a}) = 1)` says the same through
the position. After `substring` the positions count **inside the window**, not in the original string: of `xaab`, the windows of two pieces that start with `a`.

```sets
[s] where(count(pos = 1 and in {a}) = 1) {abc, bac, aaa}

#> elements: abc | aaa
```

```sets
[s] classes(A = in {a}) substring(2) where(count(pos = 1 and in A) = 1) {xaab}

#> elements: aa | ab
```

### 3.9 An ordered set of elements, even repeated ones: `units("-")`

Normally the pieces of a word are its **characters**. With `units("-")` the pieces are those separated by the given text: `alpha-beta-alpha-gamma` has 4 pieces (with `alpha`
repeated). In the result the pieces that are kept are joined again with the same separator. The classes recognize the pieces by name or by position.

```sets
[list] classes(A = in {alpha}) units("-") drop(count(in A) = 1) only {alpha-beta-alpha-gamma}

#> elements: alpha-beta-gamma | beta-alpha-gamma
```

A piece is a text like the others: of the lists below, those with two parts longer than three characters, and of their parts those that do not start with `b`.

```sets
[list] units("-") where(count(len > 3) = 2) classes(N = not like "b%") extract(count(in N) = all) only {anna-bob-carla, al-bo, bruno-elena-bob}

#> elements: anna-carla | elena
```

### 3.10 How the partitions combine with the rest

* The class functions are **functions like the others**: they are applied in the written order. Positions (`pos = 3`, …) count on the text *as it is at that moment*, so
  `classes(…) reverse extract(…)` and `classes(…) extract(…) reverse` are different things.
* `classes` and `units` are **definitions**: they hold for the whole set wherever you write them in the header (also after `file`, `text` and `pick`).
* The pools of the picks (§ 6.3) accept them like the other functions: the pieces after them are the objects.
* The choices can be very many: the program **warns** when the search exceeds about 2·10⁸ steps.

```sets
[s] classes(V = in {a, e, i, o, u}) substring(1, all) where(count(in V) = 1) lowercase uppercase {abc}

#> elements: abc | a | ab | ABC | A | AB
```

```sets
[s] classes(first = pos = 1) reverse extract(count(in first) = 1) only {abc}

#> elements: a | c
```

`reverse` comes first, so `extract` takes the first piece of `abc` and of `cba`; written the other way round (`extract(count(in first) = 1) only reverse`) the result is `a` only.

After a composite, `where(count(…))` keeps only the concatenations that follow a rule: all the strings of 4 letters among `a`, `b`, `c` with exactly two `a`, 24 out of 81 (6
ways of placing the two `a` × 2 × 2 choices for the other two letters). Other counts are written the same way: `count(in A) in {1, 2}`, `count(in A) <= 1`, `count(in A) = len` (all the
letters are `a`).

```sets
[letter] {a, b, c}

[string] cross(letter, letter, letter, letter) classes(A = in {a}) where(count(in A) = 2)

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
| `where(COND)` in the header of a set (§ 3.5) | every variant produced by the functions written before it |
| `where(COND)` written **before** the functions | the elements as they are listed; only there `idx` is their place in the list, from 1 |
| a line `where COND` under a union (§ 2.1) | every element of the union |
| a line `where COND` under `cross(…)` / `permute(…)` (§ 5.2) | every whole concatenation, separators included; the names of the components are **columns** (§ 4.4); `n` = the components present |
| `sep SET at COND` under a composite or a pick (§ 5.2, § 6.4) | every joint: `pos` = the components (objects) before it, `n` = all of them |
| the `where` of a `cross` written in a pick (§ 6.6) | the objects of the pool, with their columns |
| a line `where COND` under `pick N from POOL` (§ 6.7) | with `count`, `sum`… the objects picked (`count(P)` is how many satisfy `P`, and `P` speaks of one object); without them, the whole string produced |
| `classes(NAME = COND, …)` (§ 3.7) | every piece of the word, with its position `pos` and the number of pieces `n` |
| a line `where COND` under the cross of the candidate (§ 7.2) | the whole candidate; the name of a component is the **piece** it gave to it (§ 4.4); `n` = the pieces present |
| `sep SET at COND` under the cross of the candidate (§ 7.1) | every joint of the candidate: `pos` = the pieces before it, `n` = all of them |

The numbers of the functions (§ 3.4) and the counts of `extract` and `drop` (§ 3.8) are written in the same language.

### 4.2 The expression language

| | |
|---|---|
| numbers | `3`, `-2`; `true` and `false`, which are 1 and 0 (also as the result of a `case`) |
| arithmetic | `+ - * / % ^`, on the integers as in SQL: `/` and `%` truncate toward zero (`-7 / 2` is `-3`, `-7 % 2` is `-1`, the remainder has the sign of the dividend) and dividing by 0 gives 0; `^` is the power (`2 ^ 3` is 8; a negative power is its integer part: 0, unless the base is 1 or -1). A result beyond ±10^15 is ±10^15 (with numbers only, `*` and `^` beyond it are an error). A condition is worth 1 if true and 0 if false: `(len > 3) * 5` |
| numeric functions | `abs(x)`, `sqrt(x)` (the integer part of the square root; 0 for a negative number). The larger of two numbers is `case when x > y then x else y end` (`max` and `min` are the functions of a pick, § 6.8) |
| comparisons | `= != < <= > >=` (the equality is written `=`: `==` is a syntax error) |
| membership | `in {a, b, c}`, `in {range(2, 5)}`, `not in {…}`, `in NAME` (a declared set), `in vowels` (a predefined set, § 4.3), `in NAME union {a, b}`, also nested: `in b union (c union {z})`, and any set, written as everywhere (§ 2.1): `in cross({A}, {h})`, `in (a uppercase)`; after a number the same sets, whose elements are numbers: `len in {1} union {3}` is `len in {1, 3}` |
| logic | `and`, `or`, `not` |
| choice | `case X when V then R … else R end`, `case when C then R … else R end` (the SQL forms) |
| brackets | `( )` |

**After a comparison** (`=`, `!=`, `<`…) a text is written in quotes and a bare word is a name: under `cross(first, second)` `first = "moon"` compares the column
with the text `moon`, `first = second` compares two columns, and `first = moon` is an error, «'moon' is not a value» (the text is written `"moon"`; the membership in a
set `moon` is `first in moon`). It is
one rule everywhere: the values of a column of a pool (`suit = "h"`, `case value when "A" then 11 …`, § 6.7) and the objects of a pool (`a = "As"`) are texts too, and a
number is written as it is (`value = 10`, `value = -1`, `year >= 1990`). Where a number goes, a text in quotes that writes an integer is that number (`len = "2"` is `len = 2`, as in PHP 8);
compared with a number, a text that is not one makes the comparison false (`len = "ab"`), as a column that is not a number; in a calculation it is an error. The text of the element itself is
compared with a list: `in {moon}`, `not in {moon}`. **In a list** an empty element is written `""`: `{a, ""}` has two elements, and
`{a, }` is a syntax error.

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
[word] where(-2 ^ 2 = 4 and 2 * 3 ^ 2 = 18 and 2 ^ 3 ^ 2 = 64) {x}
#> elements: x
```

`not` goes before a condition, never after an operator of a higher level (`a = not b` is an error); `&&`, `||` and `!` are not operators, and `!=` is «different from».
There is no `if … then`: **«if A then B»** is written `not A or B`, true when A is false and, when A is true, worth B; for a number that depends on a condition write
`case when`.

```sets
[word] where(not len > 3 or like "a%") {abcd, bcde, bc}
#> elements: abcd | bc
```

The numbers are integers, as in SQL: `(len - 4) / 2` is `-1` for a word of one character (`-3 / 2` truncated toward zero), and `abs(len - 4) = 1` holds for three or five:

```sets
[word] where(abs(len - 4) = 1 or (len - 4) / 2 = -1) {a, abc, abcde, abcdefg}
#> elements: a | abc | abcde
```

### 4.3 The text of a word

* **Numbers of the text**: `len` (characters: Unicode code points, so a multi-byte UTF-8 character counts as one), `bytes`, and `idx` (the place of the element in its list,
  from 1: only in a `where` written before the functions), compared with numbers or in calculations (`len * 2 > 5`).
* **`count(P)`** is the number of **pieces** of the text that satisfy the condition P, a number like `len`: `count(in {a, e, i, o, u}) >= 2`. A piece is the longest
  element of the sets that matches at that point (an element can have several characters: `count(in {b, be})` on `abe` is 1, the piece is `be`), otherwise one character
  (with `units`, § 3.9, the part between two separators); a character that is in no set is still a piece, so `count(not in {a, e})` counts all the others. P is a condition
  like the others (§ 4.2) on **one piece**, as on an object of a pick (§ 6.7): the piece is in a set with `in`, a list (`in {a, e}`, `in range(0, 9)`), a predefined set
  (below), the name of a **declared set** (`[vowel] {a, e, i, o, u, y}`, then `count(in vowel)`: its elements after its functions, as everywhere a name stands for a set; also
  a union, a copy, a cross, a pick or a `file`); its text has `len`, `bytes`, `like` and `matches`; `pos` is its place (from 1) and `n` the number of pieces; `true`, `case`,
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

  A predefined set is made only when a name cites it, and it never enters the candidates on its own (it is an ingredient, § 1.2: `count(in vowels)`, `cross(digits, digits)`
  is the hundred numbers from `00` to `99`, `pick 2 from vowels`, `change(1, symbols)`). A set of the file with the same name replaces it, wherever it is declared
  (`[vowels] {a, e, i, o, u, y}`); the names do not distinguish case, as every name (`VOWELS`). `uppercase` and `lowercase` are only functions: `in uppercase` is the error of
  a word of the header where a set goes. A combining accent (a decomposed `é` is `e` followed by U+0301) counts for `len` and is in no set. A byte that is not valid UTF-8
  counts as one character (for `len`, `like`, `matches` and the functions) and is in no set.
* **`like "PATTERN"`** is true if the **whole** text matches the pattern: `%` stands for any sequence of characters (also none), `_` for exactly one character, `\%` and `\_`
  for a real `%` and `_`; upper and lower case are different. So `like "c%"` is "starts with c", `like "%o"` "ends with o", `like "%a%"` "contains a", `like "_%b%"` "at
  least two characters and a b after the first", `like "a_c"` "exactly three characters, an a first and a c last".
* **`matches "REGEX"`** is true if the pattern appears in the text (anywhere; `^` and `$` for the start and the end). The pattern knows `.` `[a-z]` `[^0-9]` `\d` `\w` `\s`
  `|` `( )` `*` `+` `?` `{m,n}` and, at the start, `(?i)` to ignore case. It is written **raw**: a backslash inside the quotes is not an escape (`matches "\d{2}"`); a `"`
  inside the pattern is written `\"`, and the pattern ends where every text in quotes ends (a backslash takes the character after it, so `matches "\\"` is the pattern `\\`, a
  backslash). The engine is hand-made: always linear time, even with odd patterns; for this reason it has no back-references (`\1` … `\9`, «the same text the first group
  found»): they are an error that says so.
* **`in {home, sun}`**: the text is one of those (the elements of the list are written as in § 1.4; numbers too: `{2, 5, range(7, 9)}`); **`in NAME`**: one of the **variants**
  of the declared set NAME, also a `file` set (§ 3.5); `not in …`. Any set can follow, written as everywhere a set goes (§ 2.1), and it is as its name: `in (tried)`,
  `in tried union {x, y}`, `in tried uppercase`, `in cross({A, K}, {h})`; in a pick `count(in cross(…))` takes the concatenations, as `count(in NAME)` of a cross. **A set alone is never a
  condition**, anywhere: membership is always written with `in` (`where({a})`, `count({a})`, `count(vowels)` and `count(kings)` are errors that show the form with `in`).

A declared set cited by the conditions of another set is an ingredient (§ 1.2).

```sets
[a] where((len < 3 or len > 4) and count(in letters) = len) {diana, ab, a1b, sun}

#> elements: diana | ab
```

The predefined sets: `vowels` is `a e i o u`, so `Città` has one vowel (`à` and the capitals are not in it):

```sets
[w] {Città, ABE, aiuola, ÀÉ, xyz} where(count(in vowels) >= 1)

#> elements: Città | aiuola
```

With the extended set and the capitals (`vowelsExt uppercase`: the vowels with their capitals) the words with at least two vowels are four:

```sets
[w] {Città, ABE, aiuola, ÀÉ, xyz} where(count(in (vowelsExt uppercase)) >= 2)

#> elements: Città | ABE | aiuola | ÀÉ
```

A predefined set is also a piece: the numbers of two digits that begin with `0` or have two `7`.

```sets
[pin] cross(digits, digits) where(count(in {7}) = 2 or like "0%")

#> elements: 00 | 01 | 02 | 03 | 04 | 05 | 06 | 07 | 08 | 09 | 77
```

A regular expression: one or more letters among `a`, `b`, `c` and then one digit, nothing before and nothing after. `xb1` starts with an `x`, `a12` has two digits:

```sets
[word] where(matches "^[a-c]+[0-9]$") {ab1, abc, xb1, ccc9, a12}

#> elements: ab1 | ccc9
```

A set in parentheses after `in`: the cards that are an ace or a king of hearts or diamonds, without declaring the cross.

```sets
[card] {Ah, Kd, Qs, As} where in (cross({A, K}, {h, d}))

#> elements: Ah | Kd
```

### 4.4 Names in a condition: the columns and the pieces

In the lines under a `cross` (§ 5.2; also in the `where` written right after `cross(…)` in the header, before any function), the cross of the candidate too (§ 7.2), and in a
`cross` written in a pick (§ 6.6), the name of a component is its **part** of the string: its **column** under a cross, its **piece** of the candidate (written in any case:
`NAME` is the same column). A part

* is compared with a text in quotes, as it is written, or with another part: `name = "anna"`, `name != surname`, `name in {anna, clara}`, `name in NAME`, `name like "a%"`,
  `name matches "…"`, and their negations `name not in …`, `name not like "a%"`, `name not matches "…"` (as `not name like "a%"`); after `in` a name is still a set (`name in tried` compares the part with the variants of `tried`, which does not enter the candidates on its own);
* is compared with a number: `year >= 1990` (a part that is not an integer makes the comparison false);
* has a length, `len(name)` and `bytes(name)`, and `count(name, P)`, the number of its characters that satisfy P (the conditions of `count(…)`, § 4.3:
  `count(name, in vowels) >= 2`).

A condition about one part is checked as soon as that part is chosen (under a cross, on the elements of that component, before the concatenations are built: nothing useless is
generated and the estimate of the count is exact); one about several parts (`name != surname`, `len(name) + len(year) > 6`) as soon as they are all chosen. One condition
can mix a part with the whole string (`len`, `count(…)`, a `like` without a name): `year > 1990 or len > 10` is checked on the whole string, the concatenation or the
finished candidate; with functions in the header of a cross, which change the string, it is an error that says so (write them as separate conditions, on separate lines or
joined by `and` at the top). Your names win over the words of the language: a component may be called `len`, and then the bare word `len` is that column.

---

## 5. Composite sets: `cross`, `permute`, `sep`

With `cross(…)` the concatenation of other sets becomes **a set of its own**, whose elements are the concatenated strings: the functions written after it are applied **to the
whole string** (separators and tail included), not to the single pieces. A `cross` (or a `permute`) that no other set uses **is the candidate** (§ 7): the same lines, its
components are the pieces of the candidates, and it is never built as a set.

### 5.1 `cross(…)`: product in the written order

`cross(a, b, c)` takes one element from each argument, in the written order. The arguments are **sets**: a name, a list in braces (`{"-"}` is a fixed text) or a set in
parentheses (§ 2.1). Every component is **mandatory** unless it has `?`:

| argument | meaning |
|---|---|
| `name` | an element of that set |
| `name?` | optional (present or not); when every component is missing the concatenation is the empty text (with the tail, if any), as in the candidate (§ 1.3): `where n >= 1` leaves it out |
| `name, name` | a component repeated is written several times: `name, name, name` is three elements in a row; `name, name?, name?` is from one to three |
| `{"a", "b"}` | a set written right there (also with `?`) |
| `floating(name)` | a component that can stand in **any position** among the others, which stay in the written order (§ 5.3) |

```sets
[name] {diana, paul}

[year] {1990}

[account] cross(name, {-}, year?)

#> elements: diana- | diana-1990 | paul- | paul-1990
```

All the strings of three letters, 26 × 26 × 26 = 17 576 (`az` is an ingredient, so its letters do not come out on their own):

```sets
[az] {range(a, z)}

[three_letters] cross(az, az, az)

#> count: 17576
#> contains: abc
#> contains: zzz
#> not contains: ab
#> not contains: abcd
```

There is no notation for a repetition: the component is written as many times as it is wanted, and an optional one gives strings of different lengths in one go. All the
strings of 3 or 4 binary digits:

```sets
[bit] {0, 1}

[code] cross(bit, bit, bit, bit?)

#> elements: 000 | 0000 | 0001 | 001 | 0010 | 0011 | 010 | 0100 | 0101 | 011 | 0110 | 0111 | 100 | 1000
#>+ 1001 | 101 | 1010 | 1011 | 110 | 1100 | 1101 | 111 | 1110 | 1111
```

### 5.2 The lines under a composite: `sep`, `tail`, `directions`, `where`

Under the header of a `cross(…)` or `permute(…)` go these lines, read as every clause line (§ 1.3); a `where` line holds **after the functions** of the header, as under a set,
and a `where(…)` written in the header where it is written: right after the cross, on the concatenations. The `sep` lines go under a pick too (§ 6.4), and all of them under
the cross of the candidate (§ 7.1), in the same way.

| line | meaning |
|---|---|
| `sep SET` | the separators between the components, a set as everywhere: `sep {-}`, or `sep {"", "-", "/"}` (each one is tried, **the same at all the joints**; `""` is the joint without separator). Several `sep` lines add up. Without a `sep` line the components are glued; `sep {}`, the empty set as everywhere (also a set with no elements, `sep s` with `[s] {}`), gives no separator: when all the `sep` lines give none, only the concatenations of one component remain (with a warning) |
| `sep SET at CONDITION` | another separator **instead of** the one of `sep` at the joints where the condition holds: `pos` = how many components come before the joint, `n` = how many components in all (`n - pos` after it): `sep {/} at pos in {2, 4}`, `sep {/} at pos % 2 = 0` (every two components), `sep {/} at n = 6 and pos = 3` (only with six). All the `sep … at` lines give the same separators, in the same order: each line is an **alternative layout** of the cuts, tried for every concatenation where it cuts somewhere (one that cuts nowhere is no layout; where none cuts, the joints take the separator of `sep`), and a list tries each of its separators. It reaches the first 63 joints (a condition that holds at a later one is an error) |
| `tail SET` | a text after the last component, without a separator: `tail {!}`, or `tail {"", "!"}` (each one is tried; `""` is no tail). Several `tail` lines add up. Without a `tail` line there is no tail; `tail {}`, the empty set (also `tail s` with `[s] {}`), adds no tail: when all the `tail` lines give none, nothing is left (with a warning) |
| `directions both` | the components that are not floating also in the reverse order (`cross(a, b)`: `ab` and `ba`); without the line only the written order is tried, and `directions` takes no other word |
| `where CONDITION` | keeps only the strings that satisfy the condition (§ 4), after the functions of the header; several `where` lines must all hold. It is used while the strings are generated (§ 3.5). `n` is the number of components present in the concatenation, as in `sep … at`: `where n = 2` (a condition on `n` names nothing else; it leaves out what cannot have that many pieces before it is composed) |

Two of three optional letters, in every order: `n` counts the components present.

```sets
[a] {a}
[b] {b}
[c] {c}

[p] permute(a?, b?, c?)
  where n = 2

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

Two `sep … at` lines are two layouts, each with the separators of its list; a line that holds at no joint of a concatenation is no layout for it:

```sets
[a] {x}

[w] cross(a, a, a?, a)
  sep {-}
  sep {"/", "+"} at pos = 1
  sep {"/", "+"} at n = 4 and pos = 3

#> elements: x/x-x | x+x-x | x/x-x-x | x+x-x-x | x-x-x/x | x-x-x+x
```

**The separators are a set.** After `sep` comes a set, written as everywhere a set goes (§ 2.1): the name of a set (`sep s`, in any case;
`sep [my seps]`) means the **elements of that set**, after its functions, as if they were written in braces, and so does any other set: a list, read as every list (§ 1.4),
`range(1, 3)` (it tries `1`, `2` and `3`), a union or a set with its functions (`sep s union {"."}`). The set is an ingredient (§ 1.2). A bare word is always a name (`sep x`
with no set `x` is an error), and **a text is written in a list**: `sep {-}`, `sep {" "}` for a space; a text in quotes alone is no set (`sep "-"` is a syntax
error). The set is a **list of values**, as the pool of a pick and the set of `change(K, NAME)`: any set in memory, also a `cross` or a `permute` (its strings) and a `file(…)`
set (read into memory, § 2.4); a `text(…)` set, a set generated on the fly or a pick (made after the file is read) is an error, with the same message in the three places, and so is a set optional
(`?`) or switched off (`!`), as for every ingredient. The same holds under a pick (§ 6.4), for `tail` and under the cross of the candidate (§ 7.1).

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

A tail and the two directions of a cross that is a piece of the candidate: the tail goes after the last component of the cross, `directions both` reverses its components,
and the candidate adds `.com`:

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
into `0`, a separator too (`a b0p`). With `cross(az, az, az)` and the line `sep {"", " ", /}` the separator would instead be the same at both joints.

```sets
[az] {range(a, z)}

[s] {" ", /}         # a space (in quotes, otherwise the spaces at the ends of the line do not count) and a slash

[three] cross(az, s?, az, s?, az) change(1, {0})

#> count: 281892
#> contains: a b0p
#> contains: a b/p
#> contains: a0c
#> contains: abc
#> not contains: a b00
```

**Columns.** In the `where` lines under a cross the name of a component is its **column** (§ 4.4). The whole string is `len`, `bytes`, `count(P)`, as everywhere:
under `[c] cross(name, year)` the name `c` is not a column (`len(c)` is an error), and a component called `len` makes `len` the column. An optional component (`y?`) is a column too, and its text is `""` when it is absent (`cross(a, y?)` with `where y = ""` keeps the
concatenations without `y`), and so is a `floating` one; a component written twice or repeated (`cross(y, y)`) has no column, and naming it is an error that says why.
The words `sep` and `tail` are the separator and the tail of the concatenation, as in the candidate (§ 7.2). The column is the element the component gave, before the
functions of the header, so the `where` lines name it after them too, and so does a `where(…)` anywhere in the header: right after the cross, or after a function as the
`where` line written there (`cross(a, b) uppercase where(b = "1")` is `cross(a, b) uppercase` with the line `where b = "1"`, as under a set). A condition that names a
column and the whole text (`where b > 1 or len > 4`) is checked on the concatenation, after the functions of the header if it has them, as in the candidate (§ 7.2);
in a `where(…)` after a function it is an error: split it with `and`, or write it as a line.

A cross is **the same set wherever it is**: the candidate, or a set that another set uses, they are composed by the same engine, with the same rules for every line and every
column. Only the order of the elements can tell them apart, and two equal strings, which a set keeps once (§ 2.1).

```sets
[name] {anna, bob, clara}

[year] {1985, 1990, 2001, x99}

[c] cross(name, {"-"}, year)
  where year >= 1990 and name != "bob" and len <= 10

#> elements: anna-1990 | anna-2001 | clara-1990 | clara-2001
```

All the lines together: a word, a number from 1 to 12 and a letter, written `word.N-x` or `wordN-x` (`sep {"", "."}` at every joint, `-` at the last one, `pos = n - 1`), at
least 8 characters, and never `star` followed by an even number (a `where` with a regular expression on the whole string):

```sets
[word] {star, moon}

[num] range(1, 12)

[letter] {a, b}

[code] cross(word, num, letter)
  sep {"", "."}
  sep {-} at pos = n - 1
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

### 5.3 `floating(…)`, `permute(…)`; without repeating, a pick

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

A `cross` (and a `permute`) **repeats** its sets: `cross(word, {" "}, word)` also gives `rose rose`. Two **different** elements of the same set, in every order,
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

The functions written after `cross(…)` / `permute(…)` work on the whole concatenations, in the written order: `capitalize` makes the first letter of the **string** uppercase
(`Diana-1990`), not that of every piece. The components are ingredients (§ 1.2): their functions are applied first, to their elements.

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
fit (or are more than about 2·10⁹) it **generates them on the fly**, one element at a time, as for a `file` set: the functions of the header are applied element by element, the
summary says `generated on the fly` and `--count` becomes an estimate (the same string can come out of two templates, and a `where` line is measured on a sample of the
elements). This holds only for a composite in its place among the pieces (neither `floating(…)`, nor a part of a union, nor an ingredient of another set); in the other cases the program
stops and says why. If the different **shapes** (orders × repetitions × separators, for instance `permute(a, a, a, a, a, a, a, a, a, a, a, a)` = 12! orders) are more than
2·10⁷, the program stops at once, before enumerating them: even on the fly they are all enumerated once, for the signature of the content.

---

## 6. Picks: `pick N from POOL`

A **pick** is a source of elements: a number of **objects** is picked from a **pool** (an ordinary set: a deck of cards, but also words, syllables, numbers, symbols) and
glued together with **separators**; the resulting string is an element. The **allowed** picks are described with **conditions**, and the program **does not even generate**
the picks they exclude. It reads like a query: `[hand] pick 10 from deck` followed by the lines `where …` and `sep …`. The set of the picks is a set like the
others: it has the functions of its header, it combines with the other sets, it has separators, tails, units of work…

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
  where sum(case value when "J" then 10 when "Q" then 10 when "K" then 10 when "A" then 11 else 0 end) <= 30

#> contains: As2s2hJs
```

### 6.2 The parts of a pick

```
[NAME] pick SIZE from POOL [with replacement]
  where CONDITION                          zero or more lines: all must hold
  sep SET                                  the separators between the objects
  sep SET at CONDITION                     another separator at the points where the condition holds
```

`SIZE` is a number (`10`), `range(3, 5)` or a list (`{4, 6}`, `{2, range(5, 9, 2)}`: read as every list, § 1.4). Without `with replacement` an object comes out at most as
many times as it is in the pool; with it the object goes back every time. The functions of the header go after the pick: `[hand] ? pick 4 from deck uppercase`. The lines under
the header are clause lines (§ 1.3).

`from` takes **one** set, the first one it sees: `pick 2 from a union b` (and `pick range(1, 2) from a union b`) is `(pick 2 from a) union b`, the union of the picks and
the elements of `b`; a pick from the union is written `pick 2 from (a union b)`. After `from` you can write a set in parentheses, a `cross(…)`, a `range(…)` or a list directly:
`pick 3 from cross(value, suit)`, `pick 2 from {a, b, a}` (a list keeps what is written: two copies of `a`).

```sets
[u] pick 2 from {a, b, a}

#> elements: aa | ab | ba
```

### 6.3 The pool is a set

**The elements of the pool are the objects**, and **their order is the order of the pool** (what `ascending(idx)` follows, § 6.5): a list in braces, one object per line, a copy, a
union, a `cross`. An object written **twice is two copies** (the urn above). The pool is an ingredient (§ 1.2): to have the same list also as a set, write a copy,
`[copy] deck`.

The functions and the `where` of the header of the pool make the objects: with `[deck] {Kh, Qs} uppercase` the pool has four objects, `Kh`, `Qs`, `KH`, `QS`, and `KH` is
another object than `Kh` (both can come out in the same pick: to forbid it write a condition, or put the function on the pick, `pick 2 from deck uppercase`, so it acts on the
strings it produces); `where(like "K%")` keeps only the objects that start with `K`. The parts of a union can have their own functions (`(words capitalize) union numbers`); an
object in two parts is two copies (`urn union urn` is two urns; `distinct(urn union urn)` one).

The pool cannot be optional (`?`) or switched off (`!`) (as every ingredient), a `text(…)` or another pick (a list of values is in memory, and a `file(…)` set is
read into memory, § 2.4: the same check and the same message as for `sep NAME` and `change(K, NAME)`, § 5.2).

### 6.4 `sep`: the separators

`sep` and `sep … at` are the lines of a composite (§ 5.2), with the **objects** in the place of the components: `sep {" "}` puts a space between the objects, `sep {"", "-"}`
tries both, and at a joint `pos` is how many objects come before it and `n` how many in all (with `pick {4, 6}` `n` is 4 or 6, § 6.7): `sep {" / "} at pos in {3, 7}` cuts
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
segment** only. With a `cross` written in the pick the keys can be its columns: `where ascending(suit)`, `where ascending(value, suit)` (several keys: lexicographic order).
It is a condition like the others (§ 6.7): `strict`, `where P`, inside `not` and `or`. The place of an object is its place among the strings of the pool, in the order
in which its functions give them (§ 3.1: first every element, then the variants of each function), so a variant comes after all the elements:

```sets
[pool] {ab, c} uppercase
[hand] pick 2 from pool
  where ascending(idx, strict)
  sep {-}

#> elements: ab-c | ab-AB | ab-C | c-AB | c-C | AB-C
```

A hand of 5 cards out of the 16 aces, kings, queens and jacks: the queen of diamonds, at least 2 kings, a jack and a spade; a slash after the 2nd card, and the order of the
deck inside each group but not between them: `K♥ K♦ / K♠ Q♦ J♠` is there, `K♦ K♥ / …` is not (`K♦` before `K♥` inside a group), nor `… / Q♦ J♠ K♠`.

```sets
[deck] {A♥, A♦, A♣, A♠, K♥, K♦, K♣, K♠, Q♥, Q♦, Q♣, Q♠, J♥, J♦, J♣, J♠}

[hand] pick 5 from deck
  where count(in {Q♦}) = 1
  where count(like "K%") >= 2
  where count(like "J%") >= 1
  where count(like "%♠") >= 1
  sep {" "}
  sep {" / "} at pos in {2}
  where ascending(idx, segment)

#> count: 1630
#> contains: A♠ J♠ / K♣ K♠ Q♦
#> contains: K♥ K♦ / K♠ Q♦ J♠
#> not contains: K♦ K♥ / K♠ Q♦ J♠
#> not contains: K♥ K♦ / K♠ Q♥ J♠
#> not contains: K♥ K♦ / Q♦ J♠ K♠
```

### 6.6 Columns: a `cross` written in the pick

Once built, `[deck] cross(value, suit)` is a set of 52 strings, **one column** named `deck`, and a set that uses it sees only that column (like a SQL subquery that returns one
column): `pick 2 from deck` picks among its 52 strings, as from any list, also when `deck` has `sep` lines or is a `permute`, and so does `pick 2 from (deck union {J})`. The columns `value` and `suit` exist **where the `cross` is written**: in its own `where`, and in a pick that writes it after `from`. There every object knows its
`value` and its `suit` (the first set varies slowest, so the deck is in the order of `value`):

```sets
[value] {A, K, Q}
[suit]  {♥, ♦, ♣}

[hand] pick 4 from cross(value, suit)          # 9 cards: A♥ A♦ A♣ K♥ ... Q♣
  where count(*) in {0, 2, 4} per value
  sep {" "}
  sep {" / "} at pos % 2 = 0
  where ascending(idx)

#> count: 27
#> contains: A♥ A♦ / K♦ K♣
#> not contains: A♥ K♦ / A♦ K♣
#> not contains: K♦ K♣ / A♥ A♦
```

`count(*) in {0, 2, 4} per value` repeats the condition for every value (§ 6.7): each of `A`, `K`, `Q` is in the hand 0, 2 or 4 times, so with 4 cards out of 3 suits the hand
is two pairs of different values: 3 choices of the two values × 3 × 3 choices of the suits = 27. `sep {" / "} at pos % 2 = 0` puts a slash after every two cards and
`where ascending(idx)` keeps the order of the deck. With `pick 6 from deck` (the named `[deck] cross(value, suit)`) the conditions see only the string: `count(like "K%") >= 3`.

The components are plain sets, **unions** (`[u] x union y`, then `cross(u, x)`) or **sets in parentheses** (`cross((x where not in {a}), y)`, as outside a pick), each written
once; a fixed text in the cross (`cross(value, {-}, suit)`) is part of the object. The values of a column are the elements of its set after its functions and its `where`, so it
has to be a finite list in memory (a `file(…)` set is read into memory; not a `text(…)`, a pick, a `cross` or a `permute`). The column is named after the set, the union (`u`) or the **only declared
set** cited inside the parentheses (`(x where not in {a})`, `(x uppercase)` and `(x union {c})` are the column `x`); a column has the name of its set, written as every name (§ 1.4): `[v a]` is
the column cited `count([v a] = "a")`, `pick 2 from cross([v a], suit)`. Two columns
cannot have the same name (`cross((x uppercase), x)` is an error); a set in parentheses that cites no declared set, or several, is a column **without a name**: it makes objects
like the others, but no condition can name it (declare the set with a name and write that name in the cross).

```sets
[x] {a, b, c}
[y] {p, q}
[u] x union y

[k] pick 2 from cross((x where not in {a}), u)
  where count(x = "b") >= 1 and count(u = "q") >= 1
  sep {-}

#> order: any
#> count: 26
#> contains: bq-cp
#> not contains: cp-cq
```

To leave some objects out, write a `where` right after the `cross` (in the pick, in parentheses), with the columns or with the whole object; the order stays that of the cross:

```
[hand] pick 6 from (cross(value, suit) where value != "K" and not in {Q♦})   # 47 objects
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

A `where` line is a condition (§ 4.2) on the **whole pick**; all the lines must hold (they are joined with `and`). There are **two levels**, and the program gives a clear error
when you mix them up:

* the **pick level**, the `where` line itself: all the objects together, through the **functions** of § 6.8 (`count(P) >= 1`, `sum(E) <= 40`, `count(distinct A) = 1`,
  `groups(A, 2) = 1`, `ascending(idx)`, `pattern(…)`) and the numbers `n` (the objects of the pick) and `nseg` (its segments). A line that uses none of them talks about the
  **whole string** produced by the pick: `where len <= 12`, `where like "A%"`. The two kinds can share a line when they are joined by `and` at the top:
  `where like "A%" and count(value in {K}) = 1` (inside an `or` or a `not` they cannot be mixed: the program says so);
* the **object level**, inside the brackets of the functions: `P` is a condition on **one** object, `E` a number computed from one object. They can use
  * **the object itself**, with `in`: the object is one of a list, compared with the **whole object** (`count(in {Q♦}) = 1` "the queen of diamonds is there",
    `count(in {K♥, K♦, K♣, K♠}) >= 3` "at least three kings", `first(in {K♥, K♦})`, `sum(E, in {As})`), or one of a declared set (`count(in kings) >= 3` after
    `[kings] {K♥, K♦, K♣, K♠}`, also `count(in (kings union {A♠}))`: the set stands for its elements **after its functions**, as everywhere, also a union, a copy or a
    cross, and each of them must be an object of the pool; a pick cannot be named here, also inside another set, because the picks are made after their conditions: the
    program says so); a set alone is not a condition (`count({Q♦})` is a syntax error and `count(kings)` gives «'kings' is not a value»: the membership is written with `in`);
  * the **columns** of a `cross` written in the pick (§ 6.6): `value in {J, Q, K}`, `value in faces` (a declared set of values), `value = "K"`, `suit != "♠"`: a value is a
    text, written in quotes after a comparison and as it is in a list (§ 4.2); a bare word there is a name, and `value = K` is an error, «'K' is not a value» (the text
    is `"K"`). A value
    that is a number can be written as a number (`value = 10`, `value = -1` with the minus attached). A column compared with a value uses the order of its set: `value >= 10` is "10 or a later value", and so
    is `value >= "J"`;
  * the **text** of the object: `like "K%"`, `like "%♠"`, `matches "regex"`, `len > 2`, `bytes`, `count(in digits) > 0`, `count(in vowels)`;
  * the **position**: `pos` (1 = the first object; the last one is `pos = n`, from the end `n - pos + 1`), `n`, and with segments `seg` (the segment of the object, from 1),
    `spos` (its place in the segment), `sn` (the objects of its segment) and `nseg`; `idx` is the place of the object in the pool (1, 2, …);
  * **`case`**, to give each object a number, `sum(case value when "A" then 11 when "K" then 4 when "Q" then 3 when "J" then 2 else 0 end) <= 40` (the points of the cards), or a
    label: `count(distinct case suit when "♥" then red when "♦" then red else black end) = 1` (all the cards of one colour); also `case when CONDITION then … end`. A label can be
    compared: `count(case suit when "♥" then red when "♦" then red else black end = red) = 2` (two red cards), `… end in {red, black}`, `… end != black`; a label that no `then`
    or `else` of that `case` gives is an error. A label is a name, not a number (`red` and `RED` are the same label): it cannot be summed or used in a calculation, nor
    compared with a number. `true` and `false` are not labels but the numbers 1 and 0: `sum(case when value = "A" then true else false end) = 1` (exactly one ace).

In a pick `count(…)` always counts **objects**: with the pool `{H, S, Hx}`, `pick 2` and `count(in {H, S}) = 2` give `HS` and `SH`, not `HxS`. For the characters of the string
produced use a condition on the whole string, `where matches "H.*S"`.

**`n` is a word of the language, not a number you write**: it is the number of objects of the pick **that is being built**. With `pick 7 from …` it is always 7; with
`pick {4, 6} from …` it is 4 while a hand of 4 objects is built and 6 while a hand of 6 is built, so `count(pos = n and P) >= 1` is "the **last** object satisfies P" for both
sizes and `where (n = 4 and …) or (n != 4 and …)` gives the two sizes different rules. (Under a cross `n` is the number of components, § 5.2; in the classes the number of
pieces of the word, § 3.7.) Here the last object must be `A`: for the pairs `n` is 2, for the triples 3.

```sets
[l] {A, B, C}

[w] pick {2, 3} from l
  sep {" "}
  where count(pos = n and in {A}) >= 1

#> elements: B A | C A | B C A | C B A
```

**`COND per COLUMN`** repeats the condition for **every value** of a column (the `GROUP BY … HAVING` of SQL): `where count(*) in {0, 2, 4} per value` is
`count(value = "A") in {0, 2, 4} and count(value = "K") in {0, 2, 4} and …` for all the values of the set of the column, **also those that are not in the pick** (for them `count(*)` is 0: that is why the
list has the 0). In `COND`, `count(*)` is the number of objects with the value V, `count(P)` becomes `count(value = V and P)` and `sum(E)` or `sum(E, P)` count only the objects
with the value V; the other functions cannot be repeated this way, and `count(*)` (the objects, without a condition) exists only here.

### 6.8 The functions on the pick

In the table `P` is a condition on one object, `E` a number computed from one object (a `case`, `idx`, `len`, a calculation), `A` a **column** of the `cross` written in the pick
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

The explanations use one **example hand**, seven cards in this order: `K♥ K♦ K♣ K♠ 5♥ 5♦ 7♣` (`n` is 7; `value` is `K` four times, `5` twice, `7` once). Its numbers are
checked by the block at the end of this section; the small blocks show each function at work on a small deck.

**`count(P)`**: in the hand `count(value = "K")` = 4, `count(suit = "♥")` = 2 (`K♥`, `5♥`), `count(value = 5 and suit = "♦")` = 1, `count(suit = "♠" and value != "K")` = 0. The
usual forms: `count(P) >= 1` "there is at least one", `count(P) = 0` "there is none", `count(not P) = 0` "they all satisfy P".

**`count(distinct X[, P])`**: in the hand `count(distinct value)` = 3, `count(distinct suit)` = 4, `count(distinct value, suit = "♥")` = 2 (`K♥` and `5♥`).
`count(distinct suit) = 1` is a flush. X cannot depend on the position (`pos`, `seg`…) nor on `n`. Of the 6 cards `A K Q` of hearts and diamonds, the hands of three cards of
one suit:

```sets
[value] {A, K, Q}
[suit] {h, d}

[w] pick 3 from cross(value, suit)
  where count(distinct suit) = 1
  where ascending(idx)

#> elements: AhKhQh | AdKdQd
```

**`sum(E[, P])`, `max(E[, P])`, `min(E[, P])`**: E is computed for every object (that satisfies P); they give 0 if no object satisfies P. With the points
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
are. With `[value] {A, K, Q, J}` the runs of 3 are `A K Q` and `K Q J`; with `circular` the list goes round after its last value, so `Q J A` and `J A K` are runs too. A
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
`count(pos = n and P) >= 1`; `adjacent(P, Q)` is `count(a, b, pos(b) = pos(a) + 1 and P said of a and Q said of b) >= 1` (with columns:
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
  `PROPERTY(NAME)` with the name of the pair is always the property, also when the column is called like a function (`count`, `sum`, `abs`, `len`…): with a column `count`,
  `count(a)` is its value (the function `count` needs a condition, `count(P)`); `len(a)` is the length of the text when no column is called `len`.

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

A short hand, `K♥ 5♦ K♣` (n = 3), with its pairs written out:

| the pair `a`, `b` | side by side? | `value(a) = value(b)` | `suit(a) = suit(b)` |
|---|---|---|---|---|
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
  where n = 7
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
  where pattern((value in {range(2, 5)}){2} . (value >= 10){1,2})
```

### 6.9 Examples

All tested. The pool is the deck of § 6.1 written in the pick (`[value] {range(2, 10), J, Q, K, A}`, `[suit] {c, d, h, s}`, `pick N from cross(value, suit)`); a block whose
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
  where not (n >= 4) or count(value = "A") >= 1         # with at least 4 objects there is an ace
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
  where count(a, b, pos(b) = pos(a) + 1 and value(b) != value(a) + 1) = 0 # consecutive values, in order (every card has the value after the previous one in the set)
  where count((pos = 1 or pos = 3 or pos = 5) and suit in {c, s}) = 0  # positions 1, 3 and 5 red
```

**Segments**

```where
[hand] pick 6 from cross(value, suit)
  sep {"|"} at n = 6 and pos in {2, 4}
  where ascending(value, segment)                        # ascending inside every segment
  where descending(value, where seg = 2)                # only segment 2 descending
  where count(spos = 1 and value not in {J, Q, K}) = 0 # the first object of every segment is a face card
```

```where
[hand] pick {4, 6} from cross(value, suit)
  sep {"|"} at n = 4 and pos = 2
  sep {"|"} at n = 6 and pos = 3
  where (n = 4 and count(value in {J, Q, K}) >= 1) or (n != 4 and count(value in {J, Q, K}) >= 2)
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
  where count(a, b, pos(a) + pos(b) = n + 1 and a != b) = 0            # palindrome: the 1st and the last, the 2nd and the last but one... are the same card
  where count(a, b, a = b) = 0                         # no repetition (as without 'with replacement')
  where count(in {As}) <= 2                              # the ace at most twice
```

**Words instead of cards**: the ordered pairs of two different colours, glued or with a hyphen; `capitalize`, a function of the set, works on the strings of the pick
(`Blue-red`) as on any other element.

```sets
[colors] {red, green, blue}

[pair] pick 2 from colors capitalize
  sep {"", "-"}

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

Several picks add up with `union`: `[x] two union three` (with `[two] pick 2 from p` and `[three] pick 3 from p`, each with its lines): the engine reads them as one source,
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

**Limits.** Up to 65536 objects per pool and 127 picked objects; no limit on the length of a line or of a candidate. A name can have at most 1023 characters and a value of a
column written in quotes in a condition 511 (beyond that a clear error, never a silent cut); the other texts in quotes of a condition (`like`, `matches`, `in {…}`) have no limit.
Objects with characters other than letters, digits and `_` are written in quotes (`in {"ok go"}`, `in {"a-b", "ok!"}`) or collected in a declared set
(`[odd] {"ok go", "a-b"}`, then `count(in odd)`). A pick without replacement of more objects than the pool has is a clear error.

### 6.11 Frequent errors

The messages start with `sets: line N:` (and the column, when they have a place) and then the text.

* `the component '…' is a cross or a permute` → a component of the cross of a pick is a list of values: a list, a union or a set in parentheses made of those, with their
  functions (its values are its elements after them); a `cross` or a `permute` cannot, and a `file`, a `text` or a pick give the message of every list of values (§ 6.6).
* `two components of the cross have the name 'x'` → every column has its own name, the declared set inside the parentheses; declare one of the sets with another name (a
  column written in parentheses without a name cannot be named in a condition: declare the set with a name).
* `'value' is a column of the pick: a condition without count(), sum()... is about the whole string` → `where value = "K"` alone makes no sense for a pick: write
  `where count(value = "K") >= 1`.
* `'where' needs a condition (true or false)` → `where count(value = "K")` is a number: add a comparison, `count(value = "K") >= 1`.
* `'K' is not a value` → after a comparison a bare word is a name: a value of a column and an object are texts, `count(value = "K")`,
  `a = "As"` (in a list they stay as they are: `value in {J, Q, K}`).
* `'1' is not a value of value` → a column is compared with its values (`value >= 10`); for numbers use `case`.
* `'pick' expects the number of objects and the pool: pick 10 from POOL` → the header of a pick is `pick N from POOL`.
* `'like' talks about the whole string and count, sum... about the items of the pick` → the two kinds of condition can share a line only joined by `and` at the top.
* `#` in a list (`{!, @, #}`) → a bare `#` starts a comment: write it as `"#"`.
* `'range': the end is before the start` → write the bounds in order: `range(2, 3)` (the same message for numbers and characters, in a header, in a list, among the pieces and
  in the size of a pick).

---

## 7. The candidate: the cross that nothing uses

The candidates are made of the sets that **nothing uses** (no line of the file names them: not a component, a pool, a condition, `sep NAME`, `change(K, NAME)`…). One such
set: its elements are the candidates. Several: a candidate takes one element of each (or none, for a `?` set), glued in the order of the file, with nothing between them:

```sets
[name] {diana, paul}

[year] {1990, 2000}
#> elements: diana1990 | diana2000 | paul1990 | paul2000
```

To say more, write the candidate as a **`cross` (or a `permute`) that nothing uses** (§ 5): its components are the pieces of the candidates, in its order (`year?` optional,
`floating(symbol)` in every position, `permute(…)` in every order, a list in braces a fixed text), and the lines under it say how they are joined. It is the same set as
everywhere, read in the same way, but it is never built: the module composes its candidates one by one, also when they are billions. Its name is free (`[candidate]` in this
guide); in its own lines `len` is the length of the whole candidate, as everywhere.

**The order** of the candidates is not part of the language: `--list` prints them in the order of a walk with one thread, which varies the last set first, like an odometer
(`diana1990 | diana2000 | paul1990 …` above; a piece read as a stream is the outer loop wherever it is, § 2.4). **The duplicates** stay: a candidate keeps every way of making
it, so a text that two of them give is tried twice (`[s1] {ab}`, `[s2] {ab, Oste}`, `cross(floating(s1), floating(s2)?)` with `sep {"", "-"}` gives `abab` and `ab-ab` twice),
while a cross that another set uses has each text once. A set written in it more than once floating, or optional more than once, would give **every** candidate more times: such
a cross stays a set, built as one piece.

### 7.1 Assembly: separators, tails, directions, functions

The lines under the cross of the candidate are those of every cross (§ 5.2), with the pieces in the place of the components: `sep` between the pieces (`pos` counts the
pieces before the joint, `n` the pieces present; a single piece has no separator), `tail` after the last one, `directions both`. The functions written after the cross and
then its `where` lines (§ 7.2) come after all of them; nothing else is added (below: the spaces).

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
  sep {/} at pos = n - 1
  tail {"", "!"}
#> elements: 01/1990 | 01/1990! | 01-03/1990 | 01-03/1990!
```

**`directions both`** tries the order of the file and the reverse one (without the line, only the order of the file). With `both` a candidate of two or more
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
set: `uppercase` adds its result, `uppercase only` puts it in the place of the candidate, a function of several strings (`leet`, `remove(1)`) adds them all; each variant of a
candidate is tried once. The `where` lines and the length window (§ 7.2) see the variants; a `where(…)` written right after the cross holds there, before the functions (§ 5.2).

```sets
[name] {diana}
[year] {1990}

[candidate] cross(name, year?) capitalize
  sep {"", "-"}
#> elements: diana | Diana | diana1990 | Diana1990 | diana-1990 | Diana-1990
```

```sets
[name] {diana}
[year] {1990}

[candidate] cross(name, year?) uppercase only
  where like "%9%"
#> elements: DIANA1990
```

They work on the whole string. To change **every piece by itself** there are two ways. A function on each set changes its pieces one by one, so the candidates also mix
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

The lines `where CONDITION` under the cross of the candidate are about the **whole candidate**, after the separators, the tail, the reverse order and the functions; all of
them must hold. The candidates that fail are left out: they are not tried and `--count` does not count them (a run reports them apart, as left out by the conditions, so its
numbers still add up to what the sets compose). `len` counts **characters** here too.

* **The length.** The bounds on `len` (`where len >= 8 and len <= 20`) are the fast check: a comparison between integers, which a program that composes the candidates on a GPU
  applies there too (with text that is only ASCII a character is a byte; with other text the module counts the characters of each candidate).
* **Any other condition** (`count(in digits) >= 2`, `like "%2024"`, `not in tried`) is checked on every candidate by the module, on the CPU: with such a condition the candidates
  cannot be composed on a GPU (the plan of the device says so). A set named in a condition (`tried` above, also in `name in tried` or `count(in tried)`) is a list to compare
  with: it does not enter the candidates on its own.
* **While composing.** As in a `cross` followed by `where` (the end of § 3.5), the certain bounds of the conditions are checked on every prefix of the candidate being
  composed: a prefix that no candidate can make pass is not completed, and its candidates are counted as left out. The result is the same, only cheaper. The start of a `like` is not used with floating components (they can come first) nor with `sep … at` lines;
  with functions of the candidate nothing is cut.
* **The pieces.** The name of a component is its **piece**: the element that the set gave to the candidate (after its functions, before the functions
  of the candidate), without the separators, read as § 4.4 says. As in every cross, the columns are the components: any other name after a comparison is an error
  (`'moon' is not a value`). A
  condition on pieces is checked as soon as all the pieces it names are chosen, while the candidate is being composed: a choice that cannot pass is not completed. A candidate
  that you give by hand (`--candidate`) was not composed from the sets: the conditions on pieces do not apply to it.
* **The number of pieces.** `n` is the number of pieces present in the candidate, as in `sep … at` (§ 7.1): `where n = 2` keeps the candidates of two pieces. A condition
  on `n` names nothing else; a prefix that can no longer have that many pieces is not completed (its candidates are left out), and the candidates are composed on the CPU.
* **The separator and the tail.** The words `sep` and `tail` are the separator and the tail of the candidate, texts like a piece, however its `sep` and `tail` lines are
  written: `where tail = "" or sep = "-"` keeps the tail `!` only with the separator `-`. With `sep … at` (§ 7.1) `sep` is the separator of the `sep` lines, not the one of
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
  where n = 2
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
  set generated on the fly are the piece of that set;
* only the components are pieces: an ingredient, a set switched off (`!`) or any other set is not, and naming one as a piece is an error. A declared set read after `in`
  (`name in SET`, `count(name, in SET)`) is read as a set, not as a piece, and does not enter the candidates on its own.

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
  where a != b and len(b) = 1

  directions both
#> elements: xz | yx | yz | xy | zx | zy
```

A condition can talk about pieces and about the whole string at the same time (`name = "anna" or len > 5`): it is checked when the candidate is finished, as one on the
separator or the tail; each line, or each part of a line joined with `and` at the top, is checked as early as what it names allows:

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
string, `uppercase` `lowercase` `capitalize` `swapcase` `reverse` `deaccent` `trim` `mirror` `double` `rotate(K)` `pad(N, CHAR)` `interleave(K, TEXT)` `left(n)` `right(n)`
`repeat(n)` `replace({…})` `md5` `sha1` `sha256` `sha512`, or of the word `raw` alone: nothing, the candidate as it is. The functions are those of the sets (§ 3.3), with the same meaning,
the same code and the same reading (a line is read as the words of a header: `rotate (1)` is `rotate(1)`), but in a chain each function **replaces** the string, as `only`
does in a set, so a chain is applied step by step: `sha256 left(32)` (or `sha256 left(len / 2)`) is the first 32 of the 64 hexadecimal digits, `sha256 uppercase` the uppercase
hexadecimal digest. Every form of a function that gives one string is a step of a chain, `replace({a => 4})` too (every occurrence replaced in one pass: its name is
`replace({"a" => "4"})`). A function of the header that gives several strings (`rotate(all)`, `left(min, max)` or `repeat(min, max)` with min different from max, `swapcase(1)`,
`leet`, `remove(1)`, `replace(all, {a => b})`...) is an error that says so (`'leet' gives several strings, and here a function gives one`), `rotate(K)` needs K different from 0,
and `left(n)` or `right(n)` leaves a string shorter than n as it is. The numbers can be calculations on the string (§ 3.4): a length or a `repeat` computed to 0 gives the
empty text (`left(len / 2)` or `repeat(len - 1)` on one character), and where the value is not valid for a string (`rotate(len / 2)` on one character, `repeat(len - 1)` on two), the function leaves that
string as it is. A set named in a render (`pad(count(in v) + 3, 0)`) is read as a set, as in the conditions of the candidate (§ 7.2): it does not enter the candidates on its
own (the summary marks it `off`).

```
[@renders]
raw
sha256 uppercase          # the sha256 of the candidate, in uppercase hexadecimal
sha256 uppercase reverse  # the same, written backwards
interleave(1, " ")        # the candidate with a space between every character
interleave(1, " ") sha256 # the sha256 of the spaced candidate
```

A chain written twice is an error; a `#` after a space starts a comment, and inside quotes it is a character (`interleave(1, "#")`). The section can be written more than
once: its lines add up, in the order of the file, and the names in them are those of the whole file. Without the section the program chooses its
own default (the module's tool: `raw`). The renders are not shown by `--list` and do not change the number of candidates. A program may compute some chains in a faster
way of its own and leaves the others to the module. Below, two renders: every candidate is tried as it is and with a space between every character (`a b`); the candidates are still two.

```sets
[a] {ab, c}

[@renders]
raw
interleave(1, " ")

#> elements: ab | c
```

Below, `v` is only read by `pad`: `ab` has one letter of `v`, so it is tried as `ab` (`raw`) and as `ab000`, and `v` is not a piece of the candidate.

```sets
[a] {ab}
[v] {a, e}
[c] cross(a)

[@renders]
raw
pad(count(in v) + 4, 0)

#> elements: ab
```

---

## 9. Seeing what is generated, memory, messages

### 9.1 `--count` and `--list`

* **`--count`** prints the summary (on stderr) and, on the standard output, `candidates: N` (`candidates: about N` when N is an estimate, `candidates: fewer than N` when it
  is an upper bound; beyond 2^64 N is written as `1.2e25`, because its other digits would not be true). The summary
  lists every set with its number of elements and its roles in the candidate (`optional`, `floating`); the ingredients are marked `ingredient of X`. `--explain` adds the memory plan (and, for a set with functions, the
  number of variants after the functions). N is the number of candidates that come out of the length window and the `where` lines of the candidate, the ones that a program will really try; the note
  under the first line gives the number before them (`after the conditions; 12 before`; with functions of the candidate `after the functions and the conditions; 2 before`:
  the number of its concatenations, before the variants). When that number is at most `--count-limit` (default 1e8) the candidates are composed, in parallel, and counted: N is
  **exact**, and it takes a few seconds at most. Beyond it N is an **estimate** from a sample of the candidates (a fixed seed: the same file gives the same number), printed as
  `about 1.2e9` with the sample and the error (`error about 3%`, with the error of the number before them when that is an estimate too); the sample of a set generated on
  the fly is spread over all of it, and when no candidate of the sample passes N is an upper bound (`fewer than 1.8e6`). When the estimate is rough (an error above 5%, or
  an upper bound) the candidates are composed and counted once more, with the work of 16 samples: the conditions often leave out whole parts of the candidates, and then the
  exact number is cheap however many come before them. When the sample decides most of the candidates through the parts left out whole, but what passes is in units composed
  only at their start, the note says that the error cannot be measured. `--count-exact` asks for the exact number however long it takes, `--count-sample N` changes the size
  of the sample (default 1e6).
  Without a window, without `where` lines and without functions of the candidate nothing is composed: the count is a closed form, as fast as ever; when that is an estimate too (the functions or the `where` lines
  of a streamed set, measured on a sample of its elements spread over all of it: a file of more than 4000 lines, or a set generated on the fly; the sample is an estimate also
  when every element of it gives exactly one variant, as with `capitalize only`), the note says it with the error of the sample (`the count is an estimate, error about 2%`), and
  `--count-exact` composes the candidates and counts them.
* **`--list N`** prints the first N candidates, one per line: all the directions, separators, tails and the variants of the functions
  of the candidate, filtered by its conditions. The number of the summary is the one before the window and the conditions, and a note says so
  (`before the conditions: --count tells how many pass`; with functions of the candidate `before the functions and the conditions: …`). It
  does not apply the renders (§ 8). The UTF-8 characters are written as they are (`A♥`); a backslash, `\n \r \t`, the other control characters and
  the bytes that are not UTF-8 are written with escapes: `\\ \n \r \t` and `\xHH`. The order is that of a walk with one
  thread, the units of work one after the other: it is how the module works, not a rule of the language. The set that is streamed from a file (§ 2.4; or generated on the fly, or a union read part by part) is read **once**, piece by piece, and the candidates of
  each piece (with every direction, separator and combination of the other sets) come out before those of the next piece; the candidates without an optional streamed set come
  last. For `[a] ?` with the elements `x`, `y` and `[f] file(…)` with the lines `p1`, `p2`: `p1 xp1 yp1 p2 xp2 yp2 …`, not `p1 p2 xp1 xp2 …`.
* **The sets file** is the one on the command line (`stringmosaic … FILE`, or `--sets FILE`). Without `--list`, `--count`, `--out` and `--dump` the tool writes every
  candidate on the standard output, one per line as `--list` writes them, with all the cores (`--threads 1`: in the order of `--list`).

### 9.2 Memory: in memory or on the fly

The functions *multiply* the variants, and the following ones work on all those produced before. The program does not limit anything (memory is the limit) and **warns** when a
search becomes huge; `--count` tells the number of candidates without listing them.

The variants of the sets are kept in memory, which is the fastest way. The module fixes a **limit**: by default **80% of the free RAM**, `--ram-budget MB` to choose it (also
`0.5`, `512k`, `2g`), a fixed one when several machines must cut the work in the same way. If the variants of a set do not fit, that set **generates its variants on the fly**,
one element at a time (the summary says `generated on the fly`): it costs little (1–5%), but equal variants coming from different elements are tried more than once and `--count`
becomes an estimate. The same happens to a composite that is too large (§ 5.4) and to a pick (§ 6.10), a `text` set is always read this way, and so is, without a text, the
piece in its place that reads the most bytes from files (§ 2.4): the other `file` sets are read into memory and count in the limit. **Only one set at a time** can be on the fly or streamed (one union read
part after part counts as one), and only in its place among the pieces: not `floating(…)`, not an ingredient.

A **union** whose parts do not fit is read **part after part**, each part generated on the fly from its elements (the summary says
`read part after part, each one generated on the fly`): its parts must be plain sets or unions in parentheses that no other set uses (as a component, in a condition, as a pool,
in `sep`, `change` or `insert`; a set switched off uses nothing, and a text or an element written like their name is not a use), and the union must be a piece of the candidates (not an ingredient, not `floating(…)`) without
`distinct` or `idx` (§ 2.6).

The memory plan can be saved and given back by the program that uses the module, so that a resumed run makes the same choices.

Two rare cases give the same candidate twice, on purpose (avoiding them would cost more than the few repeated candidates): a candidate made of one floating piece and at most one
piece that is not floating, which comes out in both directions (`Jx`, `xJ`); and `permute(a, a, a)` generated on the fly, which repeats the same orders.

### 9.3 Messages

There are two kinds of errors, and the messages never say how to write the file (this guide does).

* **A syntax error**: the text does not follow the grammar of the file (a header, a line, a condition, a section, a list, a text in quotes, an escape, a word that is not
  of the language where one goes). It has one message, `sets: line N, column C: syntax error`, then the line with a `^` under the column where the
  reading stops; when a bracket or a quote is never closed, the column is where it opens.
* **An error of meaning**: the text follows the grammar and asks for what cannot be done (a name that does not exist, a set where it cannot be, a limit, a file that cannot
  be read, a cycle, a value out of its range). It has one short sentence that says what is wrong, with the line and, when it has a place, the column and the `^`; in the
  renders the text begins with `[@renders]:`. A message about the whole file or about a set has only the line.

A message with a column always shows the whole line of the file as it is written, and the column is the one in that line, wherever the place is: a header, a line
under a set, a condition, an argument of a function.

```
sets: line 1, column 19: syntax error
  [a] {x} where len between 2 and 3
                    ^
sets: line 2, column 21: unknown name 'year'
  [b] {ab, abc} where(year > 3)
                      ^
sets: line 2: 'b': there is no set named "c"
```

The warnings (`WARNING: …`) and the notes (`note: …`) are not errors: the file is accepted.

| message | what it means |
|---|---|
| `WARNING: set 'X' has no elements left after its functions and conditions` | the functions or the `where` conditions removed everything: the set is ignored, as if it were not there (a set without `?` gets a different warning, because then there is no candidate to try) |
| `sets: line N: 'X' is an ingredient of 'Y': '?' is not allowed on it` | an ingredient written optional (§ 1.2) |
| `sets: line N: 'Y': there is no set named "Z"` | a component written wrongly |
| `sets: line N: 'X' contains itself` | `X` uses itself, directly or through other sets (`[a] {x} where in a`, `change(1, a)` in `a`, `[a] cross(b)` with `[b] cross(a)`, two sets that name each other in a condition): a set cannot contain itself |
| `note: 'X' (union): its parts do not fit in the memory limit of N MB: read part after part, each one generated on the fly` | a note, not an error: the union is generated on the fly (§ 9.2) |
| `note: 'X' (cross/permute): about N concatenations (~N MB in memory against a limit of N MB): not built, generated on the fly` | a note, not an error: the composite is generated on the fly (§ 5.4, § 9.2) |
| `sets: line N: 'X': with functions in the header, a condition that names the column 'Y' cannot also talk about the whole text` | in a `where(…)` after a function of a cross (or of the candidate before its functions), a condition about a column and about the whole string at once: split it with `and`, or write it as a `where` line, which is checked with the pieces at hand (§ 4.4) |
| `sets: line N, column C: syntax error` under `["bad words"]` or `[=value]` | a name in brackets has no quotes and begins with a letter of any script, where it is declared and where it is cited (§ 1.4) |
| `sets: line N, column C: syntax error` under `\q` | after `\` you can write only `n r t u \` or a punctuation mark |
| `'anna' is not a value` | after a comparison a bare word is a name (a column, a piece, the other object of a pair): a text is written in quotes, `name = "anna"`, `value = "K"` (§ 4.2); the membership in a set is written `name in anna` |
| `sets: the variants of 'X' do not fit in the memory limit (…)` | a second set (or a floating component, or an ingredient) beyond the limit: prune, switch off, or raise `--ram-budget` |
| `sets: 'X': the file F does not fit in the memory limit (N MB)` | a `file` set read into memory (§ 2.4) whose lines do not fit in the limit |
| `sets: line N: 'X' (cross/permute) would give about N concatenations: too many to fit in memory` | the composite does not fit in memory: reduce the components, the repetitions or the separators |

The messages of the picks are in § 6.11.

---

## 10. Recipes: how the pieces fit together

Each recipe solves a concrete problem and says **why** it is written that way; they go from the simple to the composite. A rule can be written at four levels: the **header** of
a set (functions and `where(…)`, applied in the written order to the elements of that set), the **lines under a composite** (`where`, `sep`: about the concatenation as a
whole), the **parts of a union** (functions and filters for some of the words only) and the `where` lines of the candidate (the whole candidate, § 7.2).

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
[p] replace(all, {a => 4, e => 3}) {table}

#> elements: table | tabl3 | t4ble | t4bl3
```

**Typing slips** (a missing letter or two adjacent letters swapped):

```sets
[p] remove(1) swap(0, 1, 1) {hello}

#> contains: hello
#> contains: helo
#> contains: hlelo
#> not contains: olleh
```

**The words of a sentence in any order**: many sets with one element each, all `floating(…)` in the candidate, give exactly the n! permutations (or a `permute(…)`).

```sets
[a] {sun}

[b] {sea}

[c] {wind}
#> count: 6
#> contains: windseasun

[candidate] cross(floating(a), floating(b), floating(c))
```

### 10.2 A name and a year, with one separator chosen among three, at least 9 characters

```sets
[name] capitalize {diana, paul}

[year] range(1990, 1991)

[account] cross(name, year)
  sep {"", ".", "_"}
  where len >= 9

#> count: 20
#> contains: diana1990
#> contains: Paul_1991
#> not contains: paul1990
```

`name` has 4 variants (`diana`, `Diana`, `paul`, `Paul`: `capitalize` adds, it does not replace), `year` 2. The cross glues one variant of each, and the `sep` line tries the
three separators (`""` = attached). `where len >= 9` looks at the **whole** concatenation, separator included: `paul1990` (8 characters) goes, `paul.1990` (9) stays. `name` and
`year` are ingredients. A `where(len >= 9)` in the header of `name` would be wrong: it would look at the names alone.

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

`sep {/}` is the separator of every joint; `sep {-} at pos = 2` replaces it at the joint that has **2 components before it** (between the month and the year). `at pos = n - 1`
is "the last joint" whatever the number of components; `at pos in {1, 3}` the joints after the 1st and the 3rd.

### 10.4 Two different pieces of a composite

```sets
[word] {sun, sea}

[num] {range(1, 3)}
[token] cross(word, num)

[pair] pick 2 from token where count(in {1, 2}) = 2
  sep {"-", "+"}
  where like "sun%"

#> count: 12
#> contains: sun1-sea2
#> contains: sun2+sun1
#> not contains: sun1-sun1
#> not contains: sun3-sea1
```

`token` is a composite (`sun1` … `sea3`, 6 strings) and the pool of `pair`: a pick takes two **different** tokens (`sun1-sun1` never, `sun1-sun2` yes), where a
`cross(token, token)` would repeat them (§ 5.3). The `where` written after the pool is on the string the pick gives: it wants **two** digits among `1` and `2`
(`count(in {1, 2})` counts the pieces of the text that are `1` or `2`), so no `3`; the `where` line under it wants the pair to start with `sun` (in the lines under a pick
`count(…)` counts the objects, § 6.7).

### 10.5 Different functions for different words, and a filter on the final variants

```sets
[word_src] {Sofa, LAKE, island, x9}

[word] (word_src where(not like "%9" and len <= 4) lowercase only replace(1, 1, {a => 4, e => 3, o => 0}) only) union (word_src where(not like "%9" and len > 4) lowercase only substring(5) only capitalize) where(count(in digits) >= 1 or count(in (letters uppercase only)) >= 1)

#> elements: sof4 | s0fa | lak3 | l4ke | Islan | Sland
```

Each part of the union is a copy of `word_src` with its own `where` and its own functions (§ 3.6). The first `where` of a part looks at the **original** words: `not like "%9"`
removes `x9`, `len <= 4` and `len > 4` choose the short and the long words. Both parts begin with `lowercase only` (`sofa`, `lake`, `island`). The short words get **exactly one**
replacement (`replace(1, 1, …) only`: with a minimum of 1 and `only` the original is not kept): `sof4`, `s0fa`, `lak3`, `l4ke`. `island` gets its substrings of 5 characters
(`islan`, `sland`: with `only` the whole word goes) and `capitalize`, which **adds** `Islan` and `Sland`. Last, the `where` at the end of the header, after the union,
keeps only the variants with a digit or a capital letter: `islan` and `sland` go.

### 10.6 An abbreviation: the word without its vowels, except the first letter

```sets
[word] classes(V = in vowels and pos > 1) drop(count(in V) = all) only uppercase {island, palace}

#> elements: islnd | plc | ISLND | PLC
```

The class `V` is "a vowel that is not the first piece" (`pos` counts from 1); `drop(count(in V) = all) only` throws away all of them (and, with `only`, keeps only the
result: `island` itself is gone). `uppercase`, written after, works on what `drop` left.

### 10.7 A digit inside a word, never at its ends

```sets
[w] insert(1, 1, {1, 2}) where(matches "^[a-z]+\d[a-z]+$") {ab}

#> elements: a1b | a2b
```

`insert(1, 1, {1, 2})` inserts exactly one of the characters `1`, `2` in every position (`1ab`, `a1b`, `ab1`…, and `ab` stays: a function adds its results); the regular
expression keeps the strings that have letters, one digit and letters again. The pattern is written as it is: `\d` is "a digit", without doubling the backslash.

### 10.8 A choice between alternatives and a symbol that can go anywhere

```sets
[name] capitalize {anna}

[when] year union day
[year] {1990}

[day] dates(2024-12-24, 2024-12-25, DDMM)

[symbol] {!}
#> count: 30
#> contains: !Anna1990
#> contains: anna!2512
#> contains: Anna!
#> not contains: anna19902412

[candidate] cross(name, [when]?, floating(symbol?))
```

`name` is in every candidate; `year` and `day` are **alternatives** (the union `when`, optional in the candidate): a candidate has a year, or a date, or neither, never both.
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

[hand] pick 2 from (cross(value, suit) where not in {Q♠})
  where count(*) in {0, 2} per value
  sep {" "}
  where ascending(idx)

#> elements: A♥ A♠ | K♥ K♠
```

A `cross` written in the pick has the **columns** `value` and `suit`; its `where` leaves out `Q♠` (to leave out both queens: `where value != "Q"`). `count(*) in {0, 2} per value`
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

The cross would make 26⁵ = 11 881 376 strings; the `where` lines are used **while** they are generated (§ 3.5): only the strings that start with `ab` are built, and among them
only those with two vowels (the `a` plus exactly one more among the last three letters: 3 positions × 5 vowels × 21 · 21 consonants = 6615). The count is exact and immediate.

### 10.12 A name, a hyphen, an optional year, and then capitals, `4` for `a` and leet

```sets
[name] {diana, paul}

[year] {1990}

[credential] cross(name, {-}, year?) capitalize replace({a => 4}) leet where(len >= 6 and len <= 12)

#> elements: diana- | Diana- | di4n4- | Di4n4- | dian4- | di4na- | d1ana- | d1an4- | d14na-
#>+ d14n4- | Dian4- | Di4na- | D1ana- | D1an4- | D14na- | D14n4- | diana-1990 | Diana-1990
#>+ di4n4-1990 | Di4n4-1990 | dian4-1990 | di4na-1990 | d1ana-1990 | d1an4-1990 | d14na-1990 | d14n4-1990 | Dian4-1990
#>+ Di4na-1990 | D1ana-1990 | D1an4-1990 | D14na-1990 | D14n4-1990 | paul-1990 | Paul-1990 | p4ul-1990 | P4ul-1990
```

The functions work in the written order on the whole strings: `capitalize` adds `Diana-1990`; `replace({a => 4})` adds the versions with **every** `a` replaced (`di4n4-1990`,
not `dian4-1990`); `leet`, last, tries every leet letter on its own (`a→4 i→1`…), so it adds `dian4-1990`, `d1ana-1990` and the others. `where(len >= 6 and len <= 12)`, on the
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

The lexicon, the expressions, the sets, the header and the lines of the sets file, in EBNF. The grammar never depends on the names declared in the file: a word is a *name*,
and what it is (a set, a column, a class, an object, a label, a function) and its type are decided when the whole file is read; the arguments of a call of the header are read
as its word says (§ A.4). Every line of the file is read once.

Notation: `a b` sequence, `a | b` choice, `[ a ]` optional, `{ a }` zero or more times, `( … )` grouping, `"word"` a word of the language (in any case), `'c'` a symbol,
CAPITALS a token, `(* … *)` the meaning of the rule. The comment of every rule ends with an example after `e.g.`, written as it is in a checked block of this guide
(`tests/t_guide.py` checks that it is there).

### A.1 The lexicon

The tokens are separated by spaces, tabs and carriage returns. A comment starts with `#` at the start of a line or after a space, never inside quotes (§ 1.4): the line is
read without it.

```ebnf
WORD      = name_char { name_char | '#' } ;                       (* a word, not only digits; a '#' attached to it is part of it: e.g. reverse#x *)
name_char = letter | digit | '_' | byte >= 0x80 ;                 (* any script: e.g. Città *)
NUMBER    = digit { digit } ;                                     (* written as it is, its zeros kept: e.g. range(008, 11) *)
TEXT      = '"' { char | '\' char } '"' ;                         (* a '"' right after a name character opens no text (5"), an apostrophe never: e.g. "e #f" *)
BRACKETS  = '[' { char - ']' } ']' ;                              (* a name, whatever its characters but quotes, beginning with a letter: e.g. [bad words] *)
SYMBOL    = '==' | '!=' | '<=' | '>=' | '=>' | any other single character ;  (* e.g. => *)
```

The escapes of a text (§ 1.4) are decoded wherever a text is; the pattern of `matches` (§ 4.3) and the paths (§ 2.4) are taken as written.

**The words of the language** are found in any case (`CASE` = `case`). The reserved ones have a place in the grammar and are never a value (§ 1.4); every other word of the
language is that word only where a rule writes it, and a name elsewhere: the next token decides, never the declared names (`count(x)` is a call, `count = 1` compares the name
`count`).

```ebnf
reserved  = "and" | "or" | "not" | "in" | "like" | "matches" | "case" | "when" | "then" | "else" | "end"
          | "where" | "distinct" | "union" | "true" | "false" ;   (* a name spelled like one of them is written in brackets: e.g. [like] *)
name      = WORD | BRACKETS ;                                     (* e.g. [copy] [reverse] *)
set_name  = ( WORD | NUMBER ) { '-' ( WORD | NUMBER ) } ;         (* where a name of a set goes, without spaces: e.g. bad-words *)
```

Where a calculation goes the hyphen is the minus: `len-1` is `len - 1`.

### A.2 Expressions

The conditions, the numbers and the labels are one language, with one rule wherever they are written (§ 4.1); what an expression is (a condition, a number, a label, a set)
and what it looks at are decided when the file is read. The precedence of the operators is the table of § 4.2.

```ebnf
expr      = or_expr ;                                             (* e.g. where len > 2 *)
or_expr   = and_expr { "or" and_expr } ;                          (* e.g. len < 3 or len > 4 *)
and_expr  = not_expr { "and" not_expr } ;                         (* e.g. len >= 6 and len <= 12 *)
not_expr  = "not" not_expr | test ;                               (* e.g. not like "x%" *)
test      = sum [ compare sum | [ "not" ] ( "in" set | ( "like" | "matches" ) TEXT ) ]  (* one test per operand: e.g. year >= 1990 *)
          | "in" set | ( "like" | "matches" ) TEXT ;              (* without a subject, the text or the object: e.g. count(in {Q♦}) = 1 *)
compare   = '=' | '!=' | '<' | '<=' | '>' | '>=' ;                (* '==' is a syntax error: e.g. name != surname *)
sum       = product { ( '+' | '-' ) product } ;                   (* e.g. len + 2 *)
product   = power { ( '*' | '/' | '%' ) power } ;                 (* e.g. len / 2 *)
power     = unary { '^' unary } ;                                 (* left associative: e.g. 2 ^ 3 ^ 2 = 64 *)
unary     = ( '-' | '+' ) unary | primary ;                       (* +1 is 1: e.g. -2 ^ 2 = 4 *)
primary   = NUMBER | TEXT | "true" | "false" | name | call | hcall | list | '(' expr ')' | case ;  (* hcall: range(…): e.g. (len - 4) / 2 *)
case      = "case" [ expr ] when { when } [ "else" expr ] "end" ;  (* e.g. case value when "A" then 11 when "K" then 4 else 3 end *)
when      = "when" expr "then" expr ;                             (* e.g. when "K" then 4 *)
call      = WORD '(' [ arg { ',' arg } ] ')'                      (* a space before '(' is allowed: e.g. groups(value, 2) *)
          | "count" '(' '*' ')' ;                                 (* count() is an error: e.g. count(*) in {0, 2} per value *)
arg       = ( "distinct" | "where" ) expr | expr ;                (* e.g. count(distinct suit) *)
pattern   = "pattern" '(' { element [ ',' ] } ')' ;               (* e.g. pattern(B+ R*) *)
element   = ( '.' | primary ) [ repeat ] ;                        (* the repetition is attached, B (x = 1) are two elements: e.g. B+ R* *)
repeat    = '?' | '*' | '+' | '{' NUMBER [ ',' [ NUMBER ] ] '}' ;  (* e.g. R* *)
```

One rule for every function of the conditions; which function takes which arguments is decided when the file is read (`disjoint(P, Q, Q)`: one object for each condition;
the numeric functions `abs` and `sqrt` take a number at the level of the call, as the operand of an operator). `pattern` has
arguments of its own, and `range(…)` is read as a call of the header (§ A.4: `range(01, 31, 2)`, `range(a, z)`, `range(!, ~)`).

### A.3 Sets

One rule wherever a set goes (§ 2.1): after `in`, after `sep` and `tail`, as a component of `cross` and `permute`, as the set of `change` and `insert`, inside `distinct(…)`
and in parentheses; after `from` one operand. Where only the name of a set goes (after `per`) only a name goes. Where a set reaches, and how a list is read: § 2.1, § 1.4.

```ebnf
set       = operand { "union" operand } { step } ;                (* the steps hold for the whole set: e.g. cross(a uppercase, b) *)
operand   = set_name | BRACKETS | list | hcall | '(' set ')'      (* e.g. (word where(idx = 1) capitalize) *)
          | "pick" expr "from" operand [ "with" "replacement" ] ;  (* e.g. pick 3 from l with replacement *)
step      = hcall | WORD | "where" ( '(' expr ')' | expr ) ;      (* a word of the header that is not a source (a function, only), where: e.g. right(2) only *)
list      = '{' [ entry { ',' entry } [ ',' ] ] '}' ;             (* {a, } is read, then refused: e.g. {"", x} *)
entry     = TEXT | bare | hcall ;                                 (* the call is range(…), another one in a list is an error: e.g. {range(a, z)} *)
table     = '{' rule { ',' rule } '}' ;                           (* the argument of replace: e.g. {a => pi, b => ci} *)
rule      = ( TEXT | bare ) '=>' ( TEXT | bare ) ;                (* e.g. ab => X *)
bare      = { char } ;                                            (* up to the ',' or '}' (or '=>'), without the spaces at its ends: e.g. a#b *)
```

### A.4 The header

```ebnf
header    = { step } [ set { step } ] ;                           (* one source, anywhere among the steps: e.g. lowercase uppercase file(examples/word_list.txt) *)
hcall     = WORD '(' [ harg { ',' harg } ] ')' ;                  (* e.g. text(examples/text_song.txt, max = 14, min = 8, max_words = 3) *)
harg      = [ name '=' ] ( set [ '?' ] | raw | table | expr | bare ) ;  (* e.g. cross(name, {-}, year?) *)
raw       = { char } ;                                            (* a path or a date, up to the ',' or ')' outside quotes and brackets: e.g. dates(2024-02-28, 2024-03-01, {"DDMM", "D/M"}) *)
```

The items of a header are the steps (the functions with their `only`, `where`) and **one source**: its operands joined by `union`, before or after the steps (§ 1.2); a second
source is a syntax error, and so is a sign `?` or `!` written anywhere but right after the name (`[b] {y} ?`, § 1.5). A word of the header (`only`, a function, a source) is always that word,
wherever it is written and whatever the file declares (§ 1.2). A `pick` followed by `union` is one operand: `pick 1 from p union q` is `(pick 1 from p) union q` (§ 6.2).

**The arguments of a call** are read as its word says, never by a name of the file: a component of `cross` and `permute` (also inside `floating(…)`) is a `set` with its `?`
(`year?`, `b union c?`); the set of `change` and `insert` and the argument of `distinct` a `set`; the paths of `file` and `text` and the dates of `dates` are `raw`; the rules
of `replace` a `table`; the classes of `classes(…)` are all named (`classes(V = in vowels, N = not in V)`) and their value is a condition; the others are an expression
when the whole argument is one, otherwise its text as an element of a list (`pad(5, -)`, `interleave(1, don't)`). `NAME = value` is read in every call, and a name that the
word does not have is a syntax error at the name (`rotate(step = 2)`, § 1.4).

### A.5 The file and its lines

A declaration goes to the next one: the header is on as many lines as it takes, up to a declaration, a section or a line that starts with a clause word; from there every line
is a clause of its block (the table of § 1.3), and a clause goes on in the next lines while a bracket is open. In the section `[@renders]` every line is a chain.

```ebnf
file      = { declaration | renders } ;                           (* e.g. [name] ? {diana, paul} *)
declaration = '[' name ']' { '?' | '!' } header { clause } ;      (* the signs right after the name: e.g. [extra]! {QQQ} *)
clause    = "where" expr [ "per" ( set_name | BRACKETS ) ]        (* per only under a pick: e.g. where count(*) in {0, 2, 4} per value *)
          | "sep" set [ "at" expr ]                               (* e.g. sep {-} at pos = n - 1 *)
          | "tail" set                                            (* under a cross: e.g. tail {"", "!"} *)
          | "directions" "both" ;                                 (* under a cross: e.g. directions both *)
renders   = '[' '@' "renders" ']' { chain } ;                     (* e.g. [@renders] *)
chain     = step { step } ;                                       (* the steps of a header that give one string (§ 8): e.g. pad(count(in v) + 4, 0) *)
```

The inside of `extract(…)`, `drop(…)`, `where(…)` and a numeric argument of a function (`left(len - count(in digits))`) are expressions (§ A.2).
