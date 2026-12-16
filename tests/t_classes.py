#!/usr/bin/env python3
# Usage: python3 tests/t_classes.py <stringmosaic> [seed] [cases]
# The classes of the partitions: classes(NAME = condition, ...) name SUBSETS of the pieces of a text (a piece can be in several classes), extract(count(in V) == 2 and count(in O) >= 1) keeps pieces, drop(...) removes them,
# count(P) counts them in a condition; extract and drop add their results to the element, with only they take its place. A condition on the piece: in a set (in {a, e}, in range(a, d), in a declared or a predefined set: in vowels, in lettersExt...), in a class defined before
# (in V), pos / n (pos % 2 == 0, pos == n, pos - 1 in B), and, or, not. The random cases are compared with a Python model that walks ALL the subsets of the pieces.
import os, re, sys, subprocess, tempfile, random, itertools
def lq(e):                                                          # an element as a list in braces reads it (L57): in quotes when it has to be
    return '"%s"' % e.replace('\\', '\\\\').replace('"', '\\"') if not e or e != e.strip(' \t') or re.search(r'[,{}()\[\]"#\\]', e) or re.match(r'\w+\s*\(', e) else e
def lst_of(els): return '{' + ', '.join(lq(e) for e in els) + '}'
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 300
WORK = tempfile.mkdtemp(prefix='classes_'); rnd = random.Random(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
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
def run(text, *extra):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p, '--list', '10000000', '--quiet'] + list(extra), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=300)
def got(r): return sorted(unescape(l) for l in r.stdout.split('\n') if l)
def hand(name, text, want):
    r = run(text); g = got(r); check(name, r.returncode == 0 and g == sorted(want), (r.returncode, g, sorted(want), r.stderr[-200:]))
def err(name, text, frag):
    r = run(text); check(name, r.returncode == 2 and frag in r.stderr, (r.returncode, r.stderr[-300:]))

# ---------------------------------------------------------------------------------------------- the examples of the guide
hand('two vowels', '[s] classes(V = in {a, e, i, o, u}) extract(count(in V) = 2) only {rotate}\n', ['oa', 'oe', 'ae'])
hand('drop a vowel', '[s] classes(V = in {a, e, i, o, u}) drop(count(in V) = 1) only {rotate}\n', ['rtate', 'rotte', 'rotat'])
hand('all the vowels', '[s] classes(V = in {a, e, i, o, u}) extract(count(in V) = all) only {babbaiou}\n', ['aaiou'])
hand('pieces of several characters', '[s] classes(V = in {b, be, ci}) drop(count(in V) = 1) only {babbeccibbeba}\n', ['abbeccibbeba', 'babeccibbeba', 'babbeccibeba', 'babbeccibbea', 'babccibbeba', 'babbeccibba', 'babbecbbeba'])
hand('even positions and the third', '[s] classes(C = pos % 2 = 0 or pos = 3) extract(count(in C) = all) only {pippopippo}\n', ['ippppo'])
hand('first and last', '[s] classes(C = pos = 1, Z = pos = n) extract(count(in C) = 1 and count(in Z) = 1) only {abcde}\n', ['ae'])
hand('position AND set', '[s] classes(X = pos % 2 = 0 and in range(a, m)) extract(count(in X) = all) only {azcdxf}\n', ['df'])
hand('the pieces after a b: pos - 1 in B', '[s] classes(B = in {b}, A = pos - 1 in B) extract(count(in A) = all) only {abcbd}\n', ['cd'])
hand('the pieces before a b: pos + 1 in B', '[s] classes(B = in {b}, A = pos + 1 in B) extract(count(in A) = all) only {abcbd}\n', ['aa'] if False else ['ac'])
hand('V or O', '[s] classes(V = in {a, e}, O = pos % 2 = 1, U = in V or in O) extract(count(in U) = 2) only {abcde}\n', ['ac', 'ae', 'ce'])
hand('overlapping classes: the order does not matter', '[s] classes(V = in {a, e}, O = pos % 2 = 1) extract(count(in V) = 1 and count(in O) = 1) only {abcde}\n', ['a', 'e'])
hand('the same, written the other way', '[s] classes(O = pos % 2 = 1, V = in {a, e}) extract(count(in V) = 1 and count(in O) = 1) only {abcde}\n', ['a', 'e'])
hand('not (the others)', '[s] classes(V = in {a, e, i, o, u}, N = not in V) extract(count(in N) = all) only {rotate}\n', ['rtt'])
hand('units with a separator', '[list] classes(A = in {alpha}) units("-") drop(count(in A) = 1) only {alpha-beta-alpha-gamma}\n', ['alpha-beta-gamma', 'beta-alpha-gamma'])
hand('a predefined set in a class', '[s] classes(D = in digits) extract(count(in D) = all) only {a1b22c}\n', ['122'])
hand('a declared set in a class', '[kinds] {x, y}\n\n[s] classes(K = in kinds) extract(count(in K) = all) only {xaybz}\n', ['xy'])
hand('range of characters by code', '[s] classes(S = in range(♠, ♦)) extract(count(in S) = all) only {K♠Q♥J♦9♣}\n', ['♠♥♦♣'])
hand('counts: range(1, all)', '[s] classes(V = in {a, e}) extract(count(in V) >= 1) only {abe}\n', ['a', 'e', 'ae'])
hand('counts: range(0, 1)', '[s] classes(V = in {a, e}) extract(count(in V) in {0, 1}) only {ae}\n', ['', 'a', 'e'] if False else ['a', 'e'])
hand('windows: substring + where(count)', '[s] classes(M = in range(a, d), F = in range(e, i)) substring(1, all) where(count(in M) = 2 and count(in F) = 1) {abefc}\n', ['abe'])
hand('windows of pieces', '[s] classes(x = in {ab}, y = in {10}) substring(1, all) where(count(in x) = 1 and count(in y) = 1) {ab10ab10}\n', ['ab10', '10ab'])
hand('filter: where(count)', '[s] classes(V = in {a, e}) where(count(in V) in {1, 2} and count(not in V) <= 1) {rotate, data, ea, aeae}\n', ['ea'])
hand('count with a class that looks at the position', '[s] classes(V = in {a, e}, E = pos - 1 in V) where(count(in E) >= 1) {xab, abx, zz, exa}\n', ['xab', 'abx', 'exa'])
hand('count(pos = 1 and in set): the first character', '[s] where(count(pos = 1 and in {a}) = 1) {abc, bac, aaa}\n', ['abc', 'aaa'])
hand('count(pos = n and in vowels): the last one', '[s] where(count(pos = n and in vowels) = 1) {data, datb, xe}\n', ['data', 'xe'])
hand('order matters: reverse first', '[s] classes(first = pos = 1) reverse extract(count(in first) = 1) only {abc}\n', ['a', 'c'])
hand('count: the strings of the other classes are pieces too', '[s] classes(A = in range(A, c) and not pos % 2 = 0, B = in {de}) where(count(in A) = 1) {1♦de♥♣♦C, de}\n', ['1♦de♥♣♦C'])
hand('the pieces before a z: the last piece of the word is in the class', '[s] classes(Z = in {z}, A = pos + 1 in Z) extract(count(in A) = all) only {abz}\n', ['b'])
hand('units with a separator of two characters', '[list] classes(A = in {a}) units("::") drop(count(in A) = 1) only {a::b::a}\n', ['a::b', 'b::a'])
hand('counts: range(1, 1) is exactly one', '[s] classes(V = in {a, e}) extract(count(in V) = 1) only {ae}\n', ['a', 'e'])
def bytes_case(name, raw, want_n):                                  # (L57: the elements that are not UTF-8 in a data file, file(...))
    head, data = raw.split(b'\n', 1); open(os.path.join(WORK, 'bd.txt'), 'wb').write(data)
    p = os.path.join(WORK, 'b.txt'); open(p, 'wb').write(head + b' file(bd.txt)\n')
    r = subprocess.run([TOOL, '--sets', p, '--list', '1000', '--quiet'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=60)
    n = len([l for l in r.stdout.split('\n') if l]); check(name, r.returncode == 0 and n == want_n, (r.returncode, n, r.stderr[-200:]))
bytes_case('count: a byte that is not valid UTF-8 is not a piece', b'[s] where(count(not in {a}) = 1)\nb\na\x80\n', 1)
bytes_case('count: a lone lead byte is not a piece either', b'[s] where(count(not in {a}) = 1)\nab\na\xc3b\na\x80b\n', 3)
bytes_case('count with pos: the same pieces', b'[s] where(count(not in {a} and pos >= 1) = 1)\nab\na\xc3b\na\x80b\n', 3)
hand('substring in a later step follows the pieces too', '[s] classes(A = in {ab}) lowercase substring(1, all) {abc}\n', ['ab', 'c', 'abc'])
hand('windows then lowercase uppercase', '[s] classes(V = in {a, e, i, o, u}) substring(1, all) where(count(in V) = 1) lowercase uppercase {abc}\n', ['a', 'A', 'ab', 'AB', 'abc', 'ABC'])
# ---------------------------------------------------------------------------------------------- errors
err('a class that does not exist', '[s] classes(x = in {a}) extract(count(in y) = 1) {ab}\n', 'the class is not defined')
err('a class defined twice', '[s] classes(x = in {a}, x = in {b}) extract(count(in x) = 1) {ab}\n', 'defined twice')
err('extract without classes', '[s] extract(count(in x) = 1) {ab}\n', 'extract and drop need classes(...) in the same header')
err('a class that is named before it is defined', '[s] classes(A = pos - 1 in B, B = in {b}) extract(count(in A) = 1) {ab}\n', 'not a set or a class defined before')
err('two limits of one class that never hold together', '[s] classes(x = in {a}) extract(count(in x) = 1 and count(in x) = 2) {ab}\n', 'can never hold together')
hand('two limits of one class add up', '[s] classes(V = in {a, e}) extract(count(in V) >= 1 and count(in V) <= 1) only {abe}\n', ['a', 'e'])
err('= all and another limit', '[s] classes(x = in {a}) extract(count(in x) = all and count(in x) >= 1) {ab}\n', 'cannot be combined')
err('count: a letter', '[s] classes(x = in {a}) extract(count(in x) = many) {ab}\n', 'compared with a number')
err('count: negative', '[s] classes(x = in {a}) extract(count(in x) = -1) {ab}\n', 'compared with a number')
err('the old form of the counts', '[s] classes(x = in {a}) extract(x = 1)\nab\n', 'line 1, column 33: syntax error')      # G4: NAME = value is an argument with a name, in every call
err('in with numbers that are not consecutive', '[s] classes(x = in {a}) extract(count(in x) in {1, 3}) {ab}\n', 'consecutive')
err('count < 0', '[s] classes(x = in {a}) extract(count(in x) < 0) {ab}\n', 'never hold')
err('in with an empty list', '[s] classes(x = in {a}) extract(count(in x) in {}) {ab}\n', 'a list of numbers')
err('empty counts', '[s] classes(x = in {a}) extract() {ab}\n', "'extract': wrong number of arguments")
err('a number is not a condition', '[s] classes(x = pos) extract(count(in x) = 1) {ab}\n', 'classes: a condition is expected, not a number')
err('empty set element', '[s] classes(x = in {a, ""}) extract(count(in x) = 1) {ab}\n', 'cannot be empty')
err('range of characters backwards', '[s] classes(x = in range(d, a)) extract(count(in x) = 1) {ab}\n', 'is before the start')
err('unknown name in an expression', '[s] classes(x = in zzz) extract(count(in x) = 1) {ab}\n', 'zzz')
err('units with an empty separator', '[s] classes(x = in {a}) units("") extract(count(in x) = 1) {ab}\n', 'the separator is empty')
err('windows is gone', '[s] classes(x = in {a}) windows(x = 1) {ab}\n', 'windows')
err('filter is gone', '[s] classes(x = in {a}) filter(x = 1) {ab}\n', 'filter')
err('classes without brackets', '[s] classes {x = a, ab} extract(count(in x) = 1)\n', 'takes its arguments in parentheses')
err('missing )', '[s] classes(x = (pos = 1) extract(count(in x) = 1)\nab\n', ')')

# ---------------------------------------------------------------------------------------------- the model
ALPH = ['a', 'b', 'c', 'd', 'e', 'é', '♠', '1']
SIMPLE = {'vowels': 'aeiou', 'consonants': 'bcdfghjklmnpqrstvwxyz', 'letters': 'abcdefghijklmnopqrstuvwxyz', 'digits': '0123456789', 'symbols': '!"#$%&\'()*+,-./:;<=>?@[\\]^_`{|}~'}
def cat_ok(name, ch):                                   # the predefined sets (G6): the simple ones are ASCII, the extended ones every script (the letters in lower case)
    import unicodedata
    if len(ch) != 1: return False
    if name in SIMPLE: return ch in SIMPLE[name]
    k = unicodedata.category(ch); low = k == 'Ll'; vowel = low and unicodedata.normalize('NFD', ch)[0] in 'aeiou'
    return {'vowelsExt': vowel, 'digitsExt': k == 'Nd', 'lettersExt': k[0] == 'L' and k != 'Lu', 'consonantsExt': low and not vowel, 'symbolsExt': k[0] in 'PS'}[name]
class Expr:
    """an expression of the language and its value for the piece k of the units (cls: the classes defined before, by name)"""
    def __init__(self, text, fn, toks=()): self.text = text; self.fn = fn; self.toks = list(toks)
def rexpr(depth, names):
    t = rnd.random()
    if depth <= 0 or t < 0.45:
        k = rnd.random()
        if k < 0.30:
            els = rnd.sample(ALPH + ['ab', 'ed'], rnd.randint(1, 3))
            return Expr('in {%s}' % ', '.join(els), lambda u, p, n, c, e=tuple(els): u in e, [x for x in els if len(x) > 1])
        if k < 0.40:
            lo, hi = sorted(rnd.sample(['a', 'b', 'c', 'd', 'e'], 2)); return Expr('in range(%s, %s)' % (lo, hi), lambda u, p, n, c, lo=lo, hi=hi: len(u) == 1 and lo <= u <= hi)
        if k < 0.50:
            nm = rnd.choice(list(SIMPLE) + [x + 'Ext' for x in SIMPLE]); return Expr('in ' + nm, lambda u, p, n, c, nm=nm: cat_ok(nm, u))
        if k < 0.65:
            m = rnd.randint(2, 3); r = rnd.randint(0, m - 1); return Expr('pos %% %d = %d' % (m, r), lambda u, p, n, c, m=m, r=r: p % m == r)
        if k < 0.72: v = rnd.randint(1, 3); return Expr('pos = %d' % v, lambda u, p, n, c, v=v: p == v)
        if k < 0.78: return Expr('pos = n', lambda u, p, n, c: p == n)
        if k < 0.83: v = rnd.randint(2, 4); return Expr('pos <= %d' % v, lambda u, p, n, c, v=v: p <= v)
        if k < 0.88: v = rnd.randint(2, 4); return Expr('n > %d' % v, lambda u, p, n, c, v=v: n > v)
        if names:
            nm = rnd.choice(names)
            if k < 0.94: return Expr('in ' + nm, lambda u, p, n, c, nm=nm: c[nm][p - 1])
            d = rnd.choice([-2, -1, 1, 2])
            return Expr('pos %s %d in %s' % ('+' if d > 0 else '-', abs(d), nm), lambda u, p, n, c, nm=nm, d=d: 1 <= p + d <= n and c[nm][p + d - 1])
        return Expr('pos = 1', lambda u, p, n, c: p == 1)
    k = rnd.random()
    if k < 0.2:
        a = rexpr(depth - 1, names); return Expr('not (%s)' % a.text, lambda u, p, n, c, a=a: not a.fn(u, p, n, c), a.toks)
    a = rexpr(depth - 1, names); b = rexpr(depth - 1, names)
    if k < 0.6: return Expr('(%s) and (%s)' % (a.text, b.text), lambda u, p, n, c, a=a, b=b: a.fn(u, p, n, c) and b.fn(u, p, n, c), a.toks + b.toks)
    return Expr('(%s) or (%s)' % (a.text, b.text), lambda u, p, n, c, a=a, b=b: a.fn(u, p, n, c) or b.fn(u, p, n, c), a.toks + b.toks)
def units_of(s, toks, sep):
    if sep: return s.split(sep)
    out = []; i = 0
    while i < len(s):
        best = 0
        for t in toks:
            if len(t) > best and s.startswith(t, i): best = len(t)
        l = best or 1; out.append(s[i:i + l]); i += l
    return out
def members(units, classes):
    n = len(units); c = {}
    for nm, ex in classes: c[nm] = [bool(ex.fn(u, k + 1, n, c)) for k, u in enumerate(units)]
    return c
def apply_op(s, kind, cons, classes, sep):
    toks = [t for _, ex in classes for t in ex.toks]
    U = units_of(s, toks, sep); c = members(U, classes); n = len(U); named = [nm for nm, _ in cons]
    elig = [any(c[nm][k] for nm in named) for k in range(n)]
    tot = {nm: sum(c[nm]) for nm in named}
    out = set(); idx = [k for k in range(n) if elig[k]]
    for r in range(len(idx) + 1):
        for chosen in itertools.combinations(idx, r):
            ch = set(chosen); good = True
            for nm, spec in cons:
                cnt = sum(1 for k in ch if c[nm][k])
                if spec[0] == 'all': lo = hi = tot[nm]
                else: lo = spec[0]; hi = tot[nm] if spec[1] is None else spec[1]
                if not (lo <= cnt <= hi): good = False; break          # cnt: the pieces that are kept (extract) or removed (drop)
            if not good: continue
            keep = ch if kind == 'extract' else set(range(n)) - ch
            out.add((sep or '').join(U[k] for k in sorted(keep)))
    return out
def where_ok(s, cons, classes, sep):
    """where(count(in N) >= lo and count(in N) <= hi) on the first count: the model counts the members of the class among the pieces (the strings of ALL the classes are pieces)"""
    toks = [t for _, ex in classes for t in ex.toks]; U = units_of(s, toks, sep); c = members(U, classes); nm, spec = cons[0]
    cnt = sum(c[nm]); lo = spec[0]; hi = cnt if spec[1] is None else spec[1]
    return lo <= cnt <= hi
def where_txt(cons):
    nm, spec = cons[0]; lo = spec[0]
    return 'count(in %s) >= %d' % (nm, lo) if spec[1] is None else 'count(in %s) >= %d and count(in %s) <= %d' % (nm, lo, nm, spec[1])
def cons_txt(cons):
    parts = []
    for nm, spec in cons:
        if spec[0] == 'all': parts.append('count(in %s) = all' % nm)
        elif spec[1] == spec[0]: parts.append('count(in %s) %s %d' % (nm, rnd.choice(['=', '=']), spec[0]))
        elif spec[1] is None: parts.append('count(in %s) >= %d' % (nm, spec[0]) if rnd.random() < 0.5 or spec[0] == 0 else 'count(in %s) > %d' % (nm, spec[0] - 1))
        elif rnd.random() < 0.5: parts.append('count(in %s) in {%s}' % (nm, ', '.join(str(v) for v in range(spec[0], spec[1] + 1))))
        else: parts.append('count(in %s) >= %d and count(in %s) < %d' % (nm, spec[0], nm, spec[1] + 1))
    return ' and '.join(parts)
nfail = 0
for i in range(N):
    sep = rnd.choice(['-', ':']) if rnd.random() < 0.2 else None
    ncls = rnd.randint(1, 3); names = []; classes = []
    for k in range(ncls):
        nm = 'ABC'[k]; classes.append((nm, rexpr(2, list(names)))); names.append(nm)
    cons = []
    for nm in rnd.sample(names, rnd.randint(1, len(names))):
        t = rnd.random()
        cons.append((nm, ('all',) if t < 0.15 else ((rnd.randint(0, 2), None) if t < 0.3 else ((lambda lo: (lo, lo + rnd.randint(0, 2)))(rnd.randint(0, 2)) if t < 0.55 else (lambda v: (v, v))(rnd.randint(0, 3))))))
    kind = rnd.choice(['extract', 'drop', 'where'])
    if kind == 'where':
        cons = [c for c in cons if c[1][0] != 'all'] or [(cons[0][0], (0, None))]
    elems = []
    for _ in range(rnd.randint(1, 3)):
        if sep: elems.append(sep.join(rnd.choice(['a', 'b', 'c', 'ab', 'e', 'é', '']) for _ in range(rnd.randint(1, 5))))
        else: elems.append(''.join(rnd.choice(ALPH + ['ab', 'ed']) for _ in range(rnd.randint(1, 6))))
    elems = [e for e in dict.fromkeys(elems) if e]
    if not elems: continue
    mode = rnd.choice(['', ' only']) if kind != 'where' else ''                  # extract and drop add their results to the element, with only they take its place (H5-u)
    head = 'classes(%s)%s %s(%s)%s' % (', '.join('%s = %s' % (nm, ex.text) for nm, ex in classes), ' units("%s")' % sep if sep else '', kind, where_txt(cons) if kind == 'where' else cons_txt(cons), mode)
    text = '[s] %s\n%s\n' % (head, lst_of(elems))
    want = set()
    for e in elems:
        if kind == 'where':
            if where_ok(e, cons, classes, sep): want.add(e)
        else: want |= apply_op(e, kind, cons, classes, sep) | ({e} if mode == '' else set())
    want = {w for w in want if w}
    r = run(text); g = set(got(r))
    if r.returncode != 0 or g != want:
        if r.returncode == 0 and not want and 'no elements left' in r.stderr: continue
        nfail += 1; check('random #%d' % i, False, 'rc=%d\n%s\nmissing: %s\nextra: %s\n%s' % (r.returncode, text, sorted(want - g)[:6], sorted(g - want)[:6], r.stderr[-300:]))
        if nfail >= 6: break
if nfail == 0: check('random: %d cases (classes that overlap, positions, predefined sets, other classes) equal to the model' % N, True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
