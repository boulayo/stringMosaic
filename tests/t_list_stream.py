#!/usr/bin/env python3
# Usage: python3 tests/t_list_stream.py <stringmosaic>
# --list (mosaic_compose_all) reads a streamed set (file(...), a union of files) ONCE, 64 pieces at a time, and walks every block of pieces as the elements of a set in memory: the order of
# the lines is "block by block", and last come the candidates without the set, if it is optional.
# Every case is written with the streamed set as file(...) and with the same lines as an ordinary set in memory: --list must give the same lines, block by block, and --list N with a small N
# the first N of them. A long file (several blocks) must give the lists of its blocks one after the other.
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
def inline(lines): return '[w] {%s}\n' % ', '.join(lines)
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
    parts = [lst(body(inline(LINES), 'w'))[0]] + ([lst(body('', ''))[0]] if opt else [])
    okc = got is not None and None not in parts; at = 0
    for part in parts if okc else []: okc = okc and Counter(got[at:at + len(part)]) == Counter(part); at += len(part)
    check('%s: --list gives the lines of the set in memory, then those without the set' % name, okc and at == len(got) and at > 0, (r.returncode, r.stderr[-200:], len(got or []), at, (got or [])[:8], parts[:2]))
    if got is not None and len(got) > 8:
        for n in (1, 5, 8):
            g2, r2 = lst(body(S, W), n)
            check('%s: --list %d gives the first %d lines of the full list' % (name, n, n), g2 == got[:n], (g2, got[:n]))

# a big file behind many elements: --list with a small N stops at once, without reading the file for every prefix
big = w('big.txt', ''.join('w%d\n' % i for i in range(300000)))
pre = ', '.join('e%d' % i for i in range(500))
t0 = time.time(); g, r = lst('[a] {' + pre + '}\n[f] file("big.txt")\n[candidate] cross(a?, f)\n  directions both\n', 6); dt = time.time() - t0
check('--list 6 behind 500 elements and a file of 300000 lines: the first 6 lines of the first block', g == ['w0', 'w1', 'w2', 'w3', 'w4', 'w5'] and dt < 20, (g, dt))
# the whole list of such a file, read once: every block of 64 pieces with every prefix, in both directions; one line is longer than the buffer of the block
rnd = random.Random(7); words = ['k%d' % rnd.randint(0, 99999) for _ in range(2000)]; words[700] = 'L' * 9000
w('mid.txt', ''.join(x + '\n' for x in words))
g, r = lst('[a] {x, y, z}\n[f] file("mid.txt")\n[candidate] cross(a?, f)\n  directions both\n')
B = 7 * 64; exp = [c for x in words for c in (x, 'x' + x, 'y' + x, 'z' + x, x + 'x', x + 'y', x + 'z')]
check('2000 lines behind 3 optional elements, both directions: each candidate once', g is not None and Counter(g) == Counter(exp), (None if g is None else len(g), len(exp)))
check('... the first block: its pieces after each prefix, then before it', g is not None and g[:B] == [p + x for p in ('', 'x', 'y', 'z') for x in words[:64]] + [x + p for x in words[:64] for p in 'xyz'], (g or [])[:8])
# conditions that cut the prefixes (len, bytes, count, the start of a like, a column) with the streamed set in any place, lines of different lengths, floating sets: as in memory
rnd = random.Random(22); wrong = []
for case in range(150):
    ws = lambda k: rnd.sample(['a', 'bb', 'ccc', 'ab', 'dddd', 'è', 'xyzxyz', 'q'], k); lines = ws(rnd.randint(2, 6)); w('cut.txt', ''.join(x + '\n' for x in lines))
    names = ['a', 'b', 'c'][:rnd.randint(1, 3)]; body = ''.join('[%s] {%s}\n' % (n, ', '.join(ws(rnd.randint(1, 4)))) for n in names)
    comp = [n + ('?' if rnd.random() < .3 else '') if rnd.random() < .75 else 'floating(%s)' % n for n in names]; comp.insert(rnd.randint(0, len(comp)), 'f' + ('?' if rnd.random() < .3 else ''))
    conds = rnd.sample(['len <= %d' % rnd.randint(2, 9), 'len >= %d' % rnd.randint(3, 10), 'bytes = %d' % rnd.randint(3, 9), 'count(in {a}) = %d' % rnd.randint(0, 2), 'like "ab%"', 'a != "bb"', 'len(f) > 1'], rnd.randint(1, 3))
    tail = '[k] cross(%s)\n%s  where %s\n' % (', '.join(comp), rnd.choice(['', '  sep {"", -}\n', '  directions both\n']), ' and '.join(conds))
    g, r = lst(body + '[f] file("cut.txt")\n' + tail); m, r2 = lst(body + '[f] {%s}\n' % ', '.join(lines) + tail)
    if g is None or m is None or Counter(g) != Counter(m): wrong.append((body + tail, lines, r.stderr[-200:], len(g or []), len(m or [])))
check('150 random crosses with conditions: a file gives the candidates of the same lines in memory', not wrong, (len(wrong), wrong[:1]))
# the estimate of --count sees what a condition leaves out before the lines are walked: one pair of nine passes
w('many.txt', ''.join('w%d\n' % i for i in range(20000)))
r = subprocess.run([TOOL, '--count', '--quiet', '--count-limit', '1', '--count-sample', '50000', '--sets', w('s.txt', '[a] range(1, 4)\n[b] range(1, 9)\n[f] file("many.txt")\n[c] cross(a, b, f)\n  where a = b\n')], capture_output=True, text=True, cwd=WORK)
est = r.stdout.split('candidates: about ')[1].split()[0] if 'candidates: about ' in r.stdout else '0'
check('--count on a sample: a ninth of 720000 candidates', 72000 < float(est) < 88000, r.stdout + r.stderr)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); shutil.rmtree(WORK, ignore_errors=True); sys.exit(1 if bad else 0)
