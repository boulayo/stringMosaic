#!/usr/bin/env python3
# Usage: python3 tests/t_picks_random.py <stringmosaic> [seed] [number_of_cases] [processes]
# Test of the PICKS: for RANDOM pools (a cross of sets, written in the pick) and rules (expression trees generated here, written in the language and evaluated
# by an INDEPENDENT Python reference on all the arrangements, by brute force) the set of candidates of --list must coincide EXACTLY, with the same
# multiplicities, and the count printed by the program (exact, without tails) must be equal to that of the reference. The program runs with
# --pick-strict: an 'uncertain' value at a leaf (i.e. a wrong bound in the pruning) is an error. If the pruning wrongly discarded a valid
# combination, here the difference shows up as a missing candidate.
import os, sys, subprocess, tempfile, random, itertools, re, collections, multiprocessing, traceback, math

TOOL = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else None
SEED0 = int(sys.argv[2]) if len(sys.argv) > 2 else 1
NCASES = int(sys.argv[3]) if len(sys.argv) > 3 else 120
NPROC = int(sys.argv[4]) if len(sys.argv) > 4 else 4
WORK = tempfile.mkdtemp(prefix='picks_')

# ----------------------------------------------------------------------------------------------------------------------------- deck
POOLS = [['2', '3', '4', '5', '6', '7', '8', '9', '10', 'J', 'Q', 'K', 'A'], ['c', 'd', 'h', 's'], ['r', 'g', 'b', 'y'], ['x1', 'x2', 'x3', 'x4', 'x5'], ['u', 'v', 'w']]
ATTRN = ['value', 'suit', 'color', 'kind']
CTXV = ['pos', 'rpos', 'cat', 'cpos', 'crpos', 'cn', 'n', 'ncat', 'idx']
OPS = {'ge': '>=', 'gt': '>', 'le': '<=', 'lt': '<', 'eq': '=', 'ne': '!='}

class Deck:
    pass

def cl(x): return max(-10**15, min(10**15, x))                       # the bounds of the domain (pe_clamp)
def fdiv(x, d): return 0 if d == 0 else (abs(x) // abs(d)) * (1 if (x < 0) == (d < 0) else -1)     # L58: truncated toward zero, as in SQL
def fmod(x, d): return 0 if d == 0 else x - d * fdiv(x, d)
def fn1(k, a): return abs(a) if k == 'abs' else ((a > 0) - (a < 0) if k == 'sign' else (math.isqrt(a) if a > 0 else 0))      # L58: abs, sign, sqrt
def fn2(k, a, b):                                                     # L58: greatest, least, % and ^ (as case, % and ^)
    if k in ('greatest', 'least'): return max(a, b) if k == 'greatest' else min(a, b)
    if k == 'modf': return fmod(a, b)
    if b == 0 or a in (0, 1): return 1 if b == 0 else a
    if a == -1: return -1 if b % 2 else 1
    return 0 if b < 0 else cl(a ** b)

def long_form(k, a, b):                                               # sign, greatest, least, mod() and power() are written as the language writes them
    if k == 'sign': return '(case when %s > 0 then 1 when %s < 0 then -1 else 0 end)' % (a, a)
    if k in ('greatest', 'least'): return '(case when %s %s %s then %s else %s end)' % (a, '>' if k == 'greatest' else '<', b, a, b)
    return '(%s %s %s)' % (a, '%' if k == 'modf' else '^', b)

def make_deck(rng):
    D = Deck(); D.name = 'cards'; D.copies = 1                  # 4.0: the picks are written in the short form: a cross pool has no copies
    tiny = rng.random() < 0.25                                 # tiny decks: few values, many cards equal by value (pairs, straights, ...)
    natt = rng.choice([1, 2]) if tiny else rng.choice([1, 2, 2, 3]); sizes = []
    pools = rng.sample(range(len(POOLS)), natt); D.base = []
    prod = 1; lim = 6 if tiny else 14
    for i in range(natt):
        pool = POOLS[pools[i]]; want = rng.randint(2, min(3 if tiny else 5, len(pool)))
        if prod * want > lim: want = max(2, lim // prod)
        if prod * want > lim: break
        if rng.random() < 0.5: start = rng.randint(0, len(pool) - want); vals = pool[start:start + want]
        else: vals = sorted(rng.sample(pool, want), key=pool.index)
        D.base.append((ATTRN[i], vals)); prod *= want
    D.all_attrs = list(D.base)
    # explicit cards (without some attributes)
    D.explicit = []
    if False:                                                  # 4.0: objects with only some attributes do not exist in the short form
        for k in range(rng.randint(1, 2)):
            av = {}
            for (an, vals) in D.base:
                if rng.random() < 0.6: av[an] = rng.randrange(len(vals))
            D.explicit.append(('Jk%d' % k, av))
    D.tpl = ['{%s}' % '}{'.join(a for a, _ in reversed(D.base))]   # the name in the order of a cross: the last attribute varies fastest (4.0: one spelling)
    D.removed = []
    # types
    D.types = []
    for idx in range(prod):
        x = idx; av = {}
        for (an, vals) in D.base: av[an] = x % len(vals); x //= len(vals)
        D.types.append({'av': av, 'name': None})
    for (nm, av) in D.explicit:
        full = {an: av.get(an, -1) for (an, _) in D.base}
        D.types.append({'av': full, 'name': nm})
    def spell(t, tpl):
        s = tpl
        for (an, vals) in D.base:
            v = t['av'][an]
            s = s.replace('{%s}' % an, vals[v] if v >= 0 else '')
        return s
    for t in D.types:
        if t['name'] is None:
            t['name'] = spell(t, D.tpl[0]); sp = [t['name']]
            for tp in D.tpl[1:]:
                x = spell(t, tp)
                if x not in sp: sp.append(x)
            t['sp'] = sp
        else: t['sp'] = [t['name']]
    if rng.random() < 0.15 and len(D.types) > 6: pass      # (removing a card by name: not generated, the pool is a cross written in the pick)
    if len(D.types) < (2 if tiny else 3): return None
    D.nt = len(D.types)
    # classes (derived attribute), ranks, groups
    D.classes = []
    if False:                                                  # 4.0: derived attributes do not exist in the short form (write a case)
        an, vals = rng.choice(D.base); labs = ['L1', 'L2', 'L3']; mp = {v: labs[rng.randrange(2 if len(vals) < 4 else 3)] for v in vals}
        if len(set(mp.values())) >= 2:
            D.classes.append(('class1', an, mp)); order = []
            for v in vals:
                if mp[v] not in order: order.append(mp[v])
            D.all_attrs.append(('class1', order))
            for t in D.types:
                v = t['av'][an]; t['av']['class1'] = -1 if v < 0 else order.index(mp[vals[v]])
    D.ranks = {}; D.rank_spec = []
    for k in range(rng.choice([0, 0, 1, 2])):
        rn = 'rk%d' % (k + 1)
        if rng.random() < 0.5:
            an, vals = rng.choice(D.base); nums = [rng.randint(-2, 9) for _ in vals]; D.rank_spec.append((rn, ('table', an, nums)))
            D.ranks[rn] = [0 if t['av'][an] < 0 else nums[t['av'][an]] for t in D.types]
        else:
            an, vals = rng.choice(D.all_attrs); ex = ('add', ('mul', ('attr', an, 0), ('num', rng.randint(1, 3))), ('num', rng.randint(-2, 2)))
            D.rank_spec.append((rn, ('expr', ex))); D.ranks[rn] = [ev(ex, D, {0: (i, None)}) for i in range(D.nt)]
    D.groups = {}; D.group_spec = []
    for k in range(rng.choice([0, 1, 2, 2, 3])):
        gn = 'grp%d' % (k + 1)
        if rng.random() < 0.7:
            an, vals = rng.choice(D.all_attrs); pick = rng.sample(range(len(vals)), rng.randint(1, max(1, len(vals) - 1)))
            names = [vals[i] for i in sorted(pick)]
            node = ('inl', ('attr', an, 0), [i + 1 for i in sorted(pick)], '[' + ' '.join(names) + ']', False)
            D.group_spec.append((gn, ('expr', node))); D.groups[gn] = frozenset(i for i in range(D.nt) if ev(node, D, {0: (i, None)}))
        else:
            ch = rng.sample(range(D.nt), rng.randint(1, min(4, D.nt - 1)))
            D.group_spec.append((gn, ('list', [D.types[i]['name'] for i in ch]))); D.groups[gn] = frozenset(i for i in range(D.nt) if D.types[i]['name'] in [D.types[j]['name'] for j in ch])
    D.names = {}
    for i, t in enumerate(D.types): D.names.setdefault(t['name'], set()).add(i)
    return D

def attr_pos(D, an, t): return D.types[t]['av'][an]
def text(D, n, e):                                                    # the text of a column of an object ('attr'), or the value written ('val')
    return n[3] if n[0] == 'val' else dict(D.all_attrs)[n[1]][D.types[e[n[2]][0]]['av'][n[1]]]
def number(v): return int(v) if v.isdigit() else None
def compare(D, o, a, b, e):
    """a column with a value or with another column: with a number as numbers (a text that is none is equal to nothing, nor more nor less), with a text in alphabetical order, two
    columns as numbers when both are, the numbers before the texts"""
    x, y = text(D, a, e), text(D, b, e); nx, ny = number(x), number(y)
    written = [as_number(n[3]) for n in (a, b) if n[0] == 'val']
    if any(written):
        if nx is None or ny is None: return int(o == 'ne')
        x, y = nx, ny
    elif not written: x, y = [(0, v, '') if v is not None else (1, 0, t) for v, t in ((nx, x), (ny, y))]
    return int({'ge': x >= y, 'gt': x > y, 'le': x <= y, 'lt': x < y, 'eq': x == y, 'ne': x != y}[o])

# --------------------------------------------------------------------------------------------------------------- evaluation (reference)
def ev(n, D, e):
    k = n[0]
    if k == 'num': return n[1]
    if k == 'attr': return number(text(D, n, e)) or 0                 # in a calculation, a text that is no number is 0
    if k == 'rank': t = e[n[2]][0]; return D.ranks[n[1]][t]
    if k == 'ctx':
        t, c = e[n[2]]
        return t + 1 if n[1] == 'idx' else c[n[1]]
    if k == 'set': return 1 if e[n[2]][0] in n[1] else 0
    if k == 'add': return cl(ev(n[1], D, e) + ev(n[2], D, e))
    if k == 'sub': return cl(ev(n[1], D, e) - ev(n[2], D, e))
    if k == 'mul': return cl(ev(n[1], D, e) * ev(n[2], D, e))
    if k in ('abs', 'sign', 'sqrt'): return fn1(k, ev(n[1], D, e))
    if k in ('greatest', 'least', 'modf', 'pow', 'powf'): return fn2(k, ev(n[1], D, e), ev(n[2], D, e))
    if k == 'div': return fdiv(ev(n[1], D, e), ev(n[2], D, e))
    if k == 'mod': return fmod(ev(n[1], D, e), ev(n[2], D, e))
    if k == 'neg': return -ev(n[1], D, e)
    if k == 'cmp':
        if n[2][0] in ('attr', 'val') and n[3][0] in ('attr', 'val'): return compare(D, n[1], n[2], n[3], e)
        x, y = ev(n[2], D, e), ev(n[3], D, e); o = n[1]
        return int({'ge': x >= y, 'gt': x > y, 'le': x <= y, 'lt': x < y, 'eq': x == y, 'ne': x != y}[o])
    if k == 'inl':
        r = (attr_pos(D, n[1][1], e[n[1][2]][0]) + 1 if n[1][0] == 'attr' else ev(n[1], D, e)) in n[2]; return int(r != n[4])
    if k == 'and': return int(bool(ev(n[1], D, e)) and bool(ev(n[2], D, e)))
    if k == 'or': return int(bool(ev(n[1], D, e)) or bool(ev(n[2], D, e)))
    if k == 'imp': return int((not ev(n[1], D, e)) or bool(ev(n[2], D, e)))
    if k == 'not': return int(not ev(n[1], D, e))
    if k in ('if', 'ifn'): return ev(n[2], D, e) if ev(n[1], D, e) else ev(n[3], D, e)
    if k == 'peq': return int((e[n[1]][0] == e[n[2]][0]) != n[3])
    if k == 'mac': return ev(n[2], D, e)
    if k == 'sprop': return sprop(n[1], D.types[e[n[2]][0]]['name'])
    if k == 'spred': return spred(n[1], n[2], D.types[e[n[3]][0]]['name'])
    if k == 'strin': return int(D.types[e[n[2]][0]]['name'] in n[1])
    raise Exception('node ' + k)

def sprop(nm, s):
    return {'len': len(s), 'digits': sum(c.isdigit() for c in s), 'letters': sum(c.isalpha() for c in s), 'upper': sum('A' <= c <= 'Z' for c in s), 'lower': sum('a' <= c <= 'z' for c in s),
            'vowels': sum(c in 'aeiouAEIOU' for c in s), 'symbols': sum(not (c.isalnum() or c in ' \t') for c in s), 'spaces': sum(c in ' \t' for c in s)}[nm]
def spred(kind, a, s): return int(s.startswith(a) if kind == 'starts' else (s.endswith(a) if kind == 'ends' else a in s))

class S: pass

def card_env(st, i): return {0: (st.seq[i], st.ctx[i])}
def evd(n, D, st):
    k = n[0]
    if k == 'mac': return evd(n[2], D, st)
    if k == 'num': return n[1]
    if k == 'n': return st.m
    if k == 'ncat': return st.nseg
    if k in ('add', 'sub', 'mul', 'div', 'mod'):
        a, b = evd(n[1], D, st), evd(n[2], D, st)
        return {'add': lambda: cl(a + b), 'sub': lambda: cl(a - b), 'mul': lambda: cl(a * b), 'div': lambda: fdiv(a, b), 'mod': lambda: fmod(a, b)}[k]()
    if k in ('abs', 'sign', 'sqrt'): return fn1(k, evd(n[1], D, st))
    if k in ('greatest', 'least', 'modf', 'pow', 'powf'): return fn2(k, evd(n[1], D, st), evd(n[2], D, st))
    if k == 'neg': return -evd(n[1], D, st)
    if k == 'cmp':
        x, y = evd(n[2], D, st), evd(n[3], D, st)
        return int({'ge': x >= y, 'gt': x > y, 'le': x <= y, 'lt': x < y, 'eq': x == y, 'ne': x != y}[n[1]])
    if k == 'and': return int(bool(evd(n[1], D, st)) and bool(evd(n[2], D, st)))
    if k == 'or': return int(bool(evd(n[1], D, st)) or bool(evd(n[2], D, st)))
    if k == 'imp': return int((not evd(n[1], D, st)) or bool(evd(n[2], D, st)))
    if k == 'not': return int(not evd(n[1], D, st))
    if k in ('if', 'ifn'): return evd(n[2], D, st) if evd(n[1], D, st) else evd(n[3], D, st)
    if k == 'dinl': return int((evd(n[1], D, st) in n[2]) != n[4])
    idxs = range(st.m)
    def counted(P): return [i for i in idxs if P is None or ev(P, D, card_env(st, i))]
    if k in ('count', 'contains', 'exists'):
        c = len(counted(n[1])); return c if k == 'count' else int(c >= 1)
    if k == 'every': return int(all(ev(n[1], D, card_env(st, i)) for i in idxs))
    if k == 'none': return int(not any(ev(n[1], D, card_env(st, i)) for i in idxs))
    if k == 'sum': return sum(ev(n[1], D, card_env(st, i)) for i in counted(n[2]))
    if k in ('max', 'min'):
        vs = [ev(n[1], D, card_env(st, i)) for i in counted(n[2]) if n[1][0] != 'attr' or number(text(D, n[1], card_env(st, i))) is not None]     # (a column: its numbers only)
        return 0 if not vs else (max(vs) if k == 'max' else min(vs))
    if k in ('values', 'groups', 'distinct', 'pairs', 'triples'):
        A = n[1]; size = {'distinct': 1, 'pairs': 2, 'triples': 3}.get(k) or n[2]; P = n[-1]
        cnt = collections.Counter()
        for i in counted(P):
            t = st.seq[i]
            if A[0] == 'attr':
                v = D.types[t]['av'][A[1]]
                if v < 0: continue
            else: v = D.ranks[A[1]][t]
            cnt[v] += 1
        if k in ('values', 'distinct'): return sum(1 for v in cnt.values() if v >= size)
        return sum(v // size for v in cnt.values())
    if k == 'run':
        _, an, L, circ, P = n; nv = len(dict(D.all_attrs)[an]); present = set()
        for i in counted(P):
            v = D.types[st.seq[i]]['av'][an]
            if v >= 0: present.add(v)
        starts = range(nv) if circ else range(nv - L + 1)
        return int(any(all(((s + j) % nv) in present for j in range(L)) for s in starts))
    if k == 'disjoint':
        reqs = n[1]
        def rec(r, used):
            if r == len(reqs): return True
            for i in idxs:
                if i not in used and ev(reqs[r], D, card_env(st, i)) and rec(r + 1, used | {i}): return True
            return False
        return int(rec(0, frozenset()))
    if k in ('first', 'last'):
        i = 0 if k == 'first' else st.m - 1; return int(bool(ev(n[1], D, card_env(st, i))))
    if k in ('adjacent', 'near'):
        for i in range(st.m - 1):
            a = card_env(st, i); b = card_env(st, i + 1)
            if ev(n[1], D, a) and ev(n[2], D, b): return 1
            if k == 'near' and ev(n[2], D, a) and ev(n[1], D, b): return 1
        return 0
    if k in ('ascending', 'descending'):
        _, keys, cat, strict, where = n
        def key(i):
            t = st.seq[i]; out = []
            for kk in keys:
                if kk[0] == 'attr': out.append(D.types[t]['av'][kk[1]] + 1)
                elif kk[0] == 'rank': out.append(D.ranks[kk[1]][t])
                else: out.append(t + 1)
            return tuple(out)
        groups = collections.defaultdict(list)
        for i in idxs:
            if where is not None and not ev(where, D, card_env(st, i)): continue
            groups[st.ctx[i]['cat'] if cat else 0].append(i)
        for g in groups.values():
            for x, y in zip(g, g[1:]):
                a, b = (key(x), key(y)) if k == 'ascending' else (key(y), key(x))
                if (a >= b) if strict else (a > b): return 0
        return 1
    if k == 'pattern':                                                          # the whole sequence is a concatenation of elements, each repeated between lo and hi times (hi None = no limit)
        items = n[1]; mm = st.m
        ok = [[bool(ev(c, D, card_env(st, i))) for (c, _, _) in items] for i in range(mm)]
        def rec(i, k):
            if k == len(items): return i == mm
            (_, lo, hi) = items[k]; cnt = 0; j = i
            while True:
                if cnt >= lo and rec(j, k + 1): return True
                if j >= mm or (hi is not None and cnt >= hi) or not ok[j][k]: return False
                j += 1; cnt += 1
        return int(rec(0, 0))
    if k in ('every_pair', 'exists_pair', 'count_pairs'):
        _, rel, va, vb, cond = n; pairs = [(i, i + 1) for i in range(st.m - 1)] if rel == 'near' else [(i, j) for i in idxs for j in idxs if i < j]
        c = sum(1 for (i, j) in pairs if ev(cond, D, {1: (st.seq[i], st.ctx[i]), 2: (st.seq[j], st.ctx[j])}))
        return int(c == len(pairs)) if k == 'every_pair' else (int(c >= 1) if k == 'exists_pair' else c)
    raise Exception('node draw ' + k)

# ---------------------------------------------------------------------------------------------------------------------------- writing (the language of today)
CTXN = {'pos': 'pos', 'cat': 'seg', 'cpos': 'spos', 'cn': 'sn', 'n': 'pieces', 'ncat': 'nseg', 'idx': 'idx'}
def nq(v): return v if re.fullmatch(r'[A-Za-z0-9_]+', v) else '"%s"' % v          # an element of a list
def as_number(v): return v.isdigit() and int(v) % 2 == 1                       # a number is written both ways: the odd ones as a number, the even ones as a text
def tq(v): return v if as_number(v) else '"%s"' % v                             # a value after a comparison or 'when'
def wctx(v, of, cut=False):                                         # of(word): the word, or of an object of a pair, word(a) (L9)
    if v == 'rpos': return '(%s - %s)' % (of('pieces'), of('pos')) if cut else '(%s - %s + 1)' % (of('pieces'), of('pos'))
    if v == 'crpos': return '(%s - %s + 1)' % (of('sn'), of('spos'))
    return of(CTXN[v])
def rewho(n, w):
    if not isinstance(n, tuple): return n
    if n[0] in ('attr', 'rank', 'ctx'): return (n[0], n[1], w) + n[3:]
    return tuple(rewho(x, w) if isinstance(x, tuple) else x for x in n)
def wrank(D, rn, w, va, vb):
    spec = dict(D.rank_spec)[rn]
    if spec[0] == 'table':
        an, nums = spec[1], spec[2]; vals = dict(D.all_attrs)[an]; col = an if w == 0 else '%s(%s)' % (an, va if w == 1 else vb)
        return '(case %s %s else 0 end)' % (col, ' '.join('when %s then %d' % (tq(v), x) for v, x in zip(vals, nums)))
    return '(%s)' % wc(D, rewho(spec[1], w), va, vb)
def wc(D, n, va='a', vb='b', cut=False):
    """an object-level (or pair-level) node in the language of today"""
    k = n[0]; R = lambda x: wc(D, x, va, vb, cut)
    def of(w): return lambda word: word if w == 0 else '%s(%s)' % (word, va if w == 1 else vb)      # L9: the property of an object of a pair, word(a)
    if k == 'num': return str(n[1])
    if k == 'attr': return of(n[2])(n[1])
    if k == 'val': return tq(n[3])
    if k == 'rank': return wrank(D, n[1], n[2], va, vb)
    if k == 'ctx': return wctx(n[1], of(n[2]), cut)
    if k == 'set':
        g = n[3]; w = n[2]; who = '' if w == 0 else (va if w == 1 else vb) + ' '
        if g in getattr(D, 'groups', {}):
            spec = dict(D.group_spec)[g]
            if spec[0] == 'list': return '(%sin {%s})' % (who, ', '.join(nq(x) for x in spec[1]))
            return '(%s)' % R(rewho(spec[1], w))
        return '(%sin {%s})' % (who, nq(g))
    if k in ('add', 'sub', 'mul', 'div', 'mod'): return '(%s %s %s)' % (R(n[1]), {'add': '+', 'sub': '-', 'mul': '*', 'div': '/', 'mod': '%'}[k], R(n[2]))
    if k in ('abs', 'sqrt'): return '%s(%s)' % (k, R(n[1]))
    if k in ('sign', 'greatest', 'least', 'modf', 'pow', 'powf'): return long_form(k, R(n[1]), R(n[2]) if len(n) > 2 else None)
    if k == 'neg': return '(-(%s))' % R(n[1])
    if k == 'cmp': return '(%s %s %s)' % (R(n[2]), OPS[n[1]], R(n[3]))
    if k == 'inl':
        e = n[1]
        if e[0] == 'attr': vals = dict(D.all_attrs)[e[1]]; items = [nq(vals[i - 1]) for i in n[2]]
        else: items = [str(i) for i in n[2]]
        return '(%s %s {%s})' % (R(e), 'not in' if n[4] else 'in', ', '.join(items))
    if k == 'and': return '(%s and %s)' % (R(n[1]), R(n[2]))
    if k == 'or': return '(%s or %s)' % (R(n[1]), R(n[2]))
    if k == 'imp': return '(not %s or %s)' % (R(n[1]), R(n[2]))
    if k == 'not': return '(not %s)' % R(n[1])
    if k == 'if': return '((%s and %s) or (not %s and %s))' % (R(n[1]), R(n[2]), R(n[1]), R(n[3]))     # there is no if in the language: and/or
    if k == 'ifn': return '(case when %s then %s else %s end)' % (R(n[1]), R(n[2]), R(n[3]))
    if k == 'mac': return R(n[2])
    if k == 'peq': return '(%s %s %s)' % (va if n[1] == 1 else vb, '!=' if n[3] else '=', va if n[2] == 1 else vb) if n[1] != n[2] else 'true'
    raise Exception('wc ' + k)
def wd(D, n):
    """a pick-level node in the language of today"""
    k = n[0]; R = lambda x: wd(D, x); C = lambda x: wc(D, x)
    opt = lambda P: '' if P is None else ', ' + C(P)
    if k == 'mac': return R(n[2])
    if k == 'num': return str(n[1])
    if k == 'n': return 'pieces'
    if k == 'ncat': return 'nseg'
    if k in ('add', 'sub', 'mul', 'div', 'mod'): return '(%s %s %s)' % (R(n[1]), {'add': '+', 'sub': '-', 'mul': '*', 'div': '/', 'mod': '%'}[k], R(n[2]))
    if k in ('abs', 'sqrt'): return '%s(%s)' % (k, R(n[1]))
    if k in ('sign', 'greatest', 'least', 'modf', 'pow', 'powf'): return long_form(k, R(n[1]), R(n[2]) if len(n) > 2 else None)
    if k == 'neg': return '(-(%s))' % R(n[1])
    if k == 'cmp': return '(%s %s %s)' % (R(n[2]), OPS[n[1]], R(n[3]))
    if k == 'and': return '(%s and %s)' % (R(n[1]), R(n[2]))
    if k == 'or': return '(%s or %s)' % (R(n[1]), R(n[2]))
    if k == 'imp': return '(not %s or %s)' % (R(n[1]), R(n[2]))
    if k == 'not': return '(not %s)' % R(n[1])
    if k == 'if': return '((%s and %s) or (not %s and %s))' % (R(n[1]), R(n[2]), R(n[1]), R(n[3]))     # there is no if in the language: and/or
    if k == 'ifn': return '(case when %s then %s else %s end)' % (R(n[1]), R(n[2]), R(n[3]))
    if k == 'dinl': return '(%s %s {%s})' % (R(n[1]), 'not in' if n[4] else 'in', ', '.join(map(str, n[2])))
    if k == 'count': return 'count(%s)' % C(n[1])
    if k in ('contains', 'exists'): return '(count(%s) >= 1)' % C(n[1])
    if k == 'every': return '(count(not %s) = 0)' % C(n[1])
    if k == 'none': return '(count(%s) = 0)' % C(n[1])
    if k in ('first', 'last'): return '%s(%s)' % ({'first': 'first', 'last': 'last'}[k], C(n[1]))
    if k in ('sum', 'max', 'min'): return '%s(%s%s)' % ({'sum': 'sum', 'max': 'max', 'min': 'min'}[k], C(n[1]), opt(n[2]))
    if k == 'distinct': return 'count(distinct %s%s)' % (C(n[1]), opt(n[2]))
    if k == 'pairs': return 'groups(%s, 2%s)' % (C(n[1]), opt(n[2]))                     # 'pairs' does not exist: it is groups(A, 2)
    if k == 'triples': return 'groups(%s, 3%s)' % (C(n[1]), opt(n[2]))                      # 'triples' does not exist: it is groups(A, 3)
    if k in ('values', 'groups'): return '%s(%s, %d%s)' % ({'values': 'values', 'groups': 'groups'}[k], C(n[1]), n[2], opt(n[3]))
    if k == 'run': return 'run(%s, %d%s%s)' % (n[1], n[2], ', circular' if n[3] else '', opt(n[4]))
    if k == 'disjoint': return 'disjoint(%s)' % ', '.join(C(P) for P in n[1])
    if k == 'adjacent': return 'adjacent(%s, %s)' % (C(n[1]), C(n[2]))
    if k == 'near': return '(adjacent(%s, %s) or adjacent(%s, %s))' % (C(n[1]), C(n[2]), C(n[2]), C(n[1]))      # the language has no near: adjacent in either order
    if k in ('ascending', 'descending'):
        _, keys, cat, strict, where = n
        kk = ', '.join({'attr': lambda x: x[1], 'rank': lambda x: x[1], 'idx': lambda x: 'idx'}[x[0]](x) for x in keys)
        return '%s(%s%s%s%s)' % ({'ascending': 'ascending', 'descending': 'descending'}[k], kk, ', segment' if cat else '', ', strict' if strict else '', '' if where is None else ', where ' + C(where))
    if k == 'pattern':
        def rep_(lo, hi): return '' if (lo, hi) == (1, 1) else ('?' if (lo, hi) == (0, 1) else ('*' if (lo, hi) == (0, None) else ('+' if (lo, hi) == (1, None) else ('{%d}' % lo if lo == hi else '{%d,%s}' % (lo, '' if hi is None else hi)))))
        return 'pattern(%s)' % ' '.join('(%s)%s' % (C(c), rep_(lo, hi)) for (c, lo, hi) in n[1])
    if k in ('every_pair', 'exists_pair', 'count_pairs'):
        _, rel, va, vb, cond = n
        cp = 'count(%s, %s, %s(%%s))' % (va, vb, 'pos(%s) = pos(%s) + 1 and ' % (vb, va) if rel == 'near' else ''); wcs = wc(D, cond, va, vb)    # (L9) every_pair / exists_pair do not exist: count(...) == 0 / >= 1
        return {'every_pair': '(' + cp % ('not (' + wcs + ')') + ' = 0)', 'exists_pair': '(' + cp % wcs + ' >= 1)', 'count_pairs': cp % wcs}[k]
    raise Exception('wd ' + k)
def wpos(items):
    c = []
    for it in items:
        if it[0] == 'p': c.append('pos = %d' % it[1])
        elif it[0] == 'r': c.append('pos = pieces + 1 - %d' % it[1])
        elif it[0] == 'range': c.append('(pos >= %d and pos <= %d)' % (it[1], it[2]))
        elif it[0] == 'rrange': c.append('(pos >= pieces + 1 - %d and pos <= pieces + 1 - %d)' % (it[2], it[1]))
        else:
            K, J = it[1], it[2]; parts = []
            if K != '*': parts.append('seg = %d' % K if K > 0 else 'seg = nseg + 1 - %d' % -K)
            if J is not None: parts.append('spos = %d' % J if J > 0 else 'spos = sn + 1 - %d' % -J)
            c.append('(' + (' and '.join(parts) or 'true') + ')')
    return '(' + ' or '.join(c) + ')'
def qs(x): return '"%s"' % x

# ---------------------------------------------------------------------------------------------------------------------------- generator
def random_seq(rng, D, m, ecop):
    cnt = collections.Counter(); seq = []
    while len(seq) < m:
        t = rng.randrange(D.nt)
        if cnt[t] < ecop: cnt[t] += 1; seq.append(t)
    return tuple(seq)

class Gen:
    def __init__(self, rng, D, m_hi, ms=None, repl=False):
        self.r = rng; self.D = D; self.mhi = m_hi; self.samples = []; self.mb = []; self.mn = []; self.mc = []
        for _ in range(8):
            m = rng.choice(ms or [m_hi]); st = make_state(m, 0); st.seq = random_seq(rng, D, m, m if repl else D.copies); self.samples.append(st)
    def cal(self, node):
        # comparison of a draw value with a threshold close to the values it takes on random arrangements (so the rules are neither always true nor always false)
        vals = [evd(node, self.D, st) for st in self.samples]
        v = self.r.choice(vals) + self.r.choice([-1, 0, 0, 0, 1])
        return ('cmp', self.r.choice(list(OPS)), node, ('num', v))
    def attrs(self): return [a for a, _ in self.D.all_attrs]
    def vals(self, an): return dict(self.D.all_attrs)[an]
    def valnode(self, an):
        vs = self.vals(an); i = self.r.randrange(len(vs)); return ('val', i + 1, an, vs[i])
    def ctxnode(self, who=0):
        v = self.r.choice(CTXV if who else CTXV)
        if who == 0 and False: v = 'n'
        return ('ctx', v, who)
    def sets(self, who=0):
        r = self.r.random(); D = self.D
        if D.groups and r < 0.55:
            g = self.r.choice(sorted(D.groups)); return ('set', D.groups[g], who, g)
        i = self.r.randrange(D.nt)
        nm = D.types[i]['name']; ids = frozenset(D.names[nm])
        return ('set', ids, who, nm)
    def num(self, d, who=0, nonattr=False):
        r = self.r; D = self.D
        if d <= 0 or r.random() < 0.45:
            c = r.random()
            if c < 0.25: n = ('num', r.randint(-1, 5))
            elif c < 0.5 and D.ranks: n = ('rank', r.choice(sorted(D.ranks)), who)
            elif c < 0.8: n = ('ctx', r.choice(CTXV), who)
            else: n = ('attr', r.choice(self.attrs()), who)
        else:
            op = r.choice(['add', 'sub', 'mul', 'add', 'div', 'mod', 'neg', 'ifn', 'f1', 'f2', 'pow'])
            if op == 'f1': n = (r.choice(['abs', 'sign', 'sqrt']), self.num(d - 1, who, True))
            elif op == 'f2': n = (r.choice(['greatest', 'least']), self.num(d - 1, who, True), self.num(d - 1, who, True)) if r.random() < 0.6 else ('modf', self.num(d - 1, who, True), ('num', r.choice([2, 3, -2])))
            elif op == 'pow': n = (r.choice(['pow', 'powf']), self.num(d - 1, who, True), ('num', r.randint(0, 3)))
            elif op == 'neg': n = ('neg', self.num(d - 1, who, True))
            elif op == 'ifn': n = ('ifn', self.card(d - 1, who), self.num(d - 1, who, True), self.num(d - 1, who, True))
            elif op in ('div', 'mod'): n = (op, self.num(d - 1, who, False), ('num', r.randint(2, 3)))
            else: n = (op, self.num(d - 1, who, False), self.num(d - 1, who, False) if op != 'mul' else ('num', r.randint(0, 3)))
        if nonattr and n[0] == 'attr': n = ('add', n, ('num', 0))
        return n
    def inlist(self, who=0):
        r = self.r
        if r.random() < 0.5:
            an = r.choice(self.attrs()); vs = self.vals(an); parts = []; ids = set()
            for _ in range(r.randint(1, 3)):
                i = r.randrange(len(vs))
                if r.random() < 0.4 and i + 1 < len(vs):
                    j = r.randint(i + 1, len(vs) - 1); parts.append('%s..%s' % (vs[i], vs[j])); ids |= set(range(i + 1, j + 2))
                else: parts.append(vs[i]); ids.add(i + 1)
            return ('inl', ('attr', an, who), sorted(ids), '[' + ' '.join(parts) + ']', r.random() < 0.2)
        e = self.num(1, who, True); parts = []; ids = set()
        for _ in range(r.randint(1, 3)):
            a = r.randint(-1, 5)
            if r.random() < 0.4: b = a + r.randint(1, 3); parts.append('%d..%d' % (a, b)); ids |= set(range(a, b + 1))
            else: parts.append(str(a)); ids.add(a)
        return ('inl', e, sorted(ids), '[' + ' '.join(parts) + ']', r.random() < 0.2)
    def cmp(self, who=0):
        r = self.r; c = r.random()
        if c < 0.4:
            an = r.choice(self.attrs()); return ('cmp', r.choice(list(OPS)), ('attr', an, who), self.valnode(an))
        return ('cmp', r.choice(list(OPS)), self.num(2, who, True), self.num(1, who, True))
    def card(self, d, who=0):                                  # card-level boolean (or pair if who>0)
        r = self.r
        if who == 0 and self.mc and r.random() < 0.2: return r.choice(self.mc)
        if d <= 0 or r.random() < 0.5:
            c = r.random()
            if c < 0.35: return self.cmp(who)
            if c < 0.55: return self.inlist(who)
            if c < 0.9 and who == 0: return self.sets(0)
            if who: return self.sets(who) if c < 0.8 else self.cmp(who)
            return self.cmp(0)
        op = r.choice(['and', 'or', 'not', 'imp', 'and', 'if'])
        if op == 'not': return ('not', self.card(d - 1, who))
        if op == 'if': return ('if', self.card(d - 1, who), self.card(d - 1, who), self.card(d - 1, who))
        return (op, self.card(d - 1, who), self.card(d - 1, who))
    def pair(self, d):                                         # boolean on two cards a (1) and b (2)
        r = self.r
        if d <= 0 or r.random() < 0.55:
            c = r.random()
            if c < 0.35:
                an = r.choice(self.attrs()); return ('cmp', r.choice(list(OPS)), ('attr', an, 1), ('attr', an, 2))
            if c < 0.5: return ('peq', 1, 2, r.random() < 0.5)
            if c < 0.65 and self.D.ranks: rk = r.choice(sorted(self.D.ranks)); return ('cmp', r.choice(list(OPS)), ('rank', rk, 1), ('add', ('rank', rk, 2), ('num', r.randint(-1, 2))))
            if c < 0.8: return ('cmp', r.choice(list(OPS)), ('add', ('ctx', r.choice(['pos', 'cpos', 'cat']), 1), ('num', r.randint(0, 2))), ('ctx', r.choice(['pos', 'cpos', 'cat']), 2))
            if c < 0.9: return self.sets(1)
            return self.cmp(1) if r.random() < 0.5 else self.cmp(2)
        op = r.choice(['and', 'or', 'not', 'imp'])
        if op == 'not': return ('not', self.pair(d - 1))
        return (op, self.pair(d - 1), self.pair(d - 1))
    def opt_filter(self, p=0.4): return self.card(1) if self.r.random() < p else None
    def domain(self):
        r = self.r
        pass                                                   # 4.0: a score (a case) is not a key of pairs / runs / values
        return ('attr', r.choice(self.attrs()), 0)
    def dnum(self, d):
        r = self.r; m = self.mhi
        if self.mn and r.random() < 0.15: return r.choice(self.mn)
        if d <= 0 or r.random() < 0.6:
            c = r.random()
            if c < 0.25: return ('count', self.card(1))
            if c < 0.4: return ('sum', self.num(1, 0), self.opt_filter())
            if c < 0.5: return (r.choice(['max', 'min']), self.num(1, 0), self.opt_filter())
            if c < 0.62: return ('distinct', self.domain(), self.opt_filter())
            if c < 0.74: return (r.choice(['pairs', 'triples']), self.domain(), self.opt_filter())
            if c < 0.84: return (r.choice(['groups', 'values']), self.domain(), r.randint(1, 3), self.opt_filter())
            if c < 0.9: return ('count_pairs', r.choice(['near', 'any']), 'pa', 'pb', self.pair(1))   # pair names that no object, value, column or set of the generated pools is called
            if c < 0.95: return ('n',)
            return ('num', r.randint(0, m))
        op = r.choice(['add', 'sub', 'mul', 'neg', 'div', 'mod', 'ifn', 'f1', 'f2', 'pow'])
        if op == 'f1': return (r.choice(['abs', 'sign', 'sqrt']), self.dnum(d - 1))
        if op == 'f2': return (r.choice(['greatest', 'least']), self.dnum(d - 1), self.dnum(d - 1)) if r.random() < 0.6 else ('modf', self.dnum(d - 1), ('num', r.choice([2, 3, -2])))
        if op == 'pow': return (r.choice(['pow', 'powf']), self.dnum(d - 1), ('num', r.randint(0, 3)))
        if op == 'neg': return ('neg', self.dnum(d - 1))
        if op == 'ifn': return ('ifn', self.draw(d - 1), self.dnum(d - 1), self.dnum(d - 1))
        if op in ('div', 'mod'): return (op, self.dnum(d - 1), ('num', r.randint(2, 3)))
        if op == 'mul': return (op, self.dnum(d - 1), ('num', r.randint(0, 3)))
        return (op, self.dnum(d - 1), self.dnum(d - 1))
    def thr(self): return ('num', self.r.randint(-1, self.mhi + 2))
    def dinlist(self):                                         # number of the draw in a list of numbers (consecutive runs and scattered numbers: the 'all inside' and 'none inside' test on the ranges)
        r = self.r; ids = set()
        for _ in range(r.randint(1, 3)):
            a = r.randint(-2, 3 * self.mhi + 6)
            if r.random() < 0.6: ids.update(range(a, a + r.randint(1, 6)))
            else: ids.add(a)
        ids = sorted(ids)
        return ('dinl', self.dnum(1), ids, '[' + ' '.join(map(str, ids)) + ']', r.random() < 0.3)
    def draw(self, d):                                         # draw-level boolean
        r = self.r; m = self.mhi
        if self.mb and r.random() < 0.15: return r.choice(self.mb)
        if d <= 0 or r.random() < 0.65:
            c = r.random()
            if c < 0.07: return self.dinlist()
            if c < 0.3: return self.cal(self.dnum(1))
            if c < 0.34: return ('cmp', r.choice(list(OPS)), ('n',) if r.random() < 0.7 else ('ncat',), ('num', r.randint(1, self.mhi)))
            if c < 0.4: return (r.choice(['contains', 'exists']), self.card(1))
            if c < 0.5: return (r.choice(['every', 'none']), self.card(1))
            if c < 0.56: return ('run', *self.scalaargs())
            if c < 0.64: return ('disjoint', [P for P in [self.card(1) for _ in range(r.randint(1, 3))] for _ in range(r.choice([1, 1, 2]))])     # a condition can be repeated
            if c < 0.7: return (r.choice(['first', 'last']), self.card(1))
            if c < 0.76: return (r.choice(['adjacent', 'near']), self.card(1), self.card(1))
            if c < 0.86: return self.order()
            if c < 0.93: return (r.choice(['every_pair', 'exists_pair']), r.choice(['near', 'any']), 'pa', 'pb', self.pair(1))   # pair names that no object, value, column or set of the generated pools is called
            return self.cal(self.dnum(2)) if r.random() < 0.6 else ('cmp', r.choice(list(OPS)), self.dnum(2), self.dnum(1))
        op = r.choice(['and', 'or', 'not', 'imp', 'if', 'and'])
        if op == 'not': return ('not', self.draw(d - 1))
        if op == 'if': return ('if', self.draw(d - 1), self.draw(d - 1), self.draw(d - 1))
        return (op, self.draw(d - 1), self.draw(d - 1))
    def scalaargs(self):
        r = self.r; an = r.choice([a for a in self.attrs() if len(self.vals(a)) >= 2]); nv = len(self.vals(an)); L = r.randint(2, nv)
        return (an, L, r.random() < 0.25, self.opt_filter(0.3))
    def order(self):
        r = self.r; keys = []
        for _ in range(r.randint(1, 2)):
            c = r.random()
            if c < 0.2: keys.append(('idx',))
            elif c < 0.45 and False: keys.append(('rank', r.choice(sorted(self.D.ranks))))
            else: keys.append(('attr', r.choice(self.attrs())))
        return (r.choice(['ascending', 'descending']), keys, r.random() < 0.4, r.random() < 0.3, self.card(1) if r.random() < 0.25 else None)
    def gap(self, d):
        r = self.r
        if d <= 0 or r.random() < 0.6:
            c = r.random(); v = ('ctx', r.choice(['pos', 'rpos', 'n']), 0)
            if c < 0.5: return ('cmp', r.choice(list(OPS)), v, ('num', r.randint(0, self.mhi)))
            if c < 0.7: return ('cmp', 'eq', ('mod', ('ctx', 'pos', 0), ('num', r.randint(2, 3))), ('num', 0))
            ids = sorted(r.sample(range(1, self.mhi + 1), min(r.randint(1, 3), self.mhi)))
            return ('inl', ('ctx', 'pos', 0), ids, '[' + ' '.join(map(str, ids)) + ']', r.random() < 0.2)
        op = r.choice(['and', 'or', 'not'])
        if op == 'not': return ('not', self.gap(d - 1))
        return (op, self.gap(d - 1), self.gap(d - 1))

# --------------------------------------------------------------------------------------------------------------------------- one case
def arrangements(nt, m, ecop, alive=None):
    cnt = [0] * nt; seq = []
    def rec():
        if len(seq) == m: yield tuple(seq); return
        for t in (range(nt) if alive is None else alive):
            if cnt[t] < ecop:
                cnt[t] += 1; seq.append(t); yield from rec(); seq.pop(); cnt[t] -= 1
    yield from rec()

def build_case(seed, mk=None, GenCls=None, post=None):
    rng = random.Random(seed)
    for attempt in range(50):
        D = (mk or make_deck)(rng)
        if D: break
    else: return None
    repl = rng.random() < 0.3
    ecop_of = lambda m: m if repl else D.copies
    # allowed m: bounded total of arrangements
    ms = []; tot = 0
    for m in range(1, 8):
        cap = D.nt * D.copies if not repl else 10 ** 9
        if m > cap: break
        cnt = sum(1 for _ in range(0))
        # number of arrangements (upper-bound estimate)
        est = 1
        for i in range(m): est *= (D.nt if repl else max(1, D.nt * D.copies - i))
        if tot + est > 40000: break
        tot += est; ms.append(m)
    if not ms: return None
    chosen = sorted(rng.sample(ms, rng.randint(1, min(3, len(ms)))))
    mhi = max(chosen); G = (GenCls or Gen)(rng, D, mhi, chosen, repl)
    E = {'deck': D.name, 'counts': chosen, 'repl': repl}
    E['simple'] = rng.choice([[''], ['', '-'], ['-'], ['', '-', '+']]); E['cat'] = rng.choice([[], [], ['|'], ['|', '/'], ['']])
    E['cuts'] = []
    for _ in range(rng.choice([0, 0, 1, 1, 2])):
        E['cuts'].append(('expr', G.gap(2)))                   # 4.0: 'cut none' does not exist in the short form
    if E['cuts'] and not E['cat'] and len(E['simple']) > 1: E['cat'] = ['|']
    E['defs'] = []
    for k in range(rng.choice([0, 0, 1, 2, 3])):
        c = rng.random(); name = 'mac%d' % k
        if c < 0.45: body = G.draw(1); E['defs'].append(name); G.mb.append(('mac', name, body))      # (the definitions are written where they are used)
        elif c < 0.7: body = G.dnum(1); E['defs'].append(name); G.mn.append(('mac', name, body))
        else: body = G.card(1); E['defs'].append(name); G.mc.append(('mac', name, body))
    E['rules'] = [G.draw(2) for _ in range(rng.choice([0, 1, 1, 2, 2, 3]))]
    if G.mn and rng.random() < 0.5: E['rules'].append(G.cal(rng.choice(G.mn)))
    E['positions'] = []
    for _ in range(rng.choice([0, 0, 1, 1, 2])):
        items = []
        for _ in range(rng.randint(1, 3)):
            c = rng.random()
            if c < 0.3: items.append(('p', rng.randint(1, mhi)))
            elif c < 0.5: items.append(('r', rng.randint(1, mhi)))
            elif c < 0.6: a = rng.randint(1, mhi); items.append(('range', a, a + rng.randint(1, 2)))
            elif c < 0.7: a = rng.randint(1, mhi); items.append(('rrange', a, a + rng.randint(1, 2)))
            elif c < 0.8: items.append(('c', rng.choice([1, 2, -1, '*']), None))
            else: items.append(('c', rng.choice([1, 2, -1, '*']), rng.choice([1, 2, -1, -2])))
        E['positions'].append((items, G.card(1)))
    if post: post(rng, D, E, G)
    return D, E

def case_text(D, E):
    """the file: one set per attribute and the pick from their cross, written in the pick (its columns are visible only there)"""
    L = ['[%s] {%s}' % (an, ', '.join(nq(v) for v in vals)) for (an, vals) in D.base]
    q = E['counts']; size = str(q[0]) if len(q) == 1 else '{%s}' % ', '.join(map(str, q))
    pool = 'cross(%s)' % ', '.join(an for an, _ in reversed(D.base))
    L.append('[%s] pick %s from %s%s' % ('test', size, pool, ' with replacement' if E['repl'] else ''))
    simple = E['simple']
    if simple != ['']: L.append('  sep {%s}' % ', '.join(qs(x) for x in simple))
    segs = E['cat'] or simple
    for c in E['cuts']: L.append('  sep {%s} at %s' % (', '.join(qs(x) for x in segs), wc(D, c[1], cut=True)))
    for r in E['rules']: L.append('  where ' + wd(D, r))
    for (items, cond) in E.get('positions', []): L.append('  where count(%s and not %s) = 0' % (wpos(items), wc(D, cond)))
    return '\n'.join(L) + '\n'

def positions_ok(items, cond, D, st):
    for i in range(st.m):
        c = st.ctx[i]; sel = False
        for it in items:
            if it[0] == 'p': sel |= c['pos'] == it[1]
            elif it[0] == 'r': sel |= c['rpos'] == it[1]
            elif it[0] == 'range': sel |= it[1] <= c['pos'] <= it[2]
            elif it[0] == 'rrange': sel |= it[1] <= c['rpos'] <= it[2]
            else:
                K, J = it[1], it[2]
                okc = K == '*' or (K > 0 and c['cat'] == K) or (K < 0 and c['cat'] == c['ncat'] + K + 1)
                okp = J is None or (J > 0 and c['cpos'] == J) or (J < 0 and c['crpos'] == -J)
                sel |= okc and okp
        if sel and not ev(cond, D, card_env(st, i)): return False
    return True

def make_state(m, mask):
    st = S(); st.m = m; ctx = []; cat = 1; cstart = 0
    for i in range(m):
        if i > 0 and (mask >> i) & 1: cat += 1; cstart = i
        ctx.append({'pos': i + 1, 'rpos': m - i, 'n': m, 'cat': cat, 'cpos': i - cstart + 1})
    nseg = cat
    for i in range(m):
        cs = i
        while cs > 0 and ctx[cs - 1]['cat'] == ctx[i]['cat']: cs -= 1
        ce = i
        while ce + 1 < m and ctx[ce + 1]['cat'] == ctx[i]['cat']: ce += 1
        ctx[i]['cn'] = ce - cs + 1; ctx[i]['crpos'] = ce - i + 1; ctx[i]['ncat'] = nseg
    st.ctx = ctx; st.nseg = nseg
    return st

def spell_tuples(lens, mv):
    """spelling indices for each card, with at most mv cards different from the first (mv < 0: no limit)"""
    m = len(lens)
    if mv < 0 or mv >= m: yield from itertools.product(*[range(n) for n in lens]); return
    cur = []
    def rec(i, left):
        if i == m: yield tuple(cur); return
        cur.append(0); yield from rec(i + 1, left); cur.pop()
        if left > 0:
            for x in range(1, lens[i]): cur.append(x); yield from rec(i + 1, left - 1); cur.pop()
    yield from rec(0, mv)

def reference(D, E):
    out = collections.Counter(); total = 0; arr_all = 0; arr_ok = 0
    for m in E['counts']:
        masks = []
        for c in E['cuts']:
            if c[0] == 'none': mk = 0
            else:
                mk = 0
                for g in range(1, m):
                    if ev(c[1], D, {0: (0, {'pos': g, 'rpos': m - g, 'n': m})}): mk |= 1 << g
                if mk == 0: continue
            if mk not in masks: masks.append(mk)
        if not masks: masks = [0]
        ecop = m if E['repl'] else D.copies
        for mask in masks:
            st = make_state(m, mask)
            ng = m - 1; cg = bin(mask).count('1'); ncat = len(E['cat'])
            uses_cat = cg > 0 and ncat > 0; uses_simple = (ng - cg > 0) or (cg > 0 and ncat == 0)
            sims = E['simple'] if uses_simple else ['']; cats = E['cat'] if uses_cat else [None]
            for seq in arrangements(D.nt, m, ecop, getattr(D, 'alive', None)):
                st.seq = seq; arr_all += 1
                if not all(evd(r, D, st) for r in E['rules']): continue
                if not all(positions_ok(it, c, D, st) for (it, c) in E.get('positions', [])): continue
                arr_ok += 1
                mv = E.get('maxvar', -1)
                for sidx in spell_tuples([len(D.types[t]['sp']) for t in seq], mv):
                    spell = [D.types[t]['sp'][x] for t, x in zip(seq, sidx)]
                    for ss in sims:
                        for cs_ in cats:
                            cs = ss if cs_ is None else cs_
                            s = spell[0]
                            for i in range(1, m): s += (cs if (mask >> i) & 1 else ss) + spell[i]
                            out[s] += 1; total += 1
    return out, total, arr_ok, arr_all

# ----------------------------------------------------------------------------------------------------------------- hand-written cases
def special_deck(base, copies=1, rank_tables=(), groups=()):
    D = Deck(); D.name = 'cards'; D.copies = copies; D.base = base; D.all_attrs = list(base); D.explicit = []; D.removed = []; D.classes = []
    D.tpl = ['{%s}' % '}{'.join(a for a, _ in reversed(base))]; prod = 1      # 4.0: the name in the order of a cross (the last attribute varies fastest)
    for (_, vals) in base: prod *= len(vals)
    D.types = []
    for idx in range(prod):
        x = idx; av = {}
        for (an, vals) in base: av[an] = x % len(vals); x //= len(vals)
        D.types.append({'av': av, 'name': ''.join(base[i][1][av[base[i][0]]] for i in reversed(range(len(base)))), 'sp': None})
    for t in D.types: t['sp'] = [t['name']]
    D.nt = len(D.types); D.ranks = {}; D.rank_spec = []
    for (rn, an, nums) in rank_tables:
        D.rank_spec.append((rn, ('table', an, nums))); D.ranks[rn] = [nums[t['av'][an]] for t in D.types]
    D.groups = {}; D.group_spec = []
    for (gn, an, names) in groups:
        vs = dict(base)[an]; ids = [vs.index(x) + 1 for x in names]
        node = ('inl', ('attr', an, 0), ids, '[' + ' '.join(names) + ']', False)
        D.group_spec.append((gn, ('expr', node))); D.groups[gn] = frozenset(i for i in range(D.nt) if ev(node, D, {0: (i, None)}))
    D.names = {}
    for i, t in enumerate(D.types): D.names.setdefault(t['name'], set()).add(i)
    return D

def special_cases():
    A = lambda an, w=0: ('attr', an, w)
    NUM = lambda k: ('num', k)
    def val(D, an, v): vs = dict(D.all_attrs)[an]; return ('val', vs.index(v) + 1, an, v)
    def C(op, a, b): return ('cmp', op, a, b)
    cases = []
    def add(D, ms, rules, repl=False, simple=('',), cat=(), cuts=()):
        cases.append((D, {'deck': D.name, 'counts': list(ms), 'repl': repl, 'simple': list(simple), 'cat': list(cat), 'cuts': list(cuts), 'rules': list(rules)}))
    # few values, many equal cards: groups, pairs and triples count the same value several times
    D1 = special_deck([('value', ['u', 'v']), ('suit', ['r', 'g', 'b'])], rank_tables=[('rk1', 'suit', [3, -2, 5])], groups=[('grp1', 'suit', ['r', 'g'])])
    v = lambda an, x: val(D1, an, x)
    for rules in ([C('ge', ('pairs', A('value'), None), NUM(3))], [C('ge', ('groups', A('value'), 3, None), NUM(2))], [C('ge', ('triples', A('value'), None), NUM(2))],
                  [C('eq', ('values', A('value'), 3, None), NUM(2))], [C('ge', ('pairs', A('suit'), None), NUM(3))],
                  [C('eq', ('distinct', A('value'), None), NUM(1)), C('ge', ('pairs', A('suit'), None), NUM(2))],
                  [C('ge', ('pairs', A('value'), ('set', D1.groups['grp1'], 0, 'grp1')), NUM(2))],
                  [C('ge', ('groups', ('rank', 'rk1', 0), 2, None), NUM(3))], [C('eq', ('pairs', ('rank', 'rk1', 0), None), NUM(2)), C('ge', ('sum', ('rank', 'rk1', 0), None), NUM(8))]):
        add(D1, [6], rules, repl=True)
        add(D1, [4, 5], rules, repl=False)
    # straights
    D2 = special_deck([('value', ['a1', 'a2', 'a3', 'a4', 'a5']), ('suit', ['r', 'g'])])
    for rules in ([('run', 'value', 3, False, None)], [('run', 'value', 4, True, None)], [('run', 'value', 3, False, ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r')))],
                  [('run', 'value', 5, False, None)], [('run', 'value', 3, True, ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r')))],
                  [('not', ('run', 'value', 3, False, None)), C('ge', ('distinct', A('value'), None), NUM(3))]):
        add(D2, [3, 4, 5], rules)
    # maximum / minimum / sum with negative numbers and empty selection
    D3 = special_deck([('value', ['a', 'b', 'c', 'd']), ('suit', ['r', 'g'])], rank_tables=[('rk1', 'value', [-3, 0, 2, 7]), ('rk2', 'suit', [4, -1]), ('rk3', 'value', [1, 2, 3, 4])])
    for rules in ([C('ge', ('max', ('rank', 'rk1', 0), None), NUM(5))], [C('le', ('min', ('rank', 'rk1', 0), None), NUM(-3))], [C('eq', ('max', ('rank', 'rk1', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(0))],
                  [C('lt', ('min', ('rank', 'rk1', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(0))], [C('ge', ('sum', ('rank', 'rk1', 0), None), NUM(9))],
                  [C('le', ('sum', ('rank', 'rk2', 0), ('cmp', 'ge', A('value'), ('val', 3, 'value', 'c'))), NUM(-1))],
                  [C('eq', ('sum', ('rank', 'rk1', 0), None), NUM(4)), C('ge', ('max', ('rank', 'rk2', 0), None), NUM(4))],
                  [C('gt', ('min', ('rank', 'rk1', 0), ('cmp', 'ge', A('value'), ('val', 2, 'value', 'b'))), NUM(-1))],
                  [C('le', ('max', ('rank', 'rk1', 0), None), NUM(2))], [C('eq', ('max', ('rank', 'rk1', 0), None), NUM(2))], [C('ge', ('min', ('rank', 'rk1', 0), None), NUM(0))],
                  [C('eq', ('min', ('rank', 'rk1', 0), None), NUM(-3))], [C('eq', ('max', ('rank', 'rk3', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(0))],
                  [C('le', ('max', ('rank', 'rk3', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(0))], [C('lt', ('min', ('rank', 'rk3', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(1))],
                  [C('ge', ('min', ('rank', 'rk3', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(1))], [C('eq', ('max', ('rank', 'rk3', 0), ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))), NUM(3))]):
        add(D3, [2, 3, 4], rules)
        add(D3, [3, 4], rules, repl=True)
    # sum(...) == K and != K for EVERY K, including the possible minimum and maximum and zero with an empty selection (set of reachable sums: boundaries included)
    gS = ('cmp', 'eq', A('suit'), ('val', 2, 'suit', 'g'))
    for K in range(-12, 30):
        for op in ('eq', 'ne'):
            add(D3, [2, 3], [C(op, ('sum', ('rank', 'rk3', 0), None), NUM(K))])
            add(D3, [3], [C(op, ('sum', ('rank', 'rk1', 0), None), NUM(K))], repl=True)
            add(D3, [2, 4], [C(op, ('sum', ('rank', 'rk1', 0), gS), NUM(K))])
            add(D3, [3], [C(op, ('sum', ('rank', 'rk2', 0), ('cmp', 'ge', A('value'), ('val', 3, 'value', 'c'))), NUM(K))], repl=True)
    # distinct with multiplicities
    D4 = special_deck([('value', ['a', 'b', 'c']), ('suit', ['r', 'g', 'b'])])
    ga = ('cmp', 'eq', A('value'), ('val', 1, 'value', 'a')); gb = ('cmp', 'eq', A('value'), ('val', 2, 'value', 'b')); gr = ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r'))
    for rules in ([('disjoint', [ga, ga, gb])], [('disjoint', [ga, gr])], [('disjoint', [gr, gr, gr])], [('disjoint', [ga, ga, gr, gr])], [('disjoint', [ga, gb, ga])]):
        add(D4, [3, 4, 5], rules)
        add(D4, [3, 4], rules, repl=True)
    # order (ascending/descending, category, where), categories and position variables
    D5 = special_deck([('value', ['a', 'b', 'c']), ('suit', ['r', 'g', 'b'])], rank_tables=[('rk1', 'value', [5, 1, 3])])
    cut_even = ('expr', ('cmp', 'eq', ('mod', ('ctx', 'pos', 0), NUM(2)), NUM(0)))
    for rules in ([('ascending', [('attr', 'value')], False, False, None)], [('descending', [('rank', 'rk1')], True, False, None)], [('ascending', [('attr', 'value'), ('attr', 'suit')], False, True, None)],
                  [('ascending', [('idx',)], False, True, None)], [('ascending', [('attr', 'value')], False, False, ('cmp', 'ne', A('suit'), ('val', 3, 'suit', 'b')))],
                  [('descending', [('attr', 'value')], True, True, None), ('every', ('imp', ('cmp', 'eq', ('ctx', 'cat', 0), NUM(1)), ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r'))))],
                  [('ascending', [('attr', 'value')], True, False, ('cmp', 'ge', ('ctx', 'cpos', 0), NUM(2)))]):
        add(D5, [4, 5], rules, simple=('', '-'), cat=('|',), cuts=[cut_even])
        add(D5, [4], rules, repl=True, simple=('-',), cat=('|', ''), cuts=[('expr', ('cmp', 'eq', ('ctx', 'pos', 0), NUM(1))), ('none',)])
    # conditions on the number of cards and categories (they fall back for each plan)
    gP = ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r')); cnt = lambda k: C('ge', ('count', gP), NUM(k)); nn = lambda op, k: C(op, ('n',), NUM(k)); nc = lambda op, k: C(op, ('ncat',), NUM(k))
    for rules in ([('and', cnt(1), nn('eq', 3))], [('or', cnt(2), nn('le', 3))], [('imp', nn('ge', 4), cnt(2))], [('if', nn('eq', 4), cnt(2), ('not', cnt(1)))], [('and', nn('ne', 4), cnt(1))],
                  [('and', cnt(1), nc('eq', 2))], [('or', nc('eq', 1), cnt(2))], [('if', nc('ge', 2), C('ge', ('count', ('cmp', 'eq', ('ctx', 'cat', 0), NUM(2))), NUM(1)), cnt(1))],
                  [('and', nn('ge', 3), ('and', cnt(1), nn('le', 5)))], [('or', ('and', nn('eq', 3), cnt(1)), ('and', nn('eq', 5), cnt(3)))]):
        add(D5, [3, 4, 5], rules, simple=('', '-'), cat=('|',), cuts=[cut_even])
    # division and remainder between draw values (also negative, also with a changing divisor)
    gR = ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r')); cR = ('count', gR); sK = ('sum', ('rank', 'rk1', 0), None)
    for rules in ([C('eq', ('mod', cR, NUM(3)), NUM(2))], [C('eq', ('mod', sK, NUM(2)), NUM(1))], [C('ge', ('div', cR, NUM(2)), NUM(1))], [C('eq', ('mod', ('neg', cR), NUM(3)), NUM(1))],
                  [C('eq', ('div', sK, NUM(3)), NUM(2))], [C('ge', ('div', sK, ('add', cR, NUM(1))), NUM(2))], [C('eq', ('mod', sK, ('add', cR, NUM(2))), NUM(1))], [C('eq', ('mod', ('sub', sK, NUM(20)), NUM(4)), NUM(3))]):
        add(D5, [2, 3, 4, 5], rules)
        add(D5, [3, 4], rules, repl=True)
    # large decks (more than 128 and 256 cards: the card sets use more 64-bit words), attributes with 64 values, many cards and many categories
    V50 = ['v%d' % i for i in range(50)]
    D6 = special_deck([('value', V50), ('suit', ['r', 'g', 'b', 'y'])], rank_tables=[('rk1', 'value', [(i * 7) % 11 - 3 for i in range(50)])], groups=[('high', 'value', V50[30:50]), ('mid', 'value', V50[60 - 40:90 - 40])])
    for rules in ([C('ge', ('pairs', A('value'), None), NUM(1))], [('contains', ('set', D6.groups['high'], 0, 'high')), C('le', ('sum', ('rank', 'rk1', 0), None), NUM(-5))], [('ascending', [('idx',)], False, True, None)],
                  [('run', 'value', 2, False, None)], [('run', 'value', 2, True, ('set', D6.groups['mid'], 0, 'mid'))], [C('eq', ('distinct', A('suit'), None), NUM(1)), C('ge', ('max', ('rank', 'rk1', 0), None), NUM(6))],
                  [('disjoint', [('set', D6.groups['high'], 0, 'high'), ('cmp', 'eq', A('suit'), ('val', 4, 'suit', 'y'))])]):
        add(D6, [2], rules)
        add(D6, [1, 2], rules, repl=True)
    V64 = ['w%d' % i for i in range(64)]
    D7 = special_deck([('value', V64), ('suit', ['r', 'g'])], rank_tables=[('rk1', 'value', [i % 5 for i in range(64)])])
    for rules in ([('run', 'value', 3, False, None), C('le', ('distinct', A('value'), None), NUM(3))], [C('ge', ('pairs', ('rank', 'rk1', 0), None), NUM(1)), C('ge', ('distinct', ('rank', 'rk1', 0), None), NUM(3))], [('run', 'value', 64, True, None)],
                  [C('ge', ('values', A('value'), 2, None), NUM(1))]):
        add(D7, [3], rules, cat=('|',), cuts=[('expr', ('cmp', 'eq', ('ctx', 'pos', 0), NUM(1)))]) if False else add(D7, [2], rules)
    D8 = special_deck([('value', ['a', 'b'])])
    cut3 = ('expr', ('cmp', 'eq', ('mod', ('ctx', 'pos', 0), NUM(2)), NUM(0)))
    pa = ('cmp', 'eq', A('value'), ('val', 1, 'value', 'a'))
    for rules in ([C('ge', ('pairs', A('value'), None), NUM(6))], [C('eq', ('count', pa), NUM(7))], [('ascending', [('attr', 'value')], True, False, None), C('ge', ('count', ('cmp', 'eq', ('ctx', 'cn', 0), NUM(2))), NUM(14))],
                  [('every_pair', 'near', 'pa', 'pb', ('cmp', 'le', ('attr', 'value', 1), ('attr', 'value', 2))), C('ge', ('ncat', ), NUM(7))]):
        add(D8, [14], rules, repl=True, simple=('', '-'), cat=('|',), cuts=[cut3])
    for rules in ([C('eq', ('count', pa), NUM(10))], [C('ge', ('sum', ('add', ('ctx', 'cpos', 0), NUM(0)), None), NUM(40)), C('le', ('count', pa), NUM(5))]):
        add(D8, [20], rules, repl=True, cuts=[('expr', ('cmp', 'eq', ('mod', ('ctx', 'pos', 0), NUM(5)), NUM(0)))], cat=('|',))
    # count(P) <= 0 / < 1 / not count(P) >= 1 at the top: P leaves the allowed objects; with a bound of 1 or more it must not (one P is still allowed)
    qa = ('cmp', 'eq', A('value'), ('val', 1, 'value', 'a')); qr = ('cmp', 'eq', A('suit'), ('val', 1, 'suit', 'r')); cqa = ('count', qa)
    for rules in ([C('le', cqa, NUM(0))], [C('lt', cqa, NUM(1))], [('not', C('ge', cqa, NUM(1)))], [C('le', cqa, NUM(1))], [C('lt', cqa, NUM(2))], [('not', C('gt', cqa, NUM(1)))],
                  [('not', C('ge', cqa, NUM(2)))], [C('le', cqa, NUM(2))], [C('le', ('count', ('or', qa, qr)), NUM(1)), C('ge', ('count', qr), NUM(1))]):
        add(D5, [2, 3, 4], rules)
        add(D5, [3], rules, repl=True)
    # pattern(...): elements with ?, *, +, {k} and {lo,hi}, a first element that cannot be skipped, a last element repeated at least twice (the automaton, its accepting states, the look-ahead)
    nqa = ('not', qa); nqr = ('not', qr)
    for items in ([(qa, 1, 1), (nqa, 0, None)], [(nqa, 0, None), (qa, 2, 2)], [(qr, 0, 1), (qa, 1, None), (nqr, 2, None)], [(qa, 0, 2), (qr, 1, 2), (nqa, 0, None)],
                  [(qa, 2, None)], [(qr, 1, 1), (qa, 0, None), (qr, 1, 1)], [(nqr, 1, 1), (qa, 1, 1), (nqa, 0, 2)], [(qa, 1, None), (nqa, 2, 3)]):
        add(D5, [2, 3, 4], [('pattern', items)])
        add(D5, [3, 4], [('pattern', items)], repl=True)
    # 4.0: the picks are written in the short form: the cases of the extended form that has no equivalent there ('cut none', a score used as the key of
    # pairs / groups / values / orderings) are left out (the features no longer exist)
    def rank_key(n):
        if not isinstance(n, tuple): return False
        if n[0] in ('pairs', 'triples', 'values', 'groups', 'distinct') and n[1][0] == 'rank': return True
        if n[0] in ('ascending', 'descending') and any(k[0] == 'rank' for k in n[1]): return True
        return any(rank_key(x) for x in n[1:] if isinstance(x, tuple))
    def removed(c):
        D, E = c
        if any(x[0] == 'none' for x in E['cuts']): return True
        return any(rank_key(r) for r in E['rules'])
    return [c for c in cases if not removed(c)]

EXTRA = os.environ.get('MOSAIC_TEST_EXTRA', '').split()               # with MOSAIC_TEST_EXTRA='--ram-budget 0.000001' the picks come out streamed (with duplicates)
STREAM = '--ram-budget' in EXTRA
def run_case(seed):
    try:
        cs = special_cases()[-seed - 1] if seed < 0 else build_case(seed)
        if cs is None: return (seed, 'skip', '')
        D, E = cs; text = case_text(D, E)
        p = os.path.join(WORK, 'c%d.txt' % seed); open(p, 'w').write(text)
        r = subprocess.run([TOOL, '--sets', p, '--list', '100000000', '--threads', '1', '--pick-strict', '--pick-budget', '2000000000'] + EXTRA, capture_output=True, text=True, errors='replace', timeout=600)
        if r.returncode != 0: return (seed, 'FAIL', 'program error (code %d):\n%s\n--- file:\n%s' % (r.returncode, r.stderr[-800:], text))
        got = collections.Counter(l for l in r.stdout.split('\n') if l)
        exp, total, arr_ok, arr_all = reference(D, E)
        if not STREAM: exp = collections.Counter(dict.fromkeys(exp, 1)); got = collections.Counter(dict.fromkeys(got, 1)); total = len(exp)       # 4.0: the elements of a set are distinct (equal candidates from different picks count once); not when streamed
        mm = re.search(r'^(about )?(\d+) candidates?(,|$)', r.stderr, re.M)        # "N candidates" (a host program may say more after a comma)
        if not mm: return (seed, 'FAIL', 'count line not found:\n' + r.stderr[-400:])
        if mm.group(1) or int(mm.group(2)) != total: return (seed, 'FAIL', 'count: program %s%s, reference %d\n--- file:\n%s' % (mm.group(1) or '', mm.group(2), total, text))
        if got != exp:
            miss = list((exp - got).items())[:6]; extra = list((got - exp).items())[:6]
            return (seed, 'FAIL', 'different candidates: %d missing (e.g. %s), %d extra (e.g. %s)\n--- file:\n%s' % (sum((exp - got).values()), miss, sum((got - exp).values()), extra, text))
        return (seed, 'OK', '%d candidates, %d/%d valid arrangements' % (total, arr_ok, arr_all))
    except Exception:
        return (seed, 'FAIL', traceback.format_exc())

if __name__ == '__main__':
    if TOOL is None: sys.exit(__doc__)
    seeds = [-i - 1 for i in range(len(special_cases()))] + [SEED0 * 100000 + i for i in range(NCASES)]
    ok = bad = skip = 0; nz = 0; mid = 0
    with multiprocessing.Pool(NPROC) as pool:
        for (seed, st, msg) in pool.imap_unordered(run_case, seeds):
            if st == 'OK':
                ok += 1
                if not msg.startswith('0 '): nz += 1
                mo = re.search(r'(\d+)/(\d+) valid arrangements', msg)
                if mo and 0 < int(mo.group(1)) < int(mo.group(2)): mid += 1
            elif st == 'skip': skip += 1
            else: bad += 1; print('FAIL suit %d: %s' % (seed, msg), flush=True)
    print('random picks: %d OK (%d of them not empty, %d with selective rules), %d FAIL, %d skipped' % (ok, nz, mid, bad, skip))
    sys.exit(1 if bad else 0)
