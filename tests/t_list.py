#!/usr/bin/env python3
# Usage: python3 tests/t_list.py <stringmosaic> [SEED] [N]
# '--list N' prints the candidates AS A PROGRAM RECEIVES THEM: all the directions, all the separators, all the tails (the reverse order only with directions both), with the floating sets in
# every position, a single-piece candidate only once, the spaces exactly as the pieces, separators and tails make them (no cleaning; the empty text is a candidate too, B4b-5), the
# length window of the candidate (in characters) and its other conditions on the whole candidate (the composer cuts a prefix that no candidate can make pass: like "ab%", bytes, count).
# Here a separately written Python model enumerates the same candidates for N random configurations (normal and floating sets, optional or not, separators, tails, window, conditions,
# UTF-8) and compares them, as a multiset, with the output of --list; without a window the number of lines must also match the one announced by --count. Then some hand-written cases (including the first line of the list, which must be a single-piece candidate).
import os, sys, subprocess, tempfile, random, re, itertools
from collections import Counter
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 150
WORK = tempfile.mkdtemp(prefix='tlist_'); rnd = random.Random(SEED)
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
def run(text, extra=(), mode='--list'):
    p = os.path.join(WORK, 'sets.txt'); open(p, 'w', encoding='utf-8').write(text)
    a = [TOOL, '--sets', p] + ([mode, '1000000'] if mode == '--list' else [mode]) + ['--quiet'] + list(extra)
    return subprocess.run(a, capture_output=True, text=True, errors='replace', timeout=120)
def layouts(cuts, n):
    """S15: the layouts of the 'sep ... at' lines for n pieces (the rule of the picks): the joints of each line, a line that holds at none is no layout; none: all plain"""
    out = []
    for f in cuts:
        m = frozenset(j for j in range(1, n) if f(j, n))
        if m and m not in out: out.append(m)
    return out or [frozenset()]
def model(sets, seps, tails, window, one_dir, cuts=(), atseps=('',), cond=None):
    """sets: [(elements, required, floating)] in the order of the file; seps, tails: exactly those; cuts and atseps: the 'sep ... at' lines; returns the list (with repetitions) of the
    candidates. The cells of the separators: a layout (one per cut), a plain separator, a separator of 'at'"""
    bb = [s for s in sets if not s[2]]; jo = [s for s in sets if s[2]]; out = []
    dirs = [bb] if (one_dir or len(bb) <= 1) else [bb, bb[::-1]]   # 3.0: with at most one set in the backbone the reverse is equal to the direct one and is not tried
    cells = [(l, si, ai) for l in range(max(len(cuts), 1)) for si in range(len(seps)) for ai in range(len(atseps))]
    for d, B in enumerate(dirs):
        for ci, (l, si, ai) in enumerate(cells):
            first = d == 0 and ci == 0; sep = seps[si]
            def place(cur, j):
                if j == len(jo):
                    if len(cur) < 2 and not first: return
                    lay = layouts(cuts, len(cur)) if len(cur) > 1 else [frozenset()]
                    if l >= len(lay): return
                    m = lay[l]
                    if (not m and ai) or (len(cur) > 1 and len(m) == len(cur) - 1 and si): return
                    base = ''.join((atseps[ai] if i in m else sep) + p if i else p for i, p in enumerate(cur))
                    for t in tails:                                    # (B4b-5: the empty text is a candidate, also with no piece)
                        w = base + t; n = len(w)
                        if (window and (n < window[0] or (window[1] and n > window[1]))) or (cond and not cond(w)): continue
                        out.append(w)
                    return
                els, req, _ = jo[j]
                if not req: place(cur, j + 1)
                for e in els:
                    for pos in range(len(cur) + 1): place(cur[:pos] + [e] + cur[pos:], j + 1)
            def walk(t, cur):
                if t == len(B): place(cur, 0); return
                els, req, _ = B[t]
                if not req: walk(t + 1, cur)
                for e in els: walk(t + 1, cur + [e])
            walk(0, [])
    return out
ALPHA = ['a', 'b', 'c', 'x', 'y', 'ab', 'é', '12', 'Z', ' a', 'b ', ' ', 'c  d', '']
def rand_conf():
    ns = rnd.randint(1, 4); sets = []
    for i in range(ns):
        els = rnd.sample(ALPHA, rnd.randint(1, 3)); sets.append((els, rnd.random() < 0.25, rnd.random() < 0.35))
    seps = [''] + rnd.sample(['-', ' ', '_', '--', '  '], rnd.randint(0, 2)); tails = [''] + rnd.sample(['!', '?', '\n', '1', ' x', '  '], rnd.randint(0, 2))
    window = None
    if rnd.random() < 0.3: lo = rnd.randint(1, 4); window = (lo, rnd.choice([0, lo + rnd.randint(0, 3)]))
    return sets, seps, tails, window
CONDS = {'like "a%"': lambda w: w.startswith('a'), 'like "ab%"': lambda w: w.startswith('ab'), 'like "x-%"': lambda w: w.startswith('x-'), 'like "é%"': lambda w: w.startswith('é'),
         'bytes <= 4': lambda w: len(w.encode()) <= 4, 'bytes >= 4': lambda w: len(w.encode()) >= 4, 'count(in {1, 2}) = 1': lambda w: sum(c in '12' for c in w) == 1,
         'count(in {a, b}) >= 2': lambda w: sum(c in 'ab' for c in w) >= 2, 'not like "%a"': lambda w: not w.endswith('a')}
def q(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'      # in quotes: the spaces at the ends count
CUTS = {'pos = 1': lambda p, n: p == 1, 'pos = pieces - 1': lambda p, n: p == n - 1, 'pos % 2 = 0': lambda p, n: p % 2 == 0, 'pieces = 3 and pos = 2': lambda p, n: n == 3 and p == 2,
        'pos in {1, 3}': lambda p, n: p in (1, 3), 'pos = 9': lambda p, n: p == 9}
def text_of(sets, seps, tails, window, one_dir=False, stream=-1, cuts=(), atseps=('',), conds=()):
    t = ''
    for i, (els, req, flt) in enumerate(sets):
        if i == stream:      # this set is read from a file (--list reads a streamed set once, piece by piece: the same candidates, as a multiset)
            p = os.path.join(WORK, 'stream%d.txt' % i); open(p, 'w', encoding='utf-8').write(''.join(e + '\n' for e in els))
            t += '[s%d] file("%s")\n' % (i, p); continue
        t += '[s%d]\n' % i + '{' + ', '.join(q(e) for e in els) + '}\n'
    comp = ['s%d%s' % (i, '' if req else '?') for i, (els, req, flt) in enumerate(sets)]
    t += '[candidate] cross(%s)\n' % ', '.join([c for c, (_, _, flt) in zip(comp, sets) if not flt] + ['floating(%s)' % c for c, (_, _, flt) in zip(comp, sets) if flt])
    if seps != ['']: t += '  sep {%s}\n' % ', '.join(q(s) for s in seps)
    if tails != ['']: t += '  tail {%s}\n' % ', '.join(q(s) for s in tails)
    for c in cuts: t += '  sep {%s} at %s\n' % (', '.join(q(s) for s in atseps), c)
    if not one_dir: t += '  directions both\n'
    if window: t += '  where len >= %d%s\n' % (window[0], (' and len <= %d' % window[1]) if window[1] else '')
    if conds: t += '  where %s\n' % ' and '.join(conds)
    return t
bad_cases = 0
for k in range(N):
    sets, seps, tails, window = rand_conf(); one_dir = rnd.random() < 0.3; notail = rnd.random() < 0.2; onesep = rnd.random() < 0.15
    extra = []; S = list(seps); T = list(tails)
    if notail: T = ['']                                       # no tail
    if onesep: S = ['', '+']                                  # one separator and the 'nothing'
    if rnd.random() < 0.2 and len(S) > 1: S = S[1:]           # L11: exactly the separators of the sep lines, without "" too
    if rnd.random() < 0.2 and len(T) > 1: T = T[1:]           # and the tails
    cuts = rnd.sample(sorted(CUTS), rnd.randint(1, 2)) if rnd.random() < 0.3 else []      # S15: 'sep ... at' lines in the candidate
    atseps = rnd.sample(['/', '|', '', '//'], rnd.randint(1, 2)) if cuts else ['']
    cand_st = [i for i, x in enumerate(sets) if not x[2] and all(e == e.strip(' ') and e for e in x[0])]
    stream = rnd.choice(cand_st) if cand_st and rnd.random() < 0.4 else -1      # one set of the backbone read from a file in some of the configurations
    conds = rnd.sample(sorted(CONDS), rnd.randint(1, 2)) if rnd.random() < 0.4 else []      # conditions on the whole candidate besides the window
    txt = text_of(sets, S, T, window, one_dir, stream, cuts, atseps, conds)
    r = run(txt, extra)
    exp = model(sets, S, T, window, one_dir, [CUTS[c] for c in cuts], atseps, (lambda w: all(CONDS[c](w) for c in conds)) if conds else None)
    gotl = [unescape(l) for l in r.stdout.split('\n')[:-1]] if r.returncode == 0 else None      # (one line per candidate, also the empty one: B4b-5)
    # a tail with '\n' inside is printed with the escape, so the comparison is on the real strings
    good = gotl is not None and Counter(gotl) == Counter(exp)
    if good and not window and not conds:
        c = run(txt, extra, '--count'); m = re.search(r'^candidates: (\d+)$', c.stdout, re.M)
        good = bool(m) and int(m.group(1)) == len(gotl)
    if not good:
        bad_cases += 1
        if bad_cases <= 5: check('random config %d' % k, False, 'rc=%s %s | expected %d lines, got %s\n%s' % (r.returncode, r.stderr[-200:], len(exp), None if gotl is None else len(gotl), txt))
check('%d random configurations: --list = the Python model (and = --count without a window)' % N, bad_cases == 0, '%d different' % bad_cases)
# ---- by hand
def hand(name, text, expected, extra=()):
    r = run(text, extra); g = [unescape(l) for l in r.stdout.split('\n')[:-1]]
    check(name, r.returncode == 0 and Counter(g) == Counter(expected), 'rc=%s got %s' % (r.returncode, g[:20]))
hand('two sets, one separator, two directions: every 2-piece candidate comes out once per direction and per separator',
     '[a] {x}\n[b] {y}\n[s] {-}\n\n[candidate] cross(a?, b?)\n  sep {""}\n  sep [s]\n  directions both\n', ['', 'x', 'y', 'xy', 'x-y', 'yx', 'y-x'])      # (B4b-5: and the empty text, both absent)
hand('tails: every candidate comes out with every tail and without', '[a] {x}\n[t] {!}\n\n[candidate] cross(a)\n  tail {""}\n  tail [t]\n', ['x', 'x!'])
hand('a single separator: {+}, plus none', '[a] {x}\n[b] {y}\n[s] {+}\n\n[candidate] cross(a?, b?)\n  sep {""}\n  sep [s]\n', ['', 'x', 'y', 'xy', 'x+y'])
hand('window len 3..3 in the candidate: characters count (é = 1)', '[a] {é, ab, abc}\n[candidate] cross(a)\n  where len >= 3 and len <= 3\n', ['abc'])
hand('window len 1..1 in the candidate: é (1 character, 2 bytes) fits', '[a] {é, ab}\n[candidate] cross(a)\n  where len >= 1 and len <= 1\n', ['é'])
hand('a floating set without ? in every position, in both directions (Z alone once only; the pairs once per direction)', '[a] {x}\n[b] {y}\n[j] {Z}\n[candidate] cross(a?, b?, floating(j))\n  directions both\n',
     ['Z', 'Zx', 'Zx', 'xZ', 'xZ', 'Zy', 'Zy', 'yZ', 'yZ', 'Zxy', 'xZy', 'xyZ', 'Zyx', 'yZx', 'yxZ'])
hand('the conditions cut while composing: like with a separator', '[a] {a, ab}\n[b] {b, x}\n[candidate] cross(a, b)\n  sep {"", "-"}\n  where like "a-b%"\n', ['a-b'])
hand('the conditions cut while composing: the separator of \'at\' counts in len', '[a] {ab, x}\n[b] {c, dd}\n[candidate] cross(a, b)\n  sep {//} at pos = 1\n  where len >= 5\n', ['ab//c', 'ab//dd', 'x//dd'])
# D3: one rule to print a candidate, as the hits print it: the UTF-8 characters as they are; \\ \n \r \t, the other control characters and the bytes that are not UTF-8 as escapes
r = run('[deck] {A♥, K♠}\n[hand] pick 2 from deck\n  sep {" "}\n')
check('--list prints A♥ K♠ as it is written, not as \\xHH', r.returncode == 0 and r.stdout.split('\n')[:2] == ['A♥ K♠', 'K♠ A♥'], (r.stdout[:200], r.stderr[-200:]))
r = run('[w] {"a\\tb\\u0001c", "x\\\\y", "\\u0085z"}\n')
check('--list: a tab, a control character (C0 and C1) and a backslash are escapes', r.returncode == 0 and r.stdout.split('\n')[:3] == ['a\\tb\\x01c', 'x\\\\y', '\\xc2\\x85z'], (r.stdout[:200], r.stderr[-200:]))
# VP1: a big set first and few prefixes: the units of work walk it in pieces of consecutive elements (CM_UNIT_PIECE), and --list walks the units in order: every candidate once, in order
r = run('[n] {range(1, 70000)}\n[z] {x, y}\n\n[candidate] cross(n, z)'); got = r.stdout.split('\n')[:-1]
check('VP1: a set of 70000 elements first, walked by the units in pieces: the 140000 candidates once each, in order', r.returncode == 0 and got == ['%d%s' % (i, z) for i in range(1, 70001) for z in 'xy'],
      (r.returncode, len(got), len(set(got)), got[:3], got[-3:]))
# EF11: no backbone (permute, or every component floating): the units of work are cut on the floating sets, each absent or an element at a position (cm_placed), and a big one is walked in
# pieces; the order is that of the walk with one thread, whatever the units are: the first set varies slowest, first absent, then each element at each position
def orders(sets):
    out = [()]
    for opt, els in sets: out = [q for p in out for q in ([p] if opt else []) + [p[:i] + (e,) + p[i:] for e in els for i in range(len(p) + 1)]]
    return [''.join(p) for p in out]
for name, sets in (('8 sets of one element', [(0, c) for c in 'abcdefgh']), ('6 sets, two of them optional, one of 5 elements', [(0, 'ab'), (1, 'c'), (0, 'defgh'), (1, 'ij'), (0, 'k'), (0, 'l')]),
                   ('a set of 40000 elements after one of one', [(0, 'x'), (0, [str(i) for i in range(1, 40001)])]), ('an optional set of 40000 elements, then one of one', [(1, [str(i) for i in range(1, 40001)]), (0, 'x')])):
    txt = ''.join('[s%d] {%s}\n' % (i, 'range(1, 40000)' if len(e) == 40000 else ', '.join(e)) for i, (o, e) in enumerate(sets)); pcs = ['s%d' % i for i in range(len(sets))]
    for head, one in (('permute', '%s'), ('cross', 'floating(%s)')):
        r = run(txt + '[candidate] %s(%s)\n' % (head, ', '.join(one % p + '?' * o for p, (o, e) in zip(pcs, sets)))); got = r.stdout.split('\n')[:-1]; exp = orders(sets)
        check('EF11: %s of %s: the %d candidates in the order of the walk' % (head, name, len(exp)), r.returncode == 0 and got == exp, (r.returncode, len(got), len(exp), got[:3], got[-3:], r.stderr[-200:]))
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
