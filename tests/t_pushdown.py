#!/usr/bin/env python3
# Usage: python3 tests/t_pushdown.py <stringmosaic> [seed] [cases]
# A where(...) right after substring(...) or cross(...) is used while the strings are generated (mosaic_pushdown.h): the result must be exactly the same as filtering afterwards.
# The random cases are compared with a Python model: substring windows and concatenations, filtered by len, bytes, count of a set of characters and the start of a like.
import os, sys, subprocess, tempfile, random, itertools
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 200
WORK = tempfile.mkdtemp(prefix='pushdown_'); rnd = random.Random(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def unescape(line):
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
def run(text, extra=()):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text + '\n[top] cross(s)\n')     # s a set (used by top), not the candidate written as a cross
    r = subprocess.run([TOOL, '--sets', p, '--list', '10000000', '--quiet'] + list(extra), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=300)
    return r, set(unescape(l) for l in r.stdout.split('\n') if l)
ALPH = ['a', 'b', 'c', 'e', 'é', '♠', '1']
OPS = {'=': lambda x, y: x == y, '=': lambda x, y: x == y, '>=': lambda x, y: x >= y, '<=': lambda x, y: x <= y, '<': lambda x, y: x < y, '>': lambda x, y: x > y, '!=': lambda x, y: x != y}
def rcond():
    """a condition in the language and its Python version"""
    terms = []
    for _ in range(rnd.randint(1, 3)):
        k = rnd.random(); op = rnd.choice(list(OPS)); v = rnd.randint(0, 5)
        if k < 0.3: terms.append(('len %s %d' % (op, v), lambda s, op=op, v=v: OPS[op](len(s), v)))
        elif k < 0.45: terms.append(('bytes %s %d' % (op, v + 1), lambda s, op=op, v=v: OPS[op](len(s.encode()), v + 1)))
        elif k < 0.75:
            st = rnd.sample(ALPH, rnd.randint(1, 3)); terms.append(('count(in {%s}) %s %d' % (', '.join(st), op, v % 4), lambda s, st=st, op=op, v=v: OPS[op](sum(ch in st for ch in s), v % 4)))
        elif k < 0.9:
            pre = rnd.choice(['a', 'ab', 'é', 'b1', '♠']); terms.append(('like "%s%%"' % pre, lambda s, pre=pre: s.startswith(pre)))
        else: terms.append(('not (len = %d)' % v, lambda s, v=v: len(s) != v))
    return ' and '.join(t for t, _ in terms), (lambda s, fs=[f for _, f in terms]: all(f(s) for f in fs))
nfail = 0
for i in range(N):
    ctext, cfun = rcond()
    if rnd.random() < 0.5:
        word = ''.join(rnd.choice(ALPH) for _ in range(rnd.randint(1, 14))); lo = rnd.randint(1, 3); hi = rnd.choice([None, lo + rnd.randint(0, 5)])
        mode = rnd.choice(['', ' only'])                                                 # without only the element stays too, if it passes the where (H5-u)
        text = '[s] {%s} substring(%d, %s)%s where(%s)' % (word, lo, '1000' if hi is None else hi, mode, ctext)
        want = set(word[a:a + l] for a in range(len(word)) for l in range(lo, (len(word) - a if hi is None else min(hi, len(word) - a)) + 1) if l > 0 and cfun(word[a:a + l]))
        if mode == '' and cfun(word): want.add(word)
    else:
        x = rnd.sample(['a', 'b', 'ab', 'é', '1', 'e'], rnd.randint(1, 4)); y = rnd.sample(['c', 'a', '♠', 'é', 'bb', 'u'], rnd.randint(1, 4))
        comps = ['x', 'y'] + [rnd.choice(['x', 'y', '{-}']) for _ in range(rnd.randint(0, 2))]; rnd.shuffle(comps)     # both sets are ingredients: the composite is the only candidate set
        pools = [x if c == 'x' else (y if c == 'y' else ['-']) for c in comps]; npc = len(comps)
        if rnd.random() < 0.5:                                                   # the condition in the header
            text = '[x] {%s}\n[y] {%s}\n[s] cross(%s) where(%s)' % (', '.join(x), ', '.join(y), ', '.join(comps), ctext)
            want = set(''.join(t) for t in itertools.product(*pools) if cfun(''.join(t)))
        else:                                                                    # the lines under the header: where (split in several lines), sep, sep ... at
            lines = ['  where %s' % t for t in ctext.split(' and ')] if rnd.random() < 0.8 else []
            seps = rnd.choice([None, [''], ['/'], ['', '/'], ['', '+', '/']]); ats = []
            if seps is not None: lines.append('  sep {%s}' % ', '.join('"%s"' % t for t in seps))
            if rnd.random() < 0.5:                                               # one or two 'sep ... at' lines (S15: alternative layouts), with one or two separators
                atseps = rnd.choice([['|'], ['1'], ['é'], ['|', '1']])
                for _ in range(rnd.choice([1, 1, 2])):
                    k = rnd.random()
                    if k < 0.4: v = rnd.randint(1, 3); ats.append(('pos = %d' % v, lambda q, n, v=v: q == v))
                    elif k < 0.7: ats.append(('pos in {1, 3}', lambda q, n: q in (1, 3)))
                    else: ats.append(('pos = pieces - 1', lambda q, n: q == n - 1))
                    lines.append('  sep {%s} at %s' % (', '.join('"%s"' % a for a in atseps), ats[-1][0]))
            rnd.shuffle(lines); lines.sort(key=lambda l: l.startswith('  where'))          # the parts of the cross, in any order, then its where lines
            text = '[x] {%s}\n[y] {%s}\n[s] cross(%s)\n%s' % (', '.join(x), ', '.join(y), ', '.join(comps), '\n'.join(lines))
            masks = []                                                           # the layouts: the joints of each line, a line that holds at no joint is none (all plain if no line holds)
            for c in ats:
                m = frozenset(j for j in range(1, npc) if c[1](j, npc))
                if m and m not in masks: masks.append(m)
            want = set()
            for m in masks or [frozenset()]:
                for a in (atseps if m else ['']):
                    for sp in (seps or ['']):
                        for t in itertools.product(*pools):
                            out = t[0]
                            for j in range(1, npc): out += (a if j in m else sp) + t[j]
                            if not lines or not any(l.startswith('  where') for l in lines) or cfun(out): want.add(out)
    small = rnd.random() < 0.3                                                   # a tiny memory budget: the pruned generation or the generation on the fly
    r, got = run(text, ['--ram-budget', '0.000001'] if small else [])
    if r.returncode != 0 or got != want:
        if r.returncode == 0 and not want and 'no' in r.stderr and not got: continue
        nfail += 1; check('random #%d' % i, False, 'rc=%d\n%s\nmissing: %s\nextra: %s\n%s' % (r.returncode, text, sorted(want - got)[:6], sorted(got - want)[:6], r.stderr[-300:]))
        if nfail >= 5: break
if nfail == 0: check('random: %d substring/cross + where (in the header or as lines with sep / sep at) equal to the model' % N, True)
# the windows of a long text are found without walking all the substrings
import time
s = ''.join(random.Random(5).choice('abcdefghi') for _ in range(6000))
t0 = time.time(); r, got = run('[s] {' + s + '} classes(M = in range(a, d), F = in range(e, i)) substring(1, 10000) where(count(in M) = 7 and count(in F) = 20)\n')
want = set()
for a in range(len(s)):
    m = f = 0
    for b in range(a, len(s)):
        m += s[b] in 'abcd'; f += s[b] in 'efghi'
        if m > 7 or f > 20: break
        if m == 7 and f == 20: want.add(s[a:b + 1])
check('windows of a text of 6000 characters: the same as the model, in a few seconds', r.returncode == 0 and got == want and time.time() - t0 < 20, (r.returncode, len(got), len(want), time.time() - t0))
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
