#!/usr/bin/env python3
# Usage: python3 tests/t_cond.py <stringmosaic>
# The language of the conditions: membership is written with in (in {K♥, K♦}: the item is one of these; on the whole text of a set: the text is one of these), a declared set is cited by
# name (count(in kings)), the predefined sets of characters (vowels, digits..., G6) are sets like the others, made only when a name cites them, and a declared set with the same name
# replaces them; has/exists/none/every are gone (count replaces them). Every pick is compared with a Python model that walks all the arrangements.
import os, sys, subprocess, tempfile, itertools, codecs
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='cond_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def run(text, *args):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p, '--quiet'] + list(args), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)
def dec(l): return codecs.escape_decode(l.encode('utf-8'))[0].decode('utf-8')
def listed(r): return sorted(dec(l) for l in r.stdout.split('\n') if l)

ITEMS = ['a', 'b', 'c', 'd', 'e']
def picks(size, cond, repl=False):
    seqs = itertools.product(ITEMS, repeat=size) if repl else itertools.permutations(ITEMS, size)
    return sorted(''.join(s) for s in seqs if cond(s))
def pickfile(rule, decl='', size=3, repl='false'):
    return decl + '[w] {%s}\n[h] pick %d from w%s\n  where %s\n' % (', '.join(ITEMS), size, ' with replacement' if repl == 'true' else '', rule)
CASES = [
 ('count(in {a, b}) = 1', lambda s: sum(x in 'ab' for x in s) == 1),
 ('count(in {a, b}) >= 2', lambda s: sum(x in 'ab' for x in s) >= 2),
 ('count(in {a}) = 1 and count(in {c, d}) >= 1', lambda s: s.count('a') == 1 and sum(x in 'cd' for x in s) >= 1),
 ('count(not in {a, b}) = 2', lambda s: sum(x not in 'ab' for x in s) == 2),
 ('count(in {a, b} or in {e}) = 3', lambda s: sum(x in 'abe' for x in s) == 3),
 ('count(in {a, b}) = 0', lambda s: not any(x in 'ab' for x in s)),
 ('count(not in {a}) = 0 or count(in {a}) = 1', lambda s: all(x == 'a' for x in s) or s.count('a') == 1),
]
for rule, f in CASES:
    r = run(pickfile(rule), '--list', '10000')
    check('a set in braces: ' + rule, r.returncode == 0 and listed(r) == picks(3, f), (r.returncode, r.stderr[-200:], len(listed(r)), len(picks(3, f))))
r = run(pickfile('count(in ab) = 1', decl='[ab] {a, b}\n\n'), '--list', '10000'); check('a declared set cited by name', r.returncode == 0 and listed(r) == picks(3, CASES[0][1]), (r.returncode, r.stderr[-200:]))
r = run(pickfile('count(in ab) >= 1 and count(in {e}) = 1', decl='[ab] {a, b}\n\n' if False else '[ab] {a, b}\n\n'), '--list', '10000'); check('declared set and a literal', listed(r) == picks(3, lambda s: sum(x in 'ab' for x in s) >= 1 and s.count('e') == 1), listed(r)[:3])
r = run(pickfile('count(in {a, q}) = 1'), '--count'); check('an item that is not in the pool is an error', r.returncode == 2 and 'is not an item of pool' in r.stderr, r.stderr[-300:])
r = run(pickfile('count(in zz) = 1'), '--count'); check('an unknown name is an error', r.returncode == 2 and 'zz' in r.stderr, r.stderr[-300:])
# with replacement
r = run(pickfile('count(in {a}) = 2', repl='true', size=3), '--list', '10000'); check('with replacement', listed(r) == picks(3, lambda s: s.count('a') == 2, repl=True), listed(r)[:3])

# the whole text of a set element: a set in braces is "the text is one of these"
r = run('[a] where(in {data, rose}) {data, rose, ten}\n', '--list', '10'); check('where({data, rose}) on the text', listed(r) == ['data', 'rose'], listed(r))
r = run('[a] where(not in {data}) {data, rose, ten}\n', '--list', '10'); check('where(not {data})', listed(r) == ['rose', 'ten'], listed(r))
# a declared set in count(...) of a text
r = run('[v] {a, e}\n\n[a] where(count(in v) = 2) {data, rose, ce, ten}\n', '--list', '10'); check('count(declared set) on a text', listed(r) == ['data'], listed(r))
r = run('[vowels] {a}\n\n[a] where(count(in vowels) = 2) {data, rose, ce}\n', '--list', '10'); check('a declared set called vowels wins over the ready-made one', listed(r) == ['data'], listed(r))
r = run('[a] where(count(in vowels) = 2) {data, rose, ce}\n', '--list', '10'); check('the ready-made set vowels', listed(r) == ['data', 'rose'], listed(r))
r = run('[v1] {a}\n[v2] {e}\n[v] v1 union v2\n[a] where(count(in v) = 2) {data, rose, ce}\n', '--count'); check('count(in NAME) on a text: a union is its elements, as in NAME (I2)', r.returncode == 0 and 'candidates: 1' in r.stdout, (r.returncode, r.stdout[-200:], r.stderr[-300:]))
r = run('[v1] {a}\n[v2] {e}\n[v] v1 union v2\n[a] where(in v) {a, e, i}\n', '--list', '10'); check('in NAME on a text takes the variants of the set, also a union', listed(r) == ['a', 'e'], (r.returncode, listed(r), r.stderr[-200:]))
# I1: a name where a set goes is the set after its functions, everywhere: in count(in NAME), in the classes, in a pick (objects and values)
r = run('[v] {a} uppercase\n[w] {xa, xA, xb} where(count(in v) >= 1)\n', '--list', '10'); check('I1: count(in NAME) takes the variants (xa and xA), as in NAME', listed(r) == ['xA', 'xa'], (r.returncode, listed(r), r.stderr[-200:]))
r = run('[v] {a} uppercase\n[w] {xa, xA, xb} classes(V = in v) where(count(in V) >= 1)\n', '--list', '10'); check('I1: a class in NAME takes the variants', listed(r) == ['xA', 'xa'], (r.returncode, listed(r), r.stderr[-200:]))
r = run('[faces] {k, q} uppercase only\n[value] {A, K, Q}\n[suit] {h}\n[k] pick 1 from cross(value, suit)\n  where count(value in faces) = 1\n', '--list', '10'); check('I1: value in NAME in a pick takes the variants (K, Q)', listed(r) == ['Kh', 'Qh'], (r.returncode, listed(r), r.stderr[-200:]))
open(os.path.join(WORK, 'v.txt'), 'w').write('a\ne\n')
r = run('[v] file(v.txt)\n[w] {data, rose, ce} where(count(in v) = 2)\n', '--list', '10'); check('I1: count(in NAME) of a file set reads the file, as in NAME', listed(r) == ['data'], (r.returncode, listed(r), r.stderr[-200:]))
for cond in ('in p', 'count(in p) >= 1', 'in c', 'count(in c) >= 1'):                      # (before: 0 candidates and a warning; count(...) an error)
    r = run('[l] {a, b}\n[p] pick 2 from l\n%s[w] {ab, ba, aa, x} where(%s)\n' % ('[c] p\n' if ' c' in cond else '', cond), '--list', '10'); check('I1: a pick named in a condition (%s) is its strings, made before the set of the condition' % cond, listed(r) == ['ab', 'ba'], (r.returncode, listed(r), r.stderr[-300:]))
r = run('[l] {a, b}\n[p] pick 2 from l\n[w] {ab, ba, aa, x}\n[candidate] cross(w)\n  where in p\n', '--list', '10'); check('I1: a pick named in a condition of the candidate is its strings', listed(r) == ['ab', 'ba'], (r.returncode, listed(r), r.stderr[-300:]))
r = run('[p] {a, b, c}\n[one] pick 1 from p\n[cc] one\n[q] {a, b, c}\n[k] pick 2 from q\n  where count(in cc) = 2\n', '--count'); check('I1: the conditions of a pick cannot name a pick, also through a copy (they make it)', r.returncode == 2 and "'one' takes its elements from a pick, made after the conditions of the picks" in r.stderr, (r.returncode, r.stderr[-300:]))
r = run('[a] {x, y} where in b\n[b] cross(a, {1})\n', '--count'); check('I1: a set built when its condition is read still finds the cycle', r.returncode == 2 and "'b' contains a set that uses it again" in r.stderr, (r.returncode, r.stderr[-300:]))
# the pieces of a text and the sets among them: an element of one character is found in the table of the codes of the set, the others as texts (the longest that matches is the piece)
import random
R = random.Random(7); ALPH = ['a', 'b', 'é', 'ü', 'ж', '€', '\U0001F600', 'ab', 'bé', 'xyz', '-', 'x']
def pieces(s, els):
    multi = sorted((e for e in els if len(e) > 1), key=len, reverse=True); out = []; i = 0
    while i < len(s): m = next((e for e in multi if s.startswith(e, i)), s[i]); out.append(m); i += len(m)
    return out
for t in range(12):
    els = R.sample(ALPH, R.randint(1, 6)); texts = sorted(set(''.join(R.choice('abéüж€\U0001F600xyz-') for _ in range(R.randint(1, 7))) for _ in range(40)))
    for cond, py in (('count(in {%s}) >= 2', lambda p: sum(x in els for x in p) >= 2), ('count(in {%s} and pos > 1) = 1', lambda p: sum(x in els for x in p[1:]) == 1)):
        r = run('[w] {%s} where(%s)\n' % (', '.join(texts), cond % ', '.join(els)), '--list', '100'); want = sorted(s for s in texts if py(pieces(s, els)))
        check('the pieces in a set of characters and texts %d: %s' % (t, cond % ', '.join(els)), r.returncode == 0 and listed(r) == want, (r.returncode, listed(r)[:8], want[:8], r.stderr[-200:]))
for nm in ('vowels', 'consonants', 'digits', 'letters', 'symbols', 'spaces', 'vowelsExt', 'lettersExt'):
    r = run('[a] where(%s >= 1) {ab}\n' % nm, '--count'); check('G6: %s is a set: alone it is not a number nor a condition' % nm, r.returncode == 2 and "line 1, column 11: '%s' is not a value" % nm in r.stderr, r.stderr[-200:])
for nm in ('uppercase', 'lowercase'):
    r = run('[a] where(%s >= 1) {ab}\n' % nm, '--count'); check('G6: %s is only a function: in a condition an unknown name' % nm, r.returncode == 2 and "unknown name" in r.stderr and 'count' not in r.stderr, r.stderr[-200:])
    r = run('[a] where(count(in %s) >= 1) {ab}\n' % nm, '--count'); check('G6: in %s is the error of a word of the header where a set goes' % nm, r.returncode == 2 and 'line 1, column 20: syntax error' in r.stderr, r.stderr[-300:])
# G6: the predefined sets are sets like the others: ASCII, the letters in lower case (the capitals with the function), the extended ones (...Ext) of every script
for nm, want in (('vowels', 'aeiou'), ('consonants', 'bcdfghjklmnpqrstvwxyz'), ('letters', 'abcdefghijklmnopqrstuvwxyz'), ('digits', '0123456789'),
                 ('symbols', '!"#$%&\'()*+,-./:;<=>?@[\\]^_`{|}~'), ('spaces', ' \t')):
    r = run('[w] cross({<}, %s, {>})\n' % nm, '--list', '100'); got = [x[1:-1] for x in listed(r)]
    check('G6: %s is %s' % (nm, want), r.returncode == 0 and got == sorted(want), (r.returncode, got, r.stderr[-200:]))
r = run('[w] {Città, ABE, xyz, aio} where(count(in vowels) >= 1)\n', '--list', '10'); check('G6: count(in vowels) counts a e i o u only (not A, not à)', listed(r) == ['Città', 'aio'], (listed(r), r.stderr[-200:]))
r = run('[w] {Città, ABE, xyz, aio} where(count(in vowelsExt) >= 2)\n', '--list', '10'); check('G6: vowelsExt has the vowels with accents, in lower case', listed(r) == ['Città', 'aio'], (listed(r), r.stderr[-200:]))
r = run('[w] {aB, Ab, ab, AB, Èx} where(count(in (letters uppercase)) = 2)\n', '--list', '10'); check('G6: the capitals with the function: count(in (letters uppercase))', listed(r) == ['AB', 'Ab', 'aB', 'ab'], (listed(r), r.stderr[-200:]))
r = run('[w] {aB, Ab, ab, AB, Èx} where(count(in (lettersExt uppercase only)) = 1)\n', '--list', '10'); check('G6: only the capitals of every script: (lettersExt uppercase only)', listed(r) == ['Ab', 'aB', 'Èx'], (listed(r), r.stderr[-200:]))
r = run('[c] cross(digits, digits)\n', '--count'); check('G6: a predefined set is a piece like another: cross(digits, digits)', r.returncode == 0 and 'candidates: 100' in r.stdout, (r.stdout[-200:], r.stderr[-200:]))
r = run('[p] pick 2 from vowels\n', '--list', '100'); check('G6: pick 2 from vowels', r.returncode == 0 and len(listed(r)) == 20 and 'ae' in listed(r) and 'ua' in listed(r), (listed(r), r.stderr[-200:]))
r = run('[w] {ab} change(1, digits) insert(1, {-}) where(count(in symbols) = 1)\n', '--list', '100'); check('G6: the set of change, a set in a condition', r.returncode == 0 and 'a-0' in listed(r) and '9b-' in listed(r) and 'ab' not in listed(r), (listed(r)[:6], r.stderr[-200:]))
r = run('[w] {x}\n[v] {y} where(count(in vowels) = 0)\n', '--list', '10'); check('G6: a predefined set enters the candidates only where it is named (here a condition: an ingredient)', listed(r) == ['xy'], (listed(r), r.stderr[-200:]))
r = run('[w] {Città, xyz} where(count(in VOWELS) >= 1)\n[Vowels] {x}\n', '--list', '10'); check('G6: a set of the file with the same name replaces the predefined one, also written after it', listed(r) == ['xyz'], (listed(r), r.stderr[-200:]))
r = run('[lettersExt] {y}\n[w] {Città, xyz} where(count(in LETTERSEXT) >= 1)\n', '--list', '10'); check('G6: also an extended one, the name in any case', listed(r) == ['xyz'], (listed(r), r.stderr[-200:]))
r = run('[w] {x} where count(in vowels) = 0\n', '--count'); check('G6: no note says that a predefined set is an ingredient (it never enters the candidates on its own)', r.returncode == 0 and 'note:' not in r.stdout + r.stderr, r.stderr[-300:])
# a range of characters among the pieces is the list of its characters, as every list (RL22): up to a million, found in the table of their codes (the case PX_RANGE is gone)
r = run('[w] {a\U0001D7D8b, ab, xyz} where count(in range(a, \\u{1FFFF})) = 3\n', '--list', '10'); check('a range of characters among the pieces, beyond plane 0', listed(r) == ['a\U0001D7D8b', 'xyz'], (listed(r), r.stderr[-200:]))
r = run('[w] {ab} where count(in range(\\u{1}, \\u{10FFFF})) >= 1\n', '--count'); check('a range of more than a million characters is the error of every list', r.returncode == 2 and "'range': 1.11e+06 elements are too many (at most 1e+06 here)" in r.stderr, r.stderr[-200:])
for old in ('has', 'exists', 'none', 'every'):
    r = run(pickfile('%s(a)' % old), '--count'); check('%s() is gone (nothing is suggested)' % old, r.returncode == 2 and 'unknown name' in r.stderr and 'count' not in r.stderr, r.stderr[-300:])

# messages for the two most common slips: like without quotes, and where without parentheses followed by something
r = run('[a] where(like ab) {ab}\n', '--count'); check('like without quotes: the message says to put the pattern in quotes', r.returncode == 2 and 'line 1, column 16: syntax error' in r.stderr and 'unknown name' not in r.stderr, r.stderr[-300:])
r = run('[a] where(matches ab) {ab}\n', '--count'); check('matches without quotes: the message says to put the pattern in quotes', r.returncode == 2 and 'line 1, column 19: syntax error' in r.stderr and 'unknown name' not in r.stderr, r.stderr[-300:])
r = run('[a] {abc} where len > 2 uppercase\n', '--count'); check('where without parentheses followed by a function: the message gives the rule and the fix', r.returncode == 2 and 'line 1, column 25: syntax error' in r.stderr and 'line 1, column 25: syntax error' in r.stderr, r.stderr[-300:])
r = run('[a] where(len > 2) uppercase only {abc}\n', '--list', '10'); check('where(len > 2) uppercase only: the fix works', r.returncode == 0 and listed(r) == ['ABC'], (r.stdout, r.stderr[-200:]))

print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
