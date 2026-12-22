#!/usr/bin/env python3
# Usage: python3 tests/t_utf8.py <stringmosaic> [SEED] [N]
# 2.12: the functions that MODIFY the text of an element (remove, swap, swapany, change, case, cap, reverse) work on CHARACTERS, not bytes, when the element is UTF-8
# (before: reverse split characters into invalid sequences, case did not touch accented letters, remove could remove half a character). For random sets with accented,
# Greek and Cyrillic letters and random title options, the candidates printed by --list must coincide EXACTLY with those of a separately written Python reference
# (Python str = characters). The min/max lengths stay in bytes (they are those of the candidate).
import os, sys, subprocess, tempfile, random
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 200
WORK = tempfile.mkdtemp(prefix='utf8_'); rnd = random.Random(SEED)
ALF = list('abcdeiostxAEIOST12') + list('àèéìòùÀÈÉçÇñÑöÜäåøæœŒžšłŁÿŸ') + list('αβγδΩΣ') + list('приветЁЖё')
LEET = {'a': '4', 'e': '3', 'i': '1', 'o': '0', 's': '5', 't': '7'}
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + note[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond

def lo(c): r = c.lower(); return r if len(r) == 1 else c
def up(c): r = c.upper(); return r if len(r) == 1 else c
def subseqs(s, k):
    res = set()
    def rec(i, acc, b):
        if i == len(s): res.add(acc); return
        rec(i + 1, acc + s[i], b)
        if b > 0: rec(i + 1, acc, b - 1)
    rec(0, '', k); return res
def leets(s):
    res = set()
    def rec(i, acc):
        if i == len(s): res.add(acc); return
        rec(i + 1, acc + s[i])
        if s[i].lower() in LEET: rec(i + 1, acc + LEET[s[i].lower()])
    rec(0, ''); return res
def changes(s, k, chars):
    res = set()
    def rec(i, acc, b):
        if i == len(s): res.add(acc); return
        rec(i + 1, acc + s[i], b)
        if b > 0:
            for c in chars:
                if c != s[i]: rec(i + 1, acc + c, b - 1)
    rec(0, '', k); return res
def swaps(cur, k, anyp):
    seen = set(cur); frontier = list(cur)
    for _ in range(k):
        new = []
        for s in frontier:
            n = len(s)
            for p in range(n):
                for q in range(p + 1, n if anyp else min(p + 2, n)):
                    if s[p] == s[q]: continue
                    t = list(s); t[p], t[q] = t[q], t[p]; t = ''.join(t)
                    if t not in seen: seen.add(t); new.append(t)
        frontier = new
    return seen
def pipeline(seeds, o):
    cur = set(seeds)
    cur = set().union(*[subseqs(s, o['remove']) for s in cur])
    if o['swap']: cur = swaps(cur, o['swap'], False)
    if o['swapany']: cur = swaps(cur, o['swapany'], True)
    if o['leet']: cur = set().union(*[leets(s) for s in cur])
    if o['change'] and o['chars']: cur = set().union(*[changes(s, o['change'], o['chars']) for s in cur])
    if o['case']: cur = cur | {''.join(lo(c) for c in s) for s in cur} | {''.join(up(c) for c in s) for s in cur}
    if o['cap']: cur = cur | {(up(s[0]) + ''.join(lo(c) for c in s[1:])) if s else s for s in cur}
    if o['rev']: cur = cur | {s[::-1] for s in cur}
    cur.discard('')
    if o['min']: cur = {s for s in cur if len(s.encode()) >= o['min']}
    if o['max']: cur = {s for s in cur if len(s.encode()) <= o['max']}
    return cur

def case_text(seeds, o):
    h = '[a] {' + ', '.join(seeds) + '}'
    if o['remove']: h += ' remove(0, %d)' % o['remove']
    if o['swap']: h += ' swap(0, %d, 1)' % o['swap']                  # adjacent swaps
    if o['swapany']: h += ' swap(0, %d)' % o['swapany']                  # swaps at any distance
    if o['leet']: h += ' leet(0, 1000)'
    if o['change'] and o['chars']: h += ' change(0, %d, {%s})' % (o['change'], o['spec'])
    if o['case']: h += ' lowercase uppercase'
    if o['cap']: h += ' capitalize'
    if o['rev']: h += ' reverse'
    if o['min']: h += ' where(bytes >= %d)' % o['min']
    if o['max']: h += ' where(bytes <= %d)' % o['max']
    return h + '\n'

def unescape(line):                       # --list prints \\ \n \r \t and \xHH for non-printable or non-ASCII bytes
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
def lines(r): return set(unescape(l) for l in r.stdout.split('\n') if l)
def run(text):
    p = os.path.join(WORK, 'sets.txt'); open(p, 'wb').write((text).encode('utf-8'))
    r = subprocess.run([TOOL, '--sets', p, '--list', '100000000', '--quiet'], capture_output=True, errors='surrogateescape', timeout=300, cwd=WORK)
    return r

def cands(ss): return set(x for x in ss if x)                     # --list prints the empty text as an empty line (B4b-5): the comparisons leave it out
# a hand-written case for each function
hand = [
    ('reverse by characters', '[a] {città} reverse', {'città', 'àttic'}),
    ('case', '[a] {città} lowercase uppercase', {'città', 'CITTÀ'}),
    ('cap', '[a] {ÉCOLE, привет} capitalize', {'ÉCOLE', 'École', 'привет', 'Привет'}),
    ('remove 1', '[a] {èé} remove(0, 1)', {'èé', 'è', 'é'}),
    ('swap 1', '[a] {àb} swap(0, 1, 1)', {'àb', 'bà'}),
    ('change with UTF-8 characters', '[a] {ae} change(0, 1, {è, é})', {'ae', 'aè', 'aé', 'èe', 'ée'}),
    ('change with a space and a comma', '[a] {ab} change(0, 1, {" ", ","})', {'ab', 'a ', 'a,', ' b', ',b'}),
    ('change 9 (the cap used to be 8)', '[a] {ab} change(0, 9, {x})', {'ab', 'ax', 'xb', 'xx'}),
]
for name, txt, want in hand:
    r = run(txt); got = lines(r)
    check(name, r.returncode == 0 and got == cands(want), '%s rc=%d %s' % (sorted(got), r.returncode, r.stderr[-200:]))

# INVALID UTF-8 sequences (overlong, surrogates, beyond U+10FFFF): every byte is a character on its own (as before 2.12), never a 3-4 byte unit
def runb(raw):
    p = os.path.join(WORK, 'insb.txt'); open(p, 'wb').write(raw)
    return subprocess.run([TOOL, '--sets', p, '--list', '100000', '--quiet'], capture_output=True, errors='surrogateescape', timeout=300, cwd=WORK)
def bs(b): return b.decode('utf-8', 'surrogateescape')
for name, raw, want in (
    ('remove 1 on an overlong E0 80 80', b'[a] {\xe0\x80\x80x} remove(0, 1)\n', {b'\xe0\x80\x80x', b'\x80\x80x', b'\xe0\x80x', b'\xe0\x80\x80'}),
    ('reverse on a surrogate ED A0 80', b'[a] {\xed\xa0\x80x} reverse\n', {b'\xed\xa0\x80x', b'x\x80\xa0\xed'}),
    ("case on an overlong 'A' (E0 81 81): no invented candidate", b'[a] {\xe0\x81\x81} lowercase uppercase\n', {b'\xe0\x81\x81'}),
    ('swap 1 on F4 90 80 80 (beyond U+10FFFF)', b'[a] {\xf4\x90\x80\x80} swap(0, 1, 1)\n', {b'\xf4\x90\x80\x80', b'\x90\xf4\x80\x80', b'\xf4\x80\x90\x80', b'\xf4\x90\x80\x80'}),
    ('remove 1 on a valid 3-byte character (U+20AC) and a 4-byte one (U+1F600)', b'[a] {\xe2\x82\xac\xf0\x9f\x98\x80} remove(0, 1)\n', {b'\xe2\x82\xac\xf0\x9f\x98\x80', b'\xe2\x82\xac', b'\xf0\x9f\x98\x80'}),
):
    r = runb(raw); got = lines(r); exp = set(bs(x) for x in want)
    check(name, r.returncode == 0 and got == exp, '%s expected %s rc=%d %s' % (sorted(got), sorted(exp), r.returncode, r.stderr[-120:]))

# random cases against the reference
nfail = 0
for i in range(N):
    seeds = []
    for _ in range(rnd.randint(1, 4)):
        s = ''.join(rnd.choice(ALF) for _ in range(rnd.randint(1, 5)))
        if s not in seeds: seeds.append(s)
    chars = []; spec = ''
    if rnd.random() < 0.5:
        for _ in range(rnd.randint(1, 4)):
            c = rnd.choice(ALF + [' ', ','])
            if c not in chars: chars.append(c)
        spec = ', '.join('" "' if c == ' ' else ('","' if c == ',' else c) for c in chars)
    o = {'remove': rnd.choice([0, 0, 1, 2]), 'swap': rnd.choice([0, 0, 1]), 'swapany': rnd.choice([0, 0, 1]), 'leet': rnd.random() < 0.3,
         'change': rnd.choice([1, 2]) if chars else 0, 'chars': chars, 'spec': spec, 'case': rnd.random() < 0.5, 'cap': rnd.random() < 0.4, 'rev': rnd.random() < 0.5,
         'min': rnd.choice([0, 0, 3]), 'max': rnd.choice([0, 0, 0, 7])}
    want = cands(pipeline(seeds, o))
    r = run(case_text(seeds, o)); got = lines(r)
    if r.returncode != 0 or got != want:
        nfail += 1
        if nfail <= 3: check('random case %d' % i, False, 'text=%r\n expected-but-not-seen=%s\n seen-but-not-expected=%s rc=%d %s' % (case_text(seeds, o), sorted(want - got)[:6], sorted(got - want)[:6], r.returncode, r.stderr[-150:]))
check('%d random sets with accented, Greek and Cyrillic letters against the Python reference' % N, nfail == 0, '%d different cases' % nfail)
print('utf8: %d OK, %d FAIL' % (ok, bad))
sys.exit(1 if bad else 0)
