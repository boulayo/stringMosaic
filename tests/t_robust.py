#!/usr/bin/env python3
# Usage: python3 tests/t_robust.py <stringmosaic>
# 2.13: ROBUSTNESS. "No limits" (2.12) means that names, separators, tails, lists, paths, lines and messages can have ANY length: none of these cases must kill the
# program (signal, stack smashing, sanitizer) nor print a summary truncated in the middle of a character. A case found this way: the sets summary wrote the lists of
# change/replace into a 600-byte buffer and the program died with a long list. Each case runs with the summary (without --quiet) and with --list: the program may exit with a clear
# error (code 1/2) but never with a signal (code < 0) nor with a sanitizer message. Better if run with an ASan/UBSan build.
import os, sys, subprocess, tempfile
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
case('an element of 200000 characters with lowercase uppercase and the summary', '[a] lowercase uppercase {%s}\n' % L(200000), want_ok=True)
case('change with a list of 3000 characters (summary)', '[a] change(1, {%s}) {ab}\n' % ', '.join(chr(0x4e00 + i) for i in range(3000)), want_ok=True)
case('replace with 500 rules of 40 characters (summary)', '[a] replace({%s}) {ab}\n' % ', '.join('%s%d => %s' % (L(20, 'q'), i, L(20, 'z')) for i in range(500)), want_ok=True)
case('2000 replace on the same line', '[a] %s {ab}\n' % ' '.join('replace({a%d => b})' % i for i in range(2000)), want_ok=True)
case('300 functions one after the other', '[a] %s {ab}\n' % ' '.join(['lowercase uppercase', 'reverse', 'capitalize'] * 100), want_ok=True)
case('300 replaces one after the other (summary)', '[a] %s {ab}\n' % ' '.join('replace({a => %s})' % chr(0x4e00 + i) for i in range(300)), want_ok=True)
case('3 change with a list of 40 characters each', '[a] %s {ab}\n' % ' '.join('change(1, {%s})' % ', '.join(chr(0x4e00 + i * 40 + j) for j in range(40)) for i in range(3)), want_ok=True)
case('bars with nothing (a bar is an unexpected symbol)', '[a] | | | {ab}\n', want_ok=False)
case('a line with 100000 functions', '[a] %s {ab}\n' % ' '.join(['lowercase uppercase'] * 50000), want_ok=True)
case('a separator of 5000 characters', '[a] {one}\n\n[b] {two}\n\n[s] {%s}\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n' % L(5000, '-'), want_ok=None)
case('a tail of 5000 characters', '[a] {one}\n\n[t] {%s}\n[candidate] cross(a)\n  tail {""}\n  tail [t]\n' % L(5000, '!'), want_ok=None)
case('3000 separators', '[a] {one}\n\n[b] {two}\n\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n[s] {%s}' % ', '.join('s%d' % i for i in range(3000)), want_ok=None)
case('a file with a path of 5000 characters', '[a] file(%s)\n' % L(5000, 'p'), want_ok=False)
case('a file with a path of 5000 characters after two functions', '[a] lowercase uppercase reverse file(%s)\n' % L(5000, 'p'), want_ok=False)
case('a union with 20000 functions on one part (100 KB)', '[a] (b where(len > 1) %s) union (b where(not (len > 1)))\n[b] {one, two}\n' % ' '.join(['lowercase uppercase'] * 20000), want_ok=True)
case('where with a condition of 100 KB', '[a] (b where(%s) leet) union (b where(not (len > 1)))\n[b] {one, two}\n' % ' and '.join(['len > 1'] * 8000), want_ok=None)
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
        check('%s in %s: a clear error' % (src, enc.upper()), r.returncode == 2 and '(%s): the file is UTF-16\n' % os.path.join(WORK, 'w16.txt') in r.stderr, 'rc=%d %s' % (r.returncode, r.stderr[-300:]))
import shutil; shutil.rmtree(WORK, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
