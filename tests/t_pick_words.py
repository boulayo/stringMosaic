#!/usr/bin/env python3
# Usage: python3 tests/t_pick_words.py <stringmosaic> [seed] [number_of_cases]
# Random test of the picks from pools of WORDS (not cards): the pool is a union of 1-3 blocks (plain sets) with functions in its header
# (uppercase, lowercase, capitalize, reverse, remove(1)): its elements after them are the objects (a set like the others); the pick has a size (number, range or list), with or without
# replacement, 'where ascending(idx)' or not, one or two separators, and 'where' lines with conditions on the TEXT of the objects
# (len, like, matches, count(in vowels), in BLOCK, in {..}, not/and/or) inside count / sum / max / first / last / adjacent.
# Each case is compared with a brute-force Python reference: the candidates of --list (each string once, as in every set) and the count must coincide.
import os, sys, subprocess, tempfile, random, itertools, collections, re
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 120
WORK = tempfile.mkdtemp(prefix='pickwords_')
NAMES = ['house', 'Dog', 'cat', 'sun2', '2024', 'ok!', 'a-b', 'Moon', '1999', 'sea', 'x', 'Ab12', 'ZZ', '03', 'mo9', 'river', 'Ro', 'ta7', 'Echo', 'v8']
BLOCKS = ['word', 'number', 'mixed']
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    if not cond: print('FAIL ' + name + (' - ' + note[:1500] if note else ''), flush=True)
    ok += bool(cond); bad += not cond

def upper(s): return ''.join(c.upper() if 'a' <= c <= 'z' else c for c in s)
def lower(s): return ''.join(c.lower() if 'A' <= c <= 'Z' else c for c in s)
FUNCS = {'uppercase': lambda s: {s, upper(s)}, 'lowercase': lambda s: {s, lower(s)}, 'reverse': lambda s: {s, s[::-1]},
         'capitalize': lambda s: {s, (upper(s[0]) + lower(s[1:])) if s else s},
         'remove(1)': lambda s: {s} | {s[:i] + s[i + 1:] for i in range(len(s))}}
def spellings(name, funcs):
    cur = [name]
    for f in funcs:                                                   # in the written order, each adds its variants
        nxt = []
        for s in cur:
            for v in sorted(FUNCS[f](s)):
                if v not in nxt: nxt.append(v)
        cur = nxt
    return cur                                                       # (B4b-6: the empty text that remove(1) gives is an object like the others)

def vowels(s, caps): return sum(c in ('aeiouAEIOU' if caps else 'aeiou') for c in s)     # the predefined set vowels is lower case (G6); with its capitals: (vowels uppercase)
def like(s, pat):
    rx = ''.join('.*' if c == '%' else '.' if c == '_' else re.escape(c) for c in pat)
    return re.fullmatch(rx, s, re.S) is not None

class Case:
    def __init__(s, r):
        s.r = r; nb = r.randint(1, 3); pool = r.sample(NAMES, r.randint(max(2, nb), 8))
        cuts = sorted(r.sample(range(1, len(pool)), nb - 1)) if nb > 1 else []
        s.blocks = list(zip(BLOCKS[:nb], [pool[a:b] for a, b in zip([0] + cuts, cuts + [len(pool)])]))
        s.funcs = r.sample(sorted(FUNCS), r.choice([0, 0, 1, 1, 2]))
        s.objs = []                                                              # the pool: its elements after the functions, in order, each string once
        for b, ws in s.blocks:
            for w in ws:
                for v in spellings(w, s.funcs):
                    if v not in [o[0] for o in s.objs]: s.objs.append((v, frozenset(bb for bb, wws in s.blocks if v in wws)))
    # ---- conditions on one object: (text for the file, python predicate on (word, block))
    def p(s, d=1):
        r = s.r; c = r.random()
        if d > 0 and c < 0.2:
            k = r.choice(['and', 'or', 'not'])
            if k == 'not': t, f = s.p(d - 1); return 'not (%s)' % t, lambda o, f=f: not f(o)
            (t1, f1), (t2, f2) = s.p(d - 1), s.p(d - 1)
            return ('(%s) %s (%s)' % (t1, k, t2), (lambda o: f1(o) and f2(o)) if k == 'and' else (lambda o: f1(o) or f2(o)))
        c = r.random(); op = r.choice(['=', '!=', '<', '<=', '>', '>=']); k = r.randint(1, 5)
        cmp = {'=': lambda a, b: a == b, '!=': lambda a, b: a != b, '<': lambda a, b: a < b, '<=': lambda a, b: a <= b, '>': lambda a, b: a > b, '>=': lambda a, b: a >= b}[op]
        if c < 0.25: return 'len %s %d' % (op, k), lambda o: cmp(len(o[0]), k)
        if c < 0.4: kk = r.randint(0, 2); caps = r.random() < 0.5; return 'count(in %s) %s %d' % ('(vowels uppercase)' if caps else 'vowels', op, kk), lambda o: cmp(vowels(o[0], caps), kk)
        if c < 0.55: b = r.choice(s.blocks)[0]; return 'in %s' % b, lambda o: b in o[1]
        if c < 0.7:
            pat = r.choice(['c%', '%2', '%a%', '_o%', '%e', 'Z%', '__', '%!']); return 'like "%s"' % pat, lambda o: like(o[0], pat)
        if c < 0.8:
            rx = r.choice(['^[a-z]+$', '[0-9]', '^[A-Z]', '[^a-zA-Z0-9]']); return 'matches "%s"' % rx, lambda o: re.search(rx, o[0]) is not None
        ws = sorted(r.sample([w for w, _ in s.objs], min(len(s.objs), r.randint(1, 3))))
        return 'in {%s}' % ', '.join('"%s"' % w for w in ws), lambda o: o[0] in ws
    # ---- conditions on the whole pick: (text, python predicate on the list of objects)
    def w(s):
        r = s.r; c = r.random(); op = r.choice(['=', '!=', '<', '<=', '>', '>='])
        cmp = {'=': lambda a, b: a == b, '!=': lambda a, b: a != b, '<': lambda a, b: a < b, '<=': lambda a, b: a <= b, '>': lambda a, b: a > b, '>=': lambda a, b: a >= b}[op]
        t, f = s.p()
        if c < 0.35: k = r.randint(0, 2); return 'count(%s) %s %d' % (t, op, k), lambda L: cmp(sum(map(f, L)), k)
        if c < 0.5: k = r.randint(3, 12); return 'sum(len) %s %d' % (op, k), lambda L: cmp(sum(len(o[0]) for o in L), k)
        if c < 0.6: k = r.randint(1, 8); return 'sum(len, %s) %s %d' % (t, op, k), lambda L: cmp(sum(len(o[0]) for o in L if f(o)), k)
        if c < 0.7: k = r.randint(2, 5); return 'max(len) %s %d' % (op, k), lambda L: cmp(max([len(o[0]) for o in L] or [0]), k)
        if c < 0.8: return 'first(%s)' % t, lambda L: bool(L) and f(L[0])
        if c < 0.88: return 'last(%s)' % t, lambda L: bool(L) and f(L[-1])
        t2, f2 = s.p(0); return 'adjacent(%s, %s)' % (t, t2), lambda L: any(f(L[i]) and f2(L[i + 1]) for i in range(len(L) - 1))

def make(seed):
    r = random.Random(seed); C = Case(r)
    sizes = r.choice([[1], [2], [3], [1, 2], [2, 3], [1, 3]]); repl = r.random() < 0.3; ordered = r.random() < 0.4
    if not repl: sizes = [k for k in sizes if k <= len(C.objs)] or [1]
    seps = r.choice([[''], ['-'], ['', '-'], ['+', '/']])
    wh = [C.w() for _ in range(r.choice([0, 1, 1, 2]))]
    sz = str(sizes[0]) if len(sizes) == 1 else ('range(%d, %d)' % (sizes[0], sizes[-1]) if sizes == list(range(sizes[0], sizes[-1] + 1)) else '{%s}' % ', '.join(map(str, sizes)))
    L = ['[%s] {%s}' % (b, ', '.join('"%s"' % w for w in ws)) for b, ws in C.blocks]
    L.append('[pool] %s%s' % (' union '.join(b for b, _ in C.blocks), (' ' + ' '.join(C.funcs)) if C.funcs else ''))
    L.append('[hand] pick %s from pool%s' % (sz, ' with replacement' if repl else ''))
    for t, _ in wh: L.append('  where ' + t)
    L.append('  sep {%s}' % ', '.join('"%s"' % x for x in seps))
    if ordered: L.append('  where ascending(idx)')
    # the reference: the objects in the order of the set (the content must be the model's)
    order = set_order(C); model = [o[0] for o in C.objs]
    if sorted(order) != sorted(model): return L and ('\n'.join(L) + '\n'), {'__pool__': 'model %s, program %s' % (sorted(model), sorted(order))}
    C.objs.sort(key=lambda o: order.index(o[0]))
    ref = collections.Counter(); idx = range(len(C.objs))
    for k in sizes:
        if ordered: gen = itertools.combinations_with_replacement(idx, k) if repl else itertools.combinations(idx, k)
        else: gen = itertools.product(idx, repeat=k) if repl else itertools.permutations(idx, k)
        for seq in gen:
            objs = [C.objs[i] for i in seq]
            if not all(f(objs) for _, f in wh): continue
            for sp in seps: ref[sp.join(o[0] for o in objs)] = 1          # the strings of a set are distinct (as in every set)
    return '\n'.join(L) + '\n', ref

def set_order(C):
    """the order of the pool = the order of its elements as a set (as --list prints the set alone); its content is checked against the model"""
    t = ''.join('[%s] {%s}\n' % (b, ', '.join('"%s"' % w for w in ws)) for b, ws in C.blocks)
    t += '[pool] %s%s\n' % (' union '.join(b for b, _ in C.blocks), (' ' + ' '.join(C.funcs)) if C.funcs else '')
    p = os.path.join(WORK, 'order.txt'); open(p, 'w').write(t)
    r = subprocess.run([TOOL, '--sets', p, '--list', '100000', '--quiet'], capture_output=True, text=True, errors='replace', timeout=600)
    return r.stdout.split('\n')[:-1]                                    # (the empty text is an empty line)
for case in range(N):
    seed = SEED * 100000 + case
    text, ref = make(seed)
    p = os.path.join(WORK, 'c%d.txt' % case); open(p, 'w').write(text)
    r = subprocess.run([TOOL, '--sets', p, '--list', '100000000', '--quiet'], capture_output=True, text=True, errors='replace', timeout=600)
    got = collections.Counter(r.stdout.split('\n')[:-1])
    if r.returncode != 0:
        check('seed %d: the program fails' % seed, False, r.stderr[-400:] + '\n--- file:\n' + text); continue
    if got != ref:
        miss = ref - got; extra = got - ref
        check('seed %d: candidates' % seed, False, 'missing %s, extra %s\n--- file:\n%s' % (list(miss.items())[:6], list(extra.items())[:6], text)); continue
    m = re.search(r'^(\d+) candidates?(,|$)', r.stderr, re.M)                     # "N candidates" (a host program may say more after a comma)
    check('seed %d: count' % seed, m is not None and int(m.group(1)) == sum(ref.values()), '%s against %d\n%s' % (m.group(1) if m else None, sum(ref.values()), text))
print('picks from pools of words: %d cases, %d OK, %d FAIL' % (N, ok, bad))
sys.exit(1 if bad else 0)
