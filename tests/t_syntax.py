#!/usr/bin/env python3
# Usage: python3 tests/t_syntax.py <stringmosaic>
# The lexicon and the grammar of the 4.0 syntax of the sets file, one test each (the references of the functions are in t_functions_random.py):
#   a text in double quotes, the apostrophe a character (L35); lists in braces without quotes; escapes everywhere (\uXXXX included); literal paths; named arguments;
#   empty parentheses may be omitted; user names do not distinguish upper and lower case (the elements do, tests/t_names.py); repeated roles (the last one wins); counts (min, max); 'key = value' sections;
#   the old syntax is rejected with a normal error (without suggestions).
import os, re, subprocess, sys, tempfile
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='syntax_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8', newline='').write(text); return p
def run(args, timeout=300):
    return subprocess.run([TOOL] + args, capture_output=True, text=True, errors='replace', cwd=WORK, timeout=timeout)
def unescape(line):                       # --list prints \\ \n \r \t and \xHH for non-printable or non-ASCII bytes
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
def lst(text):
    r = run(['--sets', w('s.txt', text), '--list', '100000', '--quiet']); return r, sorted(unescape(l) for l in r.stdout.splitlines())
def same(name, text, expected):
    r, out = lst(text); check(name, r.returncode == 0 and out == sorted(expected), (r.returncode, r.stderr[-300:], out[:20], sorted(expected)[:20]))
def err(name, text, frag):
    r = run(['--sets', w('e.txt', text), '--count']); check('clear error: ' + name, r.returncode == 2 and frag in r.stderr, (r.returncode, r.stderr[-300:]))

# ---- L35: a text is written in double quotes, the apostrophe is always a character
same('L35: the apostrophe is a character, also at the start of an element', '[a] {\'tis, rock\'n\'roll, don\'t}\n', ["'tis", "rock'n'roll", "don't"])
same('L35: an element in apostrophes keeps them', '[a] {\'ab\', "cd"}\n', ["'ab'", 'cd'])
err('L35: in a list of characters an element in apostrophes is three characters', '[a] {x} insert(0, 1, {"!", \'?\'})', 'each element of the list must be ONE character (found "\'?\'")')
err('L35: like takes a pattern in double quotes', "[a] {cart} where(like 'c%')\n", 'line 1, column 23: syntax error')
same('apostrophe inside double quotes', '[a] {ab} replace({"a" => "it\'s", b => "say \\"hi\\""})', ['ab', 'it\'ssay "hi"'])
same('\\" and \\\' are two different characters', '[a] {ab} replace({a => "\\"", b => "\\\'"})', ['ab', '"\''])
err('unclosed quotes', '[a] {x} insert(1, {"a})\n', 'line 1, column 20: syntax error')
# ---- lists without quotes
same('elements without quotes, with spaces inside', '[a] {pink blue green} replace({pink blue => x, green => y})', ['pink blue green', 'x y'])
same('a list with the spaces at the edges removed', '[a] {x} insert(0, 1, {  !  ,  ? })', ['x', '!x', 'x!', '?x', 'x?'])
same('an element with a comma in quotes', '[a] {"z a,b z"} replace({"a,b" => c})', ['z a,b z', 'z c z'])
same('an element with a comma and a backslash', '[a] {"z a,b z"} replace({a\\,b => c})', ['z a,b z', 'z c z'])
same('an apostrophe inside an element is part of it (a list is data, as in a condition)', '[a] {it\'s} replace({it\'s => x})', ["it's", 'x'])
same('# attached to an element is part of it', '[a] {a#b} replace({a#b => x})', ['a#b', 'x'])
err('a double quote at the start of an element opens a text', '[a] {ab} replace({"s => x})\n', 'line 1, column 19: syntax error')
same('L35: an apostrophe at the start of an element is a character', '[a] {it\'s} replace({\'s => x})', ["it's", 'itx'])
err('empty element', '[a] {x} insert(0, 1, {a, , b})', 'line 1, column 26: syntax error')
err('unclosed list', '[a] {x} insert(1, {a, b)\n', 'line 1, column 19: syntax error')
# ---- escapes everywhere
same('\\u2660 and \\u{2665} in the texts', '[a] {x} insert(0, 1, {\\u2660, "\\u{2665}"})', ['x', '\u2660x', 'x\u2660', '\u2665x', 'x\u2665'])
same('\\uXXXX in a line of elements', '[a] {K\\u2660}\n', ['K\u2660'])
same('\\r\\n without quotes = \\r\\n in quotes (the same text)', '[a] {} replace({\\r\\n => x})\n[b] {a\\r\\nb} replace({"\\r\\n" => x})\n\n[candidate] cross(a?, b)', ['a\r\nb', 'axb'])
err('\\u without digits', '[a] {x} insert(0, 1, {"\\u12"})', 'line 1, column 24: syntax error')
err('\\u on a surrogate', '[a] {\\uD800}\n', 'line 1, column 6: syntax error')
err('unknown escape between quotes', '[a] {x} insert(0, 1, {"\\q"})', 'syntax error')
err('an unknown escape without quotes', '[a] {x} insert(0, 1, {\\q})', 'syntax error')
# ---- L12: a comment at the end of an element line
same('# after a space ends an element line: a comment', '[a] {\n  1990,  # birth year\n  2000\t# a tab\n}\n', ['1990', '2000'])
same('# attached to a character stays in the element', '[a] {x#y, z#}\n', ['x#y', 'z#'])
same('\\# is a # of the element, also after a space', '[a] {a\\#b, c \\# d}\n', ['a#b', 'c # d'])
same('# inside quotes is not a comment', '[a] {\n  "a #b",\n  "c #d" # a comment\n}\n', ['a #b', 'c #d'])
same('L35: an apostrophe does not hide a comment', '[a] {\n  \'c #d\' # a comment\n}\n', ["'c"])
same('an apostrophe inside a word does not hide the comment', '[a] {\n  it\'s # a comment\n}\n', ["it's"])
same('the line that starts with # (also after spaces) is still a comment', '[a] {\n  x,\n# whole\n   # indented\n  y # tail\n}\n', ['x', 'y'])
same('the comment also under a set with functions', '[a] {\n  ab  # word\n} uppercase', ['AB', 'ab'])
w('hash.txt', 'p #q\nr\n')
same('file(...) is data: a # after a space stays', '[a] file(hash.txt)\n', ['p #q', 'r'])
# ---- paths
w('list.txt', 'urn\nsun\n'); os.makedirs(os.path.join(WORK, 'dir with spaces'), exist_ok=True); w('dir with spaces/l.txt', 'map\n')
same('file(PATH) without quotes', '[a] file(list.txt)\n', ['urn', 'sun'])
same('file("PATH") and file(\'PATH\') with spaces', '[a] file("dir with spaces/l.txt")\n[b]! file(\'dir with spaces/l.txt\')\n', ['map'])
same('a path is literal: no escape (\\u is not interpreted)', '[a] file(dir with spaces/l.txt)\n', ['map'])
err('file without parentheses', '[a] file list.txt\n', 'line 1, column 5: syntax error')
err('file with two arguments', '[a] file(a.txt, b.txt)\n', "'file': wrong number of arguments")
# ---- named arguments
same('range with step and the zeros written', '[a] range(01, 9, 4)\n', ['01', '05', '09'])
# G4: the arguments of a call are read as the row of its word says, NAME = value in every call (the names of its row; the classes are all named)
err('G4: a name that is not an argument of the word', '[a] {ab} rotate(step = 2)\n', 'line 1, column 17: syntax error')
err('G4: a name of a word without names', '[a] {ab} pad(4, "x", y = 1)\n', 'line 1, column 22: syntax error')
err('G4: a class is NAME = condition', '[a] {ab} classes(V == in {a}) extract(count(in V) = 1)\n', 'line 1, column 18: syntax error')
same('G4: a class with a hyphen and one in brackets', '[a] {ab, ba, bb} classes([v-a] = in {a}, [my v] = in {b}) extract(count(in [v-a]) = 1 and count(in [my v]) = 1) only\n', ['ab', 'ba'])
# G9-m2 with G1: a set is written in one way wherever a set goes, and it reaches the end of what contains it (the ')' or ',' that closes it, the end of a where
# without parentheses) or a word that cannot go on with a set; its steps hold for the whole set
AB = '[a] {x, ae}\n[b] {y, io}\n'
same('G9-m2: cross(a uppercase, b) is a and a in capitals, in a cross with b', AB + '[c] cross(a uppercase, b)\n', ['xy', 'xio', 'aey', 'aeio', 'Xy', 'Xio', 'AEy', 'AEio'])
same('G9-m2: a union as a component', AB + '[c] cross(a union b, {-})\n', ['x-', 'ae-', 'y-', 'io-'])
same('G9-m2: a union as the set of change', '[a] {x}\n[b] {y}\n[w] {zz} change(0, 1, a union b) only\n', ['xz', 'yz', 'zx', 'zy', 'zz'])
same('G9-m2: in a union b, up to and', AB + '[w] {x, y, z, ae} where in (a union b) and len = 1\n', ['x', 'y'])
same('G9-m2: where(in a union b)', AB + '[w] {x, y, z} where(in (a union b))\n', ['x', 'y'])
same('G9-m2: in v uppercase in a where of a header', '[v] {x}\n[w] {x, X, y} where in (v uppercase)\n', ['x', 'X'])
same('G9-m2: count(in v uppercase only) of a text', '[v] {a, b}\n[w] {AB, Ab, ab} where count(in (v uppercase only)) >= 2\n', ['AB'])
same('G9-m2: a where without parentheses takes the rest (the trap: in (c union b))', '[a] {x, y}\n[b] {y}\n[c] {x}\n[w] a where in (c union b)\n', ['x', 'y'])
same('G9-m2: a set in parentheses in classes', AB + '[w] {xy, xz} classes(V = in (a union b)) extract(count(in V) = 2) only\n', ['xy'])
same('G9-m2: in distinct(...)', '[a] {x, y}\n[w] {x, q} where in distinct(a union a)\n', ['x'])
err('G9-m2: a function between two operands of a component', AB + '[c] cross(a uppercase union b, {-})\n', 'syntax error')
same('SL3: the condition of a where without parentheses ends where a function begins', AB + '[c] cross(a where len > 1 uppercase, {-})\n', ['ae-', 'AE-'])
same('M1-d: sep range(1, 2) is the set {1, 2}', '[a] {p}\n[b] {q}\n[c] cross(a, b)\n  sep range(1, 2)\n', ['p1q', 'p2q'])
err('L32: after sep a bare word is a name', '[a] {p}\n[b] {q}\n[c] cross(a, b)\n  sep s\n', "sep s under 'c': 's' is not the name of a set")
err('L32: after sep a text is in quotes', '[a] {p}\n[b] {q}\n[c] cross(a, b)\n  sep -\n', 'line 4, column 7: syntax error')
same('L32: sep NAME is the set', '[s] {x, y}\n[a] {p}\n[b] {q}\n[c] cross(a, b)\n  sep s\n', ['pxq', 'pyq'])
err('L43: in a list only range(...) is a generator', '[a] {x}\n[w] {cross(a, a), z}\n\n[candidate] cross(a, w)', 'line 2, column 6: syntax error')
err('LS-c: a pieces line is a syntax error', '[a] {x}\n[candidate] cross(a)\n  sep {-}\n  pieces uppercase\n', 'line 4, column 3: syntax error')
# G7: a word of the header is never the bare name of a set, wherever a set goes (the set is written [reverse])
RV = '[reverse] {x}\n'
err('G7: a word of the header as a component', RV + '[c] cross(reverse, {-})\n', 'syntax error')
err('G7: a word of the header after in', RV + '[w] {x, y} where in reverse\n', 'syntax error')
err('G7: a word of the header after from', RV + '[w] pick 1 from reverse\n', 'syntax error')
err('G7: a word of the header as the set of change', RV + '[w] {ab} change(1, reverse)\n', 'syntax error')
err('G7: a source word', '[range] {x}\n[w] {x} where in range\n', 'line 2, column 18: syntax error')
same('G7: the set in brackets', RV + '[c] cross([reverse], {-})\n', ['x-'])
err('G7 and G6: in uppercase is no longer a category, uppercase is a function', '[w] {Ab, ab} where count(in uppercase) >= 1\n', 'line 1, column 29: syntax error')
same('G6: the capitals are a set with the function', '[w] {Ab, ab} where count(in (letters uppercase only)) >= 1\n', ['Ab'])
same('G6: [uppercase] is a set of yours', '[uppercase] {b}\n[w] {Ab, ab, a} where count(in [uppercase]) >= 1\n', ['Ab', 'ab'])
# G2-b: a set has one source (its operands joined by union), anywhere in the header; a function between two operands is an error; distinct is a function
err('G2-b: two lists', '[w] {x} {y}\n', 'syntax error')
err('G2-b: two cross', '[a] {x}\n[b] {y}\n[w] cross(a, b) cross(b, a)\n', 'syntax error')
err('G2-b: a function between two operands', '[a] {xy}\n[b] {zw}\n[w] a reverse union b\n', 'syntax error')
err('G2-b: distinct is written as a function', '[a] {x, y, x}\n[w] a distinct\n', 'line 2, column 7: syntax error')
same('G2-b: the source after the functions', '[w] {ab} uppercase', ['ab', 'AB'])
same('G2-b: the functions after a union hold for all of it', '[a] {x}\n[b] {y}\n[w] a union b uppercase\n', ['x', 'y', 'X', 'Y'])
same('G2-b: distinct(a)', '[a] {x, y, x}\n[p] pick 2 from distinct(a)\n', ['xy', 'yx'])
# G10: the signs right after the name: [a]? optional, [a]! switched off, both; the word off is gone; a sign written elsewhere is the error of any other symbol there
AY = '[b] {y}\n'
same('G10: [a]! switches the set off', '[a]! {x}\n' + AY, ['y'])
same('G10: [a] ! with a space', '[a]! {x}\n' + AY, ['y'])
same('G10: [a]?! and [a] ! ? are both signs', '[a]! {x}\n[c]! {z}\n' + AY, ['y'])
same('G10: ? is a sign of a component of a cross', '[a] {x}\n[c] {z}\n' + AY + '[d] cross(a?, c ?, b)\n', ['y', 'xy', 'zy', 'xzy'])
err('SL11: ? after the name of a set', '[a]? {x}\n', 'line 1, column 4: syntax error')
err('G10: ? elsewhere in the header', '[a] {x} ?\n' + AY, 'line 1, column 9: syntax error')
err('G10: ? after where', '[a] {xxxxxx} where(len > 5) ?\n' + AY, 'line 1, column 29: syntax error')
err('G10: ! elsewhere in the header', '[a] {x} !\n' + AY, 'line 1, column 9: syntax error')
err('G10: the word off is gone', '[a] off {x}\n' + AY, 'syntax error')
same('G10: a line that starts with ! is an element (no sign before the name)', '[w] {z, "![a] {x}", !}\n', ['z', '![a] {x}', '!'])
err('G10: an ingredient switched off', '[a]! {x}\n[b] {y} where in a\n', "'a' is switched off (!) but 'b' uses it as an ingredient")
# H6: the zeros of range are written (pad = N is an unknown argument like any other); a negative FROM: the same rule on its digits
err('H6: pad = N of range', '[a] range(1, 9, step = 4, pad = 2)\n', 'syntax error\n')
err('H6: pad = N of range in a list', '[a] {range(1, 3, pad = 2)}\n', 'syntax error')
same('H6: a negative FROM with its zeros', '[a] range(-02, 01)\n', ['-02', '-01', '00', '01'])
# M2b-5: a form that has left the language has no message of its own: it is the error of its place, which does not point to the form that replaced it
for name, text, msg in (('substring(min, max, START)', '[a] {abcdef} substring(1, 2, 3)\n', "line 1, column 14: 'substring': wrong number of arguments"),
                        ('pad = N of range', '[a] range(1, 3, pad = 2)\n', 'syntax error\n'),
                        ('cross ... without replacement', '[p] {x, y}\n[a] cross(p, p) without replacement\n', 'line 2, column 17: syntax error\n'),
                        ('a sign after the source', '[a] {x} ?\n[b] {y}\n', 'line 1, column 9: syntax error\n'),
                        ('&&', '[a] {ab} where(len = 2 && like "a%")\n', 'line 1, column 24: syntax error\n'),
                        ('L34: ==', '[a] {ab} where(len == 2)\n', 'line 1, column 20: syntax error\n'),
                        ('L34: == in a line', '[a] {ab}\n  where len == 2\n', 'line 2, column 13: syntax error\n'),
                        ('L36: count()', '[d] {A}\n[h] pick 2 from d with replacement\n  where count() in {0, 2} per value\n', 'line 3, column 15: syntax error\n'),
                        ('L56: step =', '[a] range(1, 9, step = 2)\n', 'line 1, column 17: syntax error\n'),
                        ('L56: format =', '[a] dates(2024-02-28, 2024-03-01, format = DDMM)\n', 'line 1, column 35: syntax error\n'),
                        ('!', '[a] {ab} where(!(len = 2))\n', 'line 1, column 16: syntax error\n'),
                        ('if ... then', '[a] {ab} where(if len > 1 then like "x%")\n', 'line 1, column 19: syntax error\n'),
                        ('the bar between functions', '[a] {ab} uppercase | reverse\n', 'line 1, column 20: syntax error\n'),
                        ('pairs(A)', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where pairs(value) >= 1\n', "line 4, column 9: unknown name 'pairs'\n"),
                        ('a name in brackets in quotes', '["bad words"] {moon}\n', 'line 1, column 1: syntax error\n'),
                        ('also (H5-u)', '[a] {abc} remove(1, 1) also\n', 'line 1, column 24: syntax error\n'),
                        ('also with the elements below (H5-u)', '[a] {ab} uppercase also\n', 'line 1, column 20: syntax error\n'),
                        ('order by (H2)', '[l] {a, b}\n[w] pick 2 from l\n  order by l\n', 'line 3, column 3: syntax error\n')):
    err('M2b-5: no message of its own for an old form: ' + name, text, msg)
same('H6: the zeros in a list', '[a] {range(001, 3), x}\n', ['001', '002', '003', 'x'])
err('a named argument with an unknown name', '[a] range(1, 5, foo = 2)\n', 'line 1, column 17: syntax error')
err('a named argument given twice', '[a] text(x.txt, max = 2, max = 3)\n', "argument 'max' is given twice")
err('a positional argument after a named one', '[a] text(max = 2, x.txt)\n', 'line 1, column 19: syntax error')
err('a named argument without a value', '[a] range(1, 5, )\n', 'line 1, column 17: syntax error')
# ---- empty parentheses
same('capitalize() = capitalize', '[a] {hello} capitalize()', ['hello', 'Hello'])
same('! after the name', '[a] {x}\n[j] {Z}\n[k]! {Q}\n\n[candidate] cross(a?, j?)', ['', 'x', 'Z', 'xZ'])
same('only() after a function', '[a] {ab} uppercase() only()', ['AB'])
err('non-empty parentheses where none are needed', '[a] {ab} capitalize(1)', "'capitalize' takes no arguments")
err('a function with arguments but no parentheses', '[a] {ab} remove', "'remove' takes its arguments in parentheses")
# ---- names
err('names do not distinguish case: [Name] and [name] are one set, defined twice', '[Name] {x}\n[name] {y}\n[t] cross(Name, name)\n', "the set 'name' is already defined at line 1")
same('a name written in another case is the same set', '[Name] {x}\n[t] cross(name, NAME)\n', ['xx'])
err('alt: the names of the groups do not distinguish case', '[G] a\n[a] {x}\n[g] b\n[b] {y}\n\n[candidate] cross(G?, g?)', "the set 'g' is already defined at line 1")
same('as("name with spaces")', '[my set]! [my set_src]\n[my set_src] {x}\n[b] [my set_src]\n', ['x'])
err('a name with spaces in quotes is a text, not a set (RL1)', '[my set_src] {x}\n[b] "my set_src"\n', 'line 2, column 5: syntax error')
# ---- G3: the lines under a header and in a section are read in one way: a clause of the place (where; sep under a cross or a pick), otherwise an element or an error
same('G3 (L31-a): a where line under a list is a condition', '[x] {ab, abc}\n  where len > 2\n', ['abc'])
same('G3: a where line under range filters the elements', '[x] range(1, 12)\n  where len > 1\n', ['10', '11', '12'])
same('G3: a where line holds right after the source, before the functions of the header', '[x] {ab, Xbc} uppercase\n  where like "X%"\n', ['Xbc', 'XBC'])
same('G3: the where lines and a where(...) right after the source are one condition on the list (idx)', '[x] {ab, abc, abcd} where(idx > 1)\n  where len < 4\n  where idx < 4\n', ['abc'])
same('G3: a where(...) before the functions of a partition', '[w] {ab1c, xy2z} where(like "a%") classes(D = in digits) extract(count(in D) = 1) only\n', ['1'])
same('L47: a where line under a list holds after the functions (extract only leaves no a%)', '[w] {ab1c, xy2z} classes(D = in digits) extract(count(in D) = 1) only\n  where like "a%" or len = 1\n', ['1', '2'])
same('G3: a where line and the elements below the header', '[x] {ab, abc, abcd}\n  where len > 2\n', ['abc', 'abcd'])
w('g3.txt', 'anna\nbob\nalice\n')
same('L47: a where line under file(...) holds after the functions', '[x] file(g3.txt) uppercase\n  where like "a%"\n', ['anna', 'alice'])
same('L47: a where line under a list holds after the functions, as written at the end of the header', '[a] {ab, Abcd} lowercase\n  where like "A%"\n', ['Abcd'])
same('L47: the same at the end of the header, without parentheses', '[a] {ab, Abcd} lowercase where like "A%"\n', ['Abcd'])
same('L47: a where line under a union holds after the functions', '[x] {ab} uppercase\n[y] {cd}\n[u] x union y lowercase\n  where like "A%"\n', ['AB'])
same('L47-b: under a cross that another set uses the line holds after the functions too', '[a] {ab, Abcd}\n[c] cross(a) lowercase\n  where like "A%"\n[d] cross(c)\n', ['Abcd'])
same('L47-b: the example of the decision, used by another set', '[a] {x, y}\n[b] {y, z}\n[c] cross(a, b) uppercase\n  where like "x%"\n[d] cross(c, {!})\n', ['xy!', 'xz!'])
same('L47-b: the same as the candidate', '[a] {x, y}\n[b] {y, z}\n[c] cross(a, b) uppercase\n  where like "x%"\n', ['xy', 'xz'])
same('L47-b: a where(...) right after the cross holds there, a line after the functions', '[a] {x, y}\n[b] {y, z}\n[c] cross(a, b) where(a = "x") uppercase\n  where like "X%"\n[d] cross(c, {!})\n', ['XY!', 'XZ!'])
same('L47-b: a line after the functions names a column (the piece, before them)', '[a] {x, y}\n[b] {y, z}\n[c] cross(a, b) uppercase\n  where b = "y" and pieces = 2\n[d] cross(c, {!})\n', ['xy!', 'yy!', 'XY!', 'YY!'])
same('L47-b: with functions, a line that names a column and the whole text: as in the candidate (CD1)', '[a] {x}\n[b] {1}\n[c] cross(a, b) uppercase\n  where b = "1" or len > 3\n[d] cross(c, {!})\n', ['x1!', 'X1!'])
same('SL18: a column or the whole text, before the functions', '[a] {x, yy}\n[b] {1, 23}\n[c] cross(a, b) where(b = "1" or len > 3) uppercase\n', ['x1', 'X1', 'yy1', 'YY1', 'yy23', 'YY23'])
err('L57: a line that starts with sep under a list is a clause, which a list does not take', '[x] {ab}\n  sep {-}\n', 'line 2, column 3: syntax error')
err('L46: after sep a text in quotes is no set', '[a] {x}\n[t] cross(a, a)\n  sep "-"\n', 'line 3, column 7: syntax error')
err('L46: after tail a text in quotes is no set', '[a] {x}\n[t] cross(a, a)\n  tail "!"\n', 'line 3, column 8: syntax error')
err('L46: after sep ... at a text in quotes is no set', '[a] {x}\n[t] cross(a, a, a)\n  sep "/" at pos = 1\n', 'line 3, column 7: syntax error')
err('L46: after sep a text in quotes is no set (in a pick)', '[a] {x}\n[t] pick 2 from a with replacement\n  sep "-"\n', 'line 3, column 7: syntax error')
same('G3: an element that starts with the word where is written in quotes', '[x] {"where x"}\n', ['where x'])
err('G3: an error of a where line is at its line', '[x] {ab}\n  where foo > 1\n', "line 2, column 9: unknown name 'foo'")
err('G3: an element under file(...) is the error of its lines', '[x] file(g3.txt)\nab\n', 'line 2, column 1: syntax error')
err('G3: a line under a copy of a set declared later is the error of its lines', '[a] b\nx\n[b] {z}\n', 'line 2, column 1: syntax error')
err('G3: a clause does not go on after a backslash', '[a] {ab, abc}\n[c] cross(a, {-})\n  where len > 3 and \\\n     len < 5\n', 'line 3, column 21: syntax error')
same('G3: a clause goes on while a bracket is open', '[a] {ab, abc}\n[c] cross(a, {-})\n  where (len > 3 and\n     len < 5)\n', ['abc-'])
# ---- repeated roles
err('cross cross: a set has one source (G2-b)', '[a] ? {x}\n[b] {y}\n[t] ? cross(a) cross(b)\n', 'syntax error')
same('two sep lines: the separators add up', '[a] {x}\n[t] cross(a, a)\n  sep {-}\n  sep {+}\n', ['x-x', 'x+x'])
same('sep "": no separator', '[a] {x}\n[t] cross(a, a)\n  sep {""}\n', ['xx'])
same('sep at: another separator at one point', '[a] {x}\n[t] cross(a, a, a)\n  sep {-}\n  sep {/} at pos = 2\n', ['x-x/x'])
same('sep at pos in {1}', '[a] {x}\n[t] cross(a, a, a)\n  sep {""}\n  sep {/} at pos in {1}\n', ['x/xx'])
err('G5: after at a set alone is not a condition (in a cross)', '[a] {x}\n[t] cross(a, a, a)\n  sep {""}\n  sep {/} at {1}\n', 'line 4, column 14: syntax error')
err('G5: after at a set alone is not a condition (in a pick)', '[a] {x}\n[t] pick 3 from a with replacement\n  sep {""}\n  sep {/} at {1}\n', 'line 4, column 14: syntax error')
# ---- L57: the elements only in braces; a declaration goes to the next one (the lines between are a part of the header, an end of line a space); the clauses are lines
for name, text in (('the list on the next line', '[a] {hello, pizza} uppercase'), ('the list, then the function, each on its line', '[a]\n{hello, pizza}\nuppercase\n'),
                   ('the list over several lines, with comments', '[a] {\n  hello,     # the first\n\n  # and the second:\n  pizza\n} uppercase'),
                   ('the function after the list', '[a] {hello, pizza} uppercase\n'), ('the function before the list', '[a] {hello, pizza} uppercase')):
    same('L57: ' + name, text, ['hello', 'pizza', 'HELLO', 'PIZZA'])
same('L57: a word under the header is a part of it: the copy of a set (it was an element)', '[b] {x}\n[a]\nb\n', ['x'])
same('L57: a clause ends the header; where, then a clause again', '[a]\n{ab, abc}\nuppercase\n  where len > 2\n', ['abc', 'ABC'])
same('SL3: a function after a where, on its line', '[a] {ab, abc}\n  where len > 2\n  uppercase\n', ['abc', 'ABC'])
err('L57: an element written alone under a list is a part of the header (two sources)', '[a] {ab}\ncd\n', 'line 2, column 1: syntax error')
# ---- B4c-2: sep {} and tail {} are the empty set, as {} everywhere: no joint (only one piece), no tail (nothing), with a warning when all the separators (the tails) are
# empty (E28: not when another line gives some); sep NAME and tail NAME with an empty set are the same (E28)
for name, text, want, warn in (('sep {} under the candidate', '[a] {a, b}\n[c] cross(a, a?)\n  sep {}\n', ['a', 'b'], 1),
                         ('E28: sep {} and another sep line: no warning', '[a] {a, b}\n[c] cross(a, a?)\n  sep {}\n  sep {-}\n', ['a', 'b', 'a-a', 'a-b', 'b-a', 'b-b'], 0),
                         ('E28: sep {} with sep ... at: only the joints of at, no warning', '[a] {a, b}\n[c] cross(a, a, a?)\n  sep {}\n  sep {/} at pos = 1\n', ['a/a', 'a/b', 'b/a', 'b/b'], 0),
                         ('sep {} at: these joints have no separator, no warning', '[a] {a, b}\n[c] cross(a, a)\n  sep {} at pos = 1\n', ['aa', 'ab', 'ba', 'bb'], 0),
                         ('sep {} at in a pick', '[a] {a, b}\n[c] pick 2 from a\n  sep {} at pos = 1\n', ['ab', 'ba'], 0),
                         ('tail {} under the candidate', '[a] {a, b}\n[c] cross(a, a?)\n  tail {}\n', [], 1),
                         ('E28: tail {} and another tail line: no warning', '[a] {a, b}\n[c] cross(a, a?)\n  tail {}\n  tail {!}\n', ['a!', 'b!', 'aa!', 'ab!', 'ba!', 'bb!'], 0),
                         ('sep {} under a cross that is not the candidate', '[a] {a, b}\n[c] cross(a, a?)\n  sep {}\n[d] cross(c, {!})\n', ['a!', 'b!'], 1),
                         ('tail {} under a cross that is not the candidate', '[a] {a, b}\n[c] cross(a, a?)\n  tail {}\n[d] cross(c, {!})\n', [], 1),
                         ('sep {} under a pick', '[a] {a, b}\n[h] pick {1, 2} from a\n  sep {}\n', ['a', 'b'], 1),
                         ('E28: sep NAME with an empty set, under the candidate', '[s] {}\n[a] {a, b}\n[c] cross(a, a?)\n  sep s\n', ['a', 'b'], 1),
                         ('E28: tail NAME with an empty set, under the candidate', '[s] {}\n[a] {a, b}\n[c] cross(a, a?)\n  tail s\n', [], 1),
                         ('E28: sep NAME with a set emptied by its where, under a cross', '[s] {x} where(len > 3)\n[a] {a, b}\n[c] cross(a, a?)\n  sep s\n[d] cross(c, {!})\n', ['a!', 'b!'], 1),
                         ('E28: sep NAME with an empty set and another sep line', '[s] {}\n[a] {a, b}\n[c] cross(a, a?)\n  sep s\n  sep {-}\n', ['a', 'b', 'a-a', 'a-b', 'b-a', 'b-b'], 0),
                         ('E28: sep NAME with an empty set, under a pick', '[s] {}\n[a] {a, b}\n[h] pick {1, 2} from a\n  sep s\n', ['a', 'b'], 1)):
    r, out = lst(text); c = run(['--sets', w('c.txt', text), '--count'])
    n = re.search(r'candidates: (?:about |fewer than )?(\d+)', c.stdout + c.stderr)
    check('B4c-2: ' + name, r.returncode == 0 and out == sorted(want) and ('is the empty set' in r.stderr) == bool(warn) and ('there is no candidate to try' not in r.stderr or not want) and n and int(n.group(1)) == len(want), (r.returncode, out, r.stderr[-200:], c.stdout[-100:]))
# ---- L33: x not like and x not matches, as x not in
same('L33: x not like', '[a] {ab, cd}\n[b] {x}\n[c] cross(a, b)\n  where a not like "a%"\n', ['cdx'])
same('L33: x not matches', '[a] {ab, cd}\n[b] {x}\n[c] cross(a, b)\n  where a not matches "^a"\n', ['cdx'])
same('L33: x not like is not (x like)', '[a] {ab, cd}\n[b] {xy, z}\n[c] cross(a, b)\n  where not a like "a%" and b not like "x%"\n', ['cdz'])
err('L33: one test per operand, also negated', '[a] {ab, cd}\n[b] {x}\n[c] cross(a, b)\n  where a not like "a%" = 1\n', 'line 4, column 25: syntax error')
# ---- L55: directions both is the only directions line (the written order is what holds without it)
err('L55: directions forward is a syntax error', '[a] {x, y}\n[b] {1}\n[c] cross(a, b)\n  directions forward\n', 'line 4, column 14: syntax error')
same('L55: without a directions line, the written order', '[a] {x, y}\n[b] {1}\n[c] cross(a, b)\n', ['x1', 'y1'])
same('L55: directions both, also the reverse order', '[a] {x, y}\n[b] {1}\n[c] cross(a, b)\n  directions both\n', ['x1', 'y1', '1x', '1y'])
same('L55: forward is a name of the user', '[forward] {a}\n[b] cross(forward, {1})\n', ['a1'])
# ---- L50: first_half and second_half are written left(len / 2) and right(len - len / 2)
for f in ('first_half', 'second_half'):
    err('L50: %s in a header is a syntax error' % f, '[a] {abcde} %s\n' % f, 'line 1, column 13: syntax error')
    err('L50: %s in [@renders] is a syntax error' % f, '[a] {abcde}\n[@renders]\nsha256 %s\n' % f, 'line 3, column 8: syntax error')
same('L50: the two halves of abcde', '[a] {abcde} left(len / 2) only\n[b] {abcde} right(len - len / 2) only\n[c] cross(a, b)\n', ['abcde'])
# ---- L48: under a cross its own name is not a column: the whole text is len, bytes, count(P)
L48 = '[n] {anna, bob}\n[y] {1990, 7}\n[c] cross(n, y)\n'
err('L48: len(NAME) of the cross itself', L48 + '  where len(c) > 7\n', 'line 4, column 9: len(...) takes a column of the cross')
err('L48: bytes(NAME) of the cross itself', L48 + '  where bytes(c) > 7\n', 'line 4, column 9: bytes(...) takes a column of the cross')
err('L48: count(NAME, P) of the cross itself', L48 + '  where count(c, in digits) = 1\n', "line 4, column 15: count(c, ...): 'c' is not a column of the cross")
err('L48: len(NAME) of the candidate, in its header', '[n] {anna, bob}\n[y] {1990, 7}\n[candidate] cross(n, y) where(len(candidate) > 7)\n', 'len(...) takes a column of the cross')
same('L48: len, bytes and count(P) are the whole text', L48 + '  where len > 7 and bytes < 9 and count(in digits) = 4\n', ['anna1990'])
same('L48: len(COLUMN) and count(COLUMN, P) stay', L48 + '  where len(n) = 3 and count(y, in digits) = 1\n', ['bob7'])
# ---- E26: a union after in holds for a number too, as a list does
same('E26: len in a union of lists', '[w] {a, bb, ccc, dddd} where(len in ({1} union {3}))\n', ['a', 'ccc'])
same('E26: len in a list, the same', '[w] {a, bb, ccc, dddd} where(len in {1, 3})\n', ['a', 'ccc'])
same('E26: len in a union in parentheses', '[w] {a, bb, ccc, dddd} where(len in ({1} union {3}))\n', ['a', 'ccc'])
same('E26: len not in a union', '[w] {a, bb, ccc, dddd} where(len not in ({1} union {3}))\n', ['bb', 'dddd'])
same('E26: under a cross, a set and a list', '[k] {1, 3}\n[w] {a, bb, ccc, dddd}\n[c] cross(w)\n  where len in (k union {4})\n', ['a', 'ccc', 'dddd'])
same('E26: the numbers of a set after its functions', '[k] {12, 3} left(1) only\n[w] {a, bb, ccc} where(len in k)\n', ['a', 'ccc'])
err('E26: an element of the set that is not a number', '[k] {1, x}\n[w] {a} where(len in k)\n', "'w' names 'k' in a condition: 'x' (an element of it) is not a number")
# ---- L58: the numeric expressions of SQL, on the integers: / and % toward zero, ^ and the functions abs and sqrt
W58 = '[w] {a, abc, abcde, abcdefg} where(%s)\n'
for cond, want in (('(len - 4) / 2 = -1', ['a']), ('(len - 4) % 2 = -1', ['a', 'abc']), ('(len - 8) % 3 = -1', ['a', 'abcdefg']), ('(len - 8) % -3 = -1', ['a', 'abcdefg']), ('(len - 6) % 4 = -1', ['a', 'abcde']),
                   ('len / 0 = 0 and len % 0 = 0', ['a', 'abc', 'abcde', 'abcdefg']), ('abs(len - 4) = 1', ['abc', 'abcde']),
                   ('len % 3 = 1', ['a', 'abcdefg']), ('(len - 4) % 2 = -1', ['a', 'abc']), ('len ^ 2 = 25', ['abcde']), ('len ^ 2 = 9', ['abc']),
                   ('sqrt(len) = 2', ['abcde', 'abcdefg']), ('sqrt(len - 4) = 0', ['a', 'abc']),
                   ('len ^ -1 = 1', ['a']), ('(-1) ^ len = -1', ['a', 'abc', 'abcde', 'abcdefg']), ('-2 ^ 2 = 4 and 2 * 3 ^ 2 = 18 and 2 ^ 3 ^ 2 = 64', ['a', 'abc', 'abcde', 'abcdefg']),
                   ('len ^ 40 = 1000000000000 * 1000', ['abc', 'abcde', 'abcdefg']), ('(-len) ^ 3 = -27', ['abc']), ('abs(-len) = len and sqrt(abs(-9)) = 3', ['a', 'abc', 'abcde', 'abcdefg'])):
    same('L58: ' + cond, W58 % cond, want)
same('SL10: a number beyond 10 ^ 15 is 10 ^ 15', W58 % '10 ^ 16 = 10 ^ 15 and 2 ^ 62 = 10 ^ 15 and 10 ^ 14 < 10 ^ 15 and -(10 ^ 19) < 0', ['a', 'abc', 'abcde', 'abcdefg'])
for cond, frag in (('abs() = 1', 'abs(): an argument is missing'), ('abs(len, 1) = 1', 'abs(): too many arguments'), ('mod(len, 3) = 1', "unknown name 'mod'"), ('greatest(len, 3) = 3', "unknown name 'greatest'"),
                   ('abs(case when len > 2 then "red" else "blue" end) = 1', 'abs(): a number is expected'), ('len ^ = 1', 'syntax error')):
    err('L58: ' + cond, W58 % cond, frag)
same('L58: the numbers of a function', '[w] {abc} rotate(-len / 2) only', ['cab'])
same('L58: a pick: abs of a sum', '[l] {A, B, C}\n[w] pick 2 from l\n  where count(in {A}) = 1 and abs(sum(idx) - 4) <= 1\n', ['AB', 'BA', 'AC', 'CA'])
same('L58: max and min stay the functions of a pick', '[l] {A, B, C}\n[w] pick 2 from l\n  where max(idx) = 3 and min(idx) = 2\n', ['BC', 'CB'])
# ---- L9: the pairs of a pick, count(a, b, C), a before b; a property of an object is PROPERTY(a); pos(b) = pos(a) + 1: side by side
DK9 = '[value] {A, K, Q}\n[suit] {h, d}\n[w] pick 3 from cross(value, suit)\n  where %s\n'
for cond, frag in (('count_pairs(any, x, y: x.value = y.value) >= 1', 'line 4, column 30: syntax error'), ('count_pairs(near, x, y: x.suit = y.suit) = 0', 'line 4, column 31: syntax error'),
                   ('count(x, y, x.value = y.value) >= 1', 'line 4, column 22: syntax error'), ('count(x, y) >= 1', "'x' is not a column, a set or an object of the pool"),
                   ('count(x, y, value(x) = value(y), true) >= 1', "'x' is not a column, a set or an object of the pool"), ('count(x, x, value(x) = "A") >= 1', 'must differ'),
                   ('count(x, y, value(x)) >= 1', 'count(): a condition on the two items is expected'), ('count(x, y, pos = 1) >= 1', "inside a pair 'pos' needs the item it is about"),
                   ('count(x, y, color(x) = "h") >= 1', "'color' is not a column nor a position variable")):
    err('L9: ' + cond, DK9 % cond, frag)
same('L9: every pair, x before y', DK9 % 'count(x, y, value(x) = value(y)) >= 1 and ascending(idx)', ['AhAdKh', 'AhAdKd', 'AhAdQh', 'AhAdQd', 'AhKhKd', 'AdKhKd', 'AhQhQd', 'AdQhQd', 'KhKdQh', 'KhKdQd', 'KhQhQd', 'KdQhQd'])
for near in ('pos(y) = pos(x) + 1', 'pos(x) = pos(y) - 1', 'pos(y) - pos(x) = 1', '1 + pos(x) = pos(y)', 'pos(x) - pos(y) = -1'):
    same('L9: side by side, ' + near, DK9 % ('count(x, y, %s and suit(x) = suit(y)) = 0 and value(x) = "A"' % near).replace(' and value(x) = "A"', '') + '  where first(value = "A") and count(value = "K") = 1\n',
         ['AdAhKd', 'AdKhQd', 'AdQhKd', 'AhAdKh', 'AhKdQh', 'AhQdKh'])
same('L9: the same object, idx and len of an object', DK9 % 'count(a, b, a = b or idx(a) > idx(b) or len(a) != len(b)) = 0', ['AhAdKh', 'AhAdKd', 'AhAdQh', 'AhAdQd', 'AhKhKd', 'AhKhQh', 'AhKhQd',
     'AhKdQh', 'AhKdQd', 'AhQhQd', 'AdKhKd', 'AdKhQh', 'AdKhQd', 'AdKdQh', 'AdKdQd', 'AdQhQd', 'KhKdQh', 'KhKdQd', 'KhQhQd', 'KdQhQd'])
same('L9: an object compared with a text', '[l] {A, B, C}\n[w] pick 2 from l\n  where count(x, y, pos(y) = pos(x) + 1 and x = "A") >= 1\n', ['AB', 'AC'])
# ---- L60: in a pair NAME(x) is the column NAME of the object, also when NAME is a function; [NAME](x) with any name
for col in ('count', 'sum', 'mod', 'abs', 'greatest', '[len]', '[bytes]', '[pos]', '[bad words]', '[count]'):
    same('L60: a column called %s, %s(x) in a pair' % (col, col), '[%s] {A, K}\n[suit] {h, d}\n[w] pick 2 from cross(%s, suit)\n  where count(x, y, %s(x) = %s(y)) = 0\n' % (col.strip('[]'), col, col, col),
         ['AhKh', 'AhKd', 'AdKh', 'AdKd', 'KhAh', 'KhAd', 'KdAh', 'KdAd'])
same('L60: len(x) and pos(x) are the words, [len](x) the column', '[len] {A, KK}\n[suit] {h, d}\n[w] pick 2 from cross(len, suit)\n  where count(x, y, len(x) = 3 and [len](y) = "A" and pos(y) = 2) = 1\n', ['KKhAh', 'KKhAd', 'KKdAh', 'KKdAd'])
for cond, frag in (('count(x, y, [foo](x) = 1) = 0', "'foo' is not a column nor a position variable"), ('count(x, y, [suit](z) = 1) = 0', "inside a pair 'suit' needs the item it is about"), ('count([suit](x) = "h") = 1', 'syntax error')):
    err('L60: ' + cond, DK9 % cond, frag)
err('L60: count(x) in a pair without a column count', DK9 % 'count(x, y, count(x) = 1) >= 1', "'count' is not a column nor a position variable")
same('L60: a function of the numbers on the properties of a pair', DK9 % 'count(x, y, abs(pos(x) - pos(y)) = 1 and value(x) = value(y)) = 0 and ascending(idx)',
     ['AhKhQh', 'AhKhQd', 'AhKdQh', 'AhKdQd', 'AdKhQh', 'AdKhQd', 'AdKdQh', 'AdKdQd'])
same('L9: near, any and the words of the pairs are names now', '[near] {n}\n[any] {y}\n[count_pairs] cross(near, any)\n', ['ny'])
# ---- L38: n in the where of a cross is the number of its components present (of the pieces in a candidate), as in sep ... at
same('L38: permute of three optional sets, pieces = 2', '[a] {a}\n[b] {b}\n[c] {c}\n[p] permute(a?, b?, c?)\n  where pieces = 2\n', ['ab', 'ba', 'ac', 'ca', 'bc', 'cb'])
same('L38: pieces with the conditions on the pieces and on the text', '[a] {a}\n[b] {b, bb}\n[c] {c}\n[p] cross(a?, b?, c?)\n  sep {-}\n  where pieces >= 2 and b != "bb" and len < 5\n', ['a-b', 'a-c', 'b-c'])
same('L38: pieces in the where of the header of a cross', '[a] {a}\n[b] {b, bb}\n[p] cross(a?, b?) where(pieces = 1)\n', ['a', 'b', 'bb'])
same('L38: pieces under a cross that another cross uses (its concatenations)', '[a] {a}\n[b] {b}\n[c] {c}\n[p] permute(a?, b?, c?)\n  where pieces = 2\n[d] cross(p, {!})\n', ['ab!', 'ba!', 'ac!', 'ca!', 'bc!', 'cb!'])
r = run(['--sets', w('nf.txt', '[a] {a}\n[b] {b}\n[c] {c}\n[p] permute(a?, b?, c?)\n  where pieces = 2\n[d] cross(p, {!})\n'), '--list', '100', '--quiet', '--ram-budget', '0.000001'])
check('L38: pieces under a cross generated on the fly', r.returncode == 0 and sorted(r.stdout.split()) == ['ab!', 'ac!', 'ba!', 'bc!', 'ca!', 'cb!'], (r.returncode, r.stderr[-300:], r.stdout[:200]))
same('L38: pieces = 0, the empty text', '[a] {a}\n[b] {b}\n[p] cross(a?, b?)\n  where pieces = 0\n', [''])
r = run(['--sets', w('n.txt', '[a] {a}\n[b] {b}\n[c] {c}\n[p] cross(a?, b?, c?)\n  sep {"", -}\n  where pieces = 2\n'), '--count'])
check('L38: --count of n = 2: the 6 candidates after the conditions, 12 before', re.search(r'^candidates: 6$', r.stdout, re.M) and '12 before' in r.stderr, (r.stdout, r.stderr[-200:]))
same('SL18: pieces and the text in one condition', '[a] {a, bb}\n[p] cross(a?, a?)\n  where pieces = 1 or len = 2\n[q] cross(p, {!})\n', ['a!', 'bb!', 'aa!'])
err('L38: pieces in the where of a list', '[a] {a, bb} where(pieces = 1)\n', 'the condition can use only the text properties and predicates')
# ---- L22: sep NAME uses the elements of a declared set; the text of a word is written in a list
same('L22: sep NAME under a cross: the elements of the set', '[s] {"-", "_"}\n[l] {a, b}\n[w] cross(l, l)\n  sep s\n', ['a-a', 'a-b', 'b-a', 'b-b', 'a_a', 'a_b', 'b_a', 'b_b'])
same('L22: the set of separators is an ingredient: it is not a candidate on its own', '[s] {"-"}\n[l] {a}\n[w] cross(l, l)\n  sep s\n', ['a-a'])
same('L22: sep {NAME} is the text, also when a set has that name', '[s] {"-", "_"}\n[l] {a, b}\n[w] cross(l, l)\n  sep {s}\n\n[candidate] cross(s, w)\n', ['-asa', '-asb', '-bsa', '-bsb', '_asa', '_asb', '_bsa', '_bsb'])
err('L32: a word that is not a set is an error (the text is written in quotes)', '[l] {a, b}\n[w] cross(l, l)\n  sep x\n', "'x' is not the name of a set")
same('L22: the set is declared after the cross', '[l] {a}\n\n[s] {"-", "_"}\n\n\n[w] cross(l, l)\n  sep s', ['a-a', 'a_a'])
same('L22: the elements are those after the functions of the set', '[s] {x} uppercase\n[l] {a}\n[w] cross(l, l)\n  sep s\n', ['axa', 'aXa'])
same('L22: a name with spaces, in brackets', '[my seps] {"-", "+"}\n[l] {a}\n[w] cross(l, l)\n  sep [my seps]\n', ['a-a', 'a+a'])
same('L22: sep (s union {...})', '[s] {"-", "_"}\n[l] {a}\n[w] cross(l, l)\n  sep (s union {"."})\n', ['a-a', 'a_a', 'a.a'])
same('L22: lines of different kinds keep their order and add up', '[s] {"-", "+"}\n[l] {a}\n[w] cross(l, l)\n  sep {.}\n  sep s\n  sep {""}\n', ['a.a', 'a-a', 'a+a', 'aa'])
same('L22: sep NAME at COND, a set with one element', '[s] {"-"}\n[l] {a}\n[w] cross(l, l, l)\n  sep {""}\n  sep s at pos = 1\n', ['a-aa'])
same('S15: sep NAME at COND with a set of two elements: each one is tried, as under a pick', '[s] {"-", "_"}\n[l] {a}\n[w] cross(l, l, l)\n  sep s at pos = 1\n', ['a-aa', 'a_aa'])
same('S15: several sep ... at lines under a cross are alternative layouts, as under a pick', '[a] {x}\n[w] cross(a, a, a, a)\n  sep {-}\n  sep {/} at pos = 1\n  sep {/} at pos = 3\n', ['x/x-x-x', 'x-x-x/x'])
same('S15: the same lines under a pick', '[a] {x}\n[w] pick 4 from a with replacement\n  sep {-}\n  sep {/} at pos = 1\n  sep {/} at pos = 3\n', ['x/x-x-x', 'x-x-x/x'])
same('S15: a list after sep with at under a cross', '[a] {x}\n[w] cross(a, a, a)\n  sep {"/", "+"} at pos = 1\n', ['x/xx', 'x+xx'])
same('S15: a layout that holds at no joint is no alternative, unless none holds (the rule of the picks)', '[a] {x}\n[w] cross(a, a?, a)\n  sep {-}\n  sep {/} at pos = 1\n  sep {/} at pieces = 3 and pos = 2\n', ['x/x', 'x/x-x', 'x-x/x'])
same('S15: the same with a pick of 2 or 3', '[a] {x}\n[w] pick {2, 3} from a with replacement\n  sep {-}\n  sep {/} at pos = 1\n  sep {/} at pieces = 3 and pos = 2\n', ['x/x', 'x/x-x', 'x-x/x'])
err('S15: the sep ... at lines of a cross have the same separators, as under a pick', '[a] {x}\n[w] cross(a, a, a)\n  sep {-}\n  sep {/} at pos = 1\n  sep {+} at pos = 2\n', "the 'sep ... at' lines have different texts (line 4 has another one)")
same('H1: a set made by a cross gives its strings as separators', '[s] {-, +}\n[t] cross(s, s)\n[l] {a}\n[w] cross(l, l)\n  sep t\n', ['a--a', 'a-+a', 'a+-a', 'a++a'])
w('seps.txt', '-\n_\n')
same('L30: a set read from a file gives the separators (it is read into memory)', '[s] file(seps.txt)\n[l] {a}\n[w] cross(l, l)\n  sep s\n', ['a-a', 'a_a'])
err('L22: a text cannot give the separators', '[s] text(seps.txt, max = 1)\n[l] {a}\n[w] cross(l, l)\n  sep s\n', "line 4: sep s under 'w': 's' reads from a text")
err('L22: a set cannot be its own separator', '[l] {a}\n[w] cross(l, l)\n  sep w\n', "line 3: 'w' contains itself")
same('G1: after sep a set is written as everywhere', '[l] {a}\n[w] cross(l, l)\n  sep ((l) union {x})\n', ['aaa', 'axa'])
same('L24: count(column, in CLASS) under a cross: the characters of one piece', '[n] {anna, bob, ivo}\n[y] {1990, 1991}\n[c] cross(n, y)\n  where count(n, in vowels) > 1 and count(y, in {0}) = 0\n', ['anna1991', 'ivo1991'])
same('L24: count(column, in CLASS) with two columns in one condition', '[n] {anna, bob}\n[m] {ee, zz}\n[c] cross(n, m)\n  where count(n, in vowels) + count(m, in vowels) = 4\n', ['annaee'])
same('where under cross', '[a] {x, y}\n[t] cross(a, a)\n  where not like "%x%y%"\n  where len = 2\n', ['xx', 'yx', 'yy'])
same('in {..} e not in {..}', '[a] {x, y, z} where(in {x, y})', ['x', 'y'])
same('not in NAME (a declared set)', '[no] {y}\n[a] {x, y} where(not in no)', ['x'])
same('in (NAME) in parentheses', '[si] {y}\n[a] {x, y} where(in (si))', ['y'])
err('a set on its own is not a condition', '[a] {x} where({x})', 'line 1, column 15: syntax error')
err('a declared set on its own is not a condition', '[no] {y}\n[a] {x} where(not no)\n\n[candidate] cross(no, a)', "line 2, column 19: 'no' is not a value")
# if is not a word of the language: a name like any other, followed by what cannot follow a name
err('if ... then ... else in a where of a set', '[a] {xyz} where(if len > 1 then like "x%" else true)\n', 'line 1, column 20: syntax error')
err('if ... then (implication) in a where of a set', '[a] {xyz} where(if len > 1 then like "x%")\n', 'line 1, column 20: syntax error')
err('if as a number inside a function argument of a pick', '[w] {a, b}\n[h] pick 2 from w\n  where sum(if like "a%" then 2 else 0) >= 2\n', 'line 3, column 26: syntax error')
err('if in the rules of a pick', '[w] {a, b}\n[h] pick 2 from w\n  where if count(in {a}) >= 1 then count(in {b}) >= 1\n', 'line 3, column 12: syntax error')
err('if in the candidate', '[a] {x}\n[candidate] cross(a)\n  where if len > 1 then like "x%"\n', 'line 3, column 12: syntax error')
same('case when in place of if ... then ... else (a number)', '[w] {a, b, c}\n[h] pick 2 from w\n  where sum(case when like "a%" then 2 else 0 end) >= 2\n', ['ab', 'ac', 'ba', 'ca'])
same('not A or B in place of if A then B', '[a] {xyz, abc, b} where(not len > 1 or like "x%")', ['b', 'xyz'])
err('the implication no longer exists', '[a] {xyz} where(len > 1 => len > 2)\n', 'line 1, column 25: syntax error')
same('union: the elements of two sets', '[a] {x, y}\n[b] {y, z}\n[u] a union b\n', ['x', 'y', 'z'])
same('union with a list and functions after it', '[a] {x}\n[u] a union {q} uppercase\n', ['x', 'q', 'X', 'Q'])
same('copy: [c] name', '[a] {x}\n[c] a reverse\n', ['x'])
same('a set in parentheses in a union', '[a] {x, y}\n[u] (a where not in {y}) union (a uppercase)\n', ['x', 'X', 'Y', 'y'])
same('a set in parentheses in a cross', '[v] {A, K}\n[s] {h}\n[d] cross((v where not in {K}), s)\n', ['Ah'])
same('where without parentheses at the end', '[a] {x, yz} uppercase where len > 1\n', ['yz', 'YZ'])
same('where not in of a set defined later', '\n[no] {y}\n\n\n[a] {x, y} where not in no', ['x'])
same('where in of a file set', '[f] file(%s)\n[a] {x, y} where in f\n' % w('list.txt', 'y\nz\n'), ['y'])
same('union with a file set (streamed)', '[f] file(%s)\n[a] f union {q}\n' % w('list2.txt', 'y\nz\n'), ['y', 'z', 'q'])
err('union without the second set', '[a] {x}\n[u] a union\n', 'line 2, column 12: syntax error')
err('distinct is written as a function', '[a] distinct {x}\n', 'line 1, column 5: syntax error')
err('a set cannot use itself in a condition', '[a] {x} where not in a\n', "line 1, column 22: 'a' contains itself")
same('two tail lines add up (L11)', '[a] {x}\n[candidate] cross(a)\n  tail {"", "!"}\n  tail {!}\n  tail {?}\n', ['x', 'x!', 'x?'])
# ---- counts (min, max)
same('H5-u: remove(1, 1) adds its results to the element', '[a] {abc} remove(1, 1)', ['abc', 'ab', 'ac', 'bc'])
same('H5-u: remove(1, 1) only: without the original', '[a] {abc} remove(1, 1) only', ['ab', 'ac', 'bc'])
same('remove(0, 1) = remove(1)', '[a] {abc} remove(0, 1)', ['abc', 'ab', 'ac', 'bc'])
# H5-u: one rule for every function: it adds its results to the element (after it, in the order of --list), only puts them in its place; also is not a word any more
def seq(name, text, expected):
    r = run(['--sets', w('q.txt', text), '--list', '100000', '--quiet']); out = [unescape(l) for l in r.stdout.splitlines()]
    check(name, r.returncode == 0 and out == expected, (r.returncode, r.stderr[-300:], out[:20], expected[:20]))
for hdr, want in (('{1990} right(2)', ['1990', '90']), ('{1990} right(2) only', ['90']), ('{abcd} left(len / 2)', ['abcd', 'ab']), ('{abcde} right(len - len / 2)', ['abcde', 'cde']),
                  ('{abcd} left(len / 2) only', ['ab']), ('{abcde} left(len / 2) only', ['ab']), ('{abc} substring(2)', ['abc', 'ab', 'bc']), ('{abc} substring(2) only', ['ab', 'bc']),
                  ('{ab1c} classes(D = in digits) extract(count(in D) = 1)', ['ab1c', '1']), ('{ab1c} classes(D = in digits) drop(count(in D) = 1)', ['ab1c', 'abc']),
                  ('{ab1c} classes(D = in digits) drop(count(in D) = 1) only', ['abc']), ('{ab} uppercase remove(1, 1)', ['ab', 'AB', 'a', 'b', 'A', 'B']),
                  ('{ab, abcd} left(len - 3)', ['ab', 'abcd', 'a']), ('{ab, abcd} left(len - 3) only', ['a']),
                  ('{abcd, a} remove(1, len - 2)', ['abcd', 'a', 'abc', 'abd', 'ab', 'acd', 'ac', 'ad', 'bcd', 'bc', 'bd', 'cd']),
                  ('{abcd, a} remove(1, len - 2) only', ['abc', 'abd', 'ab', 'acd', 'ac', 'ad', 'bcd', 'bc', 'bd', 'cd']), ('{sat, a} leet(1, len / 2)', ['sat', 'a', 'sa7', 's4t', '5at'])):
    seq('H5-u: [w] ' + hdr, '[w] ' + hdr + '\n', want)
same('H5-u: remove(0, 1) only keeps the original (zero changes)', '[a] {abc} remove(0, 1) only', ['abc', 'ab', 'ac', 'bc'])
same('H5-u: swap(2, 2) only: only what needs two swaps', '[a] {abc} swap(2, 2) only', ['bca', 'cab'])
same('H5-u: swap(2, 2) adds them to the element', '[a] {abc} swap(2, 2)', ['abc', 'bca', 'cab'])
same('swap(0, 2, 1): adjacent swaps', '[a] {abc} swap(0, 2, 1)', ['abc', 'bac', 'acb', 'bca', 'cab'])
same('leet(all) = leet', '[a] {sa} leet(0, 1000)', ['sa', '5a', 's4', '54'])
same('H5-u: swapcase(1, 1) only', '[a] {ab} swapcase(1, 1) only', ['Ab', 'aB'])
same('H5-u: swapcase(1, 1) with the element', '[a] {ab} swapcase(1, 1)', ['ab', 'Ab', 'aB'])
same('H5-u: replace(1, 1, {..}) only: a single replacement', '[a] {aa} replace(1, 1, {a => 4}) only', ['4a', 'a4'])
same('H5-u: replace(1, 1, {..}) with the element', '[a] {aa} replace(1, 1, {a => 4})', ['aa', '4a', 'a4'])
for form, want in (('replace({a => 0, a => 1})', ['aa', '11']), ('replace(1, {a => 0, a => 1})', ['aa', '1a', 'a1']), ('replace(1, 1, {a => 0, a => 1}) only', ['1a', 'a1']),      # E14
                   ('replace(0, 1000, {a => 0, a => 1})', ['aa', '1a', 'a1', '11']), ('replace({a => 0, aa => X, a => 1})', ['aa', 'X'])):
    same('E14: of two rules with the same left side the last one wins: ' + form, '[a] {aa} %s\n' % form, want)
same('substring(2, all)', '[a] {abcd} substring(3, 1000)', ['abc', 'bcd', 'abcd'])
same('repeat(2, 3)', '[a] {ab} repeat(2, 3)', ['ab', 'abab', 'ababab'])
err('max less than min', '[a] {abc} remove(3, 1)', 'expected min <= max')
same('SL5: no change, no distance, no pieces: the element as it is', '[a] {abc} remove(0, 0) only remove(0) only swap(1, 1, 0) insert(0, {x}) only rotate(0) only', ['abc'])
err('at most 8 insertions', '[a] {abc} insert(0, 1000, {x})', "'insert': at most 8")
err('SL4: all is no word of the language', '[a] {abc} remove(all)', "unknown name 'all'")
err('substring without arguments', '[a] {abc} substring()', "'substring': wrong number of arguments")
# ---- deaccent
same('deaccent: accents, ß, æ, combining accent', '[a] {Café, Élan, straße, Æther, école, plain} deaccent',
     ['Caf\u00e9', 'Cafe', '\u00c9lan', 'Elan', 'stra\u00dfe', 'strasse', '\u00c6ther', 'AEther', 'e\u0301cole', 'ecole', 'plain'])
same('deaccent only', '[a] {Café, plain} deaccent only', ['Cafe', 'plain'])
same('deaccent() with empty parentheses', '[a] {nè} deaccent()', ['n\u00e8', 'ne'])
# ---- sections
L = '[a] {x, ab, abc, abcd}\n[candidate] cross(a, {-})\n  where %s\n'
for cond, want in (('len != 3', ['x-', 'abc-', 'abcd-']), ('3 != len', ['x-', 'abc-', 'abcd-']), ('not len = 3', ['x-', 'abc-', 'abcd-']), ('len = 3', ['ab-']), ('4 > len', ['x-', 'ab-']), ('len > 2 and len != 4', ['ab-', 'abcd-']),
                   ('len in {2, 5}', ['x-', 'abcd-']), ('len in {2, 3}', ['x-', 'ab-']), ('len not in {3, 4}', ['x-', 'abcd-']), ('len < 3 or len > 4', ['x-', 'abcd-']), ('len <= 0', []), ('len - 1 = 2', ['ab-'])):
    same('a condition on len under the candidate: ' + cond, L % cond, want)
same('[@length] min = e max =', '[a] {ab, abc, abcd}\n[candidate] cross(a)\n  where len >= 3 and len <= 3\n', ['abc'])
err('the candidate spaces = true is no longer an entry (spaces is not a word of the language: G6)', '[a] {ab, c}\n[candidate] cross(a)\n  spaces = true\n', 'line 3, column 3: syntax error')
# ---- [@renders]: chains of functions on the whole candidate, read by the module; --list does not apply them, --count counts them as trials
same('[@renders] does not change the candidates', '[a] {ab, c}\n[@renders]\nraw\ninterleave(1, " ")\nmd5 uppercase\n', ['ab', 'c'])
r = run(['--sets', w('r.txt', '[a] {ab}\n[@renders]\nraw\ninterleave(1, " ")\nsha1 reverse left(len / 2)\n'), '--explain', '--count'])
check('[@renders]: three chains, listed by --explain', r.returncode == 0 and 'renders: raw, interleave(1, " "), sha1 reverse left(len/2)' in r.stderr, r.stderr[-300:])
r = run(['--sets', w('r1.txt', '[a] {ab}\n[@renders]\nraw, rotate (1) interleave(1, "#"),\n  sha256\nMD5   Uppercase\n'), '--explain', '--count'])
check('[@renders]: chains with a comma between them, a word in capitals', r.returncode == 0 and 'renders: raw, rotate(1) interleave(1, "#"), sha256, md5 uppercase\n' in r.stderr, r.stderr[-300:])
err('[@renders] a comma with nothing after it', '[a] {x}\n[@renders]\nraw,\n', 'line 3, column 5: syntax error')
err('[@renders] a set after a comma', '[a] {x}\n[@renders]\nraw, {b}\n', 'line 3, column 6: syntax error')
err('[@renders] unknown word', '[a] {x}\n[@renders]\nsha256 bogus\n', 'line 3, column 8: syntax error')
err('[@renders] a chain written twice', '[a] {x}\n[@renders]\nsha256 uppercase\nsha256 uppercase\n', "written twice")
err('[@renders] raw with something after it', '[a] {x}\n[@renders]\nraw uppercase\n', "'raw' is a render on its own")
# D2: two [@renders] sections add up, a chain written twice across them is still an error
r = run(['--sets', w('r2.txt', '[a] {ab}\n[@renders]\nraw\n[candidate] cross(a)\n  sep {-}\n\n[@renders]\nsha256 # the second section\n'), '--explain', '--count'])
check('D2: two [@renders] sections add up', r.returncode == 0 and 'renders: raw, sha256\n' in r.stderr, r.stderr[-300:])
err('D2: a chain written twice in two sections', '[a] {x}\n[@renders]\nsha256\n[@renders]\nsha256\n', 'sets: line 5: [@renders]: the render \'sha256\' is written twice')
err('D2: a section with no render', '[a] {x}\n[@renders]\n# nothing\n', 'sets: line 2: [@renders] enables no render')
# A4: a text argument is read as an element of a list: ' " # inside a bare text are characters, quotes go around the whole text
same("A4: interleave(1, a text), as {don't}", "[w] {ab} interleave(1, \"don't\") only", ["adon'tb"])
same('A4: interleave(1, a text), as {a#b}', '[w] {ab} interleave(1, "a#b") only', ['aa#bb'])
same('A4: pad(4,"#")', '[w] {ab} pad(4,"#") only', ['ab##'])
same("A4: dates with a format with a quote inside", "[w] dates(2024-01-01, 2024-01-02, DD'MM)\n", ["01'01", "02'01"])
err('A4: a text after the closing quote, as in a list', '[w] {ab} interleave(1, "a"b) only', 'line 1, column 27: syntax error')
# I9: cross, permute, range and dates where a set goes, also without the parentheses around them
same('I9: pick 2 from range(1, 3)', '[p] pick 2 from range(1, 3)\n', ['12', '13', '21', '23', '31', '32'])
same('I9: cross(cross(a, b), a)', '[a] {x}\n[b] {y}\n[c] cross(cross(a, b), a)\n', ['xyx'])
same('I9: cross(permute(a, b), a)', '[a] {x}\n[b] {y}\n[c] cross(permute(a, b), a)\n', ['xyx', 'yxx'])
same('I9: a union range(1, 2)', '[a] {x}\n[c] a union range(1, 2)\n', ['x', '1', '2'])
same('I9: change(1, range(0, 1))', '[w] {ab} change(0, 1, range(0, 1))', ['ab', 'a0', 'a1', '0b', '1b'])
same('I9: in cross({A}, {h})', '[w] {Ah, Kd} where in cross({A}, {h})\n', ['Ah'])
same('[@renders] raw() is raw, as uppercase() is uppercase', '[a] {ab}\n[@renders]\nraw()\nsha256\n', ['ab'])
err('[@renders] raw with an argument', '[a] {x}\n[@renders]\nraw(1)\n', "'raw' is a render on its own")
for cond, frag in (('count(len = 1, len = 2, len) = 1', 'count(): too many arguments'), ('sum(len, len = 1, len) = 1', 'sum(): too many arguments'),
                   ('first(len = 1, len = 2)', 'first(): too many arguments'), ('adjacent(len = 1, len = 2, len = 3)', 'adjacent(): too many arguments')):
    err('too many arguments: ' + cond, '[w] {ab, c}\n[p] pick 2 from w\n  where %s\n' % cond, frag)        # the use of the function, not "missing ')'"
err('too many arguments: count of a text', '[w] {ab} where(count(vowels, digits) = 1)', 'count(): too many arguments')
err('[@renders] interleave without arguments', '[a] {x}\n[@renders]\ninterleave\n', "line 3, column 1: [@renders]: 'interleave' takes its arguments in parentheses")
err('[@length] no longer exists', '[a] {x}\n[@length]\nmin = 3\n', 'line 2, column 1: syntax error')
err('the candidate wants where lines', '[a] {x}\n[candidate] cross(a)\n  len > 3\n', 'line 3, column 3: syntax error')
same('the candidate with conditions beyond the length', '[a] {ab, abc, ab1}\n[candidate] cross(a)\n  where len >= 3\n  where count(in digits) = 0\n', ['abc'])
same('the candidate two upper bounds on len: the tightest wins, whatever the order', '[a] {a, ab, abc, abcd}\n[candidate] cross(a)\n  where len <= 3\n  where len <= 2\n', ['a', 'ab'])
same('the candidate two upper bounds on len, the wider one last', '[a] {a, ab, abc, abcd}\n[candidate] cross(a)\n  where len <= 2\n  where len <= 3\n', ['a', 'ab'])
same('the candidate two lower bounds on len', '[a] {a, ab, abc, abcd}\n[candidate] cross(a)\n  where len >= 3\n  where len >= 2\n', ['abc', 'abcd'])
err('the old form directions: forward', '[a]\nx\n[candidate] cross(a)\n  directions: forward\n', 'line 4, column 13: syntax error')
err('L40: the old form directions = both', '[a]\nx\n[candidate] cross(a)\n  directions = both\n', 'line 4, column 14: syntax error')
err('L40: [@filters] is no longer a section', '[a] {x}\n[@filters]\nwhere len > 3\n\n[candidate] cross(a, [@filters])\n', 'line 2, column 1: syntax error')
err('L11: the role separator is no longer a word: a copy of a set with that name', '[a] {x}\n[s] separator\n-\n', 'line 3, column 1: syntax error')
err('L11: the role tail is no longer a word: a second source', '[a] {x}\n[t] tail {"!"}\n', 'syntax error')
same('L11: sep and tail lines in the candidate: the separators and the tails, exactly those', '[name] {anna, bob}\n[year] {1990}\n[candidate] cross(name, year)\n  sep {"", "-", "_"}\n  tail {"", "!"}\n', ['anna1990', 'anna1990!', 'bob1990', 'bob1990!', 'anna-1990', 'anna-1990!', 'bob-1990', 'bob-1990!', 'anna_1990', 'anna_1990!', 'bob_1990', 'bob_1990!'])
same('L11: without "" every candidate has a separator and a tail', '[name] {anna, bob}\n[year] {1990}\n[candidate] cross(name, year?)\n  sep {-}\n  tail {!}\n', ['anna!', 'bob!', 'anna-1990!', 'bob-1990!'])
same('L11: sep NAME and tail NAME: the elements of a set after its functions, an ingredient', '[s] {"-", "+"} where not in {"+"}\n[t] {x} uppercase only\n[a] {a}\n[b] {b}\n[candidate] cross(a, b)\n  sep s\n  tail t\n', ['a-bX'])
same('S15: sep ... at lines in the candidate: alternative layouts, a list of separators of at', '[a] {x}\n[b] {y}\n[c] {z}\n[d] {w}\n[candidate] cross(a, b, c, d)\n  sep {-}\n  sep {"/", "+"} at pos = 1\n  sep {"/", "+"} at pos = 3\n', ['x/y-z-w', 'x+y-z-w', 'x-y-z/w', 'x-y-z+w'])
same('S15: in the candidate a layout that holds at no joint is no alternative (the rule of the picks)', '[a] {x}\n[b] {y}\n[c] {z}\n[candidate] cross(a, b?, c)\n  sep {-}\n  sep {/} at pos = 1\n  sep {/} at pieces = 3 and pos = 2\n', ['x/z', 'x/y-z', 'x-y/z'])
same('S15: in the candidate with a floating set and both directions', '[a] {x}\n[b] {y}\n[f] {F}\n[candidate] cross(a, b, floating(f?))\n  sep {-}\n  sep {/} at pos = pieces - 1\n  directions both\n', ['x/y', 'y/x', 'F-x/y', 'x-F/y', 'x-y/F', 'F-y/x', 'y-F/x', 'y-x/F'])
err('S15: the sep ... at lines of the candidate have the same separators', '[a] {x}\n[b] {y}\n[candidate] cross(a, b)\n  sep {/} at pos = 1\n  sep {+} at pos = 1\n', "the 'sep ... at' lines have different texts (line 4 has another one)")
err('L11: a tail takes no at', '[a] {x}\n[candidate] cross(a)\n  tail {!} at pos = 1\n', 'line 3, column 12: syntax error')
err('the candidate: its columns are its components, as in a cross (a set that is not one is not a value)', '[moon] {zz}\n[first] {ab, cd}\n[candidate] cross(first)\n  where first = moon\n\n[candidate2] cross(moon, candidate)\n', "line 4, column 17: 'moon' is not a value")
for word in ('sep', 'tail'):                                 # E22: the message of the set of a line says the word of the line
    for line, msg in (('%s c', "%s c under 'candidate': 'c' takes its elements from a pick"), ('%s x', "%s x under 'candidate': 'x' is not the name of a set")):
        err('E22: %s' % (line % word), '[p] {x, y}\n[c] pick 1 from p\n[w] {a}\n[candidate] cross(c, w)\n  %s\n' % (line % word), msg % word)
    r = run(['--sets', w('e.txt', '[p] {x, y}\n[c] pick 1 from p\n[w] {a}\n[candidate] cross(c, w)\n  %s (p where len > 1)\n' % word), '--count'])   # E28: a set with no elements is the empty set
    check('E28: %s (p where len > 1): the empty set, with its warning' % word, r.returncode == 0 and "line 5: '%s' is the empty set" % word in r.stderr and 'candidates: 0' in r.stdout, (r.returncode, r.stderr[-300:]))
def same_count(name, text, expected):     # --count is a formula of its own: it must give as many candidates as --list
    same(name, text, expected)
    r = run(['--sets', w('c.txt', text), '--count', '--quiet']); m = re.search(r'^candidates: (\d+)$', r.stdout, re.M)
    check(name + ': --count', r.returncode == 0 and bool(m) and int(m.group(1)) == len(expected), (r.returncode, r.stderr[-300:]))
# L44: tail and directions both under a cross that is not the candidate: a text after the last piece without a separator, the fixed components in the reverse order
# too; the same in memory and generated on the fly
NEST = '[a] {x, y}\n[b] {1}\n[f] {F}\n[c] cross(a, b, floating(f?))\n  sep {-}\n  tail {"", "!"}\n  directions both\n[candidate] cross(c, {Z})\n'
NEST_WANT = [o + t + 'Z' for a in 'xy' for o in ['-'.join(p) for p in ([a, '1'], ['F', a, '1'], [a, 'F', '1'], [a, '1', 'F'], ['1', a], ['F', '1', a], ['1', 'F', a], ['1', a, 'F'])] for t in ('', '!')]
same_count('a nested cross with tail and directions both', NEST, NEST_WANT)
r = run(['--sets', w('n.txt', NEST), '--list', '100', '--quiet', '--ram-budget', '0.000001'])
check('a nested cross with tail and directions both, generated on the fly: the same candidates', sorted(unescape(l) for l in r.stdout.splitlines()) == sorted(NEST_WANT), (r.returncode, r.stderr[-300:]))
# S15: two 'sep ... at' lines under a nested cross are two alternative layouts, each with every separator of 'at': in memory and generated on the fly, listed and counted
SEPAT = '[a] {x}\n[b] {y}\n[c] {z}\n[n] cross(a, b, c)\n  sep {-}\n  sep {"/", "+"} at pos = 1\n  sep {"/", "+"} at pos = 2\n[candidate] cross(n, {!})\n'
SEPAT_WANT = ['x/y-z!', 'x+y-z!', 'x-y/z!', 'x-y+z!']
same_count('two layouts of sep ... at in a nested cross', SEPAT, SEPAT_WANT)
LAZY = ['--sets', w('sa.txt', SEPAT), '--ram-budget', '0.000001']                # (the note says that it is generated on the fly: no --quiet)
r = run(LAZY + ['--list', '100']); check('two layouts of sep ... at in a nested cross, generated on the fly', 'generated on the fly' in r.stderr and sorted(r.stdout.split()) == sorted(SEPAT_WANT), (r.returncode, r.stderr[-300:], r.stdout[-200:]))
r = run(LAZY + ['--count']); m = re.search(r'(\d+) candidates?\b', r.stderr + r.stdout)
check('two layouts of sep ... at in a nested cross, generated on the fly: --count', r.returncode == 0 and bool(m) and int(m.group(1)) == len(SEPAT_WANT), (r.returncode, r.stderr[-300:]))
# L44-g: the functions written after the cross of the candidate are applied to each candidate as to an element of a set (uppercase adds, uppercase only replaces, a
# function of several strings adds them all, each variant once), before its where lines and its window; --count counts the variants
FN = '[n] {diana}\n[s] {rossi, 1990}\n[c] cross(n, s)\n  sep {"", "-"}\n  %s\n%s'
same_count('the functions of the candidate: uppercase adds', FN % ('uppercase', ''), ['dianarossi', 'DIANAROSSI', 'diana-rossi', 'DIANA-ROSSI', 'diana1990', 'DIANA1990', 'diana-1990', 'DIANA-1990'])
same_count('the functions of the candidate: uppercase only replaces', FN % ('uppercase only', ''), ['DIANAROSSI', 'DIANA-ROSSI', 'DIANA1990', 'DIANA-1990'])
same_count('the functions of the candidate: before its where lines', FN % ('uppercase', '  where like "D%" and len < 10\n'), ['DIANA1990'])
same_count('the functions of the candidate: a function of several strings', '[n] {ab}\n[s] {1}\n[c] cross(n, s) leet(0, 1000)\n', ['ab1', '4b1'])
same_count('the functions of the candidate: a variant equal to the candidate is tried once', '[n] {12}\n[s] {ab}\n[c] cross(n, s) uppercase\n', ['12ab', '12AB'] )
same_count('the functions of the candidate: on a number, uppercase gives nothing new', '[n] {12}\n[s] {3}\n[c] cross(n, s) uppercase\n', ['123'])
same_count('L47-b: in the candidate a where(...) before the functions names a column', '[l] {a, b}\n[m] {1}\n[c] cross(l, m) where(l = "a") uppercase\n', ['a1', 'A1'])
same_count('L47-b: in the candidate a where(...) before the functions, on pieces and on the text', '[l] {a, b}\n[m] {1}\n[c] cross(l?, m) where(pieces = 2 and l != "b" and len = 2) uppercase\n  where like "%1"\n', ['a1', 'A1'])
# L47-c: a where(...) written after a function of the header of a cross names the columns as the where line written there; its conjuncts on the columns and on n are
# checked on the pieces, those on the text where it is written (none, under a set too: the two forms are worth the same)
L47C = '[a] {x, y}\n[b] {1, 2}\n[c] cross(a, b%s) uppercase %s\n%s'
for wh, line, want in (('where(b = "1")', '', ['x1', 'X1', 'y1', 'Y1']), ('', '  where b = "1"\n', ['x1', 'X1', 'y1', 'Y1']),
                       ('where(b = "1" and like "X%") lowercase', '', ['X1', 'x1']), ('where(b = "1") lowercase where(a = "x")', '', ['x1', 'X1'])):
    same_count('L47-c: the candidate, %s' % (wh or line.strip()), L47C % ('', wh, line), want)
    same('L47-c: used by another set, %s' % (wh or line.strip()), L47C % ('', wh, line) + '[d] cross(c, {!})\n', [v + '!' for v in want])
same_count('L47-c: pieces in a where(...) after a function', L47C % ('?', 'where(pieces = 2 and b = "1")', ''), ['x1', 'X1', 'y1', 'Y1'])
same('L47-c: pieces in a where(...) after a function, used by another set', L47C % ('?', 'where(pieces = 2 and b = "1")', '') + '[d] cross(c, {!})\n', ['x1!', 'X1!', 'y1!', 'Y1!'])
same_count('L47-c: sep in a where(...) after the functions of the candidate', '[a] {x}\n[b] {1}\n[c] cross(a, b)\n  sep {"", -}\n  uppercase where(sep = "-")\n', ['x-1', 'X-1'])
same('SL18: a where after a function that names a column and the whole text', '[a] {x, yy}\n[b] {1, 23}\n[c] cross(a, b) uppercase where(b = "1" or like "Y%")\n[d] cross(c, {!})\n', ['x1!', 'X1!', 'yy1!', 'YY1!', 'YY23!'])
# E32: the sets that the functions of the candidate name have their elements (in NAME, count(in NAME), change(K, NAME)), before the functions and after them, as under a
# cross that another set uses
E32 = '[big] {a1}\n[l] {a, b}\n[m] {1}\n[c] cross(l, m) %s\n%s'
for fn, want in (('uppercase where(not in big)', ['A1', 'b1', 'B1']), ('where(not in big) uppercase', ['b1', 'B1']), ('uppercase where(count(in big) = 0)', ['A1', 'b1', 'B1']),
                 ('repeat(count(in big) + 1) only', ['a1a1', 'b1']), ('change(0, 1, x) only where(not in big)', ['aZ', 'Z1', 'b1', 'bZ', 'Z1'])):
    x = '[x] {Z}\n' if 'x)' in fn else ''
    same_count('E32: the candidate, %s' % fn, x + E32 % (fn, ''), want)
    same('E32: the same cross used by another set, %s' % fn, x + E32 % (fn, '[d] cross(c, {!})\n'), sorted(set(v + '!' for v in want)))
err('E32: change(K, NAME) in the candidate checks its set', '[x] {Z, ab}\n[l] {a}\n[m] {1}\n[c] cross(l, m) change(0, 1, x) only\n', "every element of 'x' must be ONE character (found \"ab\")")
err('E34: an error in the functions of the candidate written as a cross names it', '[x] {Z, ab}\n[l] {a}\n[m] {1}\n[c] cross(l, m) change(0, 1, x) only\n', "line 4: change(..., x) in 'c': every element")
same_count('L11: --count with sep ... at in the candidate: the separators of a candidate depend on its number of pieces', '[a] {x}\n[b] {y}\n[c] {z}\n[candidate] cross(a, b?, c)\n  sep {"-", "_"}\n  sep {/} at pos = 1\n',
           ['x/z', 'x/y-z', 'x/y_z'])
same_count('L11: --count without the empty separator: empty pieces joined by "-" are not the empty text', '[a] {"", x}\n[b] {"", y}\n[candidate] cross(a, b)\n  sep {-}\n', ['-', '-y', 'x-', 'x-y'])
same_count('L11: --count without the empty tail: empty pieces with the tail "!" are not the empty text', '[a] {"", x}\n[b] {"", y}\n[candidate] cross(a, b)\n  sep {""}\n  tail {!}\n', ['!', 'y!', 'x!', 'xy!'])
# ---- the old syntax is rejected with normal errors
# a word that is not a set (case, cap, tail2) makes the header a copy of a set: the line under it goes on with the header (L57), where a second operand is an error
UNION_LINES = 'syntax error'
for hdr, frag in (('case', UNION_LINES), ('cap', UNION_LINES), ('distinct', 'line 2, column 5: syntax error'), ('alt g', 'syntax error'),
                  ('as a', 'syntax error'), ('range 1..5', 'line 2, column 5: syntax error'), ('case(1)', 'line 2, column 5: syntax error'),
                  ('remove 1', 'line 2, column 5: syntax error'), ('insert(1, {"x"}) tail2', UNION_LINES)):
    err('old syntax: ' + hdr, '[a] {x}\n[b] %s\ny\n' % hdr, frag)


# ---- unions read part after part (N12: copies and unions of 'file' sets with functions of their own; N11: unions that do not fit in the memory limit)
open(os.path.join(WORK, 'u1.txt'), 'w').write('urn\nsun\nmap\n'); open(os.path.join(WORK, 'u2.txt'), 'w').write('abc\nde\n')
same('a copy of a file set with functions of its own', '[y] file(u1.txt)\n[x] y reverse\n', ['urn', 'nru', 'sun', 'nus', 'map', 'pam'])
same('a union of files with functions and the where of the union (as in memory)', '[x] (file(u1.txt) capitalize) union (file(u2.txt)) union {zz} reverse where len >= 3\n',
     ['urn', 'Urn', 'nru', 'nrU', 'sun', 'Sun', 'nus', 'nuS', 'map', 'Map', 'pam', 'paM', 'abc', 'cba'])
same('a nested union with a file set', '[y] file(u1.txt)\n[x] (y reverse where like "%u%") union {zz} capitalize\n', ['urn', 'nru', 'Urn', 'Nru', 'sun', 'nus', 'Sun', 'Nus', 'zz', 'Zz'])
same('the same file set in two parts of the union', '[y] file(u1.txt)\n[x] (y where like "u%") union (y capitalize where not like "u%")\n', ['urn', 'Urn', 'sun', 'Sun', 'map', 'Map'])
same('L30: distinct on a union with a file set: the file is read into memory', '[y] file(u1.txt)\n[x] distinct(y union {sun, a})\n', ['urn', 'sun', 'map', 'a'])
err('distinct on a union with a text', '[y] text(u1.txt, max = 2)\n[x] distinct(y union {a})\n', "'y' reads from a text (streamed) and cannot be a component")
err('a component of a cross that reads from a text', '[w] text(u1.txt, max = 2)\n[t] cross(w, w)\n', "'w' reads from a text (streamed) and cannot be a component")
big = '[a] {' + ', '.join('w%03dsaeio' % i for i in range(60)) + '} leet(0, 1000) swapcase\n[b] {' + ', '.join('v%03dtoas' % i for i in range(60)) + '} leet(0, 1000) reverse\n'
txt = big + '[x] (a where like "%1%") union b union {zz} capitalize where len >= 3\n[n] {1}\n[c] cross(x, n)\n'
r1 = run(['--sets', w('lz.txt', txt), '--list', '10000000', '--quiet']); r2 = run(['--sets', w('lz.txt', txt), '--list', '10000000', '--ram-budget', '0.01'])
check('a union that does not fit in the budget: generated on the fly part after part, the same candidates', r1.returncode == 0 and r2.returncode == 0 and sorted(r1.stdout.split()) == sorted(r2.stdout.split())
      and "note: 'x' (union): its parts do not fit" in r2.stderr and 'read part after part, each one generated on the fly' in r2.stderr, (r1.returncode, r2.returncode, r2.stderr[-300:]))
# B4e-4: a union is read part after part when no other set uses its parts, as the sets cite them and not as their text: in memory and with a limit where nothing fits, a name
# written only as a text, an element, in a set or a cross switched off, or inside the joined where lines of the candidate reads the union part after part as without it (the same
# candidates, the copies of the parts tried again); a set that cites a part (a condition, a component, a pool, sep, change) keeps the union in memory, where it does not fit
UB = '[a] {range(1, 3000)} reverse\n[b] {range(2001, 5000)} reverse\n'
def planes(text):
    p = w('b4e4.txt', UB + text); m = run(['--sets', p, '--list', '100000', '--quiet']); l = run(['--sets', p, '--list', '100000', '--ram-budget', '0.02'])
    return m, l, 'read part after part, each one generated on the fly' in l.stderr
for name, text in (('the union alone', '[u] a union b\n'), ('an element written like a part, in a set switched off', '[u] a union b\n[z]! {a, q}\n'),
                   ('an element written like a part, in a set that is a piece', '[u] a union b\n[t] {a, x}\n\n[candidate] cross(u, t)'), ('a cross switched off', '[u] a union b\n[c]! cross({x}, a)\n'),
                   ('a set switched off that cites a part', '[u] a union b\n[z]! {1}\n  where in a\n'), ('the letter of a part in a pattern of the candidate', '[u] a union b\n[candidate] cross(u)\n  where not like "%ab%"\n'),
                   ('a part called a, and two where lines of the candidate (the "and" that joined them)', '[u] a union b\n[candidate] cross(u)\n  where len > 1\n  where len < 50\n')):
    m, l, lazy = planes(text)
    check('B4e-4: %s: read part after part, the same candidates as in memory' % name, m.returncode == 0 and l.returncode == 0 and lazy and sorted(set(l.stdout.split())) == sorted(m.stdout.split()),
          (m.returncode, l.returncode, lazy, l.stderr[-300:]))
for name, text in (('a condition of another set', '[u] a union b\n[c] {1, 2, 3000}\n  where in a\n\n[candidate] cross(u, c)\n'), ('a condition of another set, a part cited inside the union too', '[u] a union (b where not in a)\n[c] {1, 2, 3000}\n  where in a\n\n[candidate] cross(u, c)\n'),
                   ('the candidate', '[u] a union b\n[candidate] cross(u)\n  where in a\n'), ('a component of a cross', '[u] a union b\n[c] cross({x}, a)\n\n[candidate] cross(u, c)'), ('a copy', '[u] a union b\n[k] a\n\n[candidate] cross(u, k)'),
                   ('a pool', '[u] a union b\n[p] pick 1 from a\n\n[candidate] cross(u, p)'), ('sep', '[u] a union b\n[c] cross({x}, {y})\n  sep a\n\n[candidate] cross(u, c)\n')):
    m, l, lazy = planes(text)
    check('B4e-4: a part used by %s: the union stays in memory (it does not fit)' % name, m.returncode == 0 and l.returncode == 2 and not lazy and 'fit in the memory limit' in l.stderr,
          (m.returncode, l.returncode, lazy, l.stderr[-300:]))


# ---- N1: under cross(...) the name of a component is its column (conditions on one column filter that component before the concatenations)
same('columns: numbers and text', '[name] {anna, bob, carol}\n[year] {1985, 1990, 2001, x99}\n[c] cross(name, year) where year >= 1990 and name != "bob" and len <= 10\n',
     ['anna1990', 'anna2001', 'carol1990', 'carol2001'])
same('columns: like on the column and in NAME', '[name] {anna, bob}\n[year] {1985, 1990, 2001}\n[recent] {2001, 1990}\n[c] cross(name, {"-"}, year)\nwhere year in recent and name like "a%"\n', ['anna-1990', 'anna-2001'])
same('columns: a non-numeric value makes the comparison false', '[v] {7, x, 12}\n[c] cross(v, {"!"}) where v < 10\n', ['7!'])
same('L49-b: a condition on a column and on the whole text together, in a cross that is not the candidate: on the concatenation', '[a] {x, yyy}\n[b] {1, 2}\n[c] cross(a, b) where b > 1 or len > 3\n[d] cross(c, {!})\n',
     ['x2!', 'yyy1!', 'yyy2!'])
same('L49-b: the example of the decision', '[a] {x, y}\n[b] {1, 22, 333}\n[c] cross(a, b) where b > 1 or len > 4\n[d] cross(c, {!})\n', ['x22!', 'x333!', 'y22!', 'y333!'])
L49LZ = '[a] {range(1, 300)}\n[y] {range(1, 300)}\n[c] cross(a, y?)\n  where a = y or len < 3\n[e] {!}\n\n[candidate] cross(c, e)'
m = run(['--sets', w('l49m.txt', L49LZ), '--list', '1000000', '--quiet']); z = run(['--sets', w('l49z.txt', L49LZ), '--list', '1000000', '--ram-budget', '20k'])
c = run(['--sets', w('l49c.txt', L49LZ), '--count-exact', '--ram-budget', '20k'])
check('L49-b: the same on the fly: the strings of the cross in memory, --count-exact counts what --list gives', m.returncode == z.returncode == c.returncode == 0 and 'generated on the fly' in z.stderr
      and sorted(set(z.stdout.split())) == sorted(m.stdout.split()) and len(m.stdout.split()) == 390 and 'candidates: %d' % len(z.stdout.split()) in c.stdout.splitlines(), (m.stderr[-200:], z.stderr[-200:], c.stdout))
same('L49: the same in the candidate is checked on the finished candidate', '[a] {x, yyy}\n[b] {1, 2}\n[c] cross(a, b) where b > 1 or len > 3\n', ['x2', 'yyy1', 'yyy2'])
same('N13: two columns in the same condition', '[a] {x, y}\n[b] {1, 2}\n[c] cross(a, b) where a = "x" or b > 1\n', ['x1', 'x2', 'y2'])
same('N13: two compared columns', '[name] {anna, bob, carol}\n[surname] {bob, smith, anna}\n[c] cross(name, {"-"}, surname) where name != surname and surname != "smith"\n',
     ['anna-bob', 'bob-anna', 'carol-bob', 'carol-anna'])
err('columns: repeated name', '[a] {x, y}\n[c] cross(a, a) where a = "x"\n', "'a' is written more than once in the cross: it cannot be a column")
same('columns: a floating component, also when another set uses the cross (CD1)', '[a] {x, y}\n[b] {1}\n[c] cross(b, floating(a)) where a = "x"\n[d] {z}\n\n[candidate] cross(c, d)', ['x1z', '1xz'])     # (with d c is a set: L44)
same('columns: a floating component of the candidate written as a cross is a piece', '[a] {x, y}\n[b] {1}\n[c] cross(b, floating(a)) where a = "x"\n', ['1x', 'x1'])
# E18: the same checks on the right of a comparison of two columns (before, the last of the components with that name)
err('E18: a repeated name on the right', '[a] {x, y}\n[b] {x, y}\n[c] cross(a, b, a)\n  where b = a\n', "'a' is written more than once in the cross: it cannot be a column")
err('E18: a repeated name on the left, the same message', '[a] {x, y}\n[b] {x, y}\n[c] cross(a, b, a)\n  where a = b\n', "'a' is written more than once in the cross: it cannot be a column")
same('E18: a floating component on the right, the cross a set (CD1)', '[a] {x, y}\n[b] {1}\n[c] cross(b, floating(a)) where b != a\n[d] {z}\n\n[candidate] cross(c, d)', ['x1z', '1xz', 'y1z', '1yz'])
same('E18: a floating component of the candidate written as a cross on the right', '[a] {x, y}\n[b] {1}\n[c] cross(b, floating(a)) where b != a\n', ['1x', 'x1', '1y', 'y1'])
same('L44: the lines of the candidate written as a cross (sep, tail, directions, an optional component)', '[a] {x}\n[b] {1}\n[c] cross(a, b?)\n  sep {"", "-"}\n  tail {"", "!"}\n  directions both\n',
     ['1-x', '1-x!', '1x', '1x!', 'x', 'x!', 'x-1', 'x-1!', 'x1', 'x1!'])
same('L44: {} in the candidate written as a cross: no candidate', '[a] {x}\n[c] cross(a, {})\n', [])
r = run(['--sets', w('e0.txt', '[a] {x}\n[c] cross(a, {})\n'), '--count']); check('L44: {} in the candidate written as a cross: the warning of an empty set', r.returncode == 0 and "WARNING: a component of 'c' has no elements: there is no candidate to try" in r.stderr, (r.returncode, r.stderr[-300:]))
for name, text, want in (('{}? has no name: the warning says whose component it is', '[a] {x}\n[c] cross(a, {}?)\n', "a component of 'c' has no elements: it is as if the set were not there"),
                         ('an empty set with a name', '[e] {}\n[c] cross({x}, e?)\n', "set 'e' has no elements: it is as if the set were not there"),
                         ('the candidate itself', '[c] {}\n', "set 'c' has no elements: there is no candidate to try")):
    r = run(['--sets', w('e0.txt', text), '--count']); check('the warning of an empty set: ' + name, r.returncode == 0 and 'WARNING: ' + want + '\n' in r.stderr, r.stderr[-300:])
same('L44: {}? in the candidate written as a cross: the piece is absent, as in a nested cross', '[a] {x}\n[c] cross(a, {}?)\n', ['x'])
same('L44: {}? in a nested cross', '[a] {x}\n[n] cross(a, {}?)\n[c] cross(n, {!})\n', ['x!'])
same('L44: a component of the candidate written twice: two pieces, each a copy', '[a] {x, y}\n[c] cross(a, a)\n  sep {-}\n', ['x-x', 'x-y', 'y-x', 'y-y'])
same('E18: two columns written once each', '[a] {x, y}\n[b] {x, y}\n[c] cross(a, {-}, b)\n  where b = a\n', ['x-x', 'y-y'])
same('E18: two columns of a cross that is not the candidate: checked on the concatenation', '[a] {x, y}\n[b] {x, y}\n[c] cross(a, {-}, b)\n  where b = a\n[n] cross(c, {!})\n', ['x-x!', 'y-y!'])
# I4: an optional component is a column, "" when it is absent (in memory, pushed down on the component, and on the fly)
same('I4: y? = "" keeps the concatenations without y', '[a] {x}\n[y] {q}\n[c] cross(a, y?)\n  where y = ""\n', ['x'])
same('I4: y? = "q": y is never absent', '[a] {x}\n[y] {q, r}\n[c] cross(a, y?)\n  where y = "q"\n', ['xq'])
same('I4: two columns, one optional', '[a] {x, z}\n[y] {q}\n[c] cross(a, y?)\n  where a = "x" or y = "q"\n', ['x', 'xq', 'zq'])
r = run(['--sets', w('i4.txt', '[a] {range(1, 300)}\n[y] {range(1, 300)}\n[c] cross(a, y?)\n  where a = y or y = ""\n'), '--list', '1000000', '--quiet', '--ram-budget', '20k'])
check('I4: an optional column generated on the fly', r.returncode == 0 and len(r.stdout.split()) == 600 and '7' in r.stdout.split() and '1212' in r.stdout.split() and '1234' not in r.stdout.split(), r.stderr[-300:])
same('columns: after the functions too (L47-c)', '[a] {x}\n[b] {1}\n[c] cross(a, b) uppercase where b > 0\n', ['x1', 'X1'])


# ---- RL16: a word of the header is always that word (a function, a role, a source); the set with that name is written [reverse], whatever is declared
err('after union a word of the header is not a set', '[reverse] {ab}\n[x] {q} union reverse\n', 'syntax error')
same('after union [reverse] is the set', '[reverse] {ab}\n[x] {q} union [reverse]\n', ['q', 'ab'])
same('RL16: the first word is the function, also when a set is called so', '[reverse] {ab}\n[x] {cd} reverse\n\n[candidate] cross([reverse]?, x?)', ['', 'cd', 'dc', 'ab', 'abcd', 'abdc'])
same('RL16: [reverse] is the set (a copy)', '[reverse] {ab}\n[x] [reverse]\n', ['ab'])
same('RL16: the set and then the function with the same name', '[reverse] {ab}\n[x] [reverse] reverse\n', ['ab', 'ba'])
err('RL16: reverse union ... suggests [reverse]', '[reverse] {x}\n[a] {p}\n[b] {q}\n[h] reverse union cross(a, b)\n', 'syntax error')
same('N10: with elements under it, it is the function', '[reverse] {ab}\n[x] {cd} reverse\n\n[candidate] cross([reverse]?, x?)', ['', 'cd', 'dc', 'ab', 'abcd', 'abdc'])
same('N2: (pick N from a) union b', '[deck] {A, K}\n[x] (pick 2 from deck) union {zz}\n', ['AK', 'KA', 'zz'])
same('N2: pick N from (a union b)', '[deck] {A, K}\n[x] pick 2 from (deck union {zz})\n', ['AK', 'Azz', 'KA', 'Kzz', 'zzA', 'zzK'])
same('N2: from takes the first set: pick N from a union b = (pick N from a) union b', '[deck] {A, K}\n[x] pick 2 from deck union {zz}\n', ['AK', 'KA', 'zz'])

# sixth round: in (a union {..}), len(COLUMN), pools of any source with spellings, names of the sets in parentheses in the messages
same('in (A union {..}) in a where', '[a] {x}\n[d] {1, x, 2, 3}\n[s] d where(in (a union {2}))\n', ['x', '2'])
same('not in (..) in a where', '[a] {x}\n[d] {1, x, 2, 3}\n[s] d where(not in ({1} union a))\n', ['2', '3'])
same('in (..) in a pick', '[d] {1, 2, 3}\n[k] {3}\n[p] pick 2 from d\n  where count(in ({1} union k)) = 2\n', ['13', '31'])
err('in (..): a set has one source (G9-m2)', '[d] {1, 2, 3}\n[s] d where(in ({1} {2}))\n', 'syntax error')
err('in (..) that a header refuses', '[a] {x}\n[d] {1, 2}\n[s] d where(in (a {2}))\n', 'syntax error')
same('len(COLUMN) on one column', '[name] {al, bob, carol}\n[year] {7, 1990}\n[c] cross(name, year)\n  where len(name) >= 3\n', ['bob7', 'bob1990', 'carol7', 'carol1990'])
same('len(COLUMN) on two columns', '[name] {al, bob, carol}\n[year] {7, 1990}\n[c] cross(name, year)\n  where len(name) + len(year) > 6\n', ['bob1990', 'carol1990'])
err('len(...) of a name that is not a column', '[name] {al}\n[c] cross(name, {x})\n  where len(nam) > 1\n', 'takes a column of the cross')
same('a pool that is a union, with spellings', '[w] {ab}\n[n] {7}\n[p] w union n uppercase\n[h] pick 1 from p\n', ['ab', 'AB', '7'])
same('a pool that is a copy, with spellings', '[w] {ab, cd}\n[p] w capitalize\n[h] pick 1 from p\n', ['ab', 'Ab', 'cd', 'Cd'])
same('a pool with an inner cross in parentheses', '[v] {a, K}\n[s] {h}\n[p] (cross(v, s)) union {jo} capitalize\n[h] pick 1 from p\n', ['ah', 'Ah', 'Kh', 'jo', 'Jo'])
err('H1: off on a pool is the error of every ingredient off', '[d]! {ab, cd}\n[h] pick 1 from d\n', "'d' is switched off (!) but 'h' uses it as an ingredient")
same('N17: a part of a union pool with functions gives its elements after them', '[w] {ab}\n[p] (w capitalize) union {x}\n[h] pick 1 from p\n', ['ab', 'Ab', 'x'])
same('N17: the pool is a set: its elements after the functions are distinct objects', '[d] {Kh} uppercase\n[h] pick 2 from d\n', ['KhKH', 'KHKh'])
same('N17: where in the header of a pool filters its elements', '[d] {Kh, Qs} uppercase where(like "K%")\n[h] pick 1 from d\n', ['Kh', 'KH'])
same('N17: copies go to the variants', '[d] {B, B, R} lowercase\n[h] pick 3 from d\n  where count(in {b}) = 2\n', ['Bbb', 'bBb', 'bbB', 'bbR', 'bbr', 'bRb', 'brb', 'Rbb', 'rbb'])
r1 = run(['--sets', w('o1.txt', '[w] {ab, cd} reverse uppercase\n'), '--list', '100', '--quiet']); r2 = run(['--sets', w('o2.txt', '[w] {ab, cd} reverse uppercase\n[h] pick 1 from w\n  where ascending(idx)\n'), '--list', '100', '--quiet'])
check('N17: the order of the pool is the order of the set', r1.stdout.split() == r2.stdout.split() and len(r1.stdout.split()) == 8, (r1.stdout.split(), r2.stdout.split()))
same('G2: a named cross shows its columns to the pick', '[v] {A, K}\n[s] {h}\n[deck] cross(v, s)\n[h] pick 1 from deck\n  where count(v = "K") = 1\n', ['Kh'])
same('N16: the columns where the cross is written', '[v] {A, K}\n[s] {h, s}\n[h] pick 2 from cross(v, s)\n  where count(v = "K") = 2\n', ['KhKs', 'KsKh'])
same('N16: a cross written in a union in the pick', '[v] {A, K}\n[s] {h}\n[h] pick 2 from (cross(v, s) union {J})\n  where count(v = "K") = 1\n', ['AhKh', 'KhAh', 'KhJ', 'JKh'])
same('a cross is an operand of union', '[v] {A, K}\n[s] {h}\n[p] cross(v, s) union {J}\n', ['Ah', 'Kh', 'J'])
err('N18: () is not a set', '[x] () union {a}\n', 'line 1, column 6: syntax error')
err('the messages write a set in parentheses as it is written', '[a] {x}\n[b] {k}\n[u] pick 1 from ((pick 1 from a) union b)\n', "the pool ((pick 1 from a) union b): '(pick 1 from a)' takes its elements from a pick")

same('N10: [x] reverse reverse with lines below = the function twice', '[reverse] {zz}\n[x] {ab} reverse reverse\n\n[candidate] cross([reverse]?, x?)', ['', 'ab', 'ba', 'zz', 'zzab', 'zzba'])

same('N10: a component named len: the bare word is the length, [len] the column', '[len] {7, 12}\n[c] cross(len, {abc})\n  where len > 4 and [len] > 5\n', ['12abc'])
err('L48: N10: len(c), the name of the set, is no column', '[len] {7, 12}\n[c] cross(len, {abc})\n  where len(c) > 4\n', 'line 3, column 9: len(...) takes a column of the cross')
# pieces, the number of pieces, is a reserved word: alone it is never a name; [pieces] is the set, in a cross and in a pick
PIECES = '[pieces] {1, 2}\n[a] {x, y}\n[k] '
same('RG1: pieces is the number of pieces, also with a component called so', PIECES + 'cross(pieces?, a?) where pieces = 1\n', ['1', '2', 'x', 'y'])
same('RG1: in capitals too', PIECES + 'cross(pieces, a) where PIECES = 1 or a = "x"\n', ['1x', '2x'])
same('RG1: [pieces] is the component', PIECES + 'cross(pieces, a) where [pieces] = 2 and pieces = 2\n', ['2x', '2y'])
same('RG1: len([pieces]), [pieces] like', PIECES + 'cross(pieces, a) where len([pieces]) = 1 and [pieces] like "1%"\n', ['1x', '1y'])
err('RG1: pieces has no text', PIECES + 'cross(pieces, a) where len(pieces) = 1\n', 'line 3, column 28: len(...) takes a column of the cross')
err('RG1: pieces like is an error', PIECES + 'cross(pieces, a) where pieces like "1%"\n', 'line 3, column 35: syntax error')
same('RG1: in a pick, the number of objects and the column', PIECES + 'pick {1, 2} from cross(pieces, a) where pieces = 2 and count([pieces] = 1) = 2\n', ['1x1y', '1y1x'])
same('RG1: the last object of a pick, with a column called pieces', PIECES + 'pick 2 from cross(pieces, a) where count(pos = pieces and [pieces] = 2 and a = "x") = 1 and count(a = "x") = 2\n', ['1x2x'])
same('RG1: in a pick in capitals too, with a column or an object called so', PIECES + 'pick 2 from cross(pieces, a) where count(pos = PIECES and a = "x") = 1 and count(a = "x") = 2\n', ['1x2x', '2x1x'])
same('RG1: an object called PIECES', '[p] {PIECES, b}\n[k] pick 2 from p where count(pos = PIECES and in {b}) = 1\n', ['PIECESb'])
same('RG1: a key is a column: [pieces]', PIECES + 'pick 2 from cross(pieces, a) where ascending([pieces], strict)\n', ['1x2x', '1x2y', '1y2x', '1y2y'])
LEN = '[len] {1, 22}\n[a] {x, y}\n[k] '
for wd in ('len', 'bytes', 'LEN'):
    same('RG1: %s is the length, also with a component called so' % wd, LEN.replace('len', wd) + 'cross(%s, a) where %s = 2\n' % (wd, wd), ['1x', '1y'])
    same('RG1: [%s] is the component' % wd, LEN.replace('len', wd) + 'cross(%s, a) where [%s] = 22 and %s = 3\n' % (wd, wd, wd), ['22x', '22y'])
    same('RG1: %s and [%s] in a pick' % (wd, wd), LEN.replace('len', wd) + 'pick 2 from cross(%s, a) where count(%s = 2) = 1 and count([%s] = 22 and pos = 1) = 1 and count(a = "x") = 2\n' % (wd, wd, wd), ['22x1x'])
same('RG1: len, an object called so', '[p] {len, b, cc}\n[k] pick 2 from p where count(len = 3) = 1 and ascending(len)\n', ['blen', 'cclen'])
same('RG1: ascending([len]), the column', LEN + 'pick 2 from cross(len, a) where ascending([len], strict) and count(a = "x") = 2\n', ['1x22x'])
same('the copies of a list stay through a condition and a union', '[a] {x, b, b, c} where not like "x"\n[u] a union {z}\n[k] pick 2 from u where ascending(idx)\n', ['bb', 'bc', 'bz', 'cz'])
# ---- RG3: pad and interleave try the elements of a set, as change and insert; a text is in quotes
for h, want in (('interleave(1, {-, +}) only', ['d-a-t-a', 'd+a+t+a']), ('interleave(1, s) only', ['d-a-t-a', 'd+a+t+a']), ('interleave(1, s)', ['data', 'd-a-t-a', 'd+a+t+a']), ('interleave(1, "s") only', ['dsastsa']),
                ('interleave(2, {ab, "", è}) only', ['daabta', 'data', 'daèta']), ('interleave(2, (s union {/})) only', ['da-ta', 'da+ta', 'da/ta']), ('interleave(2, s where in {+}) only', ['da+ta']), ('interleave(2, range(8, 10)) only', ['da8ta', 'da9ta', 'da10ta']),
                ('pad(6, {-, +}) only', ['data--', 'data++']), ('pad(-6, s) only', ['--data', '++data']), ('pad(6, "s") only', ['datass']), ('pad(len + 1, {è, 0}) only', ['dataè', 'data0']), ('pad(3, s)', ['data']), ('pad(6, s) where like "%+"', ['data++'])):
    same('RG3: ' + h, '[s] {-, +}\n[k] {data} %s\n' % h, want)
same('RG3: on a pick and on a cross', '[a] {a, b}\n[p] pick 2 from a interleave(1, {-, +}) only\n[k] cross(p, {1}) pad(5, {x, y}) only where like "a%"\n', ['a-b1x', 'a-b1y', 'a+b1x', 'a+b1y'])
for h, frag in (('interleave(1, -)', 'syntax error'), ('pad(6, 0)', 'syntax error'), ('interleave(1, zz)', "interleave(..., zz) in 'k': 'zz' is not the name of a set"), ('pad(6, {ab})', "every element of '{ab}' must be ONE character"), ('pad(6, {})', "'{}' has no elements"),
                ('pad(6, k)', "'k' contains itself"), ('interleave(1, "")', 'the text is empty'), ('pad(6, "ab")', 'CHAR must be exactly one character')):
    err('RG3: ' + h, '[k] {data} %s\n' % h, frag)
err('RG3: a line of [@renders] gives one string', '[k] {data}\n[@renders]\npad(6, {x, y})\n', 'gives several strings, and here a function gives one')
# ---- RG4: a condition is 1 or 0 in a case too: its results, its subject and its values
W4 = '[w] {a, bcd, ab}\n[k] w where '
for cond, want in (('case when len > 1 then like "a%" else 1 end = 1', ['a', 'ab']), ('case when len > 1 then not like "a%" end = 1', ['bcd']), ('case len > 1 when 1 then like "a%" else 5 end = 5', ['a']),
                   ('case len when 1 then 7 when 3 then like "a%" or like "%d" end >= 1', ['a', 'bcd']), ('case len > 1 when like "a%" then 1 end = 1', ['ab']), ('case when like "a%" then len = 2 and like "%b" end = 1', ['ab'])):
    same('RG4: ' + cond, W4 + cond + '\n', want)
err('RG1: pieces is no key', PIECES + 'pick 2 from cross(pieces, a) where ascending(pieces)\n', "line 3, column 50: ascending(): 'pieces' is not a key")
same('RG1: n is a name like any other', '[n] {1, 2}\n[a] {x, y}\n[k] pick 2 from cross(n, a) where count(n = 1) = 2\n', ['1x1y', '1y1x'])
same('RG1: a component with the name of a position: the pool keeps its columns', '[pos] {1, 2}\n[s] {c, q}\n[k] pick 2 from cross(pos, s) where count(s = "c") = 2\n', ['1c2c', '2c1c'])
same('RG1: its column in brackets, the position without', '[pos] {1, 2}\n[s] {c, q}\n[k] pick 2 from cross(pos, s) where count([pos] = 1 and pos = 2 and s = "c") = 1 and count(s = "c") = 2\n', ['2c1c'])
same('N10: len([len]) is the length of the column', '[len] {7, 12}\n[c] cross(len, {abc})\n  where len([len]) > 1\n', ['12abc'])
err('N10: len has no text', '[len] {7, 12}\n[c] cross(len, {abc})\n  where len(len) > 1\n', 'line 3, column 9: len(...) takes a column of the cross')
err("'sep' in the header: a set has one source", '[a] sep {-}\n', 'syntax error')
# ---- A2: a calculation made only of numbers is the number, read with the header: the checks and the messages of the number written
same('rotate(2 - 2) is rotate(0)', '[w] {ab} rotate(2 - 2) only\n', ['ab'])
same('remove(0 + 0) is remove(0)', '[w] {abc} remove(0 + 0) only\n', ['abc'])
same('a render rotate(2 - 2) is rotate(0)', '[w] {ab}\n[@renders]\nrotate(2 - 2)\n', ['ab'])
same('extract(count(in V) = 1 + 1) is = 2', '[t] {ab, 5x, aei}\n[s] t classes(V = in vowels) extract(count(in V) = 1 + 1) only\n', ['ae', 'ai', 'ei'])
same('pick 1 + 1', '[l] {a, b}\n[p] pick 1 + 1 from l\n', ['ab', 'ba'])
same('range(1, 1 + 2, 1 + 1) and a calculation that starts with 0 is not padded', '[w] {range(1, 2 + 3, 1 + 1), range(0 + 8, 9)}\n', ['1', '3', '5', '8', '9'])
same('left(1 + 1) and rotate(true): true is 1', '[w] {abc} left(1 + 1) only rotate(true) only\n', ['ba'])
# ---- A5: the lines under a cross, a pick, a union and in the candidate are read in one way: the word can be followed by what it takes, attached
same('where(...) under a cross', '[a] {x, yy}\n[c] cross(a, a)\n  where(len > 3)\n', ['yyyy'])
same('where(...) under a pick', '[a] {x, yy}\n[c] pick 2 from a\n  where(len > 2)\n', ['xyy', 'yyx'])
same('where(...) under a union', '[a] {x, yy}\n[c] a union a\n  where(len > 1)\n', ['yy'])
same('sep{...} under a cross', '[a] {x, yy}\n[c] cross(a, a)\n  sep{"-"}\n', ['x-x', 'x-yy', 'yy-x', 'yy-yy'])
err('an empty where under a pick says what it needs, with the column', '[a] {x, yy}\n[c] pick 2 from a\n  where\n', 'line 3, column 8: syntax error')
err('where-x is a word of its own', '[a] {x, yy}\n[c] cross(a, a)\n  where-x len > 3\n', 'syntax error')
# ---- A6: the names are resolved at the end of the file also in classes(...), extract and drop
same('classes(V = in kinds) before [kinds]', '\n[kinds] {a}\n\n\n[s] {ab} classes(V = in kinds) extract(count(in V) = 1) only', ['a'])
err('a syntax error of a render is still reported on its line, before a later error', '[@renders]\nrotate(1\n[w] {ab} rotate(0)\n', 'line 2, column 7: syntax error')
# ---- B4e-3: a cycle between sets through a condition is an error, not an empty set
err('B4e-3: a set cited by a condition of its own component', '[a] {x, y} where in b\n[b] cross(a)\n', "'b' contains itself")
err('B4e-3: the same through change', '[a] {x, y} change(0, 1, b)\n[b] cross(a)\n', "'a' contains itself")
err('B4e-3: the same through a copy', '[a] {x, y} where in b\n[b] a uppercase\n', "'b' contains itself")
# ---- M2a-d: after an error found deep in the build (the build goes on to its end) the warnings say nothing more; without an error, and before it, they are there
for name, text, frag in (('a cycle', '[a] {x, y} where in b\n[b] cross(a)\n', 'contains itself'), ('a file that cannot be read', '[f] file(nofile.txt)\n[a] {x, y} where in f\n', 'text file not found')):
    r = run(['--sets', w('e.txt', text), '--count']); check('M2a-d: no warning after the error of ' + name, r.returncode == 2 and frag in r.stderr and 'WARNING' not in r.stderr, (r.returncode, r.stderr[-300:]))
r = run(['--sets', w('e.txt', '[a] {x, y} where in {z}\n[b] {q}\n\n[candidate] cross(a, b)'), '--count']); check('M2a-d: without an error the warning is there', r.returncode == 0 and "WARNING: set 'a' has no element left" in r.stderr, (r.returncode, r.stderr[-300:]))
r = run(['--sets', w('e.txt', '[a] {x, y} where in {z}\n[b] {q} change(0, 1, a)\n'), '--count']); check('M2a-d: a warning written before the error stays', r.returncode == 2 and "WARNING: set 'a' has no element left" in r.stderr and "'a' has no elements" in r.stderr, (r.returncode, r.stderr[-300:]))
# E19: a cross that does not fit in the memory limit is generated on the fly: a note (with its label), not an error; a warning after it still comes out (M2a-d looks at the
# error of the context, not at the level of the last message)
e19 = '[a] {' + ', '.join('a%03d' % i for i in range(120)) + '}\n[b] {' + ', '.join('b%03d' % i for i in range(120)) + '}\n[t] cross(a, b)\n[w] {x, y} where in {z}\n[c] cross(t, w?)\n'
r = run(['--sets', w('e19.txt', e19), '--count', '--ram-budget', '0.1'])
check('E19: a cross generated on the fly is a note, and a warning after it comes out', r.returncode == 0 and "note: 't' (cross/permute): about" in r.stderr and 'not built, generated on the fly' in r.stderr
      and r.stderr.index('note:') < r.stderr.index("WARNING: set 'w' has no element"), (r.returncode, r.stderr[-400:]))
# ---- a line that starts with # after its spaces is a comment (the guide: the spaces at the start do not count); an element that starts with # is written \#
same('B15: an indented comment line under a set is a comment (spaces and tab)', '[a] {\n  abc,\n   # indented comment\n\t# tab comment\n  xyz\n}\n', ['abc', 'xyz'])
same('B15: an element that starts with # is written \\# (also after spaces)', '[a] {abc, \\#tag, \\#other}\n', ['abc', '#tag', '#other'])
same('B15: an indented comment under a cross, as before', '[a] {x, y}\n[b] cross(a, {1})\n  # note\n  where a != "y"\n', ['x1'])

# ---- L18: '&&', '||' and '!' are not operators: only and, or, not (the error of any other symbol in their place); '!=' stays; text, elements and lists are not touched
NOAND = NOOR = 'syntax error'; NONOT = 'syntax error'
for lbl, mk in (('where of a set', lambda c: '[a] {ab, ac, b} where(%s)\n' % c), ('where under a cross', lambda c: '[a] {ab, ac}\n[b] cross(a, {x})\n  where %s\n' % c),
                ('where of a pick', lambda c: '[p] {a, b, c}\n[k] pick 2 from p\n  where %s\n' % c), ('the candidate', lambda c: '[a] {ab, ac, the candidate}\nwhere %s\n' % c)):
    err(lbl + ': &&', mk('len = 2 && like "a%"'), NOAND); err(lbl + ': ||', mk('len = 2 || like "a%"'), NOOR); err(lbl + ': !', mk('!like "a%"'), NONOT)
    err(lbl + ': ! before a parenthesis', mk('!(len = 2)'), NONOT)
    err(lbl + ': && inside parentheses', mk('(len = 2 && len > 0) or len = 1'), NOAND)
err('sep ... at: &&', '[a] {x, y}\n[b] cross(a, a, a)\n  sep {-} at pos = 1 && pieces > 2\n', NOAND)
err('sep ... at: ||', '[a] {x, y}\n[b] cross(a, a, a)\n  sep {-} at pos = 1 || pieces > 2\n', NOOR)
err('sep ... at: !', '[a] {x, y}\n[b] cross(a, a, a)\n  sep {-} at !(pos = 1)\n', NONOT)
err('classes: &&', '[a] {ab} classes(x = in {a} && in {b})\n', NOAND); err('classes: ||', '[a] {ab} classes(x = in {a} || in {b})\n', NOOR); err('classes: !', '[a] {ab} classes(x = !in {b})\n', NONOT)
err('extract: &&', '[a] {ab} classes(x = in {a}, y = in {b}) extract(count(in x) = 1 && count(in y) = 1)\n', NOAND)
err('a condition on pos: &&', '[a] {ab} classes(x = pos = 1 && len > 1)\n', NOAND)
same('!= between the length and a number, with spaces', '[a] {ab, ac, b} where(len != 1)\n', ['ab', 'ac'])
same('!= between a column and a text, with spaces', '[a] {x, y}\n[b] cross(a, {1})\n  where a != "y"\n', ['x1'])
same('!= between a column and a text, stuck together', '[a] {x, y}\n[b] cross(a, {1})\n  where a!="y"\n', ['x1'])
same('!= after a word, stuck together', '[a] {ab, ac, b} where(len!=1)\n', ['ab', 'ac'])
same('!= in sep ... at, stuck together', '[a] {x}\n[b] cross(a, a, a)\n  sep {-} at pos!=1\n', ['xx-x'])
same('and, or and not still work together with !=', '[a] {ab, ac, b} where(not (len != 2) or like "b")\n', ['ab', 'ac', 'b'])
same('a text with && || ! inside the quotes is not touched', '[a] {a&&b, c||d, e!f, g}\n[candidate] cross(a)\n  where like "%&&%" or like "%||%" or like "%!%"\n', ['a&&b', 'c||d', 'e!f'])
same('matches with | and ! in the pattern, in quotes, is not touched', '[a] {ab, a!x, xx, b}\n[candidate] cross(a)\n  where matches "^(a[b!]|b)"\n', ['ab', 'a!x', 'b'])
same('an element ! or a||b stays an element', '[a] {!, a||b, &&, x}\n', ['!', 'a||b', '&&', 'x'])
same('a list in braces with ! and ?', '[a] {!, ?}\n', ['!', '?'])
same('a separator "!" and change(1, {!}) and insert', '[a] {ab}\n[b] cross(a, a)\n  sep {!}\n', ['ab!ab'])
same('change(1, {!}) and insert(1, {!})', '[a] {ab} change(0, 1, {!}) insert(0, 1, {!})', ['ab', '!b', 'a!', '!ab', 'a!b', 'ab!', '!!b', '!b!', '!a!', 'a!!'])
# ---- L19: a bar '|' between functions is the error of any other symbol in the header; it stays a normal character where it is data
NOBAR = 'syntax error'
err('a bar between two functions', '[a] uppercase | reverse {ab}\n', NOBAR)
err('a bar stuck to the functions', '[a] uppercase|reverse {ab}\n', NOBAR)
err('a bar at the start of the header', '[a] | uppercase {ab}\n', NOBAR)
err('a bar at the end of the header', '[a] uppercase | {ab}\n', NOBAR)
err('a doubled bar', '[a] uppercase || reverse {ab}\n', NOBAR)
err('a bar after the list in braces', '[a] {ab} | reverse\n', NOBAR)
err('a bar after a function with arguments', '[a] {ab} replace({a => x}) | reverse\n', NOBAR)
err('a bar in a header of a union', '[b] {x}\n[a] (b uppercase) union {y} | reverse\n', NOBAR)
same('the functions one after the other (no bar)', '[a] {ab} uppercase reverse', ['ab', 'AB', 'ba', 'BA'])
same('a bar inside a list in braces is a character of the element', '[a] {a|b, c|}\n', ['a|b', 'c|'])
same('a bar inside a list with a function after it', '[a] {a|b} uppercase\n', ['a|b', 'A|B'])
same('a bar in quotes of a list in braces', '[a] {"a | b", "|"}\n', ['a | b', '|'])
same('a bar as an element under the header', '[a] {|, a|b, ||}\n', ['|', 'a|b', '||'])
same('a bar in change and replace', '[a] {ab} change(0, 1, {"|"}) replace({a => "|"})', ['ab', '|b', 'a|', '||'])
same('a bar as separator', '[a] {x}\n[b] cross(a, a)\n  sep {|}\n', ['x|x'])
same('a bar as separator and as pattern of matches', '[a] {x|y, xz}\n[candidate] cross(a)\n  where matches "x(\\\\||z)"\n', ['x|y', 'xz'])
same('a bar in a text of like', '[a] {a|b, ab}\n[candidate] cross(a)\n  where like "%|%"\n', ['a|b'])
# a file name with a bar: Windows does not allow '|' in a file name, so these two run only when neither the tests nor the program are on Windows (the Windows exe is run
# by wine through a wrapper script)
def runs_windows_exe(path):
    try: head = open(path, 'rb').read(4096)
    except OSError: return False
    return head.startswith(b'#!') and b'wine' in head
if os.name == 'nt' or runs_windows_exe(TOOL): print('SKIP file(...) with a path that contains a bar: Windows does not allow it in a file name')
else:
    bp = w('bar|name.txt', 'one\ntwo\n')
    same('file(...) with a path that contains a bar', '[a] file(%s)\n' % bp, ['one', 'two'])
    same('file(...) with a path in quotes that contains a bar, followed by a function', '[a] file("%s") uppercase\n' % bp, ['one', 'two', 'ONE', 'TWO'])

# ---- the words of the language do not distinguish case in the conditions, in the rows under a cross or a pick and in the header of a pick (the names and the elements do not change)
def kw_variants(t):
    mk = lambda f: re.sub(r'\{\{(.*?)\}\}', lambda m: f(m.group(1)), t)
    return [mk(str.lower), mk(str.upper), mk(lambda w: ''.join(c.upper() if i % 2 == 0 else c.lower() for i, c in enumerate(w)))]
KW_CASES = [
 ('range of values', '[value] {A, K}\n[suit] {c, d, h}\n[h] pick 2 from cross(value, suit)\n  sep {" "}\n  where count(suit in {{{range}}(c, d)}) = 2\n'),
 ('range of numbers', '[d] {A, B, C}\n[h] pick 2 from d\n  sep {""}\n  where sum(idx) in {{{range}}(3, 4), 9}\n'),
 ('pick/where/not/and/or/true/false', '[l] {A, B, C}\n[w] {{pick}} 2 {{from}} l\n  sep {" "}\n  {{where}} {{not}} count(in {A}) = 0 {{and}} ({{true}} {{or}} {{false}})\n'),
 ('case when then else end', '[a] {ab, abc} where({{case}} {{when}} len > 2 {{then}} 1 {{else}} 0 {{end}} = 1)\n'),
 ('in (b union {y})', '[b] {x}\n[a] {x, y} where({{in}} (b {{union}} {y}))\n'),
 ('not in', '[b] {x}\n[a] {x, y} where({{not}} {{in}} b)\n'),
 ('count distinct', '[value] {A, K}\n[suit] {c, d}\n[h] {{pick}} 2 {{from}} cross(value, suit)\n  sep {" "}\n  where count({{distinct}} suit) = 1\n'),
 ('case subject', '[value] {A, K}\n[suit] {c, d}\n[h] pick 2 from cross(value, suit)\n  sep {" "}\n  where sum({{case}} value {{when}} "A" {{then}} 11 {{else}} 1 {{end}}) = 12\n'),
 ('per / descending', '[value] {A, K}\n[suit] {c, d}\n[h] pick 2 from cross(value, suit)\n  sep {" "}\n  where count(*) in {0, 2} {{per}} value\n  {{where}} {{descending}}(idx)\n'),
 ('ascending segment', '[d] {A, B, C, D}\n[h] pick 3 from d\n  sep {" / "} {{at}} pos in {1}\n  {{where}} {{ascending}}(idx, {{segment}})\n'),
 ('with replacement', '[d] {A, B}\n[h] pick 2 from d {{with}} {{replacement}}\n  sep {""}\n'),
 ('like matches', '[d] {Ab, Ba, Cc}\n[h] pick 2 from d\n  sep {""}\n  where count({{like}} "A%") = 1\n  where count({{matches}} "b") >= 1\n'),
 ('len bytes', '[d] {Ab, Ba, Cc}\n[h] pick 2 from d\n  sep {""}\n  where sum({{len}}) = 4 and sum({{bytes}}) = 4\n'),
 ('first last adjacent', '[d] {A, B, C}\n[h] pick 3 from d\n  sep {""}\n  where {{first}}({{in}} {A}) and {{last}}({{in}} {C}) and {{adjacent}}({{in}} {A}, {{in}} {B})\n'),
 ('count pos pieces', '[d] {A, B, C}\n[h] pick 3 from d\n  sep {""}\n  where count({{pos}} = {{pieces}} and in {A}) = 0\n'),
 ('max min sum', '[d] {A, B, C}\n[h] pick 2 from d\n  sep {""}\n  where {{max}}({{idx}}) = 3 and {{min}}(idx) = 1 and {{sum}}(idx) = 4\n'),
 ('groups values run', '[value] {A, K, Q}\n[suit] {c, d}\n[h] pick 3 from cross(value, suit)\n  sep {" "}\n  where {{groups}}(value, 2) >= 1 and {{values}}(value, 2) >= 1 and {{run}}(value, 2, {{circular}}) \n'),
 ('disjoint', '[d] {A, B, C}\n[h] pick 2 from d\n  sep {""}\n  where {{disjoint}}({{in}} {A}, {{in}} {B})\n'),
 ('ascending', '[d] {A, B, C}\n[h] pick 3 from d\n  sep {" / "} at pos in {1}\n  where {{ascending}}(idx, {{segment}}, {{strict}}) \n'),
 ('descending where', '[d] {A, B, C}\n[h] pick 2 from d\n  sep {""}\n  where {{descending}}(idx, {{where}} {{not}} {{in}} {A})\n'),
 ('count of the pairs, pos and idx of an object', '[d] {A, B, C}\n[h] pick 3 from d\n  sep {""}\n  where {{count}}(x, y, {{pos}}(y) = {{pos}}(x) + 1 and {{idx}}(x) < {{idx}}(y)) >= 1 or {{count}}(x, y, {{true}}) > 5\n'),
 ('pattern', '[d] {A, B}\n[h] pick 3 from d with replacement\n  sep {""}\n  where {{pattern}}(A+ B)\n'),
 ('pick all?', '[d] {A, B, C}\n[h] pick 2 from d\n  sep {""}\n  where count(in {A}) in {0, 1}\n'),
 ('seg spos nseg sn', '[d] {A, B, C, D}\n[h] pick 4 from d\n  sep {" / "} at pos in {2}\n  where count({{seg}} = 1 and {{spos}} = 1) = 1 and {{nseg}} = 2 and count({{sn}} = 2) = 4\n'),
 ('in range list', '[d] {A, B, C}\n[h] pick 2 from d\n  sep {""}\n  where sum(idx) in {{{range}}(3, 4)}\n'),
 ('the predefined sets (names: any case)', '[a] {a1, bb, C, d}\n[b] {a1, bb} {{uppercase}} where(count(in {{digits}}) = 1 {{or}} count(in {{letters}}) = 1)\n[c] {a1B, c} where(count(in {{lettersExt}}) >= 1 and count(in ({{letters}} {{uppercase}} {{only}})) >= 0 and count(in {{symbols}}) = 0 and count(in {{spaces}}) = 0 and count(in {{vowels}}) >= 0 and count(in {{consonantsExt}}) >= 0)\n'),
 ('cross sep at where', '[a] {x, y}\n[b] {u, v}\n[t] {{cross}}(a, b)\n  {{sep}} {-} {{at}} pos = 1\n  {{where}} {{not}} (a {{in}} {x} {{and}} b = "v")\n'),
 ('cross where case', '[a] {x, y}\n[b] {u, v}\n[t] cross(a, b)\n  where {{case}} {{when}} a = "x" {{then}} 1 {{else}} 0 {{end}} = 1\n'),
 ('cross where union', '[b] {x}\n[a] {x, y}\n[c] {u}\n[t] cross(a, c)\n  where a {{in}} (b {{union}} {y})\n'),
 ('filters where', '[a] {x, y}\n[candidate] cross(a)\n  {{where}} {{case}} len {{when}} 1 {{then}} 1 {{else}} 0 {{end}} = 1\n'),
 ('partition', '[a] {ab, bb}\n[a2] {ab, bb} {{classes}}(V = {{in}} {{vowels}}) {{extract}}(count({{in}} V) = 1)\n'),
]
for name, t in KW_CASES:
    outs = []
    for v in kw_variants(t):
        r = run(['--sets', w('kw.txt', v), '--list', '1000', '--quiet']); outs.append((r.returncode, r.stdout, r.stderr))
    check('words of the language in lower, UPPER and MiXeD case: ' + name, outs[0][0] == 0 and outs[0][1].strip() != '' and outs[0] == outs[1] == outs[2], [(o[0], o[1][:60], o[2][-200:]) for o in outs])

# ---- every message with a column shows the whole line of the file as it is written, and the column is in that line: the two kinds of errors, every place of a condition
def place(name, text, lineno, tok, msg):
    line = text.split('\n')[lineno - 1].replace('\t', ' '); col = line.index(tok) + 1
    want = 'sets: line %d, column %d: %s\n  %s\n  %s^\n' % (lineno, col, msg, line, ' ' * (col - 1))
    r = run(['--sets', w('e.txt', text), '--count']); check('the line of the file and the column in it: ' + name, r.returncode == 2 and r.stderr == want, (r.returncode, r.stderr[-300:], want))
W2 = '[w] {ab, cd}\n'
place('a syntax error in a where of a header', '[w] {ab, cd} where len > 1 foo\n', 1, 'foo', 'syntax error')
place('a name in a where of a header, after other words', '[w] {ab, cd} where len > 1 and foo(1)\n', 1, 'foo', "unknown name 'foo'")
place('a name at the start of a where of a header', '[w] {ab, cd} where foo(1)\n', 1, 'foo', "unknown name 'foo'")
place('a where line under a block, with its spaces', W2 + '[c] cross(w, w)\n    where foo\n', 3, 'foo', "unknown name 'foo'")
place('a syntax error in a where line under a block', W2 + '[c] cross(w, w)\n    where len > 1 foo\n', 3, 'foo', 'syntax error')
place('a where line after a tab', W2 + '[c] cross(w, w)\n\twhere foo\n', 3, 'foo', "unknown name 'foo'")
place('a where line of the candidate', W2 + '[candidate] cross(w)\n  where bar(2)\n', 3, 'bar', "unknown name 'bar'")
place('the where of a pick in its header', W2 + '[p] pick 2 from w where zz\n', 2, 'zz', "unknown name 'zz'")
place('a where line of a pick', W2 + '[p] pick 2 from w\n  where count(zz) > 1\n', 3, 'zz', "'zz' is not a column, a set or an object of the pool 'w'")
place('the argument of a function of a condition', W2 + '[x] w where count(yy) > 1\n', 2, 'yy', "unknown name 'yy'")
place('a class', '[w] {ab} classes(V = in {a}, N = not V)\n', 1, 'V)', "classes: 'V' is not a value")
place('a numeric argument of a function', '[w] {ab} left(len - foo)\n', 1, 'foo', "unknown name 'foo'")
place('the condition after at', W2 + '[c] cross(w, w)\n  sep {-} at pos = foo\n', 3, 'foo', "'foo' is not a value")
place('a numeric argument in [@renders]', W2 + '[@renders]\n  pad(len + foo, "x")\n', 3, 'foo', "[@renders]: unknown name 'foo'")
place('a condition where a number goes in [@renders]', W2 + '[@renders]\n  sha256 pad(len > 1, "x")\n', 3, '> 1', "[@renders]: a number is needed here, not a condition")
place('L57: a line that is not a clause after a clause, with its spaces', W2 + '[c] cross(w, w)\n  sep {-}\n   hello\n', 4, 'hello', 'syntax error')
# ---- B4b-6: a pick of empty objects is the empty text, as every other string of the picked objects
same('B4b-6: a pick of the empty object', '[p] {"", ab}\n[h] pick 1 from p\n', ['', 'ab'])
same('B4b-6: a pick of objects that remove(1) made empty', '[p] {x} remove(0, 1)\n[h] pick 2 from p with replacement\n', ['', 'x', 'xx'])
# ---- L52: leet is replace with its table, in every form (the same candidates in the same order)
LT = '{a => 4, A => 4, e => 3, E => 3, i => 1, I => 1, o => 0, O => 0, s => 5, S => 5, t => 7, T => 7}'
for lf, rf in (('leet(0, 1000)', 'replace(0, 1000, %s)'), ('leet(0, 1000) only', 'replace(0, 1000, %s) only'), ('leet(1)', 'replace(1, %s)'), ('leet(1, 2) only', 'replace(1, 2, %s) only'),
               ('leet(len - 3)', 'replace(len - 3, %s)'), ('leet(2, 1000)', 'replace(2, 1000, %s)')):
    a, b = (subprocess.run([TOOL, '--sets', w('l52.txt', '[w] {Tesla, toast, xyz, "a.s.t"} %s\n' % f), '--list', '1000', '--quiet'], capture_output=True, text=True).stdout for f in (lf, rf % LT))
    check('L52: %s is %s' % (lf, rf % '{...}'), a == b and len(a.split('\n')) > 4, (a[:200], b[:200]))

# LT-b: a list in braces written where a set goes is named in the messages as it is written, without parentheses (a set in parentheses keeps them)
err('LT-b: the pool of a pick written as a list in braces is named as it is written', '[p] pick 2 from {a,  b, c}\n  where count(in zz) = 1\n', "an object of the pool '{a,  b, c}'")
err('LT-b: a pool in parentheses keeps them', '[p] pick 2 from ({a, b, c} uppercase)\n  where count(in zz) = 1\n', "an object of the pool '({a, b, c} uppercase)'")

print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
