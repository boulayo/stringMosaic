#!/usr/bin/env python3
# Usage: python3 tests/t_list_stream.py <stringmosaic>
# --list (mosaic_compose_all) reads a streamed set (file(...), a union of files) ONCE, a piece at a time, and combines every piece with all the directions, separators and combinations of the other sets,
# as a host walks them: the order of the lines is "piece by piece" (the candidates of the first piece, then those of the second, ..., and last the candidates without the set if it is optional).
# Every case is written twice, with the streamed set as file(...) and with the same lines as an ordinary set in memory. The expected list is built from the in-memory version, one piece at a time:
# the lines of --list must be those lists one after the other, each piece its block (inside a block the order is that of the units, which walk the sets in memory in another
# order). Then --list N with a small N must give the first N lines of the full list.
import os, sys, subprocess, tempfile, shutil, time, random
from collections import Counter
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='tlist_stream_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text): p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8').write(text); return p
def lst(text, n=10000000):
    r = subprocess.run([TOOL, '--sets', w('s.txt', text), '--list', str(n), '--quiet'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=300)
    return (r.stdout.split('\n')[:-1] if r.returncode == 0 else None), r      # (one line per candidate, also the empty text: B4b-5)
LINES = ['p1', 'x', 'p2', 'yy']
w('one.txt', 'p1\nx\n'); w('two.txt', 'p2\nyy\n'); w('lines.txt', ''.join(l + '\n' for l in LINES))
# each case: name, the text around the streamed set (a function of S, the text of the set or '' when it is absent), whether the set is optional, the lines of the stream in order
# the kinds of the streamed set: ('file', optional) one file; ('union', False) a union of two files (the group is one set whose pieces are the lines of the first file, then of the second)
def streamed(kind, opt):
    if kind == 'file': return '[w] file("lines.txt")\n'
    return '\n[u1] file("one.txt")\n[u2] file("two.txt")\n\n\n[w] u1 union u2'
def inline(line, kind, opt): return '[w] {%s}\n' % line
# body(S, W): the file around the streamed set S, W the streamed set as a component of the candidate ('w', 'w?', or '' when it is absent)
def cand(*c): return '[candidate] cross(%s)\n' % ', '.join(x for x in c if x)
CASES = [
    ('prefix, separator, both directions', lambda S, W: '[a] {x, y}\n' + S + '[s] {-}\n' + cand('a?', W) + '  sep {""}\n  sep [s]\n  directions both\n', 'file', False),
    ('the streamed set is optional', lambda S, W: '[a] {x, y}\n' + S + '[s] {-}\n' + cand('a?', W) + '  sep {""}\n  sep [s]\n  directions both\n', 'file', True),
    ('between two sets, floating set, tail', lambda S, W: '[a] {x, y}\n' + S + '[b] {q}\n[j] {Z}\n[t] {!}\n' + cand('a', W, 'b?', 'floating(j)') + '  tail {""}\n  tail [t]\n  directions both\n', 'file', False),
    ('optional between sets, floating set, tail', lambda S, W: '[a] {x, y}\n' + S + '[b] {q}\n[j] {Z}\n[t] {!}\n' + cand('a?', W, 'b?', 'floating(j)') + '  tail {""}\n  tail [t]\n  directions both\n', 'file', True),
    ('length window', lambda S, W: '[a] {x, yz}\n' + S + '[s] {-}\n' + cand('a?', W) + '  sep {""}\n  sep [s]\n  directions both\n  where len >= 3 and len <= 5\n', 'file', True),
    ('condition on pieces', lambda S, W: '[a] {x, y}\n' + S + cand('a', W) + '  directions both\n  where w != a\n', 'file', False),
    ('a union of two files', lambda S, W: '[a] {x, y}\n' + S + '[s] {-}\n' + cand('a?', W) + '  sep {""}\n  sep [s]\n  directions both\n', 'union', False),
    ('a union of two files, floating set', lambda S, W: '[a] {x}\n' + S + '[j] {Z}\n' + cand('a', W, 'floating(j?)') + '  directions both\n', 'union', False),
]
for name, body, kind, opt in CASES:
    S = streamed(kind, opt); W = 'w?' if opt else 'w'
    got, r = lst(body(S, W))
    pieces = LINES                                       # (the union: the lines of the first file, then of the second: the same four)
    parts = [lst(body(inline(ln, kind, opt), 'w'))[0] for ln in pieces] + ([lst(body('', ''))[0]] if opt else [])
    okc = got is not None and None not in parts; at = 0
    for part in parts if okc else []: okc = okc and Counter(got[at:at + len(part)]) == Counter(part); at += len(part)
    check('%s: --list is the in-memory list piece by piece' % name, okc and at == len(got) and at > 0, (r.returncode, r.stderr[-200:], len(got or []), at, (got or [])[:8], parts[:2]))
    if got is not None and len(got) > 8:
        for n in (1, 5, 8):
            g2, r2 = lst(body(S, W), n)
            check('%s: --list %d gives the first %d lines of the full list' % (name, n, n), g2 == got[:n], (g2, got[:n]))

# a big file behind many elements: --list with a small N stops at once, without reading the file for every prefix
big = w('big.txt', ''.join('w%d\n' % i for i in range(300000)))
pre = ', '.join('e%d' % i for i in range(500))
t0 = time.time(); g, r = lst('[a] {' + pre + '}\n[f] file("big.txt")\n[candidate] cross(a?, f)\n  directions both\n', 6); dt = time.time() - t0
check('--list 6 behind 500 elements and a file of 300000 lines: the first 6 lines of the first piece', g == ['w0', 'e0w0', 'e1w0', 'e2w0', 'e3w0', 'e4w0'] and dt < 20, (g, dt))
# the whole list of such a file, read once: every piece with every prefix (a small version, to compare the multiset)
rnd = random.Random(7); words = ['k%d' % rnd.randint(0, 99999) for _ in range(2000)]
w('mid.txt', ''.join(x + '\n' for x in words))
g, r = lst('[a] {x, y, z}\n[f] file("mid.txt")\n[candidate] cross(a?, f)\n  directions both\n')
exp = []
for x in words: exp += [x, 'x' + x, 'y' + x, 'z' + x, x + 'x', x + 'y', x + 'z']
check('2000 lines behind 3 optional elements, both directions: exactly the pieces in order', g == exp, (None if g is None else len(g), len(exp)))
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); shutil.rmtree(WORK, ignore_errors=True); sys.exit(1 if bad else 0)
