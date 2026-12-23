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
    """dyn: the function written with the calculation; const(L): the same with the number it gives for L characters (every number has its value, written or computed: SL5), or
    None when its interval is empty: such an element has no result (it stays, unless the function has only)"""
    r, got = lst('[a] %s %s%s' % (body(words).strip(), dyn, tail)); want = set()
    for L, ws in by_len(words).items():
        if const(L) is None: want.update(ws if ' only' not in tail else []); continue
        r2, g2 = lst('[a] %s %s%s' % (body(ws).strip(), const(L), tail))
        if r2.returncode != 0: check(name + ': the plain number runs', False, r2.stderr[-300:]); return
        want.update(g2)
    check(name, r.returncode == 0 and got == sorted(want), (r.stderr[-300:], sorted(set(got) ^ want)[:8]))
vs_const('pad(len + 2, "x")', 'pad(len + 2, "x")', lambda L: 'pad(%d, "x")' % (L + 2))
vs_const('pad(-(len + 1), "0") only', 'pad(-(len + 1), "0")', lambda L: 'pad(%d, "0")' % -(L + 1), ' only')
vs_const('pad(len * 2 - 3, "y"): short ones stay as they are', 'pad(len * 2 - 3, "y")', lambda L: 'pad(%d, "y")' % (L * 2 - 3))
vs_const('rotate(len / 2)', 'rotate(len / 2)', lambda L: 'rotate(%d)' % (L // 2))
vs_const('rotate(-len / 2) only', 'rotate(-len / 2)', lambda L: 'rotate(%d)' % -(L // 2), ' only')
vs_const('rotate(len % 3 - 1)', 'rotate(len % 3 - 1)', lambda L: 'rotate(%d)' % (L % 3 - 1))
vs_const('repeat(len)', 'repeat(len)', lambda L: 'repeat(%d)' % L)
vs_const('repeat(2, len) only', 'repeat(2, len)', lambda L: 'repeat(2, %d)' % L if L >= 2 else None, ' only')
vs_const('repeat(len / 2 + 1, 3)', 'repeat(len / 2 + 1, 3)', lambda L: 'repeat(%d, 3)' % (L // 2 + 1) if L // 2 + 1 <= 3 else None)
vs_const('interleave(len / 2, "-")', 'interleave(len / 2, "-")', lambda L: 'interleave(%d, "-")' % (L // 2))
vs_const('remove(len - 1)', 'remove(len - 1)', lambda L: 'remove(%d)' % (L - 1))
vs_const('remove(1, len / 2) only', 'remove(1, len / 2)', lambda L: 'remove(1, %d)' % (L // 2) if L // 2 >= 1 else None, ' only')
vs_const('remove(len / 2, len)', 'remove(len / 2, len)', lambda L: 'remove(%d, %d)' % (L // 2, L), '')
vs_const('swap(1, 1, len - 1)', 'swap(1, 1, len - 1)', lambda L: 'swap(1, 1, %d)' % (L - 1))
vs_const('swap(len / 2, len / 2, 2)', 'swap(len / 2, len / 2, 2)', lambda L: 'swap(%d, %d, 2)' % (L // 2, L // 2))
vs_const('swap(len - 2) any distance', 'swap(len - 2)', lambda L: 'swap(%d)' % (L - 2))
vs_const('swapcase(len - 2)', 'swapcase(len - 2)', lambda L: 'swapcase(%d)' % (L - 2))
vs_const('swapcase(1, len / 2) only', 'swapcase(1, len / 2)', lambda L: 'swapcase(1, %d)' % (L // 2) if L // 2 >= 1 else None, ' only')
vs_const('leet(len - 1)', 'leet(len - 1)', lambda L: 'leet(%d)' % (L - 1))
vs_const('leet(1, len / 2)', 'leet(1, len / 2)', lambda L: 'leet(1, %d)' % (L // 2) if L // 2 >= 1 else None)
vs_const('change(len / 2, {x})', 'change(len / 2, {x})', lambda L: 'change(%d, {x})' % (L // 2))
vs_const('change(1, len / 2, {x, y}) only', 'change(1, len / 2, {x, y})', lambda L: 'change(1, %d, {x, y})' % (L // 2) if L // 2 >= 1 else None, ' only')
vs_const('insert(len / 3, {x})', 'insert(len / 3, {x})', lambda L: 'insert(%d, {x})' % (L // 3), '', ['a', 'abc', 'abcd', 'abcdef', 'èsito'])
vs_const('insert(len): more than 8 is no result', 'insert(len, {x})', lambda L: 'insert(%d, {x})' % L if L <= 8 else None, '', ['a', 'ab', 'abcdefghij'])
vs_const('repeat(len * 40): at most 100 times', 'repeat(len * 40)', lambda L: 'repeat(%d)' % min(L * 40, 100), '', ['a', 'ab', 'abc'])
vs_const('replace(len / 2, {a => A, e => E})', 'replace(len / 2, {a => A, e => E})', lambda L: 'replace(%d, {a => A, e => E})' % (L // 2), '', ['aaaa', 'abea', 'ea', 'a', 'aeaeae'])
vs_const('replace(1, len, {a => A}) min 1', 'replace(1, len, {a => A})', lambda L: 'replace(1, %d, {a => A})' % L, '', ['aaaa', 'ba', 'bb', 'a'])
vs_const('substring(len / 2, len / 2) only', 'substring(len / 2, len / 2)', lambda L: 'substring(%d, %d)' % (L // 2, L // 2), ' only')
vs_const('H5-u: substring(len / 2, len / 2): the element stays', 'substring(len / 2, len / 2)', lambda L: 'substring(%d, %d)' % (L // 2, L // 2))
vs_const('substring(2, len - 1)', 'substring(2, len - 1)', lambda L: 'substring(2, %d)' % (L - 1) if L - 1 >= 2 else None)
vs_const('left(len / 2) only', 'left(len / 2)', lambda L: 'left(%d)' % (L // 2), ' only')
vs_const('H5-u: left(len / 2): the element stays', 'left(len / 2)', lambda L: 'left(%d)' % (L // 2))
vs_const('right(len / 2 + 1)', 'right(len / 2 + 1)', lambda L: 'right(%d)' % (L // 2 + 1))
vs_const('left(1, len - 1) only', 'left(1, len - 1)', lambda L: 'left(1, %d)' % (L - 1) if L - 1 >= 1 else None, ' only')
vs_const('H5-u: left(1, len - 1)', 'left(1, len - 1)', lambda L: 'left(1, %d)' % (L - 1) if L - 1 >= 1 else None)

# ---------------------------------------------------------------- the properties of the element: bytes, count(...)
def digits(s): return sum(c.isdigit() and c.isascii() for c in s)
def vowels(s): return sum(c in 'aeiouAEIOU' for c in s)
DW = ['ab12', 'x9', '007', 'abc', 'q1w2e3']
r, got = lst('[a] %s pad(count(in digits) + 2, "0") only' % body(DW).strip())
check('pad(count(in digits) + 2, "0")', r.returncode == 0 and got == sorted(set((x + '0' * max(digits(x) + 2 - len(x), 0)) for x in DW)), (r.stderr[-200:], got))
r, got = lst('[a] %s left(len - count(in digits)) only' % body(DW).strip())
check('left(len - count(in digits)): 0 is the empty text (B4b-6)', r.returncode == 0 and got == sorted(set(x[:len(x) - digits(x)] for x in DW)), (r.stderr[-200:], got))
r, got = lst('[a] %s right(count(in {a, e, i, o, u}) + 1) only' % body(['diana', 'sky', 'queue', 'a']).strip())
check('right(count(in {a, e, i, o, u}) + 1): longer than the element, the whole element', r.returncode == 0 and got == sorted(set(x[len(x) - min(vowels(x) + 1, len(x)):] for x in ['diana', 'sky', 'queue', 'a'])), (r.stderr[-200:], got))
r, got = lst('[a] %s left(bytes / 2) only' % body(['èè', 'ab', 'abcd', 'èabc']).strip())     # bytes: 4, 2, 4, 5 -> 2, 1, 2, 2 characters
check('left(bytes / 2): bytes, not characters', r.returncode == 0 and got == sorted({'èè'[:2], 'a', 'ab', 'èa'}), (r.stderr[-200:], got))
r, got = lst('[a] %s rotate(count(in vowels)) only' % body(['diana', 'sky']).strip())
check('rotate(count(in vowels)) only: the one with no value stays as it is, as in [@renders]', r.returncode == 0 and got == ['nadia', 'sky'], got)
for fn, words, want in (('rotate(len / 2) only', ['a', 'abcd'], ['a', 'cdab']), ('interleave(len - 3, "-") only', ['a', 'abcd'], ['a', 'a-b-c-d']),
                        ('pad(len - 2, "x") only', ['ab', 'abcd'], ['ab', 'abcd'])):     # a number computed outside the field: the element as it is, also with only
    r, got = lst('[a] %s %s' % (body(words).strip(), fn)); check('%s: outside the field, the element as it is' % fn, r.returncode == 0 and got == want, (r.stderr[-200:], got))
# a number of changes below 1 is no change, also with only; repeat(0) is the empty text, repeat(1) the element; a negative number is 0 where it has no meaning of its own (SL5)
for fn, words, want in (('remove(len - 3) only', ['ab', 'abcd'], ['ab', 'abc', 'abd', 'acd', 'bcd']), ('remove(0, len - 3) only', ['ab', 'abcd'], ['ab', 'abcd', 'abc', 'abd', 'acd', 'bcd']),
                        ('leet(len - 3) only', ['ae', 'aeio'], ['ae', '4eio', 'a3io', 'ae1o', 'aei0']), ('change(len - 3, {x}) only', ['ab', 'abcd'], ['ab', 'xbcd', 'axcd', 'abxd', 'abcx']),
                        ('insert(len - 3, {x}) only', ['ab', 'abcd'], ['ab', 'xabcd', 'axbcd', 'abxcd', 'abcxd', 'abcdx']), ('swapcase(len - 3) only', ['ab', 'abcd'], ['ab', 'Abcd', 'aBcd', 'abCd', 'abcD']),
                        ('repeat(len - 1) only', ['ab', 'abc'], ['ab', 'abcabc']), ('repeat(len - 2) only', ['ab', 'abc'], ['', 'abc']), ('repeat(len - 1, 2) only', ['ab', 'abc'], ['ab', 'abab', 'abcabc']),
                        ('repeat(len - 3) only', ['abc', 'abcd'], ['', 'abcd']), ('repeat(len - 3)', ['abc', 'abcd'], ['', 'abc', 'abcd']), ('repeat(len - 3) only', ['ab', 'abcd'], ['', 'abcd']),
                        ('repeat(len - 3, 2) only', ['abc', 'abcde'], ['', 'abc', 'abcabc', 'abcdeabcde'])):
    r, got = lst('[a] %s %s' % (body(words).strip(), fn))
    check('SL5: %s' % fn, r.returncode == 0 and sorted(got) == sorted(want), (r.stderr[-200:], got))

# ---------------------------------------------------------------- the position in the chain: len is that of the string at that point
r, got = lst('[a] {abcde} left(len - 1) only left(len - 1) only')
check('len after the functions written before: left(len - 1) twice', r.returncode == 0 and got == ['abc'], got)
r, got = lst('[a] {ab} uppercase pad(len + 1, "x") only')
check('len of the variants of the previous steps', r.returncode == 0 and got == sorted(['abx', 'ABx']), got)

# ---------------------------------------------------------------- constants: a calculation without the element is a number (also at the limits), a number outside the field is an error
r, got = lst('[a] {ab} pad(1 + 2, "x") only');  check('a calculation of numbers is a number', got == ['abx'], got)
r, got = lst('[a] {ab} pad(5/2 + 1, "x") only');  check('/ rounds down', got == ['abx'], got)
r, got = lst('[a] {abcd} rotate(7 % 4) only');  check('% ', got == ['dabc'], got)
for name, txt, frag in (('a condition is not a number', '[a] {ab} pad(len > 2, "x")', 'not a condition'), ('a name that is not a property', '[a] {ab} left(foo)', "unknown name 'foo'"),
                        ('remove(len > 1)', '[a] {ab} remove(len > 1)', 'not a condition')):
    r = cnt(txt); check('error: ' + name, r.returncode == 2 and frag in r.stderr, r.stderr[-300:])
r = cnt('[a] {ab, abc} left(len / 0) only'); check('a division by 0 gives 0 as in the conditions: the empty text (B4b-6)', r.returncode == 0 and 'candidates: 1\n' in r.stdout, r.stdout + r.stderr)

# ---------------------------------------------------------------- left / right (min, max)
def left_ref(s, a, b): return [s[:n] for n in range(min(a, b, len(s)), min(b, len(s)) + 1)]           # longer than the element: the whole element (LEFT of SQL)
def right_ref(s, a, b): return [s[len(s) - n:] for n in range(min(a, b, len(s)), min(b, len(s)) + 1)]
r, got = lst('[a] {diana} left(1, 3)');  check('H5-u: left(1, 3) adds them to the element', got == sorted(['diana', 'd', 'di', 'dia']), got)
r, got = lst('[a] {diana} right(2, 4) only');  check('right(2, 4) only', got == sorted(['na', 'ana', 'iana']), got)
r, got = lst('[a] {diana, abcdefgh} left(7) only'); check('left longer than the element: the whole element (LEFT of SQL, [:7] of Python)', got == ['abcdefg', 'diana'], got)
r, got = lst('[a] {anna, ab} left(3) only'); check('left(3) of ab is ab', got == ['ab', 'ann'], got)
r, got = lst('[a] {anna, ab} right(3, 6)'); check('right(3, 6): the lengths beyond the element give the whole element once', got == ['ab', 'anna', 'nna'], got)
r, got = lst('[a] {anna, ab} substring(3) only'); check('substring(3): an element too short gives nothing', got == ['ann', 'nna'], got)
for ws in (WORDS,):
    for a, b in ((1, 1), (1, 3), (2, 2), (2, 5)):
        r, g1 = lst('[a] %s left(%d, %d) only' % (body(ws).strip(), a, b)); r, g2 = lst('[a] %s right(%d, %d) only' % (body(ws).strip(), a, b))
        check('left(%d, %d) against Python' % (a, b), g1 == sorted(set(x for s in ws for x in left_ref(s, a, b))), sorted(set(g1) ^ set(x for s in ws for x in left_ref(s, a, b)))[:6])
        check('right(%d, %d) against Python' % (a, b), g2 == sorted(set(x for s in ws for x in right_ref(s, a, b))), sorted(set(g2) ^ set(x for s in ws for x in right_ref(s, a, b)))[:6])
r, g1 = lst('[a] {mary} left(1, 3)'); r, g2 = lst('[a] {mary} left(1, 1000)'); check('left(1, all)', g2 == sorted(['m', 'ma', 'mar', 'mary']), g2)
# a negative number (SL5, as in PostgreSQL): left(-2) all but the last 2, right(-2) all but the first 2
def L(s, n): return s[:n] if n >= 0 else s[:max(len(s) + n, 0)]
def R(s, n): return s[max(len(s) - n, 0):] if n >= 0 else s[-n:]
for k in (-1, -2, -5, 0): 
    for fn, f in (('left(%d) only' % k, lambda s: L(s, k)), ('right(%d) only' % k, lambda s: R(s, k)), ('left(len / 2 + %d) only' % (k - 1), lambda s: L(s, len(s) // 2 + k - 1))):
        r, got = lst('[a] %s %s' % (body(WORDS).strip(), fn)); want = sorted({f(s) for s in WORDS}); check('SL5: %s' % fn, r.returncode == 0 and got == want, (r.stderr[-200:], sorted(set(got) ^ set(want))[:6]))
for k in (2, 3, 9):
    for fn, f in (('right(len - %d) only left(1, 3) only' % (k - 1), lambda s: left_ref(R(s, len(s) - k + 1), 1, 3)), ('left(len - %d) only right(1, 3) only' % (k - 1), lambda s: right_ref(L(s, len(s) - k + 1), 1, 3))):
        r, got = lst('[a] %s %s' % (body(WORDS).strip(), fn)); want = sorted({x for s in WORDS for x in f(s)}); check('from the character %d on: %s' % (k, fn), got == want, sorted(set(got) ^ set(want))[:6])
# a third argument is the error of too many arguments, as for every function (M2b-5: no message of its own for the old form)
for txt in ('[a] {ab} substring(1, 3, 1)', '[a] {ab} substring(2, 4, -1)', '[a] {ab} substring(1, 3, 2)', '[a] {ab} substring(1, 1000, -3)', '[a] {ab} substring(2, 2, len - 2)', '[a] {ab} substring(1, 2, foo)'):
    r = cnt(txt); check('substring with a third argument: ' + txt.split('\n')[0], r.returncode == 2 and "line 1, column 10: 'substring': wrong number of arguments" in r.stderr, r.stderr[-300:])
r = cnt('[a] {ab} left(1, 2, 3)'); check('left with three arguments', r.returncode == 2 and "line 1, column 10: 'left': wrong number of arguments" in r.stderr, r.stderr[-200:])

# ---------------------------------------------------------------- the quantity of the candidates: --count and --list agree (memory and streamed set)
big = ''.join('%s\n' % x for x in WORDS)
wl = w('words.txt', big)
for fn in ('pad(len + 2, "x")', 'remove(len / 2)', 'swap(1, 1, len - 1)', 'left(len / 2)', 'change(len / 3, {x})', 'rotate(len / 2) only', 'swapcase(len - 2)', 'leet(1, len / 2) only'):
    r1, g1 = lst('[a] %s %s' % (body(WORDS).strip(), fn))
    r2 = cnt('[a] %s %s' % (body(WORDS).strip(), fn))
    r3 = cnt('[a] file(%s) %s\n' % (wl, fn))
    n1 = len(g1); n2, n3 = ([int(x) for x in re.findall(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M)] for r in (r2, r3))
    nl = sum(len(lst('[a] {%s} %s' % (x, fn))[1]) for x in WORDS)       # a streamed set counts the variants of each line (the same variant of two lines is counted twice)
    r4 = run(['--sets', w('st.txt', '[a] file(%s) %s\n' % (wl, fn)), '--list', '1000000', '--quiet'])
    n4 = len(set(unescape(l) for l in r4.stdout.splitlines()))
    check('%s: --count in memory and of the streamed set, and --list' % fn, n2 == [n1] and n4 == n1 and n3 == [nl], (n1, n2, n3, nl, n4, r3.stderr[-200:]))

for txt, frag in (('first-half\n', 'line 3, column 6: syntax error\n'), ('sha256 second-half\n', 'line 3, column 14: syntax error\n'), ('left(2, 3)\n', 'gives several strings'), ('right(1, 2)\n', 'gives several strings'),
                  ('left\n', "[@renders]: 'left' takes its arguments in parentheses"), ('left(len > 2)\n', 'not a condition'),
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
    r, g1 = lst('[s] {x}\n\n[a] {ab, abc} %s\n' % fn); r2, g2 = lst('[a] {ab, abc} %s\n' % a)
    g1 = [x for x in g1 if x != 'x']
    check('%s = %s' % (fn, a), r.returncode == 0 and g1 == g2, (r.stderr[-300:], sorted(set(g1) ^ set(g2))[:6]))
r, g1 = lst('[a] {ab} change(0, 1, ({x} union {y}))'); r2, g2 = lst('[a] {ab} change(0, 1, {x, y})'); check('a set in parentheses written with lists only', r.returncode == 0 and g1 == g2, (r.stderr[-300:], g1))
r, g1 = lst('[a] {ab} change(0, 1, (range(0, 3)))'); r2, g2 = lst('[a] {ab} change(0, 1, {range(0, 3)})'); check('a set in parentheses with a range', r.returncode == 0 and g1 == g2, (r.stderr[-300:], g1))
r, g1 = lst('[s] {x}\n\n[a] {ab} change(0, len, (s))'); check('(s) after a calculation', r.returncode == 0, r.stderr[-300:])
r = cnt('[s] {xy}\n\n[a] {ab} change(0, 1, (s))'); check('a set in parentheses with an element of two characters: error', r.returncode == 2 and 'ONE character' in r.stderr, r.stderr[-300:])
r, g1 = lst('[a] {ab} change(0, 1, (len))'); check('(len) after the count is a set, not a calculation', r.returncode == 2, r.stderr[-200:])

print('lenargs: %d OK, %d FAIL' % (ok, bad)); sys.exit(1 if bad else 0)
