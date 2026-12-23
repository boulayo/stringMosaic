#!/usr/bin/env python3
# Usage: python3 tests/t_classes.py <stringmosaic> [seed] [cases]
# The classes of the partitions: classes(NAME = condition, ...) name SUBSETS of the pieces of a text (a piece can be in several classes), extract(in V), extract(count(in V) = 2 and count(in O) >= 1) keeps pieces, drop(...) removes them,
# count(P) counts them in a condition; extract and drop add their results to the element, with only they take its place. A condition on the piece: in a set (in {a, e}, in range(a, d), in a declared or a predefined set: in vowels, in lettersExt...), in a class defined before
# (in V), pos / pieces (pos % 2 == 0, pos == pieces, pos - 1 in B), and, or, not. The random cases are compared with a Python model that walks ALL the subsets of the pieces.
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
hand('two vowels', '[s] {rotate} classes(V = in {a, e, i, o, u}) extract(count(in V) = 2) only', ['oa', 'oe', 'ae'])
hand('drop a vowel', '[s] {rotate} classes(V = in {a, e, i, o, u}) drop(count(in V) = 1) only', ['rtate', 'rotte', 'rotat'])
hand('all the vowels', '[s] {babbaiou} classes(V = in {a, e, i, o, u}) extract(in V) only', ['aaiou'])
hand('pieces of several characters', '[s] {babbeccibbeba} classes(V = in {b, be, ci}) drop(count(in V) = 1) only', ['abbeccibbeba', 'babeccibbeba', 'babbeccibeba', 'babbeccibbea', 'babccibbeba', 'babbeccibba', 'babbecbbeba'])
hand('even positions and the third', '[s] {pippopippo} classes(C = pos % 2 = 0 or pos = 3) extract(in C) only', ['ippppo'])
hand('first and last', '[s] {abcde} classes(C = pos = 1, Z = pos = pieces) extract(count(in C) = 1 and count(in Z) = 1) only', ['ae'])
hand('position AND set', '[s] {azcdxf} classes(X = pos % 2 = 0 and in range(a, m)) extract(in X) only', ['df'])
hand('the pieces after a b: pos - 1 in B', '[s] {abcbd} classes(B = in {b}, A = pos - 1 in B) extract(in A) only', ['cd'])
hand('the pieces before a b: pos + 1 in B', '[s] {abcbd} classes(B = in {b}, A = pos + 1 in B) extract(in A) only', ['aa'] if False else ['ac'])
hand('V or O', '[s] {abcde} classes(V = in {a, e}, O = pos % 2 = 1, U = in V or in O) extract(count(in U) = 2) only', ['ac', 'ae', 'ce'])
hand('overlapping classes: the order does not matter', '[s] {abcde} classes(V = in {a, e}, O = pos % 2 = 1) extract(count(in V) = 1 and count(in O) = 1) only', ['a', 'e'])
hand('the same, written the other way', '[s] {abcde} classes(O = pos % 2 = 1, V = in {a, e}) extract(count(in V) = 1 and count(in O) = 1) only', ['a', 'e'])
hand('not (the others)', '[s] {rotate} classes(V = in {a, e, i, o, u}, N = not in V) extract(in N) only', ['rtt'])
hand('units with a separator', '[list] {alpha-beta-alpha-gamma} classes(A = in {alpha}) units("-") drop(count(in A) = 1) only', ['alpha-beta-gamma', 'beta-alpha-gamma'])
hand('a predefined set in a class', '[s] {a1b22c} classes(D = in digits) extract(in D) only', ['122'])
hand('a declared set in a class', '[kinds] {x, y}\n\n[s] {xaybz} classes(K = in kinds) extract(in K) only', ['xy'])
hand('range of characters by code', '[s] {K♠Q♥J♦9♣} classes(S = in range(♠, ♦)) extract(in S) only', ['♠♥♦♣'])
hand('counts: range(1, all)', '[s] {abe} classes(V = in {a, e}) extract(count(in V) >= 1) only', ['a', 'e', 'ae'])
hand('counts: range(0, 1)', '[s] {ae} classes(V = in {a, e}) extract(count(in V) in {0, 1}) only', ['', 'a', 'e'] if False else ['a', 'e'])
hand('windows: substring + where(count)', '[s] {abefc} classes(M = in range(a, d), F = in range(e, i)) substring(1, 1000) where(count(in M) = 2 and count(in F) = 1)', ['abe'])
hand('windows of pieces', '[s] {ab10ab10} classes(x = in {ab}, y = in {10}) substring(1, 1000) where(count(in x) = 1 and count(in y) = 1)', ['ab10', '10ab'])
hand('filter: where(count)', '[s] {rotate, data, ea, aeae} classes(V = in {a, e}) where(count(in V) in {1, 2} and count(not in V) <= 1)', ['ea'])
hand('count with a class that looks at the position', '[s] {xab, abx, zz, exa} classes(V = in {a, e}, E = pos - 1 in V) where(count(in E) >= 1)', ['xab', 'abx', 'exa'])
hand('count(pos = 1 and in set): the first character', '[s] {abc, bac, aaa} where(count(pos = 1 and in {a}) = 1)', ['abc', 'aaa'])
hand('count(pos = pieces and in vowels): the last one', '[s] {data, datb, xe} where(count(pos = pieces and in vowels) = 1)', ['data', 'xe'])
hand('order matters: reverse first', '[s] {abc} classes(first = pos = 1) reverse extract(count(in first) = 1) only', ['a', 'c'])
hand('count: the strings of the other classes are pieces too', '[s] {1♦de♥♣♦C, de} classes(A = in range(A, c) and not pos % 2 = 0, B = in {de}) where(count(in A) = 1)', ['1♦de♥♣♦C'])
hand('the pieces before a z: the last piece of the word is in the class', '[s] {abz} classes(Z = in {z}, A = pos + 1 in Z) extract(in A) only', ['b'])
hand('units with a separator of two characters', '[list] {a::b::a} classes(A = in {a}) units("::") drop(count(in A) = 1) only', ['a::b', 'b::a'])
hand('counts: range(1, 1) is exactly one', '[s] {ae} classes(V = in {a, e}) extract(count(in V) = 1) only', ['a', 'e'])
def bytes_case(name, steps, data, want_n):                                  # (L57: the elements that are not UTF-8 in a data file, file(...))
    open(os.path.join(WORK, 'bd.txt'), 'wb').write(data)
    p = os.path.join(WORK, 'b.txt'); open(p, 'w').write('[s] file(bd.txt) %s\n' % steps)
    r = subprocess.run([TOOL, '--sets', p, '--list', '1000', '--quiet'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=60)
    n = len([l for l in r.stdout.split('\n') if l]); check(name, r.returncode == 0 and n == want_n, (r.returncode, n, r.stderr[-200:]))
bytes_case('count: a byte that is not valid UTF-8 is not a piece', 'where(count(not in {a}) = 1)', b'b\na\x80\n', 1)
bytes_case('count: a lone lead byte is not a piece either', 'where(count(not in {a}) = 1)', b'ab\na\xc3b\na\x80b\n', 3)
bytes_case('count with pos: the same pieces', 'where(count(not in {a} and pos >= 1) = 1)', b'ab\na\xc3b\na\x80b\n', 3)
hand('substring in a later step follows the pieces too', '[s] {abc} classes(A = in {ab}) lowercase substring(1, 1000)', ['ab', 'c', 'abc'])
hand('windows then lowercase uppercase', '[s] {abc} classes(V = in {a, e, i, o, u}) substring(1, 1000) where(count(in V) = 1) lowercase uppercase', ['a', 'A', 'ab', 'AB', 'abc', 'ABC'])
# extract and drop: the conditions on a piece take every piece where they hold, count(...) says how many
hand('without classes: a set', '[s] {aiuola, tre} extract(in vowels) only', ['aiuoa', 'e'])
hand('without classes: any condition', '[s] {abcde} drop(pos % 2 = 1 or in {b}) only', ['d'])
hand('two conditions on a piece hold together', '[s] {banana} extract(in vowels and pos > 2) only', ['aa'])
hand('every piece of one kind and one of another', '[s] {cane} extract(in vowels and count(not in vowels) = 1) only', ['cae', 'ane'])
hand('either kind', '[s] {a1-b2} extract(in vowels or in digits) only', ['a12'])
hand('units: a part between separators', '[s] {al-bob-carla} units("-") extract(len > 2) only', ['bob-carla'])
hand('the strings of extract are pieces of extract only', '[s] {abcd} substring(2, 2) only extract(in {ab, c}) only', ['ab', 'c'])
hand('the strings of classes are pieces everywhere', '[s] {abcd} classes(X = in {ab}) substring(2, 2) only', ['abc', 'cd'])
hand('a condition that begins with NAME =', '[s] {abc} extract(pos = 2) only', ['b'])
hand('count(*): any piece', '[s] {abc} extract(count(*) = 2) only', ['ab', 'ac', 'bc'])
hand('a number of the string: half of its letters', '[s] {cane, tre} extract(count(*) = len / 2) only', ['ca', 'cn', 'ce', 'an', 'ae', 'ne', 't', 'r', 'e'])
hand('a number of the string: as many vowels as half of its letters', '[s] {cane, aiuola, tre} extract(count(in vowels) = len / 2) only', ['ae', 'aiu', 'aio', 'aia', 'auo', 'aua', 'aoa', 'iuo', 'iua', 'ioa', 'uoa', 'e'])
hand('a number of the string: as many as the others', '[s] {aiuto} classes(V = in vowels) extract(count(in V) = count(not in V)) only', ['a', 'i', 'u', 'o'])
hand('a number of the string: drop', '[s] {cane} drop(count(*) >= len - 1) only', ['c', 'a', 'n', 'e'])
hand('a count out of reach gives nothing', '[s] {ab, aab} extract(count(in {a}) = 2) only', ['aa'])
hand('a negative count gives nothing, a limit below 0 limits nothing', '[s] {ab} extract(count(in {a}) = -1) extract(count(in {b}) >= -3 and count(in {a}) < 0)', ['ab'])
hand('two limits that never hold together give nothing', '[s] {ab} extract(count(in {a}) = 1 and count(in {a}) = 0)', ['ab'])
hand('the sets named in a count, written later in a step', '[k] {x, yz}\n[s] {xayzb} extract(count(in k) = count(in {a, b}) - 1) only', ['x', 'yz'])
# ---------------------------------------------------------------------------------------------- errors
err('a class that does not exist', '[s] {ab} classes(x = in {a}) extract(count(in y) = 1)', 'is not a set or a class defined before')
err('a class defined twice', '[s] {ab} classes(x = in {a}, x = in {b}) extract(count(in x) = 1)', 'defined twice')
err('a class that is named before it is defined', '[s] {ab} classes(A = pos - 1 in B, B = in {b}) extract(count(in A) = 1)', 'not a set or a class defined before')
hand('two limits of one class add up', '[s] {abe} classes(V = in {a, e}) extract(count(in V) >= 1 and count(in V) <= 1) only', ['a', 'e'])
err('count: a name', '[s] {ab} classes(x = in {a}) extract(count(in x) = many)', "unknown name 'many'")
err('count: a number of the piece', '[s] {ab} extract(count(in {a}) = pos)', 'can use only its properties')
err('count in a condition on a piece', '[s] {ab} extract(in {a} or count(in {b}) = 1)', 'not allowed in a condition on a piece')
err('two arguments', '[s] {ab} extract(in {a}, in {b})', "'extract': wrong number of arguments")
err('two separators', '[s] {ab} units("-", "x")', "'units': wrong number of arguments")
err('a name compared with a number', '[s] {ab} classes(x = in {a}) extract(x = 1)', "'x' is not a value")
err('in with numbers that are not consecutive', '[s] {ab} classes(x = in {a}) extract(count(in x) in {1, 3})', 'consecutive')
err('in with an empty list', '[s] {ab} classes(x = in {a}) extract(count(in x) in {})', 'a list of numbers')
err('empty counts', '[s] {ab} classes(x = in {a}) extract()', "'extract': wrong number of arguments")
err('a number is not a condition', '[s] {ab} classes(x = pos) extract(count(in x) = 1)', 'classes: a condition is expected, not a number')
err('empty set element', '[s] {ab} classes(x = in {a, ""}) extract(count(in x) = 1)', 'cannot be empty')
err('range of characters backwards', '[s] {ab} classes(x = in range(d, a)) extract(count(in x) = 1)', 'is before the start')
err('unknown name in an expression', '[s] {ab} classes(x = in zzz) extract(count(in x) = 1)', 'zzz')
err('units with an empty separator', '[s] {ab} classes(x = in {a}) units("") extract(count(in x) = 1)', 'the separator is empty')
err('windows is gone', '[s] {ab} classes(x = in {a}) windows(x = 1)\n', 'windows')
err('filter is gone', '[s] {ab} classes(x = in {a}) filter(x = 1)\n', 'filter')
err('classes without brackets', '[s] {x = a, ab} classes extract(count(in x) = 1)', 'takes its arguments in parentheses')
err('missing )', '[s] {ab} classes(x = (pos = 1) extract(count(in x) = 1)\n', ')')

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
        if k < 0.78: return Expr('pos = pieces', lambda u, p, n, c: p == n)
        if k < 0.83: v = rnd.randint(2, 4); return Expr('pos <= %d' % v, lambda u, p, n, c, v=v: p <= v)
        if k < 0.88: v = rnd.randint(2, 4); return Expr('pieces > %d' % v, lambda u, p, n, c, v=v: n > v)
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
def limits(spec, s, tot, classes, sep):
    """a count is from lo to hi: ('all',), (lo, hi or None) or (operator, text, number of the string)"""
    if spec[0] == 'all': return tot, tot
    if not isinstance(spec[0], str): return spec[0], tot if spec[1] is None else spec[1]
    v = spec[2](s, classes, sep); return {'=': (v, v), '>=': (v, tot), '>': (v + 1, tot), '<=': (0, v), '<': (0, v - 1)}[spec[0]]
def apply_op(s, kind, cons, classes, own, sep):
    """own: the conditions written in extract and drop, classes of theirs"""
    both = classes + own; U = units_of(s, [t for _, ex in both for t in ex.toks], sep); c = members(U, both); n = len(U); named = [nm for nm, _ in cons]
    lim = [(nm,) + limits(spec, s, sum(c[nm]), classes, sep) for nm, spec in cons]
    out = set(); idx = [k for k in range(n) if any(c[nm][k] for nm in named)]
    for r in range(len(idx) + 1):
        for chosen in itertools.combinations(idx, r):
            ch = set(chosen)
            if not all(lo <= sum(1 for k in ch if c[nm][k]) <= hi for nm, lo, hi in lim): continue          # the pieces that are kept (extract) or removed (drop)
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
def cons_txt(cons, own):
    parts = []; own = dict(own)
    for nm, spec in cons:
        c = 'count(%s)' % (own[nm].text if nm in own else 'in ' + nm)
        if spec[0] == 'all': parts.append(own[nm].text)
        elif isinstance(spec[0], str): parts.append('%s %s %s' % (c, spec[0], spec[1]))
        elif spec[1] == spec[0]: parts.append('%s = %d' % (c, spec[0]))
        elif spec[1] is None: parts.append('%s >= %d' % (c, spec[0]) if rnd.random() < 0.5 or spec[0] == 0 else '%s > %d' % (c, spec[0] - 1))
        elif rnd.random() < 0.5: parts.append('%s in {%s}' % (c, ', '.join(str(v) for v in range(spec[0], spec[1] + 1))))
        else: parts.append('%s >= %d and %s < %d' % (c, spec[0], c, spec[1] + 1))
    return ' and '.join(parts)
def rnumber(names):
    """a number of the string, and its value"""
    k = rnd.randint(1, 3); t = rnd.random()
    if t < 0.3: return 'len / %d' % (k + 1), lambda s, c, sep: len(s) // (k + 1)
    if t < 0.5: return 'len - %d' % k, lambda s, c, sep: len(s) - k
    if t < 0.65: return '(len + %d) %% 3' % k, lambda s, c, sep: (len(s) + k) % 3
    nm = rnd.choice(names) if names else None; d = rnd.randint(-1, 1)
    def cnt(s, c, sep): U = units_of(s, [t for _, ex in c for t in ex.toks], sep); return (sum(members(U, c)[nm]) if nm else len(U)) + d
    return 'count(%s)%s' % ('in ' + nm if nm else '*', '' if not d else ' + 1' if d > 0 else ' - 1'), cnt
nfail = 0
for i in range(N):
    sep = rnd.choice(['-', ':']) if rnd.random() < 0.2 else None
    ncls = rnd.randint(1, 3); names = []; classes = []
    for k in range(ncls):
        nm = 'ABC'[k]; classes.append((nm, rexpr(2, list(names)))); names.append(nm)
    kind = rnd.choice(['extract', 'drop', 'where']); own = []; cons = []
    if kind != 'where' and rnd.random() < 0.3: names = []; classes = []
    if kind != 'where' and rnd.random() < 0.35:                                   # conditions on a piece: they hold together, and take every piece where they do
        es = [rexpr(1, list(names)) for _ in range(rnd.randint(1, 2))]
        own.append(('*', Expr(' and '.join('(%s)' % e.text if ' or ' in e.text else e.text for e in es), lambda u, p, n, c, es=tuple(es): all(e.fn(u, p, n, c) for e in es), [t for e in es for t in e.toks]))); cons.append(('*', ('all',)))
    for nm in rnd.sample(names, rnd.randint(0 if cons else 1, len(names))) if names else [] if cons else ['+']:
        if kind != 'where' and (nm == '+' or rnd.random() < 0.25): nm = '+%d' % len(own); own.append((nm, rexpr(1, list(names))))                # count(any condition on a piece)
        t = rnd.random()
        cons.append((nm, (rnd.choice(['=', '=', '<=', '>=', '<', '>']),) + rnumber(names) if t < 0.25 and kind != 'where' else (rnd.randint(0, 2), None) if t < 0.35 else (lambda lo: (lo, lo + rnd.randint(0, 2)))(rnd.randint(0, 2)) if t < 0.55 else (lambda v: (v, v))(rnd.randint(0, 3))))
    if rnd.random() < 0.15 and kind != 'where': cons.append((cons[-1][0], (rnd.randint(0, 2), None)) if cons[-1][1][0] != 'all' else (lambda e: own.append(('-', e)) or ('-', (0, 1)))(rexpr(1, list(names))))
    rnd.shuffle(cons)
    elems = []
    for _ in range(rnd.randint(1, 3)):
        if sep: elems.append(sep.join(rnd.choice(['a', 'b', 'c', 'ab', 'e', 'é', '']) for _ in range(rnd.randint(1, 5))))
        else: elems.append(''.join(rnd.choice(ALPH + ['ab', 'ed']) for _ in range(rnd.randint(1, 6))))
    elems = [e for e in dict.fromkeys(elems) if e]
    if not elems: continue
    mode = rnd.choice(['', ' only']) if kind != 'where' else ''                  # extract and drop add their results to the element, with only they take its place (H5-u)
    head = '%s%s %s(%s)%s' % ('classes(%s)' % ', '.join('%s = %s' % (nm, ex.text) for nm, ex in classes) if classes else '', ' units("%s")' % sep if sep else '', kind, where_txt(cons) if kind == 'where' else cons_txt(cons, own), mode)
    text = '[s] %s %s\n' % (lst_of(elems), head)
    want = set()
    for e in elems:
        if kind == 'where':
            if where_ok(e, cons, classes, sep): want.add(e)
        else: want |= apply_op(e, kind, cons, classes, own, sep) | ({e} if mode == '' else set())
    want = {w for w in want if w}
    r = run(text); g = set(got(r))
    if r.returncode != 0 or g != want:
        if r.returncode == 0 and not want and 'no elements left' in r.stderr: continue
        nfail += 1; check('random #%d' % i, False, 'rc=%d\n%s\nmissing: %s\nextra: %s\n%s' % (r.returncode, text, sorted(want - g)[:6], sorted(g - want)[:6], r.stderr[-300:]))
        if nfail >= 6: break
if nfail == 0: check('random: %d cases (classes that overlap, positions, predefined sets, other classes) equal to the model' % N, True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
