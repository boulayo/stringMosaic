#!/usr/bin/env python3
# Usage: python3 tests/t_count.py <stringmosaic>
# count(P) in the conditions on the text (where, on, the groups and rules of the pools): how many PIECES of the text satisfy P: in {a, e}, in range(0, 9), in vowels, and, or, not, brackets.
# The pieces: at every point the longest element of the sets that matches there, otherwise one character (a character that is in no set is still a piece: count(not in {a, e})).
# Every expression is compared with a Python model on a list of words; then the predefined set consonants (the letters that are not vowels: ASCII, lower case) and its extended
# version, the errors and the use inside a pool.
import os, sys, subprocess, tempfile, random, codecs
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='count_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def run(text, *args):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p, '--quiet'] + list(args), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)
def dec(l): return codecs.escape_decode(l.encode('utf-8'))[0].decode('utf-8')
def listed(r): return sorted(dec(l) for l in r.stdout.split('\n') if l)

# the model: expression = ('set', [elements]) | ('and', a, b) | ('or', a, b) | ('not', a)
def elems(e):
    if e[0] == 'set': return set(e[1])
    return set().union(*[elems(x) for x in e[1:]])
def val(e, piece):
    if e[0] == 'set': return piece in e[1]
    if e[0] == 'and': return val(e[1], piece) and val(e[2], piece)
    if e[0] == 'or': return val(e[1], piece) or val(e[2], piece)
    return not val(e[1], piece)
def count(e, text):
    dic = sorted(elems(e), key=lambda x: (-len(x), x)); i = 0; c = 0
    while i < len(text):
        hit = next((d for d in dic if text.startswith(d, i)), None)
        if hit: c += val(e, hit); i += len(hit)
        else: c += val(e, None); i += 1
    return c
def txt(e):
    if e[0] == 'set': return 'in {' + ', '.join(e[1]) + '}'
    if e[0] == 'not': return 'not (' + txt(e[1]) + ')'
    return '(' + txt(e[1]) + ' %s ' % e[0] + txt(e[2]) + ')'
def elem(w): return '"%s"' % w if w[0] in '%_' else w

WORDS = ['data', 'rose', 'ten', 'bbb', 'aeiou', 'sky', 'babbeccibbeba', 'bebe', 'ci', 'ab12', 'x9y8z', 'datas', 'éclair', 'àbc', 'a♠b♠', '♠♠', 'zzz', 'aaa', 'be', 'bbe', 'cici', 'eee', 'Data', '123', 'a1b2c3']
SETS = [['a', 'e', 'i', 'o', 'u'], ['b', 'be', 'ci'], ['a'], ['e', 'é'], ['♠'], ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9'], ['be'], ['b', 'bb'], ['a', 'b', 'c']]
rnd = random.Random(7)
def rexpr(d):
    if d == 0 or rnd.random() < 0.4: return ('set', rnd.choice(SETS))
    k = rnd.choice(['and', 'or', 'not'])
    return ('not', rexpr(d - 1)) if k == 'not' else (k, rexpr(d - 1), rexpr(d - 1))
EXPRS = [('set', s) for s in SETS] + [rexpr(2) for _ in range(30)]
MANY = sorted({w[i:i + k] for w in ('babbeccibbeba', 'éclair', 'a♠b♠', 'x9y8z') for k in (2, 3, 4) for i in range(len(w) - k + 1)})   # CI: many pieces that share their first byte
EXPRS += [('set', MANY), ('or', ('set', MANY), ('set', SETS[0]))]
for e in EXPRS:
    for op, f in (('>=', lambda c, k: c >= k), ('=', lambda c, k: c == k)):
        k = rnd.choice([1, 2, 3])
        r = run('[a] where(count(%s) %s %d)\n' % (txt(e), op, k) + '{' + ', '.join(elem(w) for w in WORDS) + '}\n', '--list', '1000')
        exp = sorted(w for w in WORDS if f(count(e, w), k))
        check('count(%s) %s %d' % (txt(e), op, k), listed(r) == exp or (not exp and r.returncode == 2 and 'no elements left' in r.stderr), (r.returncode, listed(r), exp, r.stderr[-200:]))

# the forms of the language
r = run('[a] where(count(in range(a, b)) = 2) {abc, cab, xyz, bad, xxa}\n', '--list', '10'); check('range(a, b) without braces', listed(r) == ['abc', 'bad', 'cab'], listed(r))
r = run('[a] where(count(in {a} and not in {a}) = 0) {ab}\n', '--list', '10'); check('and, not', listed(r) == ['ab'], listed(r))
r = run('[a] where(count(in {ab, abc, cd}) = 1) {abcd, abd, cdab}\n', '--list', '10'); check('the longest piece wins among the pieces of several characters (abcd is abc and d, not ab and cd)', listed(r) == ['abcd', 'abd'], listed(r))
r = run('[a] where(count(in {a, e} or in range(0, 9)) = 2) {a1, ae, 12, zz}\n', '--list', '10'); check('or between two sets', listed(r) == ['12', 'a1', 'ae'], listed(r))
r = run('[a] (a_src where(not (count(in {a}) >= 1))) union (a_src where((count(in {a}) >= 1)) reverse)\n[a_src] {ab, cd, aa}\n', '--list', '10'); check('on count(...)', listed(r) == sorted(['ab', 'ba', 'cd', 'aa']), listed(r))
r = run('[w] {data, cake, taco, rose}\n[h] pick 1 from w\n  where count(count(in {a}) >= 2) >= 1\n', '--list', '10'); check('a group of a pool', listed(r) == ['data'], listed(r))
r = run('[a] where(COUNT(IN {a}) >= 1) {ab, cd}\n', '--list', '10'); check('the word count in capital letters', listed(r) == ['ab'], (listed(r), r.stderr[-200:]))

# a byte that is not valid UTF-8 is not a piece
open(os.path.join(WORK, 'bad.txt'), 'wb').write(b'[a] where(count(not in {a}) = 1) file(badd.txt)\n'); open(os.path.join(WORK, 'badd.txt'), 'wb').write(b'a\x80b\nab\naxb\n')
r = subprocess.run([TOOL, '--sets', os.path.join(WORK, 'bad.txt'), '--quiet', '--list', '10'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=60)
check('an invalid byte is not a piece', [l for l in r.stdout.split('\n') if l] == ['a\\x80b', 'ab'], r.stdout[-200:])

# the predefined sets (G6): consonants = the letters from a to z that are not vowels; the capitals with the function; consonantsExt = the lower case letters of every script
ASC = ['road', 'ugly', 'rose', 'book', 'AEIOU', 'xyz', 'Y', 'a1b2', 'q-w', 'hello', 'WORLD']
for k in (0, 1, 2, 3, 4):
    for cons, upper in (('consonants', False), ('(consonants uppercase)', True)):
        r = run('[a] where(count(in %s) = %d)\n' % (cons, k) + '{' + ', '.join(ASC) + '}\n', '--list', '100')
        exp = sorted(w for w in ASC if sum((c.lower() if upper else c) in 'bcdfghjklmnpqrstvwxyz' for c in w) == k)
        check('%s = %d' % (cons, k), listed(r) == exp or (not exp and r.returncode == 2), (listed(r), exp))
UNI = ['éclair', 'àbc', 'ñandú', 'über', 'ça', 'ïo', 'a♠b', 'ø', '日本']
r = run('[a] where(count(in consonantsExt) = count(in lettersExt) - count(in vowelsExt))\n' + '{' + ', '.join(UNI) + '}\n', '--list', '100'); check('consonantsExt = the lower case letters - vowelsExt (accents); lettersExt has the scripts without case too (G1b-b)', listed(r) == sorted(set(UNI) - {'日本'}), listed(r))
r = run('[a] where(count(in consonantsExt) = 2) {éclair, àbc, ñandú, über}\n', '--list', '100'); check('consonantsExt has the consonants with accents', listed(r) == sorted(['àbc', 'über']), listed(r))
r = run('[a] where(count(in consonants) = 2) {éclair, àbc, ñandú, über}\n', '--list', '100'); check('consonants is a to z: ñ is not one of them', listed(r) == sorted(['àbc', 'ñandú', 'über']), listed(r))

# RL21-u: a piece is an object like those of a pick, and P a condition like the others on it: its text (len, bytes, like, matches, the sets), true, case, its place pos
# and the number of pieces n; what counts or adds up (count, sum ...) and what describes a pick or a list (seg, idx ...) is not about a piece
for name, text, exp in (
        ('count(true) is the number of pieces', '[a] where(count(true) = 3) {abc, ab, xyz}\n', ['abc', 'xyz']),
        ('count(len ...): the pieces of several characters', '[a] classes(T = in {ab}) where(count(len = 2) = 1) {xaby, xy, abab}\n', ['xaby']),
        ('count(bytes ...): a piece is a character', '[a] where(count(bytes = 2) = 1) {àb, ab, èé}\n', ['àb']),
        ('count(like ...) on the parts between separators', '[a] units("-") where(count(like "a%") = 2) {anna-bob-al, x-y, ab-a}\n', ['ab-a', 'anna-bob-al']),
        ('count(matches ...) on the parts between separators', '[a] units("-") where(count(matches "^[0-9]+$") >= 2) {12-ab-3, 1-x}\n', ['12-ab-3']),
        ('count(case ...)', '[a] where(count(case when in vowels then 2 else 1 end = 2) = 2) {abe, ab, aei}\n', ['abe']),
        ('count(not like ... and pos ...)', '[a] units("-") where(count(not like "%x%" and pos > 1) = 1) {x-a-x, x-a-b, a-x}\n', ['x-a-x']),
        ('a class with len and like', '[a] units("-") classes(L = len > 2 and not like "b%") extract(count(in L) = 1) only {anna-bob-al, beta-gamma}\n', ['anna', 'gamma']),
        ('pos in a declared set of numbers', '[k] {1, 3}\n[a] classes(O = pos in k) extract(count(in O) = all) only {abcd}\n', ['ac']),
        ('a class in a union after in', '[a] classes(V = in vowels, W = in (V union {x})) extract(count(in W) = all) only {axbe}\n', ['axe']),
        ('in a pick, the pieces of an object', '[w] {a-b, ab-cd-ef, xy}\n[h] pick 1 from w\n  where count(count(true) = 2) = 1\n', ['xy'])):
    r = run(text, '--list', '100'); check(name, listed(r) == sorted(exp), (listed(r), r.stderr[-300:]))
for cond, msg in (('count(count(in {a}) >= 1) >= 1', 'count() is not allowed in a condition on a piece of a text'), ('count(sum(1) > 0) >= 1', 'sum() is not allowed in a condition on a piece of a text'),
                  ('count(seg = 1) >= 1', "'seg' is not allowed in a condition on a piece of a text"), ('count(idx = 1) >= 1', "'idx' is not allowed in a condition on a piece of a text"),
                  ('count(len) >= 1', 'a condition is expected, not a number'), ('count(pos - 1 in vowels) >= 1', 'is not a number')):
    r = run('[a] where(%s) {ab}\n' % cond, '--count'); check('not about a piece: ' + cond, r.returncode == 2 and msg in r.stderr, r.stderr[-300:])

# errors
for name, cond, msg in (('no set', 'count(in abc) >= 1', 'is not a set'), ('empty element', 'count(in {a, ""}) >= 1', 'cannot be empty'), ('unclosed brace', 'count(in {a) >= 1', None), ('missing )', 'count(in {a} >= 1', None)):
    r = run('[a] where(%s) {ab}\n' % cond, '--count'); check('error: ' + name, r.returncode == 2 and (msg is None or msg in r.stderr), r.stderr[-300:])
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
