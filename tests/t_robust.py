#!/usr/bin/env python3
# Usage: python3 tests/t_robust.py <stringmosaic>
# ROBUSTNESS. "No limits" means that names, separators, tails, lists, paths, lines and messages can have ANY length: none of these cases must kill the
# program (signal, stack smashing, sanitizer) nor print a summary truncated in the middle of a character. A case found this way: the sets summary wrote the lists of
# change/replace into a 600-byte buffer and the program died with a long list. Each case runs with the summary (without --quiet) and with --list: the program may exit with a clear
# error (code 1/2) but never with a signal (code < 0) nor with a sanitizer message. Better if run with an ASan/UBSan build.
import os, re, sys, subprocess, tempfile
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='robust_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + note[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', encoding='utf-8').write(text); return p
def run(args, timeout=900):
    return subprocess.run([TOOL] + args, capture_output=True, text=True, errors='replace', cwd=WORK, timeout=timeout)
def sane(r): return r.returncode >= 0 and 'Sanitizer' not in r.stderr and 'runtime error' not in r.stderr and 'stack smashing' not in r.stderr and 'Segmentation' not in r.stderr
def case(name, text, extra=(), want_ok=None):
    """want_ok: True = must succeed, False = must fail with an error, None = either, as long as there are no signals"""
    p = w('c.txt', text); good = True; note = ''
    for args in ([], ['--quiet']):
        r = run(['--sets', p, '--list', '5'] + list(extra) + args)
        if not sane(r) or (want_ok is True and r.returncode != 0) or (want_ok is False and r.returncode == 0):
            good = False; note = 'rc=%d %s' % (r.returncode, r.stderr[-300:])
    check(name, good, note)

L = lambda n, c='x': c * n
case('a set name of 5000 characters', '[%s] {one}\n' % L(5000, 'n'), want_ok=True)
case('a set name with 3000 accents', '[%s] {one}\n' % L(3000, 'è'), want_ok=True)
case('an element of 200000 characters with lowercase uppercase and the summary', '[a] {%s} lowercase uppercase' % L(200000), want_ok=True)
case('change with a list of 3000 characters (summary)', '[a] {ab} change(0, 1, {%s})' % ', '.join(chr(0x4e00 + i) for i in range(3000)), want_ok=True)
case('replace with 500 rules of 40 characters (summary)', '[a] {ab} replace({%s})' % ', '.join('%s%d => %s' % (L(20, 'q'), i, L(20, 'z')) for i in range(500)), want_ok=True)
case('2000 replace on the same line', '[a] {ab} %s\n' % ' '.join('replace({a%d => b})' % i for i in range(2000)), want_ok=True)
case('300 functions one after the other', '[a] {ab} %s\n' % ' '.join(['lowercase uppercase', 'reverse', 'capitalize'] * 100), want_ok=True)
case('300 replaces one after the other (summary)', '[a] {ab} %s\n' % ' '.join('replace({a => %s})' % chr(0x4e00 + i) for i in range(300)), want_ok=True)
case('3 change with a list of 40 characters each', '[a] {ab} %s\n' % ' '.join('change(1, {%s})' % ', '.join(chr(0x4e00 + i * 40 + j) for j in range(40)) for i in range(3)), want_ok=True)
case('bars with nothing (a bar is an unexpected symbol)', '[a] | | | {ab}\n', want_ok=False)
case('a line with 100000 functions', '[a] {ab} %s\n' % ' '.join(['lowercase uppercase'] * 50000), want_ok=True)
case('a separator of 5000 characters', '[a] {one}\n\n[b] {two}\n\n[s] {%s}\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n' % L(5000, '-'), want_ok=None)
case('a tail of 5000 characters', '[a] {one}\n\n[t] {%s}\n[candidate] cross(a)\n  tail {""}\n  tail [t]\n' % L(5000, '!'), want_ok=None)
case('3000 separators', '[a] {one}\n\n[b] {two}\n\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n[s] {%s}' % ', '.join('s%d' % i for i in range(3000)), want_ok=None)
case('a file with a path of 5000 characters', '[a] file(%s)\n' % L(5000, 'p'), want_ok=False)
case('a file with a path of 5000 characters after two functions', '[a] file(%s) lowercase uppercase reverse' % L(5000, 'p'), want_ok=False)
case('a union with 20000 functions on one part (100 KB)', '[a] (b where(len > 1) %s) union (b where(not (len > 1)))\n[b] {one, two}\n' % ' '.join(['lowercase uppercase'] * 20000), want_ok=True)
case('where with a condition of 100 KB', '[a] (b where(%s) leet(0, 1000)) union (b where(not (len > 1)))\n[b] {one, two}\n' % ' and '.join(['len > 1'] * 8000), want_ok=None)
case('a set of 5000 characters used in a condition', '[%s] {one}\n\n[a] b where(in %s)\n[b] {one, two}\n' % (L(5000, 'g'), L(5000, 'g')), want_ok=None)
case('a line without ]', '[%s\none\n' % L(5000, 'a'), want_ok=False)
case('BOM and no final empty line', '﻿[a] {one}', want_ok=True)
case('a NUL byte inside a line', '[a] {un\x00o, two}\n', want_ok=None)
case('lone CRs as line ends', '[a]\rone\rtwo\r', want_ok=None)
r = run(['--sets', L(5000, 'i'), '--list', '5'])
check('--sets with a path of 5000 characters that does not exist: a clear error', sane(r) and r.returncode != 0, 'rc=%d %s' % (r.returncode, r.stderr[-200:]))
r = run(['--sets', w('v.txt', '[a] {one}\n\n[b] {two}\n\n[s] {%s}\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n' % L(5000, '-')), '--list', '5'])
check('a separator of 5000 characters between two sets', sane(r) and r.returncode == 0, 'rc=%d %s' % (r.returncode, r.stderr[-200:]))
# a file saved as UTF-16 (PowerShell 5 with '>', Notepad "Unicode"): the sets file, a file(...) and a text(...) are a clear error with the name of the file (before: the sets file
# was "element outside a set", a file(...) one element '\xff\xfea' counted as 4 candidates, a text(...) a warning about 2 bytes)
def u16(name, text, enc):
    p = os.path.join(WORK, name); open(p, 'wb').write((b'\xfe\xff' if enc == 'utf-16-be' else b'') + text.encode(enc)); return p
for enc in ('utf-16', 'utf-16-be'):
    r = run(['--sets', u16('s16.txt', '[w] {anna, bob}\n', enc), '--list', '5'])
    check('the sets file in %s: a clear error' % enc.upper(), r.returncode == 2 and 's16.txt): the file is UTF-16\n' in r.stderr, 'rc=%d %s' % (r.returncode, r.stderr[-300:]))
    u16('w16.txt', 'anna\nbob\ncarla\n', enc)
    for src in ('file(w16.txt)', 'text("w16.txt", max = 3)'):
        r = run(['--sets', w('s.txt', '[w] %s\n' % src), '--count'])
        check('%s in %s: the error of a file that is no text' % (src, enc.upper()), r.returncode == 2 and 'text file not found: %s\n' % os.path.join(WORK, 'w16.txt') in r.stderr, 'rc=%d %s' % (r.returncode, r.stderr[-300:]))
# ---- the bugs found by a review of the language: the candidates, or a clear error, never a crash or a silent cut
def cands(text, *extra):
    r = run(['--sets', w('s.txt', text), '--list', '100000000', '--threads', '1'] + list(extra)); return r.stdout.split('\n')[:-1], r     # (--list: a host program runs this suite too)
for name, text, want in (
        ('BG1: a piece of the candidate named by its sep line stays a piece', '[a] {x, y}\n[s] {-}\n[b] cross(a, s)\n  sep s\n', ['x--', 'y--']),
        ('BG1: ... by its tail line', '[a] {x, y}\n[s] {-}\n[b] cross(a, s)\n  tail s\n', ['x--', 'y--']),
        ('BG1: ... by count(in a) in its where line', '[a] {x, y}\n[b] {1}\n[c] cross(a, b)\n  where count(in a) = 1\n', ['x1', 'y1']),
        ('BG4: a cross of optional components used by another set has the empty concatenation, as the candidate', '[a] {x}\n[b] {1}\n[c] cross(a?, b?)\n[z] {q}\n\n[candidate] cross(c, z)', ['q', '1q', 'xq', 'x1q']),
        ('BG4: ... with its tail alone', '[a] {x}\n[c] cross(a?)\n  tail {!}\n[z] {q}\n\n[candidate] cross(c, z)', ['!q', 'x!q']),
        ('BG5: a set switched off uses no set: the one it names stays a piece', '[a] {x}\n[c]! {z}\n  where in a\n', ['x']),
        ('BG5: a pick switched off is not made: its pool stays a piece', '[p] {x, y}\n[h]! pick 2 from p\n', ['x', 'y']),
        ('BG8: \\u{X} without quotes in a list', '[a] {\\u{1F600}, \\u{e9}x}\n', ['\U0001F600', '\u00e9x']),
        ('lowercase of U+0130 is i, the simple mapping of Unicode', '[a] {\u0130x} lowercase only\n', ['ix'])):
    got, r = cands(text); check(name, r.returncode == 0 and got == want, repr((got, r.stderr[-200:])))
for name, text, want in (
        ('BG2: distinct() without its set', '[c] distinct()\n', "'distinct': wrong number of arguments"),
        ('BG2: distinct with two sets', '[a] {x}\n[c] distinct(a, nosuch)\n', "'distinct': wrong number of arguments"),
        ('BG5: every set switched off', '[a]! {x}\n[b]! {y}\n', 'every set of the file is switched off'),
        ('BG5: a sign written twice', '[a] {x}\n[c] cross(a??)\n', 'syntax error')):
    r = run(['--sets', w('s.txt', text)]); check(name + ': a clear error', r.returncode == 2 and want in r.stderr and sane(r), r.stderr[-200:])
r = run(['--sets', w('s.txt', '[d] {range(0, 9)}\n[c] cross(' + ', '.join(['d'] * 25) + ')\n'), '--count'])
check('BG6: a count beyond 2^64 is written without false digits', r.returncode == 0 and 'candidates: 1e25\n' in r.stdout, r.stdout[-200:])
r = run(['--sets', w('s.txt', '[r] {range(1, 100000)}\n[c] cross(r, r, r)\n  where len = 3\n'), '--count'])
check('BG3: a rough estimate where the conditions leave out whole parts: the exact count (729), not about 9', r.returncode == 0 and 'candidates: 729\n' in r.stdout, r.stdout[-200:] + r.stderr[-300:])
r = run(['--sets', w('s.txt', '[r] {range(1, 3000)}\n[c] cross(r, r)\n  where matches "^29992999$"\n'), '--count', '--count-limit', '10'])
check('an upper bound is written fewer than N on stdout', r.returncode == 0 and 'candidates: fewer than ' in r.stdout, r.stdout[-200:])

# ---- the points decided on 2026-12-20 (BG9b, BG10a, BG10b, BG10e)
for name, text, want in (
        ('BG9b: the placeholders of a date format in either case', '[d] dates(2024-01-01, 2024-01-02, dd/mm)\n', ['01/01', '02/01']),
        ('BG10a: a text where a number goes is the number it writes', '[a] {ab, abc} where(len = "2")\n', ['ab']),
        ('BG10a: compared with a number, a text that is no number makes the comparison false', '[a] {ab, abc} where(len = "ab" or len = 3)\n', ['abc'])):
    got, r = cands(text); check(name, r.returncode == 0 and got == want, repr((got, r.stderr[-200:])))
for name, text, want in (
        ('BG10a: in a calculation a text that is no number', '[a] {ab} where(len + "x" = 3)\n', '"x" is a text: here a number or a condition goes'),
        ('BG10b: a set that names itself', '[a] {x} where in a\n', "'a' contains itself"),
        ('BG10b: two composites made of each other', '[a] cross(b)\n[b] cross(a)\n', 'contains itself'),
        ('BG10b: two sets that name each other in a condition (before: one empty candidate)', '[a] {x} where in b\n[b] {y} where in a\n', 'contains itself'),
        ('BG10b: the candidate written as a cross, named in its lines (before: unknown name)', '[a] {x}\n[b] {y}\n[c] cross(a, b)\n  where in c\n', "'c' contains itself")):
    r = run(['--sets', w('s.txt', text)]); check(name + ': ' + want, r.returncode == 2 and want in r.stderr and sane(r), r.stderr[-200:])
r = run(['--sets', w('s.txt', '[a] {x}\n[b] {y} where in a\n[k] text(%s, max = 2)\n[c] cross(b, k)\n' % w('t.txt', 'abc\n')), '--count', '--quiet'])
check('BG10e: --count --quiet writes only the result (and the warnings; a host program may add results of its own, a word and its number)', r.returncode == 0 and r.stdout.startswith('candidates: 0\n') and all(re.fullmatch(r'\w+: \d+', l) for l in r.stdout.split('\n')[:-1]) and 'candidate' not in r.stderr.replace('no candidate to try', '') and 'note:' not in r.stderr and "text 'k'" not in r.stderr, repr((r.stdout, r.stderr[-300:])))

# ---- CD1 (2026-12-21): a cross used by another set is composed as the candidate is; the same strings both ways (SL2), in memory and on the fly
for name, cross, sets in (
        ('SL2: a floating component is a column', 'cross(a, floating(b))\n  where b = "y"', '[a] {x}\n[b] {y, z}\n\n[candidate] cross(a, b)'),
        ('SL2: a where line on a column and the text after the functions', 'cross(a, b) uppercase\n  where a = "x" or len > 3', '[a] {x, yy}\n[b] {1}\n\n[candidate] cross(a, b)'),
        ('SL2: sep is a word of the where lines', 'cross(a, b)\n  sep {"", "-"}\n  where sep = "-" or a = "x"', '[a] {x, y}\n[b] {1, 2}\n\n[candidate] cross(a, b)'),
        ('SL2: tail is a word of the where lines', 'cross(a)\n  tail {"", "!"}\n  where tail = "!" or a = "x"', '[a] {x, y}\n'),
        ('SL2: an optional set written twice, a floating one and a text', 'cross(a, a?, floating(b)?, {.})\n  sep {"", "-"}', '[a] {x, y}\n[b] {1}\n\n[candidate] cross(a, b)')):
    cand, r1 = cands(sets + '[c] ' + cross + '\n'); used, r2 = cands(sets + '[c] ' + cross + '\n[d] cross(c)\n'); fly, r3 = cands(sets + '[c] ' + cross + '\n[d] cross(c)\n', '--ram-budget', '0.0001')
    check(name + ': the same strings as the candidate, as a set and on the fly', r1.returncode == 0 and cand and sorted(set(cand)) == sorted(used) == sorted(fly), repr((cand, used, fly, r2.stderr[-200:], r3.stderr[-200:])))
got, r = cands('[a] {x, y}\n[b] {1, 2}\n[d] cross(a, {p, q})\n[w] d union b\n[c] cross(w, b)\n  sep {"", "-"}\n  where sep = "-" or b = "1"\n')
check('the columns of the candidate do not move when a set in braces of a cross becomes a set of its own (before: sep read another column)', r.returncode == 0 and 'xp-2' in got and len(got) == 18, repr((got, r.stderr[-200:])))

import shutil; shutil.rmtree(WORK, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
