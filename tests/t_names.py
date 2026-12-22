#!/usr/bin/env python3
# Usage: python3 tests/t_names.py <stringmosaic>
# The names chosen by the user (sets, the columns of a cross, classes, the labels of case, the two items of a pair) do not distinguish upper and lower case, like the words of the
# language (the rule of SQL): a name cited in another case finds its set (union, copy, in NAME, count(in NAME), cross, from, change), also with letters outside
# ASCII, and [Names] with [names] is a set defined twice. The ELEMENTS keep their case: in {Abc}, like, value == "k" and the objects of a pool compare the strings as they are.
import os, re, sys, subprocess, tempfile, codecs
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='names_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def run(text, *args, quiet=True):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p] + (['--quiet'] if quiet else []) + list(args), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)
def dec(l): return codecs.escape_decode(l.encode('utf-8'))[0].decode('utf-8')
def lines(r): return [dec(l) for l in r.stdout.split('\n') if l]
def listed(text):                                   # the candidates, sorted (and the result, for the messages)
    r = run(text, '--list', '10000'); return (sorted(lines(r)) if r.returncode == 0 else ('rc=%d' % r.returncode, r.stderr[-300:])), r
def same(name, text, want):
    got, r = listed(text); check(name, got == sorted(want), got)
def empty(name, text, words):
    r = run(text, '--count'); check(name, r.returncode == 0 and all(w in r.stderr for w in words), (r.returncode, r.stderr[-300:]))
def error(name, text, words):
    r = run(text, '--count'); check(name, r.returncode == 2 and all(w in r.stderr for w in words), (r.returncode, r.stderr[-300:]))

# ---- the sets, cited in another case
same('union: NAMES finds [Names]', '[Names] {anna, luke}\n\n[t] NAMES union {x}\n', ['anna', 'luke', 'x'])
same('union: a part in brackets, in another case', '[Names] {anna}\n\n[t] {x} union [nAMES]\n', ['anna', 'x'])
error('union: a part in quotes is a text, not a set (RL1)', '[Names] {anna}\n\n[t] {x} union "nAMES"\n', ['line 3, column 15: syntax error'])
same('copy: [t] names uppercase copies [Names]', '[Names] {anna, luke}\n\n[t] names uppercase\n', ['anna', 'luke', 'ANNA', 'LUKE'])
same('copy: a set named like a function, cited in brackets in another case, is that set (RL16)', '[Reverse] {ab}\n\n[x] [REVERSE]\n', ['ab'])
same('in NAME: where(in KINGS) finds [Kings] (and k is not K)', '[Kings] {K, Q}\n\n[w] {K, k, Q, J} where(in KINGS)', ['K', 'Q'])
same('not in NAME', '[Kings] {K, Q}\n\n[w] {K, k, Q, J} where(not in kings)', ['k', 'J'])
same('count(in NAME) on a text: count(in v) finds [V]', '[V] {a, e}\n\n[w] {data, rose, ce} where(count(in v) = 2)', ['data'])
same('count(in NAME) in a pick: count(in Kings) finds [kings]', '[kings] {K}\n[w] {K, Q, J}\n[h] pick 2 from w\n  where count(in Kings) = 1\n', ['KQ', 'KJ', 'QK', 'JK'])
same('change(K, NAME) in another case', '[Chars] {x}\n\n[w] {ab} change(0, 1, CHARS)', ['ab', 'xb', 'ax'])
same('cross: the components in another case', '[Value] {k, q}\n\n[suit] {h, s}\n\n[card] cross(VALUE, Suit)\n', ['kh', 'ks', 'qh', 'qs'])
same('cross: a component written twice in two cases is one component (a, A?)', '[a] {x, y}\n[t] cross(a, A?)\n', ['x', 'y', 'xx', 'xy', 'yx', 'yy'])
same('cross: a column condition in another case', '[Value] {k, q}\n\n[suit] {h, s}\n\n[card] cross(value, suit)\n  where VALUE = "q" and SUIT != "s"\n', ['qh'])
same('cross: len(COLUMN) in another case', '[First] {ab, abc}\n[Last] {x, xy}\n[n] cross(first, last)\n  where len(FIRST) = 2\n', ['abx', 'abxy'])
same('cross: len(NAME) of a column, in another case', '[First] {ab, abc}\n[Last] {x, xy}\n[N] cross(first, last)\n  where len(FIRST) = 2\n', ['abx', 'abxy'])
same('cross: two columns compared, in another case', '[A1] {x, y}\n[B1] {x, y}\n[c] cross(a1, {-}, b1)\n  where A1 != b1\n', ['x-y', 'y-x'])
same('pick N from NAME in another case', '[Pool] {c, a, b}\n[h] pick 2 from POOL\n', ['ca', 'cb', 'ac', 'ab', 'bc', 'ba'])
same('from NAME (the pool) in another case', '[Pool] {c, a, b}\n[h] pick 2 from POOL\n  where ascending(idx)\n', ['ca', 'cb', 'ab'])
same('pick from cross: the columns in another case', '[Value] {A, K, Q}\n[Suit] {h, s}\n[hand] pick 2 from cross(value, suit)\n  where count(VALUE = "K") = 1 and count(suit = "h") = 2\n',
     ['AhKh', 'KhAh', 'KhQh', 'QhKh'])
same('descending(COLUMN): a column in another case', '[Value] {A, K, Q}\n[Suit] {h}\n[hand] pick 3 from cross(value, suit)\n  where descending(VALUE)\n', ['QhKhAh'])
same("'per COLUMN' in another case", '[Value] {A, K}\n[Suit] {h, s}\n[hand] pick 2 from cross(value, suit)\n  where count(*) = 1 per SUIT\n',
     ['AhAs', 'AhKs', 'AsAh', 'AsKh', 'KhAs', 'KhKs', 'KsAh', 'KsKh'])
same('a column in NAME, both in another case', '[Value] {A, K, Q}\n[Faces] {K, Q}\n[Suit] {h}\n[hand] pick 1 from cross(value, suit)\n  where count(VALUE in FACES) = 1\n', ['Kh', 'Qh'])
same('the two items of a pair in another case', '[v] {1, 2, 3}\n[h] pick 2 from v\n  where count(a, b, pos(b) = pos(a) + 1 and A in {1} and B in {2}) = 1\n', ['12'])
error('the two items of a pair cannot have the same name in two cases', '[v] {1, 2, 3}\n[h] pick 2 from v\n  where count(a, A, pos(A) = pos(a) + 1 and a in {1}) = 1\n', ['must differ'])

# ---- the classes and the labels of case
same('a class cited in another case: classes(V = ...) and count(in v)', '[s] {ab} classes(V = in {a, e, i, o, u}) substring(1, 1000) where(count(in v) = 1)', ['a', 'ab'])
same('extract(count(in v) ...) with the class V', '[s] {aei} classes(V = in {a, e, i, o, u}) extract(count(in v) = 1) only', ['a', 'e', 'i'])
error('a class defined twice in two cases', '[s] {ab} classes(V = in {a}, v = in {e}) substring(1, 1000) where(count(in V) = 1)', ['class defined twice'])
REDS = [v + s for v in 'AK' for s in 'hd']
same('a label of case compared in another case (Red, red, RED)', '[value] {A, K}\n[suit] {h, d, s}\n[hand] pick 2 from cross(value, suit)\n'
     '  where count(case suit when "h" then Red when "d" then red else black end = RED) = 2\n', [a + b for a in REDS for b in REDS if a != b])
same('labels in a list, in another case', '[value] {A, K}\n[suit] {h, d, s}\n[hand] pick 1 from cross(value, suit)\n'
     '  where count(case suit when "h" then red else black end in {BLACK}) = 1\n', ['Ad', 'As', 'Kd', 'Ks'])

# ---- names with letters outside ASCII
same('in CITTÀ finds [Città]', '[Città] {rome}\n\n[w] {rome, milan} where(in CITTÀ)', ['rome'])
same('cross(CITTÀ, ...) finds [Città]', '[Città] {rome}\n\n[t] cross(CITTÀ, {!})\n', ['rome!'])
same('[CITTÀ] union {x} finds [Città]', '[Città] {rome}\n\n[t] [CITTÀ] union {x}\n', ['rome', 'x'])
same('Greek: in ΛΌΓΟΣ finds [Λόγος] (σ, ς and Σ are one letter)', '[Λόγος] {α}\n\n[w] {α, β} where(in ΛΌΓΟΣ)', ['α'])

# ---- a name is defined once, in any case
error('[Names] and [names] are the same set, defined twice', '[Names] {anna}\n\n[names] {luke}\n\n[candidate] cross(Names, names)', ["line 3: the set 'names' is already defined at line 1"])
error('[Città] and [CITTÀ] are the same set, defined twice', '[Città] {rome}\n\n[CITTÀ] {milan}\n\n[candidate] cross(Città, CITTÀ)', ['already defined at line 1'])
error('[a] and [ A ] are the same set (spaces and case)', '[a] {x}\n\n[A] {y}\n\n[candidate] cross(a, A)', ['already defined at line 1'])

# ---- the elements keep their case
same('elements: where(in {Abc}) does not match abc', '[w] {abc, Abc, ABC} where(in {Abc})', ['Abc'])
same('elements: a set keeps abc and ABC as two elements', '[w] {abc, ABC}\n', ['abc', 'ABC'])
same('elements: like "A%" does not match ab', '[w] {ab, Ab} where(like "A%")', ['Ab'])
same('elements: matches "^A" does not match ab', '[w] {ab, Ab} where(matches "^A")', ['Ab'])
same('elements: value = "k" does not match K (a column compared with a text)', '[Value] {k, K}\n\n[suit] {h, s}\n\n[card] cross(value, suit)\n  where value = "k"\n', ['kh', 'ks'])
empty('elements: value = "k" does not find the value K of a pick column', '[Value] {A, K}\n[Suit] {h}\n[hand] pick 1 from cross(value, suit)\n  where count(value = "k") = 1\n', ['produce no strings'])
same('elements: the objects a and A of a pool are two objects', '[w] {a, A}\n[h] pick 2 from w\n', ['aA', 'Aa'])
same('elements: count(in {A}) counts A, not a', '[w] {a, A, b}\n[h] pick 2 from w\n  where count(in {A}) = 1\n', ['Aa', 'Ab', 'aA', 'bA'])
same('elements: a set named like an object, the object wins in a pool (count(in K) is the object K)', '[k]! {Q}\n[w] {K, Q}\n[h] pick 1 from w\n  where count(in K) = 1\n', ['K'])

# ---- long names: up to 1023 characters everywhere in a condition, never a silent cut (before: 63 characters, and a column of 32 or more was refused)
LONG = 'k' * 70; COL = 'c' * 40
same('a set of 70 characters cited in a pick condition', '[%s] {a}\n[p] {a, b}\n[h] pick 1 from p\n  where count(in %s) = 1\n' % (LONG, LONG), ['a'])
same('a column of 40 characters in a cross written in the pick', '[%s] {a, b}\n[s] {h, d}\n[h] pick 1 from cross(%s, s)\n  where count(%s = "a") = 1\n' % (COL, COL, COL), ['ah', 'ad'])
same('a set of 70 characters in count(in NAME) on a text', '[%s] {a, e}\n[w] {abe, xyz} where(count(in %s) >= 2)' % (LONG, LONG), ['abe'])
error('a name of more than 1023 characters in a condition is a name that no set has (D8: the reader has no limit)', '[p] {a, b}\n[h] pick 1 from p\n  where count(in %s) = 1\n' % ('k' * 1100), ['is not a column, a set or an object of the pool'])

# ---- one grammar of the names: a bare name is made of letters (any script), digits and _ everywhere; a hyphen is part of a name only when the whole name is a declared set (it is also the minus);
#      anything else goes in brackets, without quotes ([bad words])
same('letters outside ASCII bare: [Città] copied', '[Città] {a, b}\n[x] Città uppercase only\n', ['A', 'B'])
same('letters outside ASCII bare: in a union, on the right', '[Città] {a, b}\n[y] {q} union Città\n', ['q', 'a', 'b'])
same('letters outside ASCII bare: in a union, on the left', '[Città] {a, b}\n[y] Città union {q}\n', ['q', 'a', 'b'])
same('letters outside ASCII bare: a set in parentheses', '[Città] {a, b}\n[x] (Città uppercase only)\n', ['A', 'B'])
same('letters outside ASCII bare: a name that starts with one', '[éa] {a, b}\n[x] éa uppercase only\n', ['A', 'B'])
same('letters outside ASCII bare: the name in another case', '[Città] {a, b}\n[x] CITTÀ uppercase only\n', ['A', 'B'])
LONG1023 = 'n' * 1023
same('a name of 1023 characters is copied, as the guide says', '[%s] {a, b}\n[x] %s uppercase only\n' % (LONG1023, LONG1023), ['A', 'B'])
same('a name of 1023 characters in a union', '[%s] {a, b}\n[y] {q} union %s\n' % (LONG1023, LONG1023), ['q', 'a', 'b'])
# A8 and B4e-2: a name in brackets is written without quotes, where it is declared and where it is cited; the name of a set begins with a letter (of any script)
error('A8: ["bad words"] declared is an error', '["bad words"] {moon}\n[w] {sun}\n\n[candidate] cross(["bad words"], w)', ['line 1, column 1: syntax error\n'])
error('A8: ["bad words"] cited is the same error', '[bad words] {moon}\n[w] {moon, sun} where(not in ["bad words"])\n\n[candidate] cross([bad words], w)', ['line 2, column 30: syntax error\n'])
error('A8: [a "b"] has a text in quotes too', '[a "b"] {moon}\n', ['line 1, column 4: syntax error\n'])
for nm in ('<1>', '=value', '#h', '1a', '_a', '♥x'): error('B4e-2: [%s] does not begin with a letter' % nm, '[%s] {moon}\n' % nm, ['line 1, column 1: syntax error'])
same('B4e-2: [ a ] is the name a, [Σοφία] begins with a letter', '[a] {x}\n[Σοφία] {y}\n[w] a\n\n[candidate] cross(Σοφία, w)', ['yx'])
# M2a-c, M2b3-c: a name in brackets begins with a letter wherever it is cited, so no name cites a set written in parentheses (its internal name is <1>)
HID = '[b] {y}\n[c] cross(b, ({p} union {q}))\n'
for what, text in (('a copy', '[d] [<1>]\n'), ('a part of a union', '[d] b union [<1>]\n'), ('a component', '[d] cross(b, [<1>])\n'), ('a pool', '[d] pick 1 from [<1>]\n'),
                   ('sep [NAME]', '[d] cross(b, b)\n  sep [<1>]\n')):
    error('M2a-c: the internal name of a set in parentheses cannot be cited: ' + what, HID + text, ['syntax error'])
error('M2a-c: ...nor bare where a set goes (G1)', HID + '[d] {x} change(1, <1>)\n', ['line 3, column 19: syntax error'])
error('M2a-c: ...nor as a column under its cross', '[b] {y}\n[c] cross(b, ({p} union {q}))\n  where [<1>] = "p"\n', ['line 3, column 9: syntax error'])
error('M2a-c: ...nor after sep (L32: a text is written in quotes)', HID + '[e] cross(b, b)\n  sep <1>\n', ['line 4, column 7: syntax error'])
for nm in ('1a', '_a'): error('M2b3-c: a bare name that does not begin with a letter is no set (none is declared so)', '[b] {y}\n[d] cross(b, %s)\n' % nm, ["line 2: 'd': there is no set named \"%s\"" % nm])
error('M2b3-c: a number is no set', '[b] {y}\n[d] cross(b, 2024)\n', ['line 2, column 14: syntax error'])
for nm in ('1a', '_a', '2024'): error('M2b3-c: a name in brackets that does not begin with a letter, cited', '[b] {y}\n[d] cross(b, [%s])\n' % nm, ['line 2, column 14: syntax error'])
# M2b3-c: one rule, a name in brackets begins with a letter wherever it is written: an object of a pool that does not begin with a letter is written in a list
PL = '[l] {2c, 3c}\n[w] pick 2 from l\n'
error('M2b3-c: an object in brackets after in', PL + '  where count(in [2c]) = 1\n', ['line 3, column 18: syntax error'])
error('M2b3-c: an object in brackets in pattern', PL + '  where pattern([2c] .)\n', ['line 3, column 17: syntax error'])
error('M2b3-c: an object in brackets after a comparison of a pair', PL + '  where count(x, y, pos(y) = pos(x) + 1 and x = [2c]) >= 1\n', ['syntax error'])
error('M2b3-c: a class in brackets', '[w] {ab} classes([1v] = in {a}) extract(count(in [1v]) = 1)\n', ['line 1, column 18: syntax error'])
same('M2b3-c: the object written in a list', PL + '  where count(in {2c}) = 1\n', ['2c3c', '3c2c'])
same('M2b3-c: in pattern the object written bare', PL + '  where pattern(2c .)\n', ['2c3c'])
# RL1: in a condition [bad words] is the name, "bad words" a text: where a set goes a text in quotes is an error that suggests the two forms
same('in [bad words]: a name in brackets in a condition', '[bad words] {moon}\n[w] {moon, sun} where(not in [bad words])', ['sun'])
error('in "bad words": a text where a set goes is an error (RL1)', '[bad words] {moon}\n[w] {moon, sun} where(not in "bad words")\n', ['line 2, column 30: syntax error'])
same('in ([bad words] union {sun}): a name in brackets in a union of the condition', '[bad words] {moon}\n[w] {moon, sun, star} where(in ([bad words] union {sun}))', ['moon', 'sun'])
error('in ("bad words" union {sun}): the same in a union (RL1)', '[bad words] {moon}\n[w] {moon, sun, star} where(in ("bad words" union {sun}))\n', ['line 2, column 33: syntax error'])
same('count(in [bad words]) on a text', '[bad words] {a, e}\n[w] {data, rose} where(count(in [bad words]) = 2)', ['data'])
same('count(in {"ta"}) on a text counts the pieces "ta": a text in quotes is a text (RL1)', '[w] {data, rose} where(count(in {"ta"}) = 1)', ['data'])
same('a name in brackets is in another case too', '[Bad Words] {moon}\n[w] {moon, sun} where(in [bad words])', ['moon'])
same('pick N from [bad words] and in [bad words] inside the pick', '[bad words] {a, b, c}\n[p] pick 2 from [bad words]\n  where count(in [bad words]) = 2 and count(in {a}) = 1\n', ['ab', 'ba', 'ac', 'ca'])
same('pick N from [bad words] union another', '[bad words] {moon}\n[big] {x}\n[p] pick 1 from [bad words] union big\n', ['moon', 'x'])
error('pick N from "bad words": a text in quotes is not a set (RL1)', '[bad words] {moon}\n[p] pick 1 from "bad words"\n', ['syntax error'])
same('in bad-words: a name with a hyphen that is declared', '[bad-words] {moon}\n[w] {moon, sun} where(not in [bad-words])', ['sun'])
# RL5: where a calculation can be the hyphen is the minus, whatever is declared: the set is [my-l] there (after in, where a set goes, my-l is the name)
same('count(in [my-l]) on a text, and the minus after it', '[my-l] {a}\n[w] {a, b} where(count(in [my-l]) - 1 = 0 and count(in [my-l])-1 >= 0)', ['a'])
error('count(my-l): my - l, the minus (RL5)', '[my-l] {a}\n[w] {a, b} where(count(my-l) = 1)\n\n[candidate] cross([my-l], w)', ["unknown name 'my'"])
same('count(in my-l) in a pick from my-l', '[my-l] {a, b, c}\n[w] pick 2 from [my-l]\n  where count(in [my-l]) = 2\n', ['ab', 'ac', 'ba', 'bc', 'ca', 'cb'])
same('a pick from a set written after the pick, with a hyphen', '\n[my-l] {a, b, c}\n\n\n[w] pick 2 from [my-l]\n  where count(in [my-l]) = 2 and count(in {a}) = 1', ['ab', 'ac', 'ba', 'ca'])
same('a column with a hyphen in a cross: [x-y] = "a"', '[x-y] {a, b}\n[z] {1, 2}\n[w] cross([x-y], z)\n  where [x-y] = "a"\n', ['a1', 'a2'])
error('a column with a hyphen in a cross: x-y = a is x minus y (RL5)', '[x-y] {a, b}\n[z] {1, 2}\n[w] cross([x-y], z)\n  where x-y = a\n', ["unknown name 'x'"])
same('classes(V = in [x-y])', '[x-y] {a, e}\n[w] {abc, xyz, bcd} classes(V = in [x-y]) extract(count(in V) = 1) only', ['a'])
same('the minus stays the minus when no set has a hyphen in its name', '[x] {a}\n[w] {a, b} where(count(in x)-1 = 0 and count(in x) - 1 = 0)', ['a'])
same('the minus stays the minus when the whole name is not declared: [my-l] and count(in my) - l', '[my] {a}\n[l] {b}\n[my-l]! {c}\n[w] {a, b, ab} where(count(in my) - count(in l) = 1)', ['a'])

# ---- a message never shows a name that the user did not write: a set in parentheses shows its text, a pick the name of its set
for name, text, words in (('a pick before union: its text, not pick4', '[a] {q}\n[x] {r}\n[p] pick 2 from a union x\n', ["'(pick 2 from a)': the pool has only 1 objects"]),
                          ('a pick of a set with a space in its name: the name of the set, not pick1', '[my hand] pick 3 from {a, b}\n', ["'my hand': the pool has only 2 objects"]),
                          ('change(0, 1, (s union {0})): its text, not <1>', '[s] {a, bb}\n[w] {xy} change(0, 1, (s union {0}))\n', ["change(..., (s union {0})) in 'w'", "every element of '(s union {0})'"]),
                          ('an ingredient off: the set in parentheses that uses it shows its text', '[s]! {x}\n[w] {ab} change(0, 1, (s union {0}))\n', ["'s' is switched off (!) but '(s union {0})' uses it"])):
    r = run(text, '--count'); check('names in the messages, ' + name, r.returncode == 2 and all(w in r.stderr for w in words) and not re.search(r"<\d|pick\d", r.stderr), (r.returncode, r.stderr[-300:]))
r = run('[a] {x} union (cross({x}, {y}) where(len > 5))\n', '--count'); check('names in the messages, a warning on a cross in parentheses shows its text', "'(cross({x}, {y}) where(len > 5))' (cross/permute)" in r.stderr, r.stderr[-300:])
r = run('[two] pick 1 from {a, b}\n[my three] pick 1 from {c}\n[x] two union [my three]\n', '--count', quiet=False)                  # (the summary: not with --quiet)
check('names in the summary: the picks of a set are named after their sets', 'pick(two, my three)' in r.stderr + r.stdout and 'pick3' not in r.stderr + r.stdout, r.stderr[-300:])

print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
