#!/usr/bin/env python3
# Usage: python3 tests/t_functions_random.py <stringmosaic> [seed] [cases]
# The 4.0 syntax written by hand (without the migrator) against independent Python references:
#   uppercase / lowercase / sha256, only, substring(min, max), swap(min, max, distance), swapcase(min, max), leet(min, max), remove(min, max), change(min, max, ...), replace([min, max,] {..}),
#   where(COND) with the English words, cross / permute / floating / sep, tail and separator roles without hidden defaults.
import hashlib, itertools, os, random, re, subprocess, sys, tempfile
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 60
WORK = tempfile.mkdtemp(prefix='phase3_'); random.seed(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8', newline='').write(text); return p
def run(args, timeout=600):
    return subprocess.run([TOOL] + args, capture_output=True, text=True, errors='replace', cwd=WORK, timeout=timeout)
def unescape(line):                              # --list writes the non-ASCII bytes as \xNN
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
def lst(text, extra=()):
    r = run(['--sets', w('s.txt', text), '--list', '10000000', '--quiet'] + list(extra))
    return r, [unescape(l) for l in r.stdout.split('\n') if l]
def sani(s): return re.sub(' {2,}', ' ', s.lstrip(' '))
def same(name, text, expected):
    r, out = lst(text); want = sorted(set(x for x in map(sani, expected) if x))
    check(name, r.returncode == 0 and sorted(out) == want and len(out) == len(set(out)), (r.returncode, r.stderr[-300:], 'got', sorted(out)[:25], 'expected', want[:25]))

def same_set(name, text, expected): same(name, text + '[top] cross(t)\n', expected)     # t a set (used by top), not the candidate written as a cross: the concatenations without copies
# ------------------------------------------------------------------------------------------------ references
def lower_upper(s, upper): return s.upper() if upper else s.lower()
def flip(c):
    u = c.upper()
    return u if u != c and len(u) == 1 else (c.lower() if c.lower() != c and len(c.lower()) == 1 else c)
def ref_case_k(s, K):                         # up to K letters with changed case (K = None: every combination)
    pos = [i for i, c in enumerate(s) if flip(c) != c]; out = set()
    for r in range(0, (len(pos) if K is None else min(K, len(pos))) + 1):
        for sub in itertools.combinations(pos, r):
            l = list(s)
            for i in sub: l[i] = flip(l[i])
            out.add(''.join(l))
    return out
LEET = {'a': '4', 'e': '3', 'i': '1', 'o': '0', 's': '5', 't': '7'}
def ref_leet_k(s, K):
    pos = [i for i, c in enumerate(s) if c.lower() in LEET]; out = set()
    for r in range(0, (len(pos) if K is None else min(K, len(pos))) + 1):
        for sub in itertools.combinations(pos, r):
            l = list(s)
            for i in sub: l[i] = LEET[l[i].lower()]
            out.add(''.join(l))
    return out
def ref_remove_k(s, K):
    out = set()
    for r in range(0, K + 1):
        for sub in itertools.combinations(range(len(s)), r): out.add(''.join(c for i, c in enumerate(s) if i not in sub))
    out.discard(''); return out
def ref_swap(s, n, k):                        # up to n swaps, each between two positions at distance <= k (k = None: any)
    cur = {s}; seen = {s}
    for _ in range(n):
        nxt = set()
        for x in cur:
            for i in range(len(x)):
                for j in range(i + 1, len(x) if k is None else min(len(x), i + k + 1)):
                    l = list(x); l[i], l[j] = l[j], l[i]; y = ''.join(l)
                    if y not in seen: nxt.add(y)
        seen |= nxt; cur = nxt
    return seen
def ref_change(s, K, chars):
    out = {s}
    cur = {s}
    for _ in range(K):
        nxt = set()
        for x in cur:
            for i in range(len(x)):
                for c in chars:
                    y = x[:i] + c + x[i + 1:]
                    if y not in out: nxt.add(y)
        out |= nxt; cur = nxt
    return out
def ref_replace_all(s, rules):                # all the occurrences, rule by rule in the written order (the first one that matches at each position)
    out = []; i = 0
    while i < len(s):
        for a, b in rules:
            if s.startswith(a, i): out.append(b); i += len(a); break
        else: out.append(s[i]); i += 1
    return ''.join(out)
def ref_replace_each(s, rules, K):            # up to K occurrences replaced, each independent (K = None: all the combinations)
    out = set()
    def rec(i, acc, left):
        if i == len(s): out.add(acc); return
        for a, b in rules:
            if left != 0 and s.startswith(a, i): rec(i + len(a), acc + b, left - 1)
        rec(i + 1, acc + s[i], left)
    rec(0, '', -1 if K is None else K); return out
def ref_substring(s, k, n):                   # k: None (any position) | (a, b) with a,b from 1 or negative from the end; n: (lo, hi)
    L = len(s); out = set()
    if k is None: starts = range(1, L + 1)
    else:
        a = k[0] if k[0] > 0 else L + 1 + k[0]; b = k[1] if k[1] > 0 else L + 1 + k[1]
        starts = range(max(a, 1), min(b, L) + 1)
    for a in starts:
        for ln in range(n[0], n[1] + 1):
            if a - 1 + ln <= L and ln >= 1: out.add(s[a - 1:a - 1 + ln])
    return out

WORDS = ['mandy', 'Luke', 'sun', 'tiSta', 'Oste', 'ab', 'x', 'paper', 'èsito', 'aaa', 'pink', 'Zeta', 'note']
def pick(n=None): return random.sample(WORDS, n or random.randint(1, 4))
def body(els): return '{' + ', '.join(els) + '}\n'

# ------------------------------------------------------------------------------------------------ upper / lower / sha256 and the modes
els = ['Ab', 'cd', 'EF', 'gH1']
same('uppercase (adds by default)', '[s] uppercase\n' + body(els), set(els) | {e.upper() for e in els})
same('lowercase (adds by default)', '[s] lowercase\n' + body(els), set(els) | {e.lower() for e in els})
same('uppercase only', '[s] uppercase only\n' + body(els), {e.upper() for e in els})
same('lowercase only', '[s] lowercase only\n' + body(els), {e.lower() for e in els})
same('sha256 (adds the hexadecimal)', '[s] sha256\n' + body(els), set(els) | {hashlib.sha256(e.encode()).hexdigest() for e in els})
same('sha256 only', '[s] sha256 only\n' + body(els), {hashlib.sha256(e.encode()).hexdigest() for e in els})
same('sha256 uppercase in two functions: sha256 only, then uppercase', '[s] sha256 only uppercase only\n' + body(els), {hashlib.sha256(e.encode()).hexdigest().upper() for e in els})
same('upper/lower case of an accented letter', '[s] uppercase {èsito, ÀB}\n', {'èsito', 'ÈSITO', 'ÀB'})

# ------------------------------------------------------------------------------------------------ substring
same('substring(3) only on mandy', '[s] substring(3) only {mandy}\n', {'man', 'and', 'ndy'})
same('substring(2, 3) only on mandy', '[s] substring(2, 3) only {mandy}\n', {'ma', 'an', 'nd', 'dy', 'man', 'and', 'ndy'})
same('substring(2, all) on mandy: from 2 characters up to the end', '[s] substring(4, all) only {mandy}\n', {'mand', 'andy', 'mandy'})
same('H5-u: substring(3, 3): the original stays, as with every function', '[s] substring(3, 3) {mandy}\n', {'mandy', 'man', 'and', 'ndy'})
same('an element that is too short produces nothing', '[s] substring(4) only {mandy, abc}\n', {'mand', 'andy'})
same('H5-u: an element that is too short stays without only', '[s] substring(4) {mandy, abc}\n', {'mandy', 'abc', 'mand', 'andy'})
same('substring on UTF-8: whole characters', '[s] substring(2) only {èsito}\n', {'ès', 'si', 'it', 'to'})
for it in range(N):
    els = pick(); n0 = random.randint(1, 3); n1 = random.randint(n0, 4)
    arg = '%d, %d' % (n0, n1) if n1 != n0 or random.random() < 0.3 else str(n0)
    if arg.isdigit(): n1 = n0
    mode = random.choice(['', ' only'])
    want = set()
    for e in els: want |= ref_substring(e, None, (n0, n1)) | ({e} if mode == '' else set())
    same('substring(%s)%s on %s' % (arg, mode, els), '[s] substring(%s)%s\n' % (arg, mode) + body(els), want)

# ------------------------------------------------------------------------------------------------ swap(min, max, distance)
def ref_swap_min(s, lo, hi, k):               # the strings at minimum distance (minimum number of swaps) between lo and hi; k = maximum distance of each swap (None: any)
    dist = {s: 0}; cur = {s}
    for d in range(1, hi + 1):
        nxt = set()
        for x in cur:
            for i in range(len(x)):
                for j in range(i + 1, len(x) if k is None else min(len(x), i + k + 1)):
                    l = list(x); l[i], l[j] = l[j], l[i]; y = ''.join(l)
                    if y not in dist: dist[y] = d; nxt.add(y)
        cur = nxt
    return {x for x, d in dist.items() if lo <= d <= hi}
for it in range(N):
    els = pick(); nn = random.randint(1, 3); k = random.choice([None, 1, 2, 3]); lo = random.choice([0, 0, 1, 2]) if nn > 1 else random.choice([0, 1])
    lo = min(lo, nn)
    if k is None and random.random() < 0.5 and lo == 0: arg = '%d' % nn
    elif k is None: arg = '%d, %d' % (lo, nn)
    else: arg = '%d, %d, %d' % (lo, nn, k)
    mode = random.choice(['', ' only']); want = set()
    for e in els: want |= ref_swap_min(e, lo, nn, k) | ({e} if mode == '' else set())
    same('swap(%s)%s on %s' % (arg, mode, els), '[s] swap(%s)%s\n' % (arg, mode) + body(els), want)
same('swap(1) only = swap(1)', '[s] swap(1) only {abc}\n', ref_swap('abc', 1, None))
same('H5-u: swap(1, 1): the original stays', '[s] swap(1, 1) {abc}\n', ref_swap('abc', 1, None))
same('swap(1, 1) only: without the original', '[s] swap(1, 1) only {abc}\n', ref_swap('abc', 1, None) - {'abc'})

# ------------------------------------------------------------------------------------------------ case(K), leet(K), remove(K), change(K, ..)
for it in range(N):
    els = pick(); K = random.choice([0, 1, 2, 3])
    want = set()
    for e in els: want |= ref_case_k(e, None if K == 0 else K)
    ka = 'all' if K == 0 else str(K)
    same('swapcase(%s) on %s' % (ka, els), '[s] swapcase(%s)\n' % ka + body(els), want)
for it in range(N):
    els = pick(); K = random.choice([0, 1, 2, 3])
    want = set()
    for e in els: want |= ref_leet_k(e, None if K == 0 else K)
    ka = 'all' if K == 0 else str(K)
    same('leet(%s) on %s' % (ka, els), '[s] leet(%s)\n' % ka + body(els), want)
for it in range(N):
    els = pick(); K = random.choice([1, 2, 3])
    want = set()
    for e in els: want |= ref_remove_k(e, K)
    same('remove(%d) on %s' % (K, els), '[s] remove(%d)\n' % K + body(els), want)
# the counts (min, max): the variants that require from min to max changes, added to the element (H5-u); with only the element stays when min is 0 (zero changes)
def nchanged(a, b): return sum(1 for x, y in zip(a, b) if x != y)
def ref_case_min(s, lo, hi): return {x for x in ref_case_k(s, hi) if lo <= nchanged(s, x) <= hi}
def ref_leet_min(s, lo, hi): return {x for x in ref_leet_k(s, hi) if lo <= nchanged(s, x) <= hi}
def ref_remove_min(s, lo, hi):
    out = set()
    for r in range(lo, hi + 1):
        for sub in itertools.combinations(range(len(s)), r): out.add(''.join(c for i, c in enumerate(s) if i not in sub))
    out.discard(''); return out
def ref_change_min(s, lo, hi, chars):
    return {x for x in ref_change(s, hi, chars) if len(x) == len(s) and lo <= nchanged(s, x) <= hi}
def ref_insert_min(s, lo, hi, chars):
    cur = {s}; res = {s if lo == 0 else None}
    for k in range(1, hi + 1):
        cur = {x[:i] + c + x[i:] for x in cur for i in range(len(x) + 1) for c in chars}
        if k >= lo: res |= cur
    # a string reachable with k insertions is len+k long: the number of insertions is the length difference
    return {x for x in res if x is not None and lo <= len(x) - len(s) <= hi}
for it in range(N):
    els = pick(); hi = random.choice([1, 2, 3]); lo = random.randint(0, hi); mode = random.choice(['', ' only'])
    for fn, ref, arg in (('swapcase', ref_case_min, '%d, %d' % (lo, hi)), ('leet', ref_leet_min, '%d, %d' % (lo, hi)), ('remove', ref_remove_min, '%d, %d' % (lo, hi))):
        want = set()
        for e in els:
            want |= ref(e, lo, hi)
            if mode == '' or lo == 0: want.add(e)
        same('%s(%s)%s on %s' % (fn, arg, mode, els), '[s] %s(%s)%s\n' % (fn, arg, mode) + body(els), want)
for it in range(N):
    els = pick(3); hi = random.choice([1, 2]); lo = random.randint(0, hi); chars = random.sample(['0', '1', '!', 'x', '9'], random.randint(1, 3)); mode = random.choice(['', ' only'])
    want = set()
    for e in els:
        want |= ref_change_min(e, lo, hi, chars)
        if lo == 0 or mode == '': want.add(e)
    ins = '{' + ', '.join(random.choice(['"%s"' % c, c]) for c in chars) + '}'
    same('change(%d, %d, %s)%s on %s' % (lo, hi, ins, mode, els), '[s] change(%d, %d, %s)%s\n' % (lo, hi, ins, mode) + body(els), want)
    want2 = set()
    for e in els[:2]:
        if len(e) <= 4:
            want2 |= ref_insert_min(e, lo, hi, chars)
            if mode == '': want2.add(e)
    if len(els[0]) <= 4 and len(els[1]) <= 4:
        same('insert(%d, %d, %s)%s' % (lo, hi, ins, mode), '[s] insert(%d, %d, %s)%s\n' % (max(lo, 0), hi, ins, mode) + body(els[:2]), want2)
for it in range(N):
    els = pick(3); K = random.choice([1, 2]); chars = random.sample(['0', '1', '!', 'x', '9'], random.randint(1, 3))
    want = set()
    for e in els: want |= ref_change(e, K, chars)
    ins = '{' + ', '.join('"%s"' % c for c in chars) + '}'
    same('change(%d, %s) on %s' % (K, ins, els), '[s] change(%d, %s)\n' % (K, ins) + body(els), want)
    same('change(%d, NAME) with the declared set' % K, '[sim]\n' + body(chars) + '\n[s] change(%d, sim)\n' % K + body(els), want)
same('lowercase uppercase: the original plus lowercase and UPPERCASE', '[s] lowercase uppercase {Ab, cD}\n', {'Ab', 'ab', 'AB', 'cD', 'cd', 'CD'})
same('lowercase only uppercase: only lowercase and UPPERCASE', '[s] lowercase only uppercase {Ab, cd}\n', {'ab', 'AB', 'cd', 'CD'})

# ------------------------------------------------------------------------------------------------ replace
RULES = [[('a', '4')], [('a', '4'), ('e', '3')], [('ar', 'X')], [('a', 'AA'), ('i', '')], [('o', '0'), ('s', '$')]]
def rtxt(rules): return '{' + ', '.join('"%s"=>"%s"' % ab for ab in rules) + '}'
for it in range(N):
    els = pick(); rules = random.choice(RULES); mode = random.choice(['', ' only'])
    want = set()
    for e in els:
        r = ref_replace_all(e, rules); want.add(r)
        if mode == '': want.add(e)
    same('replace(%s)%s on %s' % (rtxt(rules), mode, els), '[s] replace(%s)%s\n' % (rtxt(rules), mode) + body(els), want)
for it in range(N):
    els = pick(); rules = random.choice(RULES); K = random.choice([0, 1, 2])
    want = set()
    for e in els: want |= ref_replace_each(e, rules, None if K == 0 else K)
    ka = 'all' if K == 0 else str(K)
    same('replace(%s, %s) on %s' % (ka, rtxt(rules), els), '[s] replace(%s, %s)\n' % (ka, rtxt(rules)) + body(els), want)

# ------------------------------------------------------------------------------------------------ where(COND)
def has(s, f): return f(s)
CONDS = [('len >= 4', lambda s: len(s) >= 4), ('len = 2', lambda s: len(s) == 2), ('count(in digits) > 0', lambda s: sum(c.isdigit() for c in s) > 0),
         ('count(in (letters uppercase only)) >= 1', lambda s: sum('A' <= c <= 'Z' for c in s) >= 1), ('count(in lettersExt) = 0', lambda s: sum(c.isalpha() and not c.isupper() for c in s) == 0),
         ('count(in vowels) >= 2', lambda s: sum(c in 'aeiou' for c in s) >= 2), ('like "m%"', lambda s: s.startswith('m')),
         ('like "%a"', lambda s: s.endswith('a')), ('like "%ar%"', lambda s: 'ar' in s),
         ('len >= 4 and not like "m%"', lambda s: len(s) >= 4 and not s.startswith('m')),
         ('like "a%" or like "%a"', lambda s: s.startswith('a') or s.endswith('a')),
         ('(len < 3 or len > 4) and count(in letters) = len', lambda s: (len(s) < 3 or len(s) > 4) and sum('a' <= c <= 'z' for c in s) == len(s))]
base = ['mandy', 'Luke', 'sun', 'a1b', 'ab', 'x', 'paper', 'PINK', 'note', 'ae', 'aia']
for cond, f in CONDS:
    same('where(%s)' % cond, '[s] where(%s)\n' % cond + body(base), {e for e in base if f(e)})
same('where after uppercase: it acts on the variants produced', '[s] uppercase where(like "M%") {mandy, sun}\n', {'MANDY'})
# 'lung' is the old Italian word for len: it must stay rejected (the Italian is the data of this test)
r, out = lst('[s] where(lung >= 3) {abc}\n')
check('where(lung ...): lung is not a word of the language', r.returncode == 2 and "unknown name 'lung'" in r.stderr, r.stderr[-300:])
# 'e' is the old Italian 'and': it must stay rejected too
r, out = lst('[s] where(len >= 3 e vowels > 0) {abc}\n')
check("where(... e ...): an error", r.returncode == 2, (r.returncode, r.stderr[-300:]))

# ------------------------------------------------------------------------------------------------ cross / permute / floating / sep
def pieces_expand(shape, seps):               # shape: list of sets (already ordered); seps: non-empty separators; ONE separator for each concatenation (the same at every joint)
    out = set()
    for s in [''] + list(seps):
        for combo in itertools.product(*[sorted(x) for x in shape]): out.add(s.join(combo))
    return out
def orders(nfix, nfl):                        # positions of the floating ones: permutations of (fixed in order) + floating anywhere
    n = nfix + nfl; res = []
    for perm in itertools.permutations(range(n)):
        fx = [p for p in perm if p < nfix]
        if fx == sorted(fx): res.append(perm)
    return res
def ref_cross(items, seps=()):
    """items: [(set, lo, hi, floating)]. Returns the concatenations."""
    res = set()
    ranges = [range(lo, hi + 1) for (_, lo, hi, _) in items]
    for counts in itertools.product(*ranges):
        comps = []                                                   # (set, floating) one per repetition
        for (st, lo, hi, fl), c in zip(items, counts): comps += [(st, fl)] * c
        if not comps: continue
        fixed = [i for i, (_, fl) in enumerate(comps) if not fl]; fl_idx = [i for i, (_, fl) in enumerate(comps) if fl]
        seen_shapes = set()
        for perm in orders(len(fixed), len(fl_idx)):
            ids = [fixed[p] if p < len(fixed) else fl_idx[p - len(fixed)] for p in perm]
            shape = [comps[i][0] for i in ids]
            key = tuple(map(id, shape))
            if key in seen_shapes: continue
            seen_shapes.add(key); res |= pieces_expand(shape, seps)
    res.discard(''); return res
A = ['sun', 'moon']; B = ['sea', 'hill']; Cc = ['wind']
SA = '[a]\n' + body(A) + '\n'; SB = '[b]\n' + body(B) + '\n'; SC = '[c]\n' + body(Cc) + '\n'
SETS = SA + SB
same_set('cross(a, b)', SETS + '[t] cross(a, b)\n', ref_cross([(A, 1, 1, False), (B, 1, 1, False)]))
same_set('cross(a, {"-"}, b)', SETS + '[t] cross(a, {"-"}, b)\n', ref_cross([(A, 1, 1, False), (['-'], 1, 1, False), (B, 1, 1, False)]))
same_set('cross(a, {"-", "+"}?, b)', SETS + '[t] cross(a, {"-", "+"}?, b)\n', ref_cross([(A, 1, 1, False), (['-', '+'], 0, 1, False), (B, 1, 1, False)]))
same_set('cross(a?, b?, c?)', SETS + SC + '[t] cross(a?, b?, c?)\n', ref_cross([(A, 0, 1, False), (B, 0, 1, False), (Cc, 0, 1, False)]))
same_set('cross(a, a) = a twice', SA + '[t] cross(a, a)\n', ref_cross([(A, 2, 2, False)]))
same_set('cross(a, a?, a?) = a from 1 to 3 times', SA + '[t] cross(a, a?, a?)\n', ref_cross([(A, 1, 3, False)]))
same_set('cross(a, b, c) with sep {"", "_"}', SETS + SC + '[t] cross(a, b, c)\n  sep {"", "_"}\n', ref_cross([(A, 1, 1, False), (B, 1, 1, False), (Cc, 1, 1, False)], ['_']))
same_set('sep with texts without quotes', SETS + '[t] cross(a, b)\n  sep {"", ., _}\n', ref_cross([(A, 1, 1, False), (B, 1, 1, False)], ['.', '_']))
perm3 = ref_cross([(A, 1, 1, True), (B, 1, 1, True), (Cc, 1, 1, True)])
check('permute(a, b, c): 24 strings (checked by hand)', len(perm3) == 24, len(perm3))
same_set('permute(a, b, c)', SETS + SC + '[t] permute(a, b, c)\n', perm3)
NAME = ['luke', 'anna']; YEAR = ['1990', '2001']; SYMB = ['!']
SETS2 = '[name]\n' + body(NAME) + '\n[year]\n' + body(YEAR) + '\n[symbol]\n' + body(SYMB) + '\n'
r28 = ref_cross([(NAME, 1, 1, True), (YEAR, 1, 1, True), (SYMB, 0, 1, True)])
check('permute(name, year, symbol?): 8 without the symbol + 24 with it = 32', len(r28) == 32, len(r28))
same_set('permute(name, year, symbol?)', SETS2 + '[t] permute(name, year, symbol?)\n', r28)
f12 = ref_cross([(NAME, 1, 1, False), (YEAR, 1, 1, False), (SYMB, 1, 1, True)])
check('cross(name, year, floating(symbol)): 12 (checked by hand)', len(f12) == 12, len(f12))
same_set('cross(name, year, floating(symbol))', SETS2 + '[t] cross(name, year, floating(symbol))\n', f12)
same_set('cross with two floating', SETS2 + '[t] cross(name, floating(year), floating(symbol))\n', ref_cross([(NAME, 1, 1, False), (YEAR, 1, 1, True), (SYMB, 1, 1, True)]))
same_set('cross with an optional floating', SETS2 + '[t] cross(name, year, floating(symbol)?)\n', ref_cross([(NAME, 1, 1, False), (YEAR, 1, 1, False), (SYMB, 0, 1, True)]))
same_set('the functions after cross act on the whole string', SETS + '[t] cross(a, b) uppercase only\n', {x.upper() for x in ref_cross([(A, 1, 1, False), (B, 1, 1, False)])})
same_set('where after cross', SETS + '[t] cross(a, b) where(len >= 9)\n', {x for x in ref_cross([(A, 1, 1, False), (B, 1, 1, False)]) if len(x) >= 9})
# the ingredients do not enter on their own
same_set('an ingredient does not enter the assembly on its own', SETS + '[t] cross(a, b)\n', ref_cross([(A, 1, 1, False), (B, 1, 1, False)]))
same('as: the copy has the elements and the functions (not the roles: off stays with the original)', '[a]! a_src\n[a_src] uppercase {x, y}\n[a2] a_src\n', {'x', 'y', 'X', 'Y'})
same('as: its own elements after the copied ones', '[a]! a_src\n[a_src] {x}\n[a2] a_src union {y}\n', {'x', 'y'})
same('as a chain', '[a]! a_src\n[a_src] capitalize {x}\n[b]! b_src\n[b_src] a_src\n[c] b_src\n', {'x', 'X'})
for name, txt, frag in (('copy: a name that does not exist', '[b] zz union {x}\n', 'there is no set named "zz"'), ('two names in a row', '[a] {x}\n[c] {y}\n[b] a c\n', 'syntax error'), ('union without the second set', '[a] {x}\n[b] a union\n', 'line 2, column 7: syntax error')):
    r, out = lst(txt); check(name + ': clear error', r.returncode == 2 and frag in r.stderr, (r.returncode, r.stderr[-300:]))
for it in range(N):
    sets = [pick(random.randint(1, 3)) for _ in range(3)]
    items = []; args = []
    for i in range(random.randint(1, 3)):
        j = random.randrange(3); lo, hi = random.choice([(1, 1), (0, 1), (1, 2), (2, 2)]); fl = random.random() < 0.4
        for (l1, h1) in [(1, 1)] * lo + [(0, 1)] * (hi - lo):                 # 3.2: no name*N: a repeated component is written several times (and with ? the optional ones)
            suf = '' if (l1, h1) == (1, 1) else '?'
            arg = ('floating(s%d)' % j + suf) if fl else ('s%d' % j + suf)
            items.append((sets[j], l1, h1, fl)); args.append(arg)
    seps = random.choice([[], [], ['-'], ['-', '+']])
    head = random.choice(['cross', 'cross', 'permute'])
    if head == 'permute':
        items = [(s, lo, hi, True) for (s, lo, hi, _) in items]; args = [re.sub(r'^floating\((s\d)\)', r'\1', a) for a in args]
    used = sorted(set(int(m) for a in args for m in re.findall(r's(\d)', a)))
    txt = ''.join('[s%d]\n%s\n' % (i, body(sets[i])) for i in used)
    line = '[t] %s(%s)' % (head, ', '.join(args)) + ('\n  sep {"", %s}' % ', '.join('"%s"' % s for s in seps) if seps else '')
    ref = ref_cross(items, seps)
    if len(ref) > 60000: continue
    same_set(line, txt + line + '\n', ref)

# ------------------------------------------------------------------------------------------------ roles: tail and separator, without defaults
def lines(text, extra=()):
    r = run(['--sets', w('s.txt', text), '--list', '100000', '--quiet'] + list(extra)); return r, r.stdout.splitlines()
r, out = lines('[a] {x, y}\n\n[b] {1, 2}\n')
check('without separator nor tail: the pieces are glued with nothing (x1 = the two pieces) and there are no tails', r.returncode == 0 and 'x1' in out and 'x-1' not in out and 'x1!' not in out and 'x1.' not in out, out[:20])
r, out = lines('[a] {x, y}\n\n[b] {1, 2}\n\n[sep] {-, _}\n\n[candidate] cross(a, b)\n  sep {""}\n  sep [sep]\n')
check('a declared separator: "-" and "_" between the pieces, nothing else', r.returncode == 0 and 'x-1' in out and 'y_2' in out and 'x1' in out and 'x.1' not in out, out[:30])
r, out = lines('[a] {x}\n\n[end] {!, ?}\n\n[candidate] cross(a)\n  tail {""}\n  tail [end]\n')
check('a declared tail: attached at the end, the candidate without a tail stays', r.returncode == 0 and sorted(out) == ['x', 'x!', 'x?'], out)
r, out = lines('[a] {x}\n\n[e1] {!}\n[e2] {?}\n\n[candidate] cross(a)\n  tail {""}\n  tail [e1]\n  tail {""}\n  tail [e2]\n')
check('two tail lines add up (L11)', r.returncode == 0 and sorted(out) == ['x', 'x!', 'x?'], (out, r.stderr[-300:]))
r, out = lines('[a] {x}\n[b] {y}\n\n[s1] {-}\n[s2] {+}\n\n[candidate] cross(a, b)\n  sep {""}\n  sep [s1]\n  sep {""}\n  sep [s2]\n')
check('two sep lines add up (L11)', r.returncode == 0 and sorted(out) == ['x+y', 'x-y', 'xy'], (out, r.stderr[-300:]))
r, out = lines('[a] {x}\n\n[end]? {!}\n\n[candidate] cross(a)\n  tail {""}\n  tail [end]\n')
check('tail ?: error', r.returncode == 2, r.stderr[-300:])

# ------------------------------------------------------------------------------------------------ the lines of the candidate, chained renders, removed options
import collections, csv
def ref_assembly(A, B, seps, both=False):
    """two sets in the backbone (optional), separators seps (the empty separator is implicit), no tail: the candidates as --list prints them (multiset)"""
    out = collections.Counter(); S = [''] + list(seps)
    orders = [(0, 1), (1, 0)] if both else [(0, 1)]
    for xa in [None] + A:
        for xb in [None] + B:
            ps = [x for x in (xa, xb) if x is not None]
            if not ps: continue
            for o in (orders if len(ps) > 1 else [(0,)]):
                for sp in (S if len(ps) > 1 else ['']):
                    out[sp.join(ps[i] for i in o)] += 1
    return out
def same_multi(name, text, want):
    r, out = lst(text); got = collections.Counter(out)
    check(name, r.returncode == 0 and got == want, (r.returncode, r.stderr[-300:], 'extra', list((got - want).items())[:8], 'missing', list((want - got).items())[:8]))
A2 = ['ab', 'Èx', 'q']; B2 = ['Xy', '1']
for it in range(max(4, N // 4)):
    seps = random.choice([[], ['-'], ['-', '+']]); both = random.random() < 0.5
    txt = '[a]\n' + body(A2) + '[b]\n' + body(B2) + ('[s]\n' + body(seps) if seps else '') + '[candidate] cross(a?, b?)\n' + ('  sep {""}\n  sep [s]\n' if seps else '')
    txt += '  directions both\n' if both else ''
    same_multi('the candidate: sep %s, directions %s' % (seps, 'both' if both else 'forward'), txt, ref_assembly(A2, B2, seps, both))
# 'all' = no limit in every count (not in insert), max = all in [@length], minus/intersect with a list
import itertools as _it
same('remove(all): every subset of the characters (the empty one never enters)', '[w] remove(all) {abc}\n', {''.join(c) for r in range(1, 4) for c in _it.combinations('abc', r)})
same('remove(2, all) only: at least two characters removed', '[w] remove(2, all) only {abc}\n', {'a', 'b', 'c'})
same('swap(all): every order', '[w] swap(all) {abc}\n', {''.join(p) for p in _it.permutations('abc')})
same('change(all, {x}): every character x or not', '[w] change(all, {x}) {ab}\n', {'ab', 'xb', 'ax', 'xx'})
r = run(['--sets', w('s.txt', '[w] insert(all, {x}) {ab}\n'), '--count']); check("insert(all) = error (no end)", r.returncode == 2 and "'insert': 'all' is not accepted" in r.stderr, r.stderr[-200:])
same('[@length] max = all', '[w] {ab, abcdef}\n[candidate] cross(w)\n  where len >= 3\n', {'abcdef'})
same('minus({..}) and intersect({..})', '[w] where(not in {b, "c d"}) {a, b, c d}\n[v] where(in {k}) {k, z}\n[candidate] cross(w?, v?)\n  directions both\n', {'a', 'k', 'ak', 'ka'})
for name, txt, frag in (('the candidate: an unknown word', '[a] {x}\n[candidate] cross(a)\n  direction forward\n', 'line 2, column 22: syntax error'),
                        ('the candidate: a wrong value', '[a] {x}\n[candidate] cross(a)\n  directions yes\n', 'line 3, column 14: syntax error'),
                        ('the candidate: the old form key = value (L40)', '[a] {x}\n[candidate] cross(a)\n  directions = both\n', 'line 3, column 14: syntax error'),
                        ('the candidate: directions written twice', '[a] {x}\n[candidate] cross(a)\n  directions both\n  directions both\n', "'directions' is already written at line 3"),
                        ('the candidate: spaces is not a word of it', '[a] {x}\n[candidate] cross(a)\n  spaces = true\n', 'line 2, column 22: syntax error')):
    r, out = lst(txt); check(name + ': clear error', r.returncode == 2 and frag in r.stderr, (r.returncode, r.stderr[-300:]))
# 'grezza' and 'sha-dei-pezzi' are old Italian render names: they must stay rejected (the Italian is the data of this test)
for name, txt, frag in (('renders: a name of the 2.x', 'grezza\n', 'line 3, column 1: syntax error'), ('renders: sha-dei-pezzi', 'sha-dei-pezzi\n', 'line 3, column 1: syntax error'),
                        ('renders: a word that does not exist', 'sha256 upper\n', 'line 3, column 8: syntax error'), ('renders: a repeated line', 'raw\nRAW\n', "the render 'raw' is written twice")):
    r = run(['--sets', w('s.txt', '[a] {x}\n[@renders]\n' + txt), '--count'])
    check(name + ': clear error', r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
# ------------------------------------------------------------------------------------------------ defects found by the review
# 'off' applies also to tail and separator: the set that is off does not contribute
same('tail off: the tail that is off is not tried', '[a] ? {x}\n\n[b] ? {y}\n\n[t]! {!}\n\n[s]! {-}\n', ['x', 'y', 'xy'])
same('a tail that is off and one that is on are not "two tails"', '[a] {x}\n\n[t1]! {!}\n\n[t2] {?}\n\n[candidate] cross(a)\n  tail {""}\n  tail [t2]\n', ['x', 'x?'])
# the new functions in the header of a deck (before they were silently ignored)
r = run(['--sets', w('d.txt', '[d] {a, b} uppercase\n[c] pick 1 from d\n'), '--list', '100', '--quiet'])
check('a pool with uppercase in the header: the uppercase spellings are there', r.returncode == 0 and sorted(r.stdout.split()) == ['A', 'B', 'a', 'b'], (r.returncode, r.stdout[:200], r.stderr[-200:]))
# change(K, NAME) in a [@rules] clause
same('change(K, NAME) in on COND:', '[a] (a_src where(not (like "a%"))) union (a_src where((like "a%")) change(1, sym))\n[a_src] {ab, cd}\n\n[sym] {x, y}\n', ['ab', 'ax', 'ay', 'xb', 'yb', 'cd'])
r = run(['--sets', w('s.txt', '[a] (a_src where(not (like "a%"))) union (a_src where((like "a%")) change(1, sym))\n[a_src] {ab}\n\n[sym] {x}\n'), '--count'])
check('... and NAME stays an ingredient', r.returncode == 0 and re.search(r'^\s*sym\s+1\s+ingredient of a$', r.stderr, re.M), r.stderr[-300:])
# 3.1: zero is not valid (write all), uppercase/lowercase/swapcase/capitalize, bytes/len, in {..}, [@length] min:/max:
for name, txt, frag in (('swapcase(0)', '[a] swapcase(0) {ab}\n', "'swapcase': the maximum number of changes must be at least 1"), ('leet(0)', '[a] leet(0) {ab}\n', "'leet': the maximum number of changes must be at least 1"), ('replace(0, ..)', '[a] replace(0, {"a"=>"b"}) {ab}\n', "'replace': the maximum number of changes must be at least 1"),
                        ('case()', '[a] case() {ab}\n', 'line 1, column 5: syntax error'), ('upper', '[a] upper {ab}\n', 'line 1, column 11: syntax error'), ('lower', '[a] lower {ab}\n', 'line 1, column 11: syntax error'),
                        ('min(3)', '[a] min(3) {ab}\n', 'syntax error'), ('in [..]', '[a] where(in ["ab"]) {ab}\n', 'line 1, column 15: syntax error\n')):
    r = run(['--sets', w('s.txt', txt), '--count']); check('3.1, %s: error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
same('swapcase', '[a] swapcase {aBc, Èx}\n', ['aBc', 'AbC', 'Èx', 'èX'])
same('swapcase only', '[a] swapcase only {aBc}\n', ['AbC'])
same('capitalize', '[a] capitalize {hello}\n', ['hello', 'Hello'])
same('swapcase(all)', '[a] swapcase(all) {ab}\n', ['ab', 'Ab', 'aB', 'AB'])
same('len counts the characters, bytes the bytes', '[a] where(len = 2) {èa, abc, ab}\n', ['èa', 'ab'])
same('bytes counts the bytes', '[a] where(bytes = 3) {èa, abc, ab}\n', ['èa', 'abc'])
same('name in {..} with commas', '[a] where(in {ab, c}) {ab, c, xy}\n', ['ab', 'c'])
same('name not in {..}', '[a] where(not in {"ab", "c"}) {ab, c, xy}\n', ['xy'])
same('[@length] min: e max:', '[a] {ab, abc, abcd}\n[candidate] cross(a)\n  where len >= 3 and len <= 3\n', ['abc']) if False else None
r, out = lst('[a] {ab, abc, abcd}\n\n[candidate] cross(a)\n  where len >= 3 and len <= 3\n'); check('[@length] min: 3 max: 3', r.returncode == 0 and sorted(out) == ['abc'], (r.returncode, r.stderr[-200:], out))
r, out = lst('[a] {ab, abc, abcd}\n\n[candidate] cross(a)\n  where len >= 3\n'); check('[@length] max: infinity', r.returncode == 0 and sorted(out) == ['abc', 'abcd'], (r.returncode, r.stderr[-200:], out))
# 3.1: insert, repeat, mirror, double (independent Python references)
def ref_insert(s, K, chars):
    cur = {s}; res = {s}
    for _ in range(K):
        cur = {x[:i] + c + x[i:] for x in cur for i in range(len(x) + 1) for c in chars}; res |= cur
    return res
for it in range(max(6, N // 3)):
    els = pick()[:3]; K = random.choice([1, 2]); chars = random.sample(['!', '1', 'è', '_', 'x'], random.randint(1, 3))
    want = set()
    for e in els: want |= ref_insert(e, K, chars) if len(e) <= 5 else {e}
    els = [e for e in els if len(e) <= 5]; want = set()
    for e in els: want |= ref_insert(e, K, chars)
    if els: same('insert(%d, %s) on %s' % (K, chars, els), '[s] insert(%d, {%s})\n' % (K, ', '.join('"%s"' % c for c in chars)) + body(els), want)
same('insert(K, NAME) = insert(K, {..})', '[s] insert(2, sym) {ab}\n\n[sym] {!, 1}\n', sorted(ref_insert('ab', 2, ['!', '1'])))
same('insert only = the same set (the original is "zero insertions")', '[s] insert(1, {"!"}) only {ab}\n', sorted(ref_insert('ab', 1, ['!'])))
same('insert in a clause on COND:', '[s] (s_src where(not (like "a%"))) union (s_src where((like "a%")) insert(1, {"!"}))\n[s_src] {ab, cd}\n', sorted(ref_insert('ab', 1, ['!']) | {'cd'}))
for name, hdr, want in (('mirror', 'mirror', lambda e: {e, e + e[::-1]}), ('double', 'double', lambda e: {e, ''.join(c * 2 for c in e)}), ('repeat(3)', 'repeat(3)', lambda e: {e, e * 3}),
                       ('repeat(2, 4)', 'repeat(2, 4)', lambda e: {e, e * 2, e * 3, e * 4}), ('swapcase', 'swapcase', lambda e: {e, e.swapcase()}), ('mirror only', 'mirror only', lambda e: {e + e[::-1]}),
                       ('repeat(2) only', 'repeat(2) only', lambda e: {e * 2}), ('double only', 'double only', lambda e: {''.join(c * 2 for c in e)})):
    els = ['ab', 'Xy1', 'è', 'a_b']
    same(name, '[s] %s\n' % hdr + body(els), set().union(*[want(e) for e in els]))
same('mirror after case (the order matters)', '[s] lowercase uppercase mirror {ab}\n', {'ab', 'AB', 'abba', 'ABBA'})
for name, txt, frag in (('insert(0, ..)', '[a] insert(0, {"x"}) {ab}\n', 'the maximum number of changes must be at least 1'), ('insert with an element of several characters', '[a] insert(1, {"xy"}) {ab}\n', 'each element of the list must be ONE character'),
                        ('insert beyond 8', '[a] insert(9, {"x"}) {ab}\n', 'at most 8 characters can be inserted'), ('repeat(1)', '[a] repeat(1) {ab}\n', 'must be from 2 to 100'), ('repeat(101)', '[a] repeat(101) {ab}\n', 'must be from 2 to 100'),
                        ('insert(1, NONEXISTENT)', '[a] insert(1, zz) {ab}\n', "insert(1, zz) in 'a': 'zz' is not the name of a set"), ('insert(1, NAME) with long elements', '[a] insert(1, s) {ab}\n[s] {xy}\n', "every element of 's' must be ONE character")):
    r = run(['--sets', w('s.txt', txt), '--count']); check('3.1, %s: clear error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
# 3.1: range / dates / different / minus / intersect
import datetime
same('range 1950..1954', '[a] range(1950, 1954)\n', [str(v) for v in range(1950, 1955)])
same('range with the zeros and a step', '[a] range(01, 31, 7)\n', ['%02d' % v for v in range(1, 32, 7)])
same('a range of characters', '[a] range(a, e)\n', list('abcde'))
same('a range of non-ASCII characters', '[a] range(à, ä)\n', [chr(c) for c in range(0xe0, 0xe5)])
same('range with a function after it', '[a] range(008, 10) reverse\n', ['008', '009', '010', '800', '900'])
same('range of negative numbers (RL22)', '[a] range(-2, 1)\n', ['-2', '-1', '0', '1'])
same('range in a list of a condition, also negative', '[l] {a, bb, ccc}\n[p] l where len in {range(-1, 1)}\n', ['a'])
same('range from a digit to a letter: the characters by code, as among the pieces', '[a] {range(8, A)}\n', list('89:;<=>?@A'))
same('range(0, a) among the pieces', '[t] {ab, 5x}\n[s] t classes(A = in range(0, a)) extract(count(in A) = 1) only\n', ['a', '5'])
same('range plus elements written under it', '[a] {range(1, 3), x}\n', ['1', '2', '3', 'x'])
same('range copied from as', '[a]! a_src\n[a_src] range(1, 3)\n[b] a_src\n', ['1', '2', '3'])
for place, txt in (('a header', '[a] range(%s)\n'), ('a list', '[a] {range(%s)}\n'), ('the size of a pick', '[w] {a, b}\n[p] pick range(%s) from w\n'),
                   ('a list after in', '[w] where(len in {range(%s)}) {ab}\n'), ('the pieces', '[a] classes(A = in range(%s)) extract(count(in A) = 1) {ab}\n')):
    for args, msg in (('3, 2', "'range': the end is before the start"), ('c, a', "'range': the end is before the start"), ('3', "'range': wrong number of arguments"),
                      ('1, 99999999', "'range': 1e+08 elements are too many (at most")):       # I5: one message, with the line and the place, wherever range is written
        r = run(['--sets', w('s.txt', txt % args), '--count'])
        check('range(%s) in %s: one message' % (args, place), r.returncode == 2 and msg in r.stderr and "': 'range'" not in r.stderr and '^' in r.stderr, r.stderr[-300:])
d0, d1 = datetime.date(2023, 12, 29), datetime.date(2024, 3, 2)
days = [d0 + datetime.timedelta(k) for k in range((d1 - d0).days + 1)]
same('dates DDMMYYYY', '[a] dates(2023-12-29, 2024-03-02, DDMMYYYY)\n', [d.strftime('%d%m%Y') for d in days])
same('dates with two formats (D and M without the zero, YY)', '[a] dates(2024-02-27, 2024-03-02, {D.M.YY, YYYY-MM-DD})\n',
     ['%d.%d.%02d' % (d.day, d.month, d.year % 100) for d in days if datetime.date(2024, 2, 27) <= d <= datetime.date(2024, 3, 2)] + [d.isoformat() for d in days if datetime.date(2024, 2, 27) <= d <= datetime.date(2024, 3, 2)])
same('dates with a step of 30 days', '[a] dates(2024-01-01, 2024-04-30, MMDD, 30)\n', [(datetime.date(2024, 1, 1) + datetime.timedelta(k)).strftime('%m%d') for k in range(0, 121, 30)])
same('dates leap year', '[a] dates(2024-02-28, 2024-03-01, "DD/MM")\n', ['28/02', '29/02', '01/03'])
for name, txt, frag in (('range reversed', '[a] range(5, 1)\n', 'the end is before the start'), ('range reversed, characters', '[a] range(c, a)\n', 'the end is before the start'),
                        ('range of a text', '[a] range(ab, 1)\n', "'range': the bounds are two integers or two characters"), ('range reversed among the pieces', '[a] classes(A = in range(c, a)) extract(count(in A) = 1) {ab}\n', 'the end is before the start'), ('range with a single end', '[a] range(12)\n', "line 1, column 5: 'range': wrong number of arguments"),
                        ('pad on characters', '[a] range(a, c, pad = 2)\n', 'line 1, column 17: syntax error'), ('a huge range', '[a] range(0, 999999999)\n', 'are too many (at most 5e+07 here)'), ('dates without a format', '[a] dates(2024-01-01, 2024-01-02)\n', "'dates': wrong number of arguments"),
                        ('dates with a date that does not exist', '[a] dates(2023-02-29, 2023-03-02, DD)\n', "line 1, column 5: 'dates': a bound is not a date YYYY-MM-DD that exists"), ('dates backwards', '[a] dates(2024-02-02, 2024-02-01, DD)\n', 'the end date is before the start date'),
                        ('dates with a format of Y only', '[a] dates(2024-01-01, 2024-01-02, Y)\n', 'YYYY'), ('range in a clause', '[a] (a_src where(not (len > 0))) union (a_src where((len > 0)) range(1, 3))\n[a_src] {x}', 'range'),
                        ('range with cross', '[a] {x}\n[b] cross(a, a) range(1, 3)\n', 'range')):
    r = run(['--sets', w('s.txt', txt), '--count']); check('3.1, %s: clear error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
P3 = ['pink', 'moon', 'sun']
same('cross without different: the same word twice too', '[p] {pink, moon, sun}\n\n[f] cross(p, {" "}, p)\n', [a + ' ' + b for a in P3 for b in P3])
# H3: without repeating is a pick (a cross repeats its sets); 'without replacement' is a word after the source, like any other
same('two different words: a pick', '[p] {pink, moon, sun}\n\n[f] pick 2 from p\n  sep {" "}\n', [a + ' ' + b for a in P3 for b in P3 if a != b])
same('three different words: a pick', '[p] {pink, moon, sun}\n\n[f] pick 3 from p\n', [a + b + c2 for a in P3 for b in P3 for c2 in P3 if len({a, b, c2}) == 3])
for name, txt, frag in (('H3: cross ... without replacement', '[p] {x, y}\n[f] cross(p, p) without replacement\n', 'line 2, column 17: syntax error'),
                        ('H3: permute ... without replacement', '[p] {x, y}\n[f] permute(p, p) without replacement\n', 'line 2, column 19: syntax error'),
                        ('H3: without replacement alone', '[a] {x}\n[b] without replacement\n', 'line 2, column 13: syntax error')):
    r = run(['--sets', w('s.txt', txt), '--count']); check('3.1, %s: clear error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
BAN = w('ban.txt', 'moon\nsea\n\nSUN\n')
same('minus(NAME)', '[w]! w_src\n[w_src] {pink, moon, sun, sea}\n\n[x] w_src where(not in bad)\n\n[bad] {moon, sea}\n', ['pink', 'sun'])
same('minus(file "..")', '[w_minus1] file("%s")\n[w] where(not in w_minus1) {pink, moon, sun, sea}\n' % BAN.replace('\\', '/'), ['pink', 'sun'])
same('intersect(file "..")', '[w_intersect1] file("%s")\n[w] where(in w_intersect1) {pink, moon, sun, sea}\n' % BAN.replace('\\', '/'), ['moon', 'sea'])
same('intersect(NAME) after uppercase: exact comparison of the uppercase', '[w] uppercase where(in bad) {pink, moon}\n\n[bad] {MOON, xyz}\n', ['MOON'])
same('minus after lowercase uppercase: it removes the variants too', '[w] lowercase uppercase where(not in bad) {pink, moon}\n\n[bad] {MOON}\n', ['pink', 'PINK', 'moon'])
for name, txt, frag in (('minus of a set that does not exist', '[w] where(not in zz) {pink}\n', "unknown name 'zz'"), ('minus of itself', '[w] where(not in w) {pink}\n', "'w' contains itself"),
                        ('minus of a file that does not exist', '[w_minus1] file("nonexistent.txt")\n[w] where(not in w_minus1) {pink}\n', 'text file not found'),
                        ('in of a text set', '[t] text(%s, max = 2)\n[w] where(not in t) {pink}\n' % BAN.replace('\\', '/'), "'t' reads from a text: a condition cannot name it")):
    r = run(['--sets', w('s.txt', txt), '--count']); check('3.1, %s: clear error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
# only: where it cannot be written
for name, hdr, frag in (('min(1) unknown', 'uppercase min(1)', 'syntax error'), ('max(5) unknown', 'uppercase max(5)', 'syntax error'), ('only only in a row', 'uppercase only only', "'only' is written once, right after the function"),
                        ('only after where', 'where(len > 0) only', 'where')):
    r = run(['--sets', w('s.txt', '[base] uppercase {x}\n\n[b] ' + hdr + '\ny\n'), '--count'])
    check(name + ': clear error', r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
same('only after a function, with the copy too', '[base]! base_src\n[base_src] uppercase {x}\n\n[b] base_src union {y} lowercase only\n', ['x', 'y'])
# 'as': copies one inside another without limit
chain = '[c0] uppercase {x}\n\n' + ''.join('[c%d] c%d\n\n' % (i, i - 1) for i in range(1, 60)) + '[z] c59\n\n'
r = run(['--sets', w('s.txt', chain), '--count'])
check("chained copies (60): no limit", r.returncode == 0, r.stderr[-300:])
for name, txt, frag in (("copy + cross", '[a] {x}\n\n[b] a cross(a)\n', 'syntax error'), ("copy + file", '[a] {x}\n\n[b] a file(' + w('f.txt', 'q\n') + ')\n', 'syntax error')):
    r = run(['--sets', w('s.txt', txt), '--count'])
    check(name + ': a clear error (the copied elements are not lost in silence)', r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
same('cross(a, floating (b)) with the space', '[a] {x}\n\n[b] {y}\n\n[c] cross(a, floating (b))\n', ['xy', 'yx'])


# ------------------------------------------------------------------------------------------------ second independent review
same('change(K, NAME) on an ingredient used twice: the functions apply once only', '[e] {0, 1}\n\n[d] change(1, e) {ab, cd}\n\n[w] cross(d, d)\n',
     [x + y for x in ['ab', 'cd', 'a0', 'a1', '0b', '1b', 'c0', 'c1', '0d', '1d'] for y in ['ab', 'cd', 'a0', 'a1', '0b', '1b', 'c0', 'c1', '0d', '1d']])
big = '[big] {' + ', '.join('w%03d' % i for i in range(120)) + '}\n\n'
t_ch = '[e] {0, 1}\n\n[d] change(1, e) {ab, cd}\n\n' + big + '[w] cross(big, d)\n[candidate] cross(w)\n'
r1, o1 = lst(t_ch); r2, o2 = lst(t_ch, ['--ram-budget', '0.003']); r3 = run(['--sets', w('s.txt', t_ch), '--count', '--ram-budget', '0.003'])
check('a composite on the fly with change(K, NAME) on the last component: the same candidates as the composite in RAM', r1.returncode == 0 and r2.returncode == 0 and 'generated on the fly' in r3.stderr and set(o1) == set(o2) and len(o1) == 1200, (r3.returncode, r3.stderr[:300], len(set(o1)), len(set(o2)), sorted(set(o1) ^ set(o2))[:5]))
for name, kw in (('tail', 'tail'), ('separator', 'sep')):
    r = run(['--sets', w('s.txt', '[a] {x}\n\n[t] swapcase(all) {abcdefghijklmnopqrst}\n[candidate] cross(a)\n  %s [t]\n' % kw), '--count', '--ram-budget', '1'])
    check('a %s set beyond the memory budget: a clear error, it is not generated on the fly' % name, r.returncode == 2 and 'cannot be generated on the fly' in r.stderr and 'FATAL ERROR' not in r.stderr, (r.returncode, r.stderr[-300:]))
sp2 = '[a] {x, ab}\n\n[b] {y}\n\n[@renders]\nraw\ninterleave(1, " ")\n\n[candidate] cross(a, b)\n  sep {"", "-"}\n'
r = run(['--sets', w('s.txt', sp2), '--count', '--quiet']); mc = re.search(r'candidates: (?:about |fewer than )?(\d+)', r.stdout); rl, ol = lst(sp2)
check('--count with the spaced render and two separators: equal to the list', mc and int(mc.group(1)) == len(ol), (mc and mc.group(1), len(ol)))


# ------------------------------------------------------------------------------------------------ final audit on the specification
r = run(['--sets', w('s.txt', '[a] max(0) {x}\n'), '--count']); check('max(0): unknown function', r.returncode == 2 and 'syntax error' in r.stderr, r.stderr[-200:])
r = run(['--sets', w('s.txt', '[a] {x}\n[candidate] cross(a)\n  where len <= 0\n'), '--count']); check('the candidate: len <= 0 gives no candidate, as under a cross', r.returncode == 0 and 'candidates: 0' in r.stdout, r.stdout[-200:] + r.stderr[-200:])
r = run(['--sets', w('s.txt', '[a] {x}\n[candidate] cross(a)\n  where len >= 5 and len <= 3\n'), '--count']); check('the candidate: min greater than max gives no candidate, as under a cross', r.returncode == 0 and 'candidates: 0' in r.stdout, r.stdout[-200:] + r.stderr[-200:])
r = run(['--sets', w('s.txt', '[a] {x}\n[candidate] cross(a?)\n  where len <= 0 or len > 3 and len < 2\n'), '--count']); check('the candidate: len <= 0 keeps the empty candidate', r.returncode == 0 and 'candidates: 1' in r.stdout, r.stdout[-200:] + r.stderr[-200:])
r = run(['--sets', w('s.txt', '[a] leet {abc}\n\n[s] {-}\n\n[b] {x}\n\n[c] cross(a, b)\n\n[candidate] cross(c?)\n  sep {""}\n  sep [s]\n'), '--count', '--explain'])
check('--explain on the sets: memory plan, ingredients, directions', r.returncode == 0 and 'memory budget' in r.stderr and 'variants after the functions' in r.stderr and re.search(r'^\s*a\s+2\s+ingredient of c$', r.stderr, re.M) and re.search(r'^\s*s\s+1\s+off$', r.stderr, re.M) and 'directions: 1' in r.stderr, r.stderr[-500:])


# ------------------------------------------------------------------------------------------------ final audit (reviewers' reports)
for name, txt, frag in (("the operator 'e' in the condition", '[a] where(len > 1 e len < 3) {ab}\n', 'syntax error'),
                        ("'where variant' without s", '[a] a_src where((variant len > 1))\n[a_src] {ab}', 'line 1, column 26: syntax error'),
                        ("'where variants' in the header", '[a] {ab} where variants(len > 1)\n', "unknown name 'variants'"),
                        ('the candidate: a line without where', '[a] {ab}\n[candidate] cross(a)\n  1 2\n', 'line 2, column 22: syntax error'),
                        ("'off' on an ingredient", '[x]! {1}\n[c] cross(x, {"a"})\n', "'x' is switched off (!) but 'c' uses it as an ingredient")):
    r = run(['--sets', w('s.txt', txt), '--count']); check(name + ': clear error', r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
r = run(['--sets', w('s.txt', '[a] {x}\n[@renders]\n#raw\n'), '--count']); check('renders: a file with no render on = an error', r.returncode == 2 and 'enables no render' in r.stderr, r.stderr[-200:])
r = run(['--sets', w('d.txt', '[d] {a, b}\n[c] pick 1 from d\n[t] {!}\n\n[candidate] cross(c)\n  tail {""}\n  tail [t]\n'), '--list', '100', '--quiet'])
check('pick --list: every tail', r.stdout.split() == ['a', 'a!', 'b', 'b!'], r.stdout[:200])
# 'vero' and 'vicine' are old Italian words of the picks language: they must stay rejected
for name, txt, frag in (("'vero'", '[d] {a, b}\n[c] pick 1 from d\n  where vero\n', "unknown name 'vero'"),
                        ("count_pairs(vicine", '[d] {a, b}\n[c] pick 2 from d\n  where count_pairs(vicine, a, b: true) = 0\n', 'line 3, column 33: syntax error')):
    r = run(['--sets', w('d.txt', txt), '--count']); check('pick, %s: error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])

# ------------------------------------------------------------------------------------------------ final audit (fuzz and inefficiencies)
r = run(['--sets', w('s.txt', '[a] ? {x}\n[b] {y}\n[t] ? cross(a) cross(b)\n'), '--count']); check("two cross: a set has one source (G2-b)", r.returncode == 2 and 'syntax error' in r.stderr, r.stderr[-200:])
for name, txt, frag in (
                        ("the candidate: where without a condition", '[a] {x}\n[candidate] cross(a)\n  where\n', 'line 3, column 8: syntax error'),
                        ('remove(0)', '[a] remove(0) {x}\n', 'the maximum number of changes must be at least 1'),
                        ('swap(0)', '[a] swap(0) {x}\n', 'the maximum number of changes must be at least 1'),
                        ('change(0, ..)', '[a] change(0, {"1"}) {x}\n', 'the maximum number of changes must be at least 1'),
                        ('number beyond long', '[a] remove(99999999999999999999) {x}\n', "'remove': the number 99999999999999999999 is too large"),
                        ('the candidate: beyond int', '[a] {x}\n[candidate] cross(a)\n  where len <= 99999999999\n', 'length too large'),
                        ('permute with too many orders: an error at once', '[a] {x}\n[p] permute(a, a, a, a, a, a, a, a, a, a, a, a)\n', 'too many different shapes'),
                        ('[@rules] no longer exists: line', '[@rules zz]\nwhere len > 1\n\n[a] {x}\n', 'line 1, column 2: syntax error'),
                        ("'?' on an ingredient: line", '[a] ? {x}\n\n[b] cross(a, a)\n', "line 1: 'a' is an ingredient")):
    r = run(['--sets', w('s.txt', txt), '--count']); check('fuzz, %s: clear error' % name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
open(os.path.join(WORK, 's.txt'), 'wb').write(b'[a] change(1, {"\xff"})\nx\n'); r = run(['--sets', os.path.join(WORK, 's.txt'), '--count']); check('fuzz, bytes that are not UTF-8 in braces: an error', r.returncode == 2 and 'UTF-8' in r.stderr, r.stderr[-200:])
same('name with spaces around: [a ] = [a]', '[a ] {x}\n\n[b] cross( a , a)\n', ['xx'])
r = run(['--sets', w('s.txt', '[a ] {x}\n\n[A] {y}\n\n[b] cross(a, A)\n'), '--count']); check('names do not distinguish case: [a] and [A] are one set, defined twice', r.returncode == 2 and "the set 'A' is already defined at line 1" in r.stderr, r.stderr[-200:])
same('a name in another case is the same set: cross(a, A)', '[a ] {x}\n\n[b] cross(a, A)\n', ['xx'])
import time as _tm
asch = '[s0] {' + ', '.join('w%d' % i for i in range(30)) + '}' + ''.join('\n\n[s%d] s%d' % (i, i - 1) for i in range(1, 1500)) + '\n'
t0 = _tm.time(); r = run(['--sets', w('s.txt', asch), '--count']); dt = _tm.time() - t0
check("a chain of 1500 copies: solved in linear time (< 5 s)", r.returncode == 0 and 'candidates: 30' in r.stdout and dt < 5, (r.returncode, dt, r.stdout[-100:]))
same('replace with a long table (precomputed lengths)', '[a] replace({' + ', '.join('"%s"=>"%d"' % (chr(97 + i), i) for i in range(26)) + '}) only {abz}\n', ['0125'])

# ------------------------------------------------------------------------------------------------ 3.2: rotate, named alt, file/draw wherever one wants, no name*N
def ref_rot(s, k):                                                   # k > 0 to the left, k < 0 to the right; k = None: all the rotations
    n = len(s)
    if n < 2: return []
    ks = range(1, n) if k is None else [k % n]
    return [s[r:] + s[:r] for r in ks if r]
for w_, k_ in (('hello', 1), ('hello', -1), ('hello', 2), ('hello', 5), ('abcde', -3), ('a', 1), ('èaiu', 1), ('日本語です', -2)):
    same('rotate(%d) of %s' % (k_, w_), '[a] rotate(%d) {%s}\n' % (k_, w_), [w_] + ref_rot(w_, k_))
same('rotate(all)', '[a] rotate(all) {abcd}\n', ['abcd'] + ref_rot('abcd', None))
same('rotate only', '[a] rotate(1) only {abc}\n', ref_rot('abc', 1))
same('rotate and uppercase in the written order', '[a] rotate(1) uppercase {ab}\n', ['ab', 'ba', 'AB', 'BA'])
for name, txt, frag in (('rotate(0)', '[a] rotate(0) {x}\n', 'expected a nonzero integer'), ('rotate without arguments', '[a] rotate {x}\n', "line 1, column 5: 'rotate' takes its arguments in parentheses"), ('rotate(x)', '[a] rotate(x) {x}\n', "unknown name 'x'")):
    r = run(['--sets', w('s.txt', txt), '--count']); check('clear error: ' + name, r.returncode == 2 and frag in r.stderr, r.stderr[-200:])
same('alt with a name', '[choice] ? a union b\n[a] {x}\n\n[b] {y}\n\n[c] ? {z}\n', ['x', 'y', 'z', 'xz', 'yz'])
r = run(['--sets', w('s.txt', '[Choice] ? a\n[a] {x}\n\n[cHOICE] ? b\n[b] {y}\n'), '--count']); check('alt: the names of the groups do not distinguish case (one name, defined twice)', r.returncode == 2 and "the set 'cHOICE' is already defined at line 1" in r.stderr, r.stderr[-200:])
same('alt: a name in quotes, with spaces', '[alt_two words] a union b\n[a] {x}\n\n[b] {y}\n', ['x', 'y'])
same('alt: two groups with different names', '[g1] ? a union b\n[a] {x}\n\n[b] {y}\n\n[g2] ? c union d\n[c] {z}\n\n[d] {w}\n', ['x', 'y', 'z', 'w', 'xz', 'xw', 'yz', 'yw'])
same('alt: a number works as a name', '[alt_1] a union b\n[a] {x}\n\n[b] {y}\n', ['x', 'y'])
r = run(['--sets', w('s.txt', '[a] alt {x}\n'), '--count']); check("alt without a name: an error", r.returncode == 2 and 'line 1, column 9: syntax error' in r.stderr, r.stderr[-200:])
LP = os.path.join(WORK, 'list words.txt'); open(LP, 'w').write('one\ntwo\n')
same('file before the functions', '[p] file("%s") uppercase\n' % LP, ['one', 'ONE', 'two', 'TWO'])
same('file after the functions', '[p] uppercase file("%s")\n' % LP, ['one', 'ONE', 'two', 'TWO'])
same('file, functions after it: remove(1)', '[p] file("%s") remove(1)\n' % LP, ['one', 'on', 'oe', 'ne', 'two', 'tw', 'to', 'wo'])
same('file: a path with spaces can also be written without quotes (the parentheses close it)', '[p] file(%s)\n' % LP, ['one', 'two'])
r = run(['--sets', w('s.txt', '[p] file("%s") file("%s")\n' % (LP, LP)), '--count']); check('two sources: error', r.returncode == 2 and 'syntax error' in r.stderr, r.stderr[-200:])
for name, txt in (('cross(a*2)', '[a] {x}\n[t] cross(a*2)\n'), ('permute(a*1..3)', '[a] {x}\n[t] permute(a*1..3)\n')):
    r = run(['--sets', w('s.txt', txt), '--count']); check('name*N is not syntax: ' + name, r.returncode == 2 and 'syntax error' in r.stderr, r.stderr[-200:])
A2 = [x + y for x in 'ab' for y in 'ab']
same('cross(a, a?, a?) = from 1 to 3 times (equal components and neighbours merged)', '[ab] {a, b}\n\n[x] cross(ab, ab?, ab?)\n', ['a', 'b'] + A2 + [x + y + z for x in 'ab' for y in 'ab' for z in 'ab'])
same('cross(a?, a?) without the empty one', '[ab] {a, b}\n\n[x] cross(ab?, ab?)\n', ['a', 'b'] + A2)
same('cross({"-"}, {"-"}, c) repeated fixed text', '[c] {1}\n\n[x] cross({"-"}, {"-"}, c)\n', ['--1'])


# limits and estimates of the composites (read from the messages): too many shapes; beyond 2e9 concatenations never in memory, even with a huge budget; the estimate counts the separators
txt = ''.join('[s%d] {x%d}\n' % (i, i) for i in range(21)) + '[t] cross(' + ', '.join('s%d?' % i for i in range(21)) + ')\n'
r = run(['--sets', w('s.txt', txt + '[top] cross(t)\n'), '--count']); check('cross with 21 different optional components: too many shapes', r.returncode == 2 and 'too many different shapes' in r.stderr, r.stderr[-200:])
r = run(['--sets', w('s.txt', txt), '--count']); check('the same cross as the candidate: its components are the pieces, no shapes (L44)', r.returncode == 0 and re.search(r'^candidates: 2097152$', r.stdout, re.M), (r.stdout[-200:], r.stderr[-200:]))
txt = ''.join('[%s] {' % n + ', '.join('%s%d' % (n, i) for i in range(1001)) + '}\n' for n in 'abc') + '[t] cross(a, b, c, {x}?)\n[top] cross(t)\n'
# process memory limited to 4 GB: a wrong program that tried to build it fails immediately instead of filling the RAM; only on Linux (Windows has no limit
# of the address space and macOS refuses one) and without a sanitizer, whose shadow memory alone takes terabytes of it
lim = None
if sys.platform == 'linux' and not any(m in open(TOOL, 'rb').read() for m in (b'__asan_init', b'__tsan_init')):
    import resource
    lim = lambda: resource.setrlimit(resource.RLIMIT_AS, (4 << 30, 4 << 30))
r = subprocess.run([TOOL, '--sets', w('s.txt', txt), '--count', '--ram-budget', '100000g'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120, preexec_fn=lim)
check('cross beyond 2e9 concatenations: on the fly even with a huge --ram-budget' + ('' if lim else ' (without the limit of 4 GB of address space)'), r.returncode == 0 and 'generated on the fly' in r.stderr, r.stderr[-200:])
txt = ''.join('[%s] {' % n + ', '.join('%s%d' % (n, i) for i in range(10)) + '}\n' for n in 'ab') + '[t] cross(a, b)\n  sep {"", -, _}\n[top] cross(t)\n'
r = run(['--sets', w('s.txt', txt), '--count', '--ram-budget', '0.000001']); check('the estimate of a cross with sep: 10*10*(2 separators + none) = 300', 'about 300 concatenations' in r.stderr, r.stderr[-200:])


print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
