#!/usr/bin/env python3
# Usage: python3 tests/t_regex.py <stringmosaic> [seed] [n]
# 3.1: the predicate  matches "pattern"  is a hand-made regular expression engine (src/mosaic_regex.h). Here it is compared with Python's re module
# (with re.ASCII: \d \w \s and (?i) are ASCII only, as in the program) on random patterns of the common subset and on a fixed list of texts:
# every pattern must keep EXACTLY the same texts. Then the syntax errors of the patterns and a pathological pattern (linear time).
import os, random, re, subprocess, sys, tempfile, time
def lq(e):                                                          # an element as a list in braces reads it (L57): in quotes when it has to be
    return '"%s"' % e.replace('\\', '\\\\').replace('"', '\\"') if not e or e != e.strip(' \t') or re.search(r'[,{}()\[\]"#\\]', e) or re.match(r'\w+\s*\(', e) else e
def lst_of(els): return '{' + ', '.join(lq(e) for e in els) + '}'
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 300
WORK = tempfile.mkdtemp(prefix='regex_'); ok = bad = 0; rnd = random.Random(SEED)
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8', newline='').write(text); return p
def lst(sets, extra=()):
    r = subprocess.run([TOOL, '--sets', sets, '--list', '100000', '--quiet'] + list(extra), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)
    return r
ALPHA = 'abcd01 _-'
TEXTS = ['', 'a', 'b', 'ab', 'abc', 'abcd', 'aab', 'abab', 'dcba', 'a1', '1a', '10', '007', 'a_b', 'a-b', 'a b', ' a', 'a ', 'ccc', 'cd01', 'Abc', 'ABC', 'aBc', 'xyz', 'èa', 'abécd', '___', '--', '0000', 'abcabc', 'bbbb', 'a0b1c', 'd', 'dd', 'ddd', 'ba', 'bca', 'cab', '1', '12', '123', 'a1b2', ' ', '  ', 'a  b', 'caab', 'daad']
TEXTS = sorted(set(t for t in TEXTS if t and '\n' not in t and t == t.strip(' ')))        # written as bare lines, which lose the spaces at their ends: here spaces only in the middle
def atom(d):
    r = rnd.random()
    if r < 0.40: return rnd.choice('abcd01_-')
    if r < 0.50: return '.'
    if r < 0.62: return rnd.choice([r'\d', r'\w', r'\s', r'\D', r'\W', r'\S'])
    if r < 0.78:
        neg = '^' if rnd.random() < 0.3 else ''
        items = ''.join(rnd.choice(['a-c', 'b-d', '0-1', 'a', 'd', r'\d', '_', ' ', '-', r'\u0061-\u0063', r'\u00e8']) if rnd.random() < 0.9 else 'c' for _ in range(rnd.randint(1, 3)))
        if items.endswith('-') : items = items[:-1] + r'\-'
        return '[' + neg + items + ']'
    if d > 0 and r < 0.92: return '(' + alt(d - 1) + ')'
    return rnd.choice(['a', 'b', 'c', 'd', r'\u0062', r'\u00e8', r'\-'])
def piece(d):
    a = atom(d); r = rnd.random()
    if r < 0.50: return a
    if r < 0.62: return a + '*'
    if r < 0.74: return a + '+'
    if r < 0.84: return a + '?'
    m = rnd.randint(0, 2); n = rnd.choice([m, m + 1, m + 2, None])
    return a + ('{%d}' % m if n == m else ('{%d,}' % m if n is None else '{%d,%d}' % (m, n)))
def cat(d): return ''.join(piece(d) for _ in range(rnd.randint(1, 3)))
def alt(d): return '|'.join(cat(d) for _ in range(rnd.choice([1, 1, 1, 2])))
def pattern():
    p = alt(2)
    if rnd.random() < 0.25: p = '^' + p
    if rnd.random() < 0.25: p = p + '$'
    if rnd.random() < 0.15: p = '(?i)' + p
    return p
def pyflags(p):
    f = re.ASCII
    if p.startswith('(?i)'): f |= re.I; p = p[4:]
    return p, f
elems = lst_of(TEXTS)
bads = 0
for it in range(N):
    p = pattern()
    pp, fl = pyflags(p)
    try: rx = re.compile(pp, fl)
    except re.error: continue
    want = sorted(t for t in TEXTS if rx.search(t))
    hdr = 'where(matches "%s")' % p.replace('"', '\\"')
    r = lst(w('s.txt', '[a] %s %s\n' % (elems, hdr)))
    got = sorted(r.stdout.split('\n')[:-1]) if r.returncode == 0 else None
    got = sorted(x.encode('latin-1').decode('unicode_escape').encode('latin-1').decode('utf-8') if '\\x' in x else x for x in got) if got is not None else None
    if got != want:
        bads += 1
        if bads <= 6: check('pattern %r' % p, False, (r.returncode, r.stderr[-200:], 'got', got, 'expected', want))
check('%d random patterns = Python re module' % N, bads == 0, bads)
BADRX = 'line 1, column 23: matches "%s": invalid regular expression'
for name, p, frag in (('unclosed class', '[abc', BADRX), ('unclosed group', '(ab', BADRX), ('extra closing parenthesis', 'ab)', BADRX), ('repeat of nothing', '*a', BADRX),
                      ('{m,n} reversed', 'a{3,1}', BADRX), ('{ without a number', 'a{x}', BADRX), ('too many repetitions', 'a{101}', BADRX), ('it ends with a backslash (the quote stays open)', 'ab\\', 'line 1, column 23: syntax error'), ('\\D in a class', '[\\D]', BADRX),
                      ('a back-reference (E13: it was read as the digit)', '(a)\\1', 'back-references are not supported'), ('a back-reference without a group', 'a\\9b', 'back-references are not supported')):
    r = lst(w('s.txt', '[a] {x} where(matches "%s")' % p.replace('"', '\\"')))
    check('clear error: ' + name, r.returncode == 2 and (frag % p if '%s' in frag else frag) in r.stderr, r.stderr[-300:])
t0 = time.time(); long_s = 'a' * 5000
r = lst(w('s.txt', '[a] {%s, ab, b} where(matches "^(a*)*b$")' % long_s))
check('the pathological pattern (a*)*b on 5000 characters: linear time (< 10 s)', r.returncode == 0 and r.stdout.split('\n')[:-1] == ['ab', 'b'] and time.time() - t0 < 10, (r.returncode, r.stdout[:80], time.time() - t0))
BITS = [''.join(rnd.choice('ab') for _ in range(rnd.randint(9, 24))) for _ in range(60)]; MANY = '^(a|b)*a(a|b){9}$'
r = lst(w('s.txt', '[a] %s where(matches "%s")' % (lst_of(sorted(set(BITS))), MANY)))
check('a pattern with too many states for a table (2^10)', r.returncode == 0 and r.stdout.split('\n')[:-1] == [x for x in sorted(set(BITS)) if re.search(MANY, x)], r.stderr[-200:])
r = lst(w('s.txt', '[a] {a1, ab}\n[c] cross(a, {-})\n  where a matches "a\\1"\n'))
check('a back-reference: the message has its place (line 3, the pattern, with the mark)', r.returncode == 2 and 'line 3, column 19: matches "a\\1": back-references are not supported\n    where a matches "a\\1"\n                    ^\n' in r.stderr, r.stderr[-300:])
# ---- the escapes of a pattern: the classes, those of every text, a sign; the rest is an error
W = ['perché', 'u6', '日本', 'casa', 'bcasab', 'a.b', 'q', 'K♠', 'a-', '"', '\\']
for p, want in ((r'\u65e5', ['日本']), (r'\u{65e5}\u672c$', ['日本']), (r'^[\u0800-\uFFFF]+$', ['日本']), (r'[\u{2660}\u{e9}]', ['perché', 'K♠']), (r'\é$', ['perché']), (r'[\é\♠]', ['perché', 'K♠']), (r'\.', ['a.b']), (r'^[\u0061-c]\-$', ['a-']),
                (r'\"', ['"']), (r'\\', ['\\\\']), (r'(?i)^\u0043ASA$', ['casa']), (r'\u0063{1}asa\u{62}+', ['bcasab']), (r'[^\u{0}-\u{7f}]', None), (r'\t|\n|\r|^\w$', ['q'])):
    r = lst(w('s.txt', '[a] {%s}\n[k] a where matches "%s"\n' % (', '.join('"%s"' % x.replace('\\', '\\\\').replace('"', '\\"') for x in W), p))); got = r.stdout.split('\n')[:-1]
    check('escapes: %s' % p, (r.returncode == 0 and sorted(got) == sorted(want)) if want else 'wrong escape \\u' in r.stderr, (r.returncode, got, r.stderr[-200:]))
for p, c in ((r'\bcasa\b', 'b'), (r'\q', 'q'), (r'\x41', 'x'), (r'\f', 'f'), (r'a\0', '0'), (r'[\1]', '1'), (r'[a-\z]', 'z'), (r'\u12', 'u'), (r'\u{}', 'u'), (r'\u{110000}', 'u'), (r'[\B]', 'B')):
    r = lst(w('s.txt', '[a] {casa, q, x41, a0}\n[k] a where matches "%s"\n' % p))
    check('a wrong escape is an error: %s' % p, r.returncode == 2 and 'line 2, column 21: matches "%s": wrong escape \\%s\n' % (p, c) in r.stderr, (r.returncode, r.stdout[:80], r.stderr[-200:]))
r = lst(w('s.txt', '[a] {x} where(matches "^(?i)A")'))
check('(?i) not at the start: an error', r.returncode == 2, r.stderr[-200:])
import shutil; shutil.rmtree(WORK, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
