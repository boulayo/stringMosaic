#!/usr/bin/env python3
# Usage: python3 tests/t_lenargs.py <stringmosaic>
# The numbers of the functions as calculations on the element (SETS_GUIDE § 3.4): len, bytes, count(...), + - * / %, in EVERY integer argument of every function of the sets and of
# [@renders]; the values outside the field of a function (nothing for that element; rotate, pad and interleave give it as it is); left(n) / right(n) and left / right (min, max); the third argument of substring (the error of too many arguments);
# left(len / 2) and right(len - len / 2), the two halves (L50: first_half and second_half are no longer words); the errors of [@renders]; a set in parentheses as the last argument of change and insert.
# The method: for words of different lengths (ASCII and UTF-8) the candidates of a function written with a calculation must be those that the same function written with the number that the calculation
# gives for each length (run on its own, the module's own code for a plain number), or a Python model when there is no such number (out of the field).
import os, re, sys, subprocess, tempfile
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='lenargs_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8', newline='').write(text); return p
def run(args, timeout=300):
    return subprocess.run([TOOL] + args, capture_output=True, text=True, errors='replace', cwd=WORK, timeout=timeout)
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
def lst(text):
    r = run(['--sets', w('s.txt', text), '--list', '1000000', '--quiet'])
    return r, sorted(set(unescape(l) for l in r.stdout.splitlines()))
def cnt(text):
    r = run(['--sets', w('c.txt', text), '--count', '--quiet']); return r
WORDS = ['a', 'ab', 'abc', 'abcd', 'abcde', 'abcdef', 'abcdefg', 'èsito', '♠x♥', 'a1b22', 'x9', 'ñandú-Çé', 'Hello', 'sat']
def body(words): return '{' + ', '.join(words) + '}\n'
def by_len(words):
    g = {}
    for x in words: g.setdefault(len(x), []).append(x)
    return g

# ---------------------------------------------------------------- the same as the plain number, for each length
def vs_const(name, dyn, const, tail='', words=WORDS):
    """dyn: the function written with the calculation; const(L): the same with the number it gives for L characters, '' when it is a length 0 (B4b-6: the empty text), or None
    when the value is outside the field of the function. The elements without a value: they stay (every function adds its results, H5-u), with only they give nothing."""
    r, got = lst('[a] %s%s\n%s' % (dyn, tail, body(words)))
    want = set()
    for L, ws in by_len(words).items():
        c = const(L)
        if not c:
            if ' only' not in tail: want.update(ws)
            if c == '': want.add('')
            continue
        r2, g2 = lst('[a] %s%s\n%s' % (c, tail, body(ws)))
        if r2.returncode != 0: check(name + ': the plain number runs', False, r2.stderr[-300:]); return
        want.update(g2)
    check(name, r.returncode == 0 and got == sorted(want), (r.stderr[-300:], sorted(set(got) ^ want)[:8]))
vs_const('pad(len + 2, x)', 'pad(len + 2, x)', lambda L: 'pad(%d, x)' % (L + 2))
vs_const('pad(-(len + 1), 0) only', 'pad(-(len + 1), 0)', lambda L: 'pad(%d, 0)' % -(L + 1), ' only')
vs_const('pad(len * 2 - 3, y): short ones stay as they are', 'pad(len * 2 - 3, y)', lambda L: 'pad(%d, y)' % (L * 2 - 3) if L * 2 - 3 != 0 else None)
vs_const('rotate(len / 2)', 'rotate(len / 2)', lambda L: 'rotate(%d)' % (L // 2) if L // 2 else None)
vs_const('rotate(-len / 2) only', 'rotate(-len / 2)', lambda L: 'rotate(%d)' % -(L // 2) if L // 2 else 'rotate(1)', ' only')   # (L58: / truncates toward zero: one character gives rotate(0), which leaves it as it is also with only)
vs_const('rotate(len % 3 - 1)', 'rotate(len % 3 - 1)', lambda L: 'rotate(%d)' % (L % 3 - 1) if L % 3 - 1 else None)
vs_const('repeat(len)', 'repeat(len)', lambda L: 'repeat(%d)' % L if L >= 2 else None)
vs_const('repeat(2, len) only', 'repeat(2, len)', lambda L: 'repeat(2, %d)' % L if L >= 2 else None, ' only')
vs_const('repeat(len / 2 + 1, 3)', 'repeat(len / 2 + 1, 3)', lambda L: 'repeat(%d, 3)' % (L // 2 + 1) if 2 <= L // 2 + 1 <= 3 else None)
vs_const('interleave(len / 2, -)', 'interleave(len / 2, "-")', lambda L: 'interleave(%d, "-")' % (L // 2) if L // 2 >= 1 else None)
vs_const('remove(len - 1)', 'remove(len - 1)', lambda L: 'remove(%d)' % (L - 1) if L - 1 >= 1 else None)
vs_const('remove(1, len / 2) only', 'remove(1, len / 2)', lambda L: 'remove(1, %d)' % (L // 2) if L // 2 >= 1 else None, ' only')
vs_const('remove(len / 2, len)', 'remove(len / 2, len)', lambda L: 'remove(%d, %d)' % (L // 2, L), '')
vs_const('swap(1, 1, len - 1)', 'swap(1, 1, len - 1)', lambda L: 'swap(1, 1, %d)' % (L - 1) if L - 1 >= 1 else None)
vs_const('swap(len / 2, len / 2, 2)', 'swap(len / 2, len / 2, 2)', lambda L: 'swap(%d, %d, 2)' % (L // 2, L // 2) if L // 2 >= 1 else None)
vs_const('swap(len - 2) any distance', 'swap(len - 2)', lambda L: 'swap(%d)' % (L - 2) if L - 2 >= 1 else None)
vs_const('swapcase(len - 2)', 'swapcase(len - 2)', lambda L: 'swapcase(%d)' % (L - 2) if L - 2 >= 1 else None)
vs_const('swapcase(1, len / 2) only', 'swapcase(1, len / 2)', lambda L: 'swapcase(1, %d)' % (L // 2) if L // 2 >= 1 else None, ' only')
vs_const('leet(len - 1)', 'leet(len - 1)', lambda L: 'leet(%d)' % (L - 1) if L - 1 >= 1 else None)
vs_const('leet(1, len / 2)', 'leet(1, len / 2)', lambda L: 'leet(1, %d)' % (L // 2) if L // 2 >= 1 else None)
vs_const('change(len / 2, {x})', 'change(len / 2, {x})', lambda L: 'change(%d, {x})' % (L // 2) if L // 2 >= 1 else None)
vs_const('change(1, len / 2, {x, y}) only', 'change(1, len / 2, {x, y})', lambda L: 'change(1, %d, {x, y})' % (L // 2) if L // 2 >= 1 else None, ' only')
vs_const('insert(len / 3, {x})', 'insert(len / 3, {x})', lambda L: 'insert(%d, {x})' % (L // 3) if L // 3 >= 1 else None, '', ['a', 'abc', 'abcd', 'abcdef', 'èsito'])
vs_const('insert(len): over 8 is outside the field', 'insert(len, {x})', lambda L: 'insert(%d, {x})' % L if L <= 8 else None, '', ['a', 'ab', 'abcdefghij'])
vs_const('replace(len / 2, {a => A, e => E})', 'replace(len / 2, {a => A, e => E})', lambda L: 'replace(%d, {a => A, e => E})' % (L // 2) if L // 2 >= 1 else None, '', ['aaaa', 'abea', 'ea', 'a', 'aeaeae'])
vs_const('replace(1, len, {a => A}) min 1', 'replace(1, len, {a => A})', lambda L: 'replace(1, %d, {a => A})' % L, '', ['aaaa', 'ba', 'bb', 'a'])
vs_const('substring(len / 2, len / 2) only', 'substring(len / 2, len / 2)', lambda L: 'substring(%d, %d)' % (L // 2, L // 2) if L // 2 >= 1 else '', ' only')
vs_const('H5-u: substring(len / 2, len / 2): the element stays', 'substring(len / 2, len / 2)', lambda L: 'substring(%d, %d)' % (L // 2, L // 2) if L // 2 >= 1 else '')
vs_const('substring(2, len - 1)', 'substring(2, len - 1)', lambda L: 'substring(2, %d)' % (L - 1) if L - 1 >= 2 else None)
vs_const('left(len / 2) only', 'left(len / 2)', lambda L: 'left(%d)' % (L // 2) if L // 2 >= 1 else '', ' only')
vs_const('H5-u: left(len / 2): the element stays', 'left(len / 2)', lambda L: 'left(%d)' % (L // 2) if L // 2 >= 1 else '')
vs_const('right(len / 2 + 1)', 'right(len / 2 + 1)', lambda L: 'right(%d)' % (L // 2 + 1))
vs_const('left(1, len - 1) only', 'left(1, len - 1)', lambda L: 'left(1, %d)' % (L - 1) if L - 1 >= 1 else None, ' only')
vs_const('H5-u: left(1, len - 1)', 'left(1, len - 1)', lambda L: 'left(1, %d)' % (L - 1) if L - 1 >= 1 else None)

# ---------------------------------------------------------------- the properties of the element: bytes, count(...)
def digits(s): return sum(c.isdigit() and c.isascii() for c in s)
def vowels(s): return sum(c in 'aeiouAEIOU' for c in s)
DW = ['ab12', 'x9', '007', 'abc', 'q1w2e3']
r, got = lst('[a] pad(count(in digits) + 2, 0) only\n' + body(DW))
check('pad(count(in digits) + 2, 0)', r.returncode == 0 and got == sorted(set((x + '0' * max(digits(x) + 2 - len(x), 0)) for x in DW)), (r.stderr[-200:], got))
r, got = lst('[a] left(len - count(in digits)) only\n' + body(DW))
check('left(len - count(in digits)): 0 is the empty text (B4b-6)', r.returncode == 0 and got == sorted(set(x[:len(x) - digits(x)] for x in DW)), (r.stderr[-200:], got))
r, got = lst('[a] right(count(in {a, e, i, o, u}) + 1) only\n' + body(['diana', 'sky', 'queue', 'a']))
check('right(count(in {a, e, i, o, u}) + 1): longer than the element, the whole element', r.returncode == 0 and got == sorted(set(x[len(x) - min(vowels(x) + 1, len(x)):] for x in ['diana', 'sky', 'queue', 'a'])), (r.stderr[-200:], got))
r, got = lst('[a] left(bytes / 2) only\n' + body(['èè', 'ab', 'abcd', 'èabc']))     # bytes: 4, 2, 4, 5 -> 2, 1, 2, 2 characters
check('left(bytes / 2): bytes, not characters', r.returncode == 0 and got == sorted({'èè'[:2], 'a', 'ab', 'èa'}), (r.stderr[-200:], got))
r, got = lst('[a] rotate(count(in vowels)) only\n' + body(['diana', 'sky']))
check('rotate(count(in vowels)) only: the one with no value stays as it is, as in [@renders]', r.returncode == 0 and got == ['nadia', 'sky'], got)
for fn, words, want in (('rotate(len / 2) only', ['a', 'abcd'], ['a', 'cdab']), ('interleave(len - 3, -) only', ['a', 'abcd'], ['a', 'a-b-c-d']),
                        ('pad(len - 2, x) only', ['ab', 'abcd'], ['ab', 'abcd'])):     # a number computed outside the field: the element as it is, also with only
    r, got = lst('[a] %s\n%s' % (fn, body(words))); check('%s: outside the field, the element as it is' % fn, r.returncode == 0 and got == want, (r.stderr[-200:], got))
# M1-c: a count computed below 1 that asks for no change is zero changes and a repeat computed to 1 is the element once: the element as it is, also with only (a count that
# asks for at least one change, swapcase(1, len / 2) on one character, a repeat below 0 or one from 1 to 2 are still outside the field: nothing); B6-a: a repeat computed to 0
# is the empty text
for fn, words, want in (('remove(len - 3) only', ['ab', 'abcd'], ['ab', 'abcd', 'abc', 'abd', 'acd', 'bcd']), ('remove(len - 3, len - 3) only', ['ab', 'abcd'], ['ab', 'abc', 'abd', 'acd', 'bcd']),
                        ('leet(len - 3) only', ['ae', 'aeio'], ['ae', 'aeio', '4eio', 'a3io', 'ae1o', 'aei0']), ('change(len - 3, {x}) only', ['ab', 'abcd'], ['ab', 'abcd', 'xbcd', 'axcd', 'abxd', 'abcx']),
                        ('insert(len - 3, {x}) only', ['ab', 'abcd'], None), ('swapcase(len - 3) only', ['ab', 'abcd'], None),
                        ('repeat(len - 1) only', ['ab', 'abc'], ['ab', 'abcabc']), ('repeat(len - 2) only', ['ab', 'abc'], ['', 'abc']), ('repeat(len - 1, 2) only', ['ab', 'abc'], ['abcabc'])):
    r, got = lst('[a] %s\n%s' % (fn, body(words)))
    check('M1-c: %s: the element with a count below 1 as it is' % fn, r.returncode == 0 and (sorted(got) == sorted(want) if want else words[0] in got), (r.stderr[-200:], got))
for fn, want in (('{abc, abcd} repeat(len - 3) only', ['', 'abcd']), ('{abc, abcd} repeat(len - 3)', ['', 'abc', 'abcd']), ('{ab, abcd} repeat(len - 3) only', ['abcd']),
                 ('{abc, abcde} repeat(len - 3, 2) only', ['abcdeabcde'])):
    r, got = lst('[a] %s\n' % fn); check('B6-a: %s: a repeat computed to 0 is the empty text, as REPEAT(s, 0) of SQL (a range from 0 still nothing)' % fn, r.returncode == 0 and got == want, (r.stderr[-200:], got))

# ---------------------------------------------------------------- the position in the chain: len is that of the string at that point
r, got = lst('[a] left(len - 1) only left(len - 1) only {abcde}\n')
check('len after the functions written before: left(len - 1) twice', r.returncode == 0 and got == ['abc'], got)
r, got = lst('[a] uppercase pad(len + 1, x) only {ab}\n')
check('len of the variants of the previous steps', r.returncode == 0 and got == sorted(['abx', 'ABx']), got)

# ---------------------------------------------------------------- constants: a calculation without the element is a number (also at the limits), a number outside the field is an error
r, got = lst('[a] pad(1 + 2, x) only {ab}\n');  check('a calculation of numbers is a number', got == ['abx'], got)
r, got = lst('[a] pad(5/2 + 1, x) only {ab}\n');  check('/ rounds down', got == ['abx'], got)
r, got = lst('[a] rotate(7 % 4) only {abcd}\n');  check('% ', got == ['dabc'], got)
for name, txt, frag in (('rotate(1 - 1) is the number 0', '[a] rotate(1 - 1) {ab}\n', "'rotate': expected a nonzero integer"), ('repeat(1 + 0)', '[a] repeat(1 + 0) {ab}\n', 'the number of repetitions must be from 2 to 100'),
                        ('a condition is not a number', '[a] pad(len > 2, x) {ab}\n', 'not a condition'), ('a name that is not a property', '[a] left(foo) {ab}\n', "unknown name 'foo'"),
                        ('remove(0)', '[a] remove(0) {ab}\n', 'at least 1'), ('B6-a: repeat(0) written', '[a] repeat(0) {ab}\n', 'the number of repetitions must be from 2 to 100'), ('left(0)', '[a] left(0) {ab}\n', 'must be >= 1'), ('remove(len > 1)', '[a] remove(len > 1) {ab}\n', 'not a condition')):
    r = cnt(txt); check('error: ' + name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
r = cnt('[a] left(len / 0) only {ab, abc}\n'); check('a division by 0 gives 0 as in the conditions: the empty text (B4b-6)', r.returncode == 0 and '1 candidate' in r.stdout + r.stderr, r.stdout + r.stderr)

# ---------------------------------------------------------------- left / right (min, max)
def left_ref(s, a, b): return [s[:n] for n in range(min(a, b, len(s)), min(b, len(s)) + 1)]           # longer than the element: the whole element (LEFT of SQL)
def right_ref(s, a, b): return [s[len(s) - n:] for n in range(min(a, b, len(s)), min(b, len(s)) + 1)]
r, got = lst('[a] left(1, 3) {diana}\n');  check('H5-u: left(1, 3) adds them to the element', got == sorted(['diana', 'd', 'di', 'dia']), got)
r, got = lst('[a] right(2, 4) only {diana}\n');  check('right(2, 4) only', got == sorted(['na', 'ana', 'iana']), got)
r, got = lst('[a] left(7) only {diana, abcdefgh}\n'); check('left longer than the element: the whole element (LEFT of SQL, [:7] of Python)', got == ['abcdefg', 'diana'], got)
r, got = lst('[a] left(3) only {anna, ab}\n'); check('left(3) of ab is ab', got == ['ab', 'ann'], got)
r, got = lst('[a] right(3, 6) {anna, ab}\n'); check('right(3, 6): the lengths beyond the element give the whole element once', got == ['ab', 'anna', 'nna'], got)
r, got = lst('[a] substring(3) only {anna, ab}\n'); check('substring(3): an element too short gives nothing', got == ['ann', 'nna'], got)
for ws in (WORDS,):
    for a, b in ((1, 1), (1, 3), (2, 2), (2, 5)):
        r, g1 = lst('[a] left(%d, %d) only %s' % (a, b, body(ws))); r, g2 = lst('[a] right(%d, %d) only %s' % (a, b, body(ws)))
        check('left(%d, %d) against Python' % (a, b), g1 == sorted(set(x for s in ws for x in left_ref(s, a, b))), sorted(set(g1) ^ set(x for s in ws for x in left_ref(s, a, b)))[:6])
        check('right(%d, %d) against Python' % (a, b), g2 == sorted(set(x for s in ws for x in right_ref(s, a, b))), sorted(set(g2) ^ set(x for s in ws for x in right_ref(s, a, b)))[:6])
r, g1 = lst('[a] left(1, 3) {mary}\n'); r, g2 = lst('[a] left(1, all) {mary}\n'); check('left(1, all)', g2 == sorted(['m', 'ma', 'mar', 'mary']), g2)
# left / right written for the old third argument of substring give its candidates (compared with the Python model of the old substring)
def old_sub(s, a, b, k):
    L = len(s); end = k if k > 0 else L + 1 + k
    if k == 0 or not 1 <= end <= L: return []
    maxlen = L - end + 1 if k > 0 else end
    top = min(b, maxlen)
    return [s[end - 1:end - 1 + n] if k > 0 else s[end - n:end] for n in range(min(a, top), top + 1)]       # from the start on, left / right beyond the rest give the whole rest
for k, fn in ((1, 'left(1, 3) only'), (-1, 'right(1, 3) only'), (2, 'right(len - 1) only left(1, 3) only'), (3, 'right(len - 2) only left(1, 3) only'), (-2, 'left(len - 1) only right(1, 3) only'),
              (-3, 'left(len - 2) only right(1, 3) only'), (9, 'right(len - 8) only left(1, 3) only')):
    r, got = lst('[a] %s\n%s' % (fn, body(WORDS))); want = set(x for s in WORDS for x in old_sub(s, 1, 3, k)) | ({''} if any(len(s) == abs(k) - 1 for s in WORDS) else set())
    check('the rewriting of substring(1, 3, %d): %s (B4b-6: and the empty text of a word one character shorter than the start)' % (k, fn), got == sorted(want), sorted(set(got) ^ want)[:6])
# a START that is a calculation
for expr, fn in (('len - 2', 'right(len - (len - 2) + 1) only left(2, 2) only'),):
    r, got = lst('[a] %s\n%s' % (fn, body(WORDS)))
    want = set(s[len(s) - min(3, len(s)):][:2] for s in WORDS)            # right(3) left(2, 2): with a START of 0 (two characters) the whole element, as left and right beyond it
    check('the rewriting of substring(2, 2, %s)' % expr, got == sorted(want), sorted(set(got) ^ want)[:6])
# a third argument is the error of too many arguments, as for every function (M2b-5: no message of its own for the old form)
for txt in ('[a] substring(1, 3, 1) {ab}\n', '[a] substring(2, 4, -1) {ab}\n', '[a] substring(1, 3, 2) {ab}\n', '[a] substring(1, all, -3) {ab}\n', '[a] substring(2, 2, len - 2) {ab}\n', '[a] substring(1, 2, foo) {ab}\n'):
    r = cnt(txt); check('substring with a third argument: ' + txt.split('\n')[0], r.returncode == 2 and "line 1, column 5: 'substring': wrong number of arguments" in r.stderr, r.stderr[-300:])
r = cnt('[a] left(1, 2, 3) {ab}\n'); check('left with three arguments', r.returncode == 2 and "line 1, column 5: 'left': wrong number of arguments" in r.stderr, r.stderr[-200:])

# ---------------------------------------------------------------- the quantity of the candidates: --count and --list agree (memory and streamed set)
big = ''.join('%s\n' % x for x in WORDS)
wl = w('words.txt', big)
for fn in ('pad(len + 2, x)', 'remove(len / 2)', 'swap(1, 1, len - 1)', 'left(len / 2)', 'change(len / 3, {x})', 'rotate(len / 2) only', 'swapcase(len - 2)', 'leet(1, len / 2) only'):
    r1, g1 = lst('[a] %s\n%s' % (fn, body(WORDS)))
    r2 = cnt('[a] %s\n%s' % (fn, body(WORDS)))
    r3 = cnt('[a] %s file(%s)\n' % (fn, wl))
    n1 = len(g1); n2, n3 = ([int(x) for x in re.findall(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M)] for r in (r2, r3))
    nl = sum(len(lst('[a] %s\n%s' % (fn, '{%s}\n' % x))[1]) for x in WORDS)       # a streamed set counts the variants of each line (the same variant of two lines is counted twice)
    r4 = run(['--sets', w('st.txt', '[a] %s file(%s)\n' % (fn, wl)), '--list', '1000000', '--quiet'])
    n4 = len(set(unescape(l) for l in r4.stdout.splitlines()))
    check('%s: --count in memory and of the streamed set, and --list' % fn, n2 == [n1] and n4 == n1 and n3 == [nl], (n1, n2, n3, nl, n4, r3.stderr[-200:]))

for txt, frag in (('first-half\n', 'line 3, column 1: syntax error\n'), ('sha256 second-half\n', 'line 3, column 8: syntax error\n'), ('left(2, 3)\n', 'gives several strings'), ('right(1, 2)\n', 'gives several strings'),
                  ('left(0)\n', 'the length must be >= 1'), ('left\n', "[@renders]: 'left' takes its arguments in parentheses"), ('left(len > 2)\n', 'not a condition'),
                  ('first_half\n', 'line 3, column 1: syntax error\n'), ('sha256 second_half\n', 'line 3, column 8: syntax error\n')):
    r = run(['--sets', w('e.txt', '[a] {x}\n[@renders]\n%s' % txt), '--count'])
    check('[@renders] error: ' + txt.strip(), r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
r = run(['--sets', w('e.txt', '[a] {x}\n[@renders]\nsha256 left(32)\nsha256 left(32)\n'), '--count'])
check('[@renders] the same chain twice is an error', r.returncode == 2 and 'written twice' in r.stderr, r.stderr[-200:])
r = run(['--sets', w('e.txt', '[a] {x}\n[@renders]\nleft(len / 2)\nleft(len/2)\n'), '--count'])
check('[@renders] the same calculation twice is an error', r.returncode == 2 and 'written twice' in r.stderr, r.stderr[-200:])
r = run(['--sets', w('e.txt', '[a] {x}\n[@renders]\nsha256 left(len / 2)\n'), '--explain', '--count'])
check('[@renders] --explain names the render with its calculation', 'sha256 left(len/2)' in r.stderr + r.stdout, (r.stderr + r.stdout)[-300:])

# ---------------------------------------------------------------- a set in parentheses as the list of change / insert
for fn, a, b in (('change(1, (s union {y}))', 'change(1, {x, y})', ''), ('insert(1, (s uppercase))', 'insert(1, {x, X})', ''), ('change(1, 2, (s union {y}))', 'change(1, 2, {x, y})', ''),
                 ('change(1, (s where(like "x")))', 'change(1, {x})', '')):
    r, g1 = lst('[s] {x}\n\n[a] %s {ab, abc}\n' % fn); r2, g2 = lst('[a] %s {ab, abc}\n' % a)
    g1 = [x for x in g1 if x != 'x']
    check('%s = %s' % (fn, a), r.returncode == 0 and g1 == g2, (r.stderr[-300:], sorted(set(g1) ^ set(g2))[:6]))
r, g1 = lst('[a] change(1, ({x} union {y})) {ab}\n'); r2, g2 = lst('[a] change(1, {x, y}) {ab}\n'); check('a set in parentheses written with lists only', r.returncode == 0 and g1 == g2, (r.stderr[-300:], g1))
r, g1 = lst('[a] change(1, (range(0, 3))) {ab}\n'); r2, g2 = lst('[a] change(1, {range(0, 3)}) {ab}\n'); check('a set in parentheses with a range', r.returncode == 0 and g1 == g2, (r.stderr[-300:], g1))
r, g1 = lst('[s] {x}\n\n[a] change(len, (s)) {ab}\n'); check('(s) after a calculation', r.returncode == 0, r.stderr[-300:])
r = cnt('[s] {xy}\n\n[a] change(1, (s)) {ab}\n'); check('a set in parentheses with an element of two characters: error', r.returncode == 2 and 'ONE character' in r.stderr, r.stderr[-300:])
r, g1 = lst('[a] change(1, (len)) {ab}\n'); check('(len) after the count is a set, not a calculation', r.returncode == 2, r.stderr[-200:])

print('lenargs: %d OK, %d FAIL' % (ok, bad)); sys.exit(1 if bad else 0)
