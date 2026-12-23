#!/usr/bin/env python3
# Usage: python3 tests/t_filters_pieces.py <stringmosaic> [SEED] [N]
# In the candidate the name of a set is the PIECE it gave to the candidate, with the syntax of the columns of a cross (name != surname, len(name) >= 3, name like "a%", year > 5, name in {a, b}):
# an optional set that is absent has the empty text as its piece, a floating set has its piece wherever it is, with 'directions both' the piece stays the one of its set, the names of the
# separator and tail sets are the separator and the tail used (empty if none), a set read from a file or generated is the line it gave. The conditions on pieces and on the whole string are joined with 'and'.
# Here a separately written Python model composes the candidates (every direction, separator, tail, the floating sets in every position, a single-piece candidate only once), keeps the pieces of each
# one and applies the same conditions: for N random configurations (sets in memory and a set read from a file, optional, floating, separators, tails, conditions with and / or / not) it must give the
# same candidates, as a multiset, as --list. Then by hand: the example of the guide, the errors, --count (it counts the candidates that pass the conditions, on pieces or not).
import os, sys, subprocess, tempfile, random, re, unicodedata
from collections import Counter
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 120
WORK = tempfile.mkdtemp(prefix='tfp_'); rnd = random.Random(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:900] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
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
def run(text, *args, mode='--list'):
    p = os.path.join(WORK, 'sets.txt'); open(p, 'w', encoding='utf-8').write(text)
    a = [TOOL, '--sets', p] + ([mode, '1000000'] if mode == '--list' else [mode]) + ['--quiet'] + list(args)
    return subprocess.run(a, capture_output=True, text=True, errors='replace', cwd=WORK, timeout=40)
def listed(text, *args):
    r = run(text, *args); return ([unescape(l) for l in r.stdout.split('\n')[:-1]] if r.returncode == 0 else None), r      # (also the empty text: B4b-5)
def count_of(text):
    r = run(text, mode='--count'); m = re.search(r'^candidates: (\d+)$', r.stdout, re.M); return int(m.group(1)) if m and r.returncode == 0 else None
def q(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'

# ---- the Python model: the candidates with the piece that every set gave
def model(sets, seps, tails, one_dir, keep):
    """sets: [dict(name, els, req, flt)] in the order of the file; keep(pieces, candidate) -> bool, pieces: name -> text ('' for an absent set; 'sp' and 'tl' for the separator and the tail used)"""
    bb = [s for s in sets if not s['flt']]; jo = [s for s in sets if s['flt']]; out = []
    dirs = [bb] if (one_dir or len(bb) <= 1) else [bb, bb[::-1]]
    for d, B in enumerate(dirs):
        for si, sep in enumerate(seps):
            first = d == 0 and si == 0
            def place(cur, asg, j):
                if j == len(jo):
                    if len(cur) < 2 and not first: return
                    base = sep.join(cur)                          # (B4b-5: the empty text is a candidate too)
                    for t in tails:
                        pcs = dict(asg); pcs['sp'] = sep if len(cur) >= 2 else ''; pcs['tl'] = t
                        w = base + t
                        if keep(pcs, w): out.append(w)
                    return
                s = jo[j]
                if not s['req']: place(cur, dict(asg, **{s['name']: ''}), j + 1)
                for e in s['els']:
                    for pos in range(len(cur) + 1): place(cur[:pos] + [e] + cur[pos:], dict(asg, **{s['name']: e}), j + 1)
            def walk(t, cur, asg):
                if t == len(B): place(cur, asg, 0); return
                s = B[t]
                if not s['req']: walk(t + 1, cur, dict(asg, **{s['name']: ''}))
                for e in s['els']: walk(t + 1, cur + [e], dict(asg, **{s['name']: e}))
            walk(0, [], {})
    return out

# ---- count(PIECE, in SET): the characters of the piece that are in a predefined set (G6; the reference, from the Unicode database: the extended sets have the characters of a class,
# vowelsExt the lower case Latin letters a e i o u with or without diacritics, lettersExt the letters that are not capitals (G1b-b); the simple sets the ASCII characters among them), or in the capitals
CLASSES = ['vowels', 'consonants', 'digits', 'letters', 'symbols', 'spaces', 'vowelsExt', 'consonantsExt', 'digitsExt', 'lettersExt', 'symbolsExt', 'spacesExt', '(lettersExt uppercase only)']
SIMPLE = {'vowels': 'az', 'consonants': 'az', 'letters': 'az', 'digits': '09', 'symbols': '!~', 'spaces': '\t '}
UPPER_ONLY = {(c.upper() if len(c.upper()) == 1 else c) for c in map(chr, range(0x30000)) if unicodedata.category(c)[0] == 'L' and unicodedata.category(c) != 'Lu'}     # lettersExt made capitals, where there is one
def in_class(name, ch):
    if name[0] == '(': return ch in UPPER_ONLY
    if name in SIMPLE: return SIMPLE[name][0] <= ch <= SIMPLE[name][1] and in_class(name + 'Ext', ch)
    cat = unicodedata.category(ch); low = cat == 'Ll'; vowel = low and unicodedata.normalize('NFD', ch)[0] in 'aeiou'
    return {'vowelsExt': vowel, 'consonantsExt': low and not vowel, 'digitsExt': cat == 'Nd', 'lettersExt': cat[0] == 'L' and cat != 'Lu',
            'symbolsExt': cat[0] in 'PS' or cat in ('Cc', 'Cf') or (ch < '\x80' and not ch.isalnum() and ch not in ' \t'), 'spacesExt': cat in ('Zs', 'Zl', 'Zp') or ch == '\t'}[name]
def count_class(name, text): return sum(1 for ch in text if in_class(name, ch))
# ---- the random conditions: (text, python function of the pieces)
ALPHA = ['a', 'b', 'c', 'x', 'y', 'ab', 'é', '12', 'Z', '7', 'ba']
def num(v): return int(v) if re.fullmatch(r'-?\d+', v) else None
def atom(names, roles):
    kind = rnd.choice(['ne', 'eq', 'lit', 'empty', 'len', 'like', 'like2', 'in', 'num', 'count', 'count', 'role'] if roles else ['ne', 'eq', 'lit', 'empty', 'len', 'like', 'like2', 'in', 'num', 'count', 'count'])
    I = rnd.choice(names); J = rnd.choice(names)
    if kind == 'ne': return '%s != %s' % (I, J), lambda a, I=I, J=J: a[I] != a[J]
    if kind == 'eq': return '%s = %s' % (I, J), lambda a, I=I, J=J: a[I] == a[J]
    if kind == 'lit': x = rnd.choice(ALPHA); op = rnd.choice(['=', '!=']); return '%s %s %s' % (I, op, q(x)), (lambda a, I=I, x=x: a[I] == x) if op == '=' else (lambda a, I=I, x=x: a[I] != x)
    if kind == 'empty': return '%s != ""' % I, lambda a, I=I: a[I] != ''
    if kind == 'len': k = rnd.randint(0, 2); op = rnd.choice(['>=', '<=', '=']); return 'len(%s) %s %d' % (I, op, k), (lambda a, I=I, k=k, op=op: {'>=': len(a[I]) >= k, '<=': len(a[I]) <= k, '=': len(a[I]) == k}[op])
    if kind == 'count':                                       # a piece of a set, or the separator / the tail used
        I = rnd.choice(names + roles); cl = rnd.choice(CLASSES + ['{a, é}']); k = rnd.randint(0, 2); op = rnd.choice(['>=', '=', '<'])
        cnt = (lambda t, cl=cl: sum(1 for ch in t if ch in ('a', 'é'))) if cl[0] == '{' else (lambda t, cl=cl: count_class(cl, t))
        return 'count(%s, in %s) %s %d' % (I, cl, op, k), (lambda a, I=I, cnt=cnt, k=k, op=op: {'>=': cnt(a[I]) >= k, '=': cnt(a[I]) == k, '<': cnt(a[I]) < k}[op])
    if kind == 'like': return '%s like "a%%"' % I, lambda a, I=I: a[I].startswith('a')
    if kind == 'like2': return '%s like "%%b"' % I, lambda a, I=I: a[I].endswith('b')
    if kind == 'in': return '%s in {a, b, 12}' % I, lambda a, I=I: a[I] in ('a', 'b', '12')
    if kind == 'num': k = rnd.randint(1, 10); return '%s > %d' % (I, k), lambda a, I=I, k=k: num(a[I]) is not None and num(a[I]) > k
    r = rnd.choice(roles); x = rnd.choice(['', '-', '!', '1']) if r == 'sp' else rnd.choice(['', '!', '?']); op = rnd.choice(['=', '!='])
    return '%s %s %s' % (r, op, q(x)), (lambda a, r=r, x=x: a[r] == x) if op == '=' else (lambda a, r=r, x=x: a[r] != x)
def cond(names, roles, depth=0):
    r = rnd.random()
    if depth > 1 or r < 0.5: return atom(names, roles)
    if r < 0.7:
        (t1, f1), (t2, f2) = cond(names, roles, depth + 1), cond(names, roles, depth + 1); return '(%s) and (%s)' % (t1, t2), lambda a, f1=f1, f2=f2: f1(a) and f2(a)
    if r < 0.9:
        (t1, f1), (t2, f2) = cond(names, roles, depth + 1), cond(names, roles, depth + 1); return '(%s) or (%s)' % (t1, t2), lambda a, f1=f1, f2=f2: f1(a) or f2(a)
    t1, f1 = cond(names, roles, depth + 1); return 'not (%s)' % t1, lambda a, f1=f1: not f1(a)

def rand_case(k):
    ns = rnd.randint(1, 4); sets = []
    for i in range(ns):
        sets.append(dict(name='p%d' % i, els=rnd.sample(ALPHA, rnd.randint(1, 3)), req=rnd.random() < 0.6, flt=rnd.random() < 0.3, file=None))
    if rnd.random() < 0.25:                                  # one backbone set read from a file (a stream: its piece is the line)
        c = [s for s in sets if not s['flt']]
        if c: s = rnd.choice(c); s['file'] = os.path.join(WORK, 'words%d.txt' % k); open(s['file'], 'w').write(''.join(e + '\n' for e in s['els']))
    seps = [''] + rnd.sample(['-', '_', '--'], rnd.randint(0, 2)); tails = [''] + rnd.sample(['!', '?', '1'], rnd.randint(0, 2))
    roles = []                                                # (L11: the separator and the tail are lines of the candidate, not sets that a condition names)
    names = [s['name'] for s in sets]; lines = []; fns = []
    for _ in range(rnd.randint(1, 2)):
        t, f = cond(names, roles); lines.append(t); fns.append(f)
    if rnd.random() < 0.3:                                    # a condition on the whole string, joined with the others by 'and'
        lo = rnd.randint(1, 4); lines.append('len >= %d' % lo); whole = lo
    else: whole = 0
    one_dir = rnd.random() < 0.4
    text = ''
    for s in sets:
        text += '[%s]%s\n' % (s['name'], (' file(%s)' % s['file']) if s['file'] else '')
        if not s['file']: text += '{' + ', '.join(q(e) for e in s['els']) + '}\n'
    comp = lambda s: ('floating(%s)' if s['flt'] else '%s') % (s['name'] + ('' if s['req'] else '?'))
    text += '[candidate] cross(%s)\n' % ', '.join([comp(s) for s in sets if not s['flt']] + [comp(s) for s in sets if s['flt']])
    if len(seps) > 1: text += '  sep {%s}\n' % ', '.join(q(s) for s in seps)
    if len(tails) > 1: text += '  tail {%s}\n' % ', '.join(q(s) for s in tails)
    if not one_dir: text += '  directions both\n'
    text += ''.join('  where %s\n' % l for l in lines)
    keep = lambda a, w: all(f(a) for f in fns) and len(w) >= whole
    return text, sets, seps, tails, one_dir, keep
bad_cases = 0
# ---- RANDOM
for k in range(N):
    text, sets, seps, tails, one_dir, keep = rand_case(k)
    got, r = listed(text); exp = model(sets, seps, tails, one_dir, keep)
    good = got is not None and Counter(got) == Counter(exp)
    if good:                                                  # --count counts the candidates that pass the conditions: as many as --list gives
        good = count_of(text) == len(got)
    if not good:
        bad_cases += 1
        if bad_cases <= 5: check('random config %d' % k, False, 'rc=%s %s | expected %d, got %s\n%s' % (r.returncode, r.stderr[-200:], len(exp), None if got is None else len(got), text))
check('%d random configurations: --list = the Python model (and --count the number of the list)' % N, bad_cases == 0, '%d different' % bad_cases)

# ---- by hand
def hand(name, text, expected, *args):
    g, r = listed(text, *args); check(name, g is not None and Counter(g) == Counter(expected), (r.returncode, r.stderr[-300:], g[:30] if g else g))
def error(name, text, words):
    r = run(text, mode='--count'); check(name, r.returncode == 2 and all(w in r.stderr for w in words), (r.returncode, r.stderr[-400:]))
hand('sep of a candidate of no piece or of one is the empty text', '[a] {x}\n[b] {y}\n[c] cross(a?, b?)\n  sep {-}\n  where sep = "-"\n', ['x-y'])
hand('the example of the guide: name != surname, name optional', '[name] {anna, bob}\n[surname] {anna, smith}\n[candidate] cross(name?, surname)\n  where name != surname\n', ['annasmith', 'bobanna', 'bobsmith', 'anna', 'smith'])
hand('an absent optional set is the empty text: name != "" means it is there', '[name] {anna, bob}\n[surname] {anna, smith}\n[candidate] cross(name?, surname)\n  where name != ""\n', ['annaanna', 'annasmith', 'bobanna', 'bobsmith'])
hand('the pieces of two sets with the same text are told apart by the name', '[a] {x}\n[b] {x}\n[candidate] cross(a?, b?)\n  where a != ""\n', ['x', 'xx'])
hand('directions both: the piece stays the one of its set', '[a] {x, y}\n[b] {x, z}\n[candidate] cross(a, b)\n  directions both\n  where a != b and len(b) = 1\n', ['yx', 'xz', 'yz', 'xy', 'zx', 'zy'])
hand('a floating set: its piece wherever it is', '[a] {x, y}\n[j] {x, q}\n[candidate] cross(a, floating(j))\n  where j != a\n', ['qx', 'xq', 'xy', 'yx', 'qy', 'yq'])
# L11: the separator and the tail are lines of the candidate: the set that a sep or tail line names is not a piece, and a condition cannot name it (before, the role set could)
error('L11: the set of the separators is not a piece (the rule of a cross: not a component, not a column)', '[a] {x}\n[b] {y}\n[s] {"", -}\n[candidate] cross(a?, b?)\n  sep s\n  where s != ""\n', ["line 6, column 9: 's' is not a value"])
# M3-a: in the where lines of the candidate the words sep and tail are its separator and its tail
hand('M3-a: the tail ! only with the separator - (8 of 12; before M3 with the roles)', '[name] {anna, bob}\n[year] {1990}\n[candidate] cross(name, year)\n  sep {"", "-", "."}\n  tail {"", "!"}\n  where tail = "" or sep = "-"\n',
     ['anna1990', 'anna-1990', 'anna-1990!', 'anna.1990', 'bob1990', 'bob-1990', 'bob-1990!', 'bob.1990'])
hand('M3-a: a piece that contains the separator does not make it the separator (anne-marie)', '[name] {anne-marie, bob}\n[year] {1990}\n[candidate] cross(name, year)\n  sep {"", "."}\n  tail {"", "!"}\n  where tail = "" or sep = "-"\n',
     ['anne-marie1990', 'anne-marie.1990', 'bob1990', 'bob.1990'])
hand('M3-a: one piece has no separator; a set of tails named by sep and tail lines; sep in a list', '[a] {x}\n[b] {1}\n[t] {"", "!"}\n[candidate] cross(a, b?)\n  sep {"", "-"}\n  tail t\n  where sep in {"-"} or tail = "!"\n',
     ['x!', 'x1!', 'x-1', 'x-1!'])
hand('M3-a: one piece has no separator, also in the first cell (whose separator is -)', '[a] {x}\n[b] {1}\n[candidate] cross(a, b?)\n  sep {"-", ""}\n  where sep = "-"\n', ['x-1'])
hand('M3-a: with sep ... at, sep is the separator of the sep lines; "" when every joint takes that of at (CD1)', '[a] {x}\n[b] {1}\n[candidate] cross(a, b)\n  sep {"-", "+"}\n  sep {"/"} at pieces = 2\n  where sep = ""\n', ['x/1'])
hand('M3-a: with sep ... at, sep is the separator of the joints that do not take that of at', '[a] {x}\n[b] {1}\n[c] {2}\n[candidate] cross(a, b, c)\n  sep {"-", "+"}\n  sep {"/"} at pos = 1\n  where sep = "-"\n', ['x/1-2'])
hand('M3-a: sep compared with a piece, len(sep), count(sep, P)', '[a] {x, -, ab}\n[b] {1}\n[candidate] cross(a, b)\n  sep {"", "-", "--"}\n  where a = sep or len(sep) = 2 and count(sep, in {"-"}) = 2\n', ['--1', 'x--1', '---1', 'ab--1'])
hand('M3-a: the words, also when a component is called sep ([sep] is the set)', '[sep] {a, b}\n[x] {1}\n[candidate] cross([sep], x)\n  sep {"", "-"}\n  where [sep] = "a" and sep = "-"\n', ['a-1'])
hand('the piece is the element after the functions of its set', '[a] {ab} uppercase\n[b] {x}\n[candidate] cross(a, b)\n  where a = "AB"\n', ['ABx'])
hand('an alternative: a union gives the element it chose', '[a] {x}\n[u] {p, q} union {r}\n[candidate] cross(a, u)\n  where u != "q"\n', ['xp', 'xr'])
hand('a generated set: range(1, 4) gives the number', '[a] {x}\n[n] range(1, 4)\n[candidate] cross(a, [n])\n  where n >= 2\n', ['x2', 'x3', 'x4'])
hand('a column compared with a number: a text that is not an integer is false', '[n] {5, ab, 12}\n[candidate] cross([n])\n  where n > 6\n', ['12'])
hand('len(name) counts characters', '[a] {ab, é}\n[b] {z}\n[candidate] cross(a, b)\n  where len(a) = 1\n', ['éz'])
hand('like and in on a piece', '[a] {abc, xbc, abd}\n[b] {z}\n[candidate] cross(a, b)\n  where a like "a%" and a in {abc, xbc}\n', ['abcz'])
hand('conditions on pieces and on the whole string: and', '[a] {x, yy}\n[b] {z, ww}\n[candidate] cross(a, b)\n  where len(a) = 2\n  where len >= 4\n', ['yyww'])
hand('a piece in a declared set: name in NAME (the set stays a set, and is not a piece when it is off)', '[a] {x, y, z}\n[tried]! {x, q}\n[candidate] cross(a)\n  where a in tried\n', ['x'])
open(os.path.join(WORK, 'hw.txt'), 'w').write('x\ny\n'); open(os.path.join(WORK, 'ht.txt'), 'w').write('abc\n')
hand('a file set: the piece is the line', '[a] {x, y}\n[w] file(%s)\n[candidate] cross(a, w)\n  where w != "x" and a != w\n' % os.path.join(WORK, 'hw.txt'), ['xy'])
hand('a text(...) set: the substring is the piece', '[a] {x}\n[w] text(%s, min = 1, max = 2)\n[candidate] cross(a, w)\n  where w = "bc"\n' % os.path.join(WORK, 'ht.txt'), ['xbc'])
# ---- count(PIECE, in SET): every predefined set, ASCII and not ASCII pieces, against the reference
PIECES = ['', 'a', 'bcd', 'Hello World', 'x y', 'àéîöü', 'ÀÉÜ', 'ßç', 'Ωλ', '日本', '٣4', '€♠!', 'a1_B', 'éa', 'Zz9', '-+*']
def qq(t): return '"' + t.replace('\\', '\\\\').replace('"', '\\"') + '"'
for cl in CLASSES:
    for op, k in (('>=', 1), ('=', 0), ('>', 1), ('=', 2)):
        want = [t for t in PIECES if t and {'>=': count_class(cl, t) >= k, '=': count_class(cl, t) == k, '>': count_class(cl, t) > k}[op]] if op != '=' or k != 2 else [t for t in PIECES if t and count_class(cl, t) == 2]
        hand('count(n, in %s) %s %d on pieces of every script' % (cl, op, k), '[n]\n' + '{' + ', '.join(qq(t) for t in PIECES if t) + '}\n' + '[candidate] cross(n)\n  where count(n, in %s) %s %d\n' % (cl, op, k), want)
hand('count(n, in {a, e}) and a list with a non-ASCII character', '[n] {"banane", "été", "xyz", "aé"}\n[candidate] cross([n])\n  where count(n, in {a, é}) = 2\n', ['banane', 'été', 'aé'])
hand('count(n, in NAME): a declared set (its elements as listed; off: it is not a piece)', '[v]! {a, e}\n[n] {"abE", "xyz", "ee", "aA", "abe"}\n[candidate] cross([n])\n  where count(n, in v) >= 2\n', ['ee', 'abe'])
hand('count(n, in CLASS) on one of two pieces, with the other one in the same condition', '[n] {ab, xy}\n[m] {ee, zz}\n[candidate] cross([n], m)\n  where count(n, in vowels) + count(m, in vowels) = 3\n', ['abee'])
hand('count(n, in vowels) is true for the piece of an absent optional set as for the empty text', '[n] {ab, xy}\n[m] {z}\n[candidate] cross([n]?, m)\n  where count(n, in letters) = 0\n', ['z'])
hand('count(n, in CLASS) like len(n): the separator and the tail are not pieces', '[a] {x}\n[b] {y}\n[candidate] cross(a, b)\n  sep {"", "-"}\n  tail {"", "!"}\n  where count(a, in letters) = 1 and count(in symbols) = 2\n', ['x-y!'])
hand('count(n, in CLASS) and count(in CLASS) in the same filter: a piece and the whole string', '[n] {ab, ee}\n[m] {zz}\n[candidate] cross([n], m)\n  where count(n, in vowels) = 2 and count(in vowels) = 2\n', ['eezz'])
hand('count(n, in CLASS) with a floating set: the piece wherever it is', '[a] {xy}\n[j] {ee, zz}\n[candidate] cross(a, floating(j))\n  where count(j, in vowels) = 2\n', ['eexy', 'xyee'])
error('count(NAME, in CLASS) with a name that is not a set', '[a] {x}\n[candidate] cross(a)\n  where count(nothing, in vowels) > 0\n', ['count(nothing, ...)', 'not a column'])
error('count(NAME, in CLASS) with a class that is not one', '[a] {x}\n[candidate] cross(a)\n  where count(a, in nothing) > 0\n', ['nothing'])
error('count(NAME, in CLASS) names an ingredient: it is not a piece', '[a] {x}\n[c] cross(a, {1})\n[candidate] cross(c)\n  where count(a, in letters) > 0\n', ["count(a, ...): 'a' is not a column of the cross"])
# ---- the errors
# L49: a condition that names a piece and the whole text is checked on the finished candidate
hand('L49: a piece or the whole text', '[name] {anna, bob}\n[surname] {anna, smith}\n[candidate] cross(name, surname)\n  where name = "anna" or len > 7\n', ['annaanna', 'annasmith', 'bobsmith'])
hand('L49: with an optional piece, a separator, inside not', '[n] {anna, bob}\n[y] {1990, 12}\n[candidate] cross(n, y?)\n  sep {"", "-"}\n  where not (n = "bob" and len < 7)\n',
     ['anna', 'anna1990', 'anna-1990', 'anna12', 'anna-12', 'bob1990', 'bob-1990'])
hand('L49: len(piece) against len, with the functions of the candidate (the whole text after them)', '[a] {ab, abc}\n[b] {x, yz}\n[candidate] cross(a, b) uppercase only\n  where len(a) * 2 = len or like "%Z"\n',
     ['ABYZ', 'ABCYZ'])
hand('L49: with sep and tail (M3-a)', '[a] {x}\n[b] {1}\n[candidate] cross(a, b)\n  sep {"", "-"}\n  tail {"", "!"}\n  where sep = "-" or like "%!"\n', ['x1!', 'x-1', 'x-1!'])
error('an ingredient is not a piece', '[a] {x}\n[c] cross(a, {1})\n[candidate] cross(c)\n  where a != "y"\n', ["'a' is not a value"])
error('a set that is off is not a piece', '[a] {x}\n[b]! {y}\n[candidate] cross(a)\n  where b != a\n', ["'b' is not a value"])
error('an unknown name', '[a] {x}\n[candidate] cross(a)\n  where nothing = a\n', ["unknown name 'nothing'"])
error('a name that is not a condition: where a', '[a] {x}\n[candidate] cross(a)\n  where a\n', ['expected a condition'])
# ---- --count and the information for a device
c0 = count_of('[a] {x, y}\n[b] {z}\n\n[candidate] cross(a?, b)'); c1 = count_of('[a] {x, y}\n[b] {z}\n[candidate] cross(a?, b)\n  where a != "x"\n')
l1 = listed('[a] {x, y}\n[b] {z}\n[candidate] cross(a?, b)\n  where a != "x"\n')[0]; l2 = listed('[a] {x, y}\n[b] {z}\n[candidate] cross(a?, b)\n  where len >= 3 and count(in digits) = 0\n')[0]
check('--count counts the candidates that pass a condition on pieces, and on the whole string: the number of the list, less than without them', c0 is not None and c1 == len(l1) and c1 < c0 and count_of('[a] {x, y}\n[b] {z}\n[candidate] cross(a?, b)\n  where len >= 3 and count(in digits) = 0\n') == len(l2) < c0, (c0, c1, l1, l2))
# E20: a set written in parentheses in a chain of [@renders] is not a piece of the candidates (before, it entered them on its own)
for name, text, want in (('[@renders]', '[a] {ab}\n[@renders]\npad(count(in ({a} union {b})) + 3, "0")\n', ['ab']), ('[@renders], in parentheses', '[a] {ab}\n[@renders]\npad(count(in ({a} uppercase)) + 3, "0")\n', ['ab'])):
    got, r = listed(text); c = count_of(text)
    check('E20: a set in parentheses in a chain of %s is not a piece' % name, got == want and c == len(want), (got, c, r.stderr[-300:]))
# ---- the candidate with in NAME on the whole string: the set NAME is read (before, the list was empty: 'in' dropped everything and 'not in' kept everything)
TRIED = '[tried] {abcd, cdef}\n[a] {ab, cd, ef}\n[b] {cd, ef}\n'
for cond, want in (('in tried', ['abcd', 'cdef']), ('not in tried', ['abef', 'cdcd', 'efcd', 'efef']), ('in tried and len = 4', ['abcd', 'cdef']), ('not in tried and not in {abef}', ['cdcd', 'efcd', 'efef'])):
    got, r = listed(TRIED + '[candidate] cross(a, b)\n  where %s\n' % cond)
    check('the candidate where %s on the whole string' % cond, got is not None and sorted(got) == sorted(want), (got, r.stderr[-300:]))
# I3: in the candidate a set named in a condition is always an ingredient, also when a piece is compared with it (before, 'name in t' kept t as a piece: annaanna)
for cond, want in (('in t', ['anna']), ('not in t', ['bob']), ('name in t', ['anna']), ('name not in t', ['bob']), ('count(in t) >= 1', ['anna'])):
    got, r = listed('[name] {anna, bob}\n[t] {anna, nn}\n[candidate] cross(name)\n  where %s\n' % cond)
    check('I3: the candidate where %s: t is not a piece' % cond, got is not None and sorted(got) == sorted(want), (got, r.stderr[-300:]))
# the conditions on the pieces cut the walk also when the candidate has functions: 10^13 concatenations, 3 of them kept, in a moment
BIG = ''.join('[%s] range(10001, 20000)\n' % x for x in 'ab') + '[d] range(1, 100000)\n[candidate] cross(a, b, d)\n'
for steps in ('  where a = 10007 and b = 10009 and d <= 3\n  reverse only\n', '  reverse only\n  where a = 10007 and b = 10009 and d <= 3\n', '  where a = b and a = 10007 and d <= 3 and like "%7%"\n  reverse only\n'):
    try: got, r = listed(BIG + steps, '--threads', '1')
    except subprocess.TimeoutExpired as e: got, r = None, e
    y = '10007' if 'a = b' in steps else '10009'
    check('the conditions on the pieces are checked early also with functions: ' + ' '.join(steps.split()), got is not None and sorted(got) == sorted(('10007' + y + x)[::-1] for x in '123'), (got, r))
    if got is None: break                                              # (one wait is enough)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
