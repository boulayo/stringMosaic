#!/usr/bin/env python3
# Usage: python3 tests/t_like.py <stringmosaic>
# like "pattern": % = any sequence of characters (also empty), _ = exactly one character (a whole UTF-8 character), \% and \_ = a literal % and _, capital letters and small letters are different.
# It replaces starts("x"), ends("x"), contains("x") (gone: an ordinary unknown name). Every pattern is compared with a Python model on a list of words with accents, % and _; then the places where a
# condition can be written (where, on, group of a pool, a rule of a pick), the errors.
import os, sys, subprocess, tempfile, re, codecs
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='like_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def run(text, *args):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p, '--quiet'] + list(args), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)
def dec(l): return codecs.escape_decode(l.encode('utf-8'))[0].decode('utf-8')           # --list writes a backslash as \\, a UTF-8 character as it is and a byte that is not UTF-8 as \xNN
def listed(r): return sorted(dec(l) for l in r.stdout.split('\n') if l)
def model(pat, t):
    rx = ''; i = 0
    while i < len(pat):
        c = pat[i]
        if c == '\\' and i + 1 < len(pat) and pat[i + 1] in '%_': rx += re.escape(pat[i + 1]); i += 2; continue
        rx += '.*' if c == '%' else ('.' if c == '_' else re.escape(c)); i += 1
    return re.fullmatch(rx, t, re.S) is not None
def elem(w): return '"%s"' % w.replace('\\', '\\\\').replace('"', '\\"') if (w[0] in '%_' or '\\' in w or '"' in w) else w

WORDS = ['cart', 'cup', 'rose', 'a', 'ab', 'abc', 'a_c', 'a%c', '50%', 'x_y', 'éclair', 'àb', 'aXc', 'ac', 'Cart', 'b%', '_', '%', 'a\\c', 'aa', 'aaa', 'ba', 'abab', 'ñandú', '日本語', 'é']
PATS = ['a%', '%a', '%a%', '_%b%', 'a_c', 'a\\%c', 'a\\_c', '%\\%', '\\%%', '%', '_', '__', '%_%', 'c%e', '_a%', '\\%', '\\_', 'é%', '_clair', '%r', 'a%c', '%%a', 'a%%', 'A%', '%x', 'ab%ab', '%a%b%', '___', '日_語', '_本%', 'a%a', '%aa%', '\\\\%']
for pat in PATS:
    r = run('[a] where(like "%s")\n' % pat.replace('\\', '\\\\') .replace('\\\\%', '\\%').replace('\\\\_', '\\_') + '{' + ', '.join(elem(w) for w in WORDS) + '}\n', '--list', '1000')
    exp = sorted(w for w in WORDS if model(pat, w))
    check('like "%s"' % pat, r.returncode == 0 and listed(r) == exp or (not exp and r.returncode == 2), (r.returncode, listed(r), exp, r.stderr[-200:]))

# the places where a condition is written
r = run('[a] where(len >= 3 and not like "c%") {cart, rose, lake}\n', '--list', '10'); check('not like, and', listed(r) == ['lake', 'rose'], listed(r))
r = run('[a] where(LIKE "%e") {cart, rose, lake}\n', '--list', '10'); check('the word like in capital letters', listed(r) == ['lake', 'rose'], listed(r))
r = run("[a] where(like 'c%') {cart, rose}\n", '--list', '10'); check('L35: single quotes are no text: an error', r.returncode == 2 and 'syntax error' in r.stderr, r.stderr[-200:])
r = run('[a] (a_src where(not (like "a%"))) union (a_src where((like "a%")) reverse)\n[a_src] {ab, cd}\n', '--list', '10'); check('on like', listed(r) == ['ab', 'ba', 'cd'], listed(r))
r = run('[a] a_src where((not (like "a%")))\n[a_src] {ab, cd, ax}\n', '--list', '10'); check('where not (like ...)', listed(r) == ['cd'], listed(r))
r = run('[a] a_src uppercase where((like "A%"))\n[a_src] {ab, cd}\n', '--list', '10'); check('where variants like', listed(r) == ['AB'] or listed(r) == ['AB'], listed(r))
r = run('[w] {cart, cup, radio, rose}\n[h] pick 2 from w\n  sep {+}\n  where count(like "c%") >= 1 and count(like "%o") = 0\n', '--list', '20')
check('a group and a rule of a pick', listed(r) == sorted(['cart+cup', 'cart+rose', 'cup+cart', 'cup+rose', 'rose+cart', 'rose+cup']), listed(r))
r = run('[a] where(like "a%") {ab}\n', '--count'); check('--count with like', 'candidates: 1' in r.stdout, r.stdout[-200:])
# like is a reserved word (RL9): a column called like is written [like] in a condition
r = run('[like] {1, 2}\n[kind] {x, y}\n[h] pick 1 from cross(like, kind)\n  where count([like] = 1) >= 1\n', '--list', '10')
check('like as the name of an attribute: [like]', r.returncode == 0 and listed(r) == ['1x', '1y'], (r.returncode, listed(r), r.stderr[-200:]))
r = run('[like] {1, 2}\n[kind] {x, y}\n[h] pick 1 from cross(like, kind)\n  where count(like = 1) >= 1\n', '--list', '10')
check('like written bare is the word: it needs a pattern', r.returncode == 2 and 'syntax error' in r.stderr, (r.returncode, r.stderr[-200:]))

# errors: the old predicates are not words of the language any more (an ordinary unknown name, nothing is suggested)
for old in ('starts("c")', 'ends("c")', 'contains("c")'):
    r = run('[a] where(%s) {cart}\n' % old, '--count'); check('%s: unknown name' % old, r.returncode == 2 and 'unknown name' in r.stderr and 'like' not in r.stderr, r.stderr[-300:])
r = run('[a] where(like) {cart}\n', '--count'); check('like without a pattern', r.returncode == 2, r.stderr[-300:])
r = run('[a] where(like "c\\q") {cart}\n', '--count'); check('like: unknown escape', r.returncode == 2 and 'line 1, column 18: syntax error' in r.stderr, r.stderr[-300:])
r = run('[a] where(like "c%)\ncart\n', '--count'); check('like: unclosed quotes', r.returncode == 2 and 'line 1, column 16: syntax error' in r.stderr, r.stderr[-300:])
r = run('[a] where(like "\\u0001") {cart}\n', '--count'); check('like: the characters 1 and 2 are not allowed', r.returncode == 2 and 'cannot be used in a like pattern' in r.stderr, r.stderr[-300:])
r = run('[w] {x, y}\n[h] pick 2 from w\n  where like "x"\n', '--count'); check('a where without count talks about the whole string produced (4.0)', r.returncode == 0, r.stderr[-300:])

print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
