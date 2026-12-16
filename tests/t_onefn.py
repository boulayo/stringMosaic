#!/usr/bin/env python3
# Usage: python3 tests/t_onefn.py <stringmosaic>
# ONE list of functions that give one string, the same in [@renders] and the sets:
#   uppercase lowercase capitalize swapcase reverse deaccent trim mirror double rotate(K) pad(N, C) interleave(K, TEXT) repeat(n) left(n) right(n) replace({...}) md5 sha1 sha256 sha512
# In [@renders] each function REPLACES the string, as `only` does in the sets, and it is the same code (a host compares its renders with these strings).
#   * for every function and a set of words (ASCII and not), the result of the function with `only` in a set, and, for the ASCII words, the same as a Python model
#     (hashlib, str methods)
#   * [@renders]: the same chain written twice is an error, arguments with spaces and a # in quotes; trim in a set
#   * the two halves, left(len / 2) and right(len - len / 2), in the sets (L50: first_half and second_half are no longer words); rotate(K) only keeps a rotation equal to the element
#   * the errors: rotate(0), pad with two characters, empty parentheses where nothing is needed, one message for a function that gives several strings
import os, subprocess, sys, tempfile
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='onefn_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8', newline='').write(text); return p
def run(args, timeout=300, cwd=None):
    return subprocess.run([TOOL] + args, capture_output=True, text=True, errors='replace', cwd=cwd or WORK, timeout=timeout)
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
def lst(text):
    r = run(['--sets', w('s.txt', text), '--list', '100000', '--quiet']); return r, sorted(unescape(l) for l in r.stdout.splitlines())

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from ref_onefn import WORDS, ASCII, FUNCS, py

# ---- the sets with `only` are the reference (a function with no result for a string, as rotate on a single character, leaves it as it is in [@renders])
REF = {}
for f in FUNCS:
    for s in WORDS:
        r, out = lst('[w] %s only {%s}\n' % (f, s))
        REF[f, s] = out[0] if len(out) == 1 else (s if not out else None)
        check('the sets: %s only on %r gives one string' % (f, s), r.returncode == 0 and REF[f, s] is not None, (r.stderr[-200:], out))
        if s in ASCII and REF[f, s] is not None and not (f.startswith('rotate') and len(s) < 2):
            check('the sets: %s only on %r agrees with Python' % (f, s), REF[f, s] == py(f, s), (REF[f, s], py(f, s)))

# ---- [@renders]: the same chain twice, arguments with spaces; trim in a set
r, out = lst('[a] trim {"  anna   maria "}\n')
check('trim in a set adds the cleaned string', r.returncode == 0 and out == sorted(['  anna   maria ', 'anna maria']), (out, r.stderr[-200:]))
r = run(['--sets', w('s.txt', '[a] {x}\n[@renders]\nrotate(1)\nROTATE( 1 )\n'), '--count'])
check('[@renders]: the same chain twice is an error', r.returncode == 2 and 'is written twice' in r.stderr, r.stderr[-200:])
r = run(['--sets', w('s.txt', '[a] {x}\n[@renders]\ninterleave(2, "a b") pad(9, "#") rotate(-3)\n'), '--count'])
check('[@renders]: arguments with spaces and a # inside the quotes', r.returncode == 0, r.stderr[-200:])

# ---- the two halves, left(len / 2) and right(len - len / 2), are functions like the others: in the sets too (B4b-6: left of one character is the empty text)
HALF = {'left(len / 2)': lambda s: s[:len(s) // 2], 'right(len - len / 2)': lambda s: s[len(s) // 2:]}
for f, h in HALF.items():
    r, out = lst('[w] %s only\n{%s}\n' % (f, ', '.join(WORDS)))
    check('the sets: %s only' % f, r.returncode == 0 and out == sorted(set(h(s) for s in WORDS)), (r.stderr[-200:], out))
    r, out = lst('[w] %s {abcd, abc}\n' % f)
    check('the sets: %s adds its variant' % f, r.returncode == 0 and out == sorted({'abcd', 'abc', h('abcd'), h('abc')}), (r.stderr[-200:], out))
for f in ('first_half', 'second_half'):
    r, out = lst('[w] %s {abcd}\n' % f); check('L50: %s is a syntax error' % f, r.returncode == 2 and 'syntax error' in r.stderr, (r.stderr[-200:], out))
# rotate(K) with only keeps a rotation that gives the element itself, as reverse only keeps a palindrome (the same code as [@renders])
for body, want in (('[w] rotate(2) only {ab, abc}\n', ['ab', 'cab']), ('[w] rotate(1) only {a, abc}\n', ['a', 'bca']), ('[w] rotate(len) only {ab, abc}\n', ['ab', 'abc']),
                   ('[w] reverse only {aa, abc}\n', ['aa', 'cba'])):
    r, out = lst(body); check('the sets: %s' % body.split('\n')[0], r.returncode == 0 and out == want, (r.stderr[-200:], out))

# ---- the errors
ERR = [('[@renders]', 'rotate(0)\n', 'rotate'), ('[@renders]', 'rotate(all)\n', 'gives several strings'), ('[@renders]', 'rotate\n', "'rotate' takes its arguments in parentheses"),
       ('[@renders]', 'pad\n', "'pad' takes its arguments in parentheses"), ('[@renders]', 'pad(3, ab)\n', 'exactly one character'), ('[@renders]', 'pad(0, x)\n', 'N goes from'),
       ('[@renders]', 'interleave(2, "")\n', 'must not be empty'), ('[@renders]', 'interleave(" ")\n', "'interleave': wrong number of arguments"),
       ('[@renders]', 'capitalize(1)\n', "'capitalize' takes no arguments"), ('[@renders]', 'mirror(1)\n', "'mirror' takes no arguments"), ('[@renders]', 'foo\n', 'line 3, column 1: syntax error')]
for sec in ('[@renders]',):                              # a function of the header that gives several strings: one message, with the function as it is written
    for body in ('leet', 'swapcase(1)', 'remove(1)', 'rotate(all)', 'left(2, 3)', 'substring(2)', 'change(1, {x})', 'repeat(2, 3)', 'replace(all, {a => b})', 'replace(1, {a => b})'):
        ERR.append((sec, body + '\n', "'%s' gives several strings, and here a function gives one" % body))
HEAD = {'[@renders]': ('[@renders]\n', 1)}                # where a chain is written, and the column where it starts
def chain_text(sec, body): return '[a] {x}\n' + HEAD[sec][0] + body
for sec, body, frag in ERR:
    r = run(['--sets', w('s.txt', chain_text(sec, body)), '--count'])
    check('%s %s: a clear error' % (sec, body.strip()), r.returncode == 2 and frag in r.stderr and ('several strings' not in frag or 'column %d:' % HEAD[sec][1] in r.stderr), (r.returncode, r.stderr[-300:]))   # under the function
for sec in ('[@renders]',):                              # a chain gives one string: the messages of rotate say what is wrong and never name rotate(all), which it refuses (a set accepts it)
    for body in ('rotate', 'rotate(0)', 'rotate(1, 2)'):
        r = run(['--sets', w('s.txt', chain_text(sec, body + '\n')), '--count'])
        check('%s %s: the message is about rotate and does not name rotate(all)' % (sec, body), r.returncode == 2 and "line 3, column %d: %s: 'rotate'" % (HEAD[sec][1], sec) in r.stderr and 'all' not in r.stderr, (r.returncode, r.stderr[-300:]))
r = run(['--sets', w('s.txt', '[a] rotate(0) {x}\n'), '--count']); check('a set: rotate(0) has the same message', r.returncode == 2 and '\'rotate\': expected a nonzero integer (found "0")' in r.stderr, r.stderr[-300:])
for sec in ('[@renders]',):                              # the empty parentheses of a word that takes no arguments are the same as the word (as in the sets)
    r = run(['--sets', w('s.txt', chain_text(sec, 'capitalize() mirror( )\n')), '--count'])
    check('%s: capitalize() mirror( ) with empty parentheses' % sec, r.returncode == 0, r.stderr[-300:])
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
