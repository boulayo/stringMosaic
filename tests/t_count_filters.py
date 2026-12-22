#!/usr/bin/env python3
# Usage: python3 tests/t_count_filters.py <stringmosaic>
# The numbers that a run prints are the candidates that come OUT of the length window and the conditions of the candidate, not the ones the sets compose: --count is
# exact (the candidates are composed and counted) up to --count-limit, an estimate on a fixed sample beyond it, --count-exact to have it exact anyway; without the conditions
# of the candidate nothing changes; --list says the number before the conditions, with a note.
import os, sys, subprocess, tempfile, re, time, shutil
BIN = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='cf_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def w(name, text):
    p = os.path.join(WORK, name); open(p, 'w', newline='').write(text); return p              # (newline='': the same bytes on Windows, which a sample reads)
def run(text, *args, name='s.txt', timeout=300):
    p = w(name, text); return subprocess.run([BIN, '--sets', p] + list(args), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=timeout)
def nlist(text):                                                  # the number of candidates --list prints
    r = run(text, '--list', '10000000', '--quiet'); return len([l for l in r.stdout.split('\n') if l]) if r.returncode == 0 else None
def count(text, *args):
    r = run(text, '--count', *args); m = re.search(r'^candidates: (?:about |fewer than )?(\d+)$', r.stdout, re.M)
    return (int(m.group(1)) if m else None), r
w('lines.txt', 'l1\nl2\nl3\nl4\nm1\n')

# ---- --count after the filters: exact, and the same as what --list prints
CASES = [
    ('the length window', '[name] {anna, bob, clara}\n[year] {1990, 2001}\n[candidate] cross(name, year)\n  where len >= 9\n', 2, 6),
    ('like', '[a] {x, y, z}\n[b] {x1, y1, w}\n[candidate] cross(a, b)\n  where like "%1"\n', None, 9),
    ('not in NAME', '[a] {x, y, z}\n[b] {x, y, w}\n[bad] {xy, zx}\n[candidate] cross(a, b)\n  where not in bad\n', 7, 9),
    ('a condition on the pieces', '[a] {x, y, z}\n[b] {x, y, w}\n[candidate] cross(a, b)\n  where a != b\n', 7, 9),
    ('a streamed set, file(...)', '[a] {x, y, z}\n[f] file("lines.txt")\n[candidate] cross(a, f)\n  where like "%1"\n', None, 15),
    ('a streamed set, optional', '[a] {x, y, z}\n[f] file("lines.txt")\n[candidate] cross(a, f?)\n  where len >= 3\n', None, None),
    ('a pick', '[pool] {A, B, C, D}\n[h] pick 2 from pool\n  sep {""}\n[a] {x, y}\n[candidate] cross(h, a)\n  where like "A%"\n', 6, 24),
]
for nm, text, want, before in CASES:
    n, r = count(text); L = nlist(text)
    check('--count with %s: the candidates that pass' % nm, n is not None and n == L and (want is None or n == want) and 'after the conditions' in r.stderr, (n, L, want, r.stderr[-300:]))
    if before: check('--count with %s: the count before the filters is in the note' % nm, ('%d before' % before) in r.stderr and n < before, r.stderr[-300:])
    r = run(text, '--list', '1'); check('--list with %s: the number of the summary is the one before the conditions, and a note says so (E31)' % nm, re.search(r'candidates.*\n\(before the conditions: --count tells how many pass\)', r.stderr) is not None, r.stderr[-300:])

# the functions of the candidate: each candidate gives its variants, and the words say that the number before is before the functions too
fn = '[l] {a, b}\n[m] {1}\n[c] cross(l, m) uppercase\n'
n, r = count(fn); check('LT-a: --count with functions of the candidate: 4 after the functions and the conditions, 2 before', n == 4 == nlist(fn) and '(after the functions and the conditions; 2 before)' in r.stderr, r.stderr[-300:])
r = run(fn, '--list', '1'); check('LT-a: --list with functions of the candidate: the number before the functions and the conditions, and a note says so',
                              re.search(r'(?m)^2 candidates.*\n\(before the functions and the conditions: --count tells how many pass\)', r.stderr) is not None, r.stderr[-300:])
n, r = count('[a] {range(1, 30000)}\n[b] {x, y}\n[c] cross(a, b) uppercase\n  where len >= 3\n', '--count-limit', '10', '--count-sample', '100')
check('LT-a: an estimate with functions of the candidate says so too', '(after the functions and the conditions, estimated on a sample of ' in r.stderr, r.stderr[-300:])
# RV-a: the estimate counts how many variants each candidate of the sample gives (it took the share of the variants that passed: about 60000 here, the number before the functions)
A = '[a] {range(1, 30000)}\n[b] {sat, tea, xy, ok}\n\n[candidate] cross(a, b)'
for nm, text in (('uppercase', '[a] {range(1, 30000)}\n[b] {x, y}\n[c] cross(a, b) uppercase\n  where len >= 3\n'), ('capitalize', A + '[c] cross(b, a) capitalize\n  where len >= 4\n'),
                 ('leet (up to 8 variants)', A + '[c] cross(a, b) leet(0, 1000)\n  where len >= 4\n'), ('leet(1, 1) only (none for xy)', A + '[c] cross(a, b) leet(1, 1) only\n  where len >= 4\n'),
                 ('conditions that only some variants pass', A + '[c] cross(a, b) leet(0, 1000) uppercase\n  where like "%4%" and len >= 5\n')):
    ne, _ = count(text, '--count-exact'); n, r = count(text, '--count-limit', '10', '--count-sample', '20000')
    m = re.search(r'estimated on a sample of \S+ candidates \((\d+) before\), error about (\d+)%', r.stderr); err = int(m.group(2)) / 100 if m else 0
    check('RV-a: the estimate with %s in the candidate is inside 3 times its error of the exact count, and close' % nm,
          m and ne and n is not None and abs(n - ne) <= 3 * err * ne and abs(n - ne) <= 0.1 * ne, (n, ne, r.stderr[-300:]))
n, r = count(A + '[c] cross(a, b) leet(0, 1000)\n  where len < 4 and like "1%"\n', '--count-limit', '10', '--count-sample', '20000')
check('RV-a: none of the sample passes: an upper bound, with the variants per candidate, that contains the number (3)', n is not None and n >= 3 and 'none passed in a sample of' in r.stderr
      and 'fewer than' in r.stderr, r.stderr[-300:])

# without the conditions of the candidate nothing changes
plain = '[a] {x, y, z}\n[b] {x, y, w}\n\n[candidate] cross(a, b)'
n, r = count(plain); check('no filters: the same number and no note', n == 9 and nlist(plain) == 9 and 'after the conditions' not in r.stderr and 'estimated on a sample' not in r.stderr, r.stderr[-200:])
r = run(plain, '--list', '1'); check('no filters: --list has no note either', '9 candidates' in r.stderr and 'conditions' not in r.stderr, r.stderr[-200:])
n, r = count(plain, '--count-exact'); check('no filters, --count-exact: the same', n == 9 and 'after the conditions' not in r.stderr, r.stderr[-200:])

# ---- beyond the limit: an estimate on a fixed sample, inside the error it declares; --count-exact gives the real number
import random
rnd = random.Random(3)
def words(k, lo, hi): return [''.join(rnd.choice('abcdefghij') for _ in range(rnd.randint(lo, hi))) for _ in range(k)]
BIG = '[a] {%s}\n[b] {%s}\n[c] {%s}\n[d] {%s}\n[candidate] cross(a, b, c, d)\n  where len >= 9 and like "%%a%%"\n' % tuple(', '.join(words(k, 2, 6)) for k in (30, 30, 30, 25))
ne, re_ = count(BIG, '--count-exact')
check('--count-exact: composed and counted', ne is not None and 'estimated' not in re_.stderr and 'after the conditions' in re_.stderr, re_.stderr[-300:])
n1, r1 = count(BIG, '--count-limit', '1000'); n2, r2 = count(BIG, '--count-limit', '1000')
m = re.search(r'estimated on a sample of (\S+) candidates \((\d+) before\), error about (\d+)%', r1.stderr)
check('beyond --count-limit: an estimate, with the sample, the number before and the error', bool(m) and re.search(r'^about \S+ candidates', r1.stderr, re.M) is not None, r1.stderr[-400:])
check('the estimate is repeatable (fixed seed)', n1 is not None and n1 == n2 and r1.stderr == r2.stderr, (n1, n2))
if m and ne:
    err = max(int(m.group(3)), 1) / 100.0
    check('the estimate is inside 3 times the declared error of the exact count (%s vs %s, error %d%%)' % (n1, ne, int(m.group(3))), abs(n1 - ne) <= 3 * err * ne, (n1, ne, err))
    check('the estimate is close (a tenth of the count)', abs(n1 - ne) <= 0.1 * ne, (n1, ne))
    check('the note gives the number before the filters, more than the count', int(m.group(2)) > ne, m.group(2))
n3, r3 = count(BIG, '--count-limit', '1e12'); check('--count-limit above the count: exact', n3 == ne and 'estimated' not in r3.stderr, (n3, ne))
r = run(BIG, '--count', '--count-limit', 'abc'); check('--count-limit: a bad number is an error', r.returncode == 2, r.stderr[-200:])
for args, msg in ((('--count-limit', 'abc'), '--count-limit expects a number from 0 to 1e30 (found "abc")'), (('--count-limit', 'inf'), '--count-limit expects a number from 0 to 1e30 (found "inf")'),
                  (('--count-sample', '0'), '--count-sample expects a number from 1 to 1e19 (found "0")'), (('--threads', '+2'), '--threads expects a whole number from 0 to 2147483647 (found "+2")'),
                  (('--ram-budget', '0'), '--ram-budget expects a positive number of MB up to 1e12, also 0.5, 512k or 2g (found "0")'),
                  (('--count-limit', '0x10'), '--count-limit expects a number from 0 to 1e30 (found "0x10")'), (('--count-limit', '1e'), '--count-limit expects a number from 0 to 1e30 (found "1e")'),
                  (('--count-limit', 'nan'), '--count-limit expects a number from 0 to 1e30 (found "nan")'), (('--threads', '-0'), '--threads expects a whole number from 0 to 2147483647 (found "-0")'),
                  (('--ram-budget', '0x1p4'), '--ram-budget expects a positive number of MB up to 1e12, also 0.5, 512k or 2g (found "0x1p4")'),
                  (('--list', '2000000000000000000'), '--list expects a whole number from 1 to 1e18 (found "2000000000000000000")'),       # D10-e: above the highest value (10^18 + 1 would be
                  # 10^18 where a long double has the 53 bits of a double, as on macOS on ARM)
                  (('--count-sample', '1e20'), '--count-sample expects a number from 1 to 1e19 (found "1e20")'),
                  (('--ram-budget', '2e12'), '--ram-budget expects a positive number of MB up to 1e12, also 0.5, 512k or 2g (found "2e12")')):
    r = run(BIG, '--count', *args); check('D10-b, D10-c, D10-e: %s: the message of the reader of the module, the same in every program' % ' '.join(args), r.returncode == 2 and msg in r.stderr.splitlines(), r.stderr[-200:])
# ---- a set generated on the fly (10^12 concatenations): the sample takes only the beginning of each unit, and the walk of the unit stops there too (before: it went on to the end of
#      every unit without composing, and --count did not end); with the module's tool --list 1 stops at once as well (the program stops its walks by itself)
E1 = '[a] {' + ', '.join('e%d' % i for i in range(1000)) + '}\n[t] cross(a, a, a, a)\n'
t0 = time.time()
try: r4 = run(E1 + '[candidate] cross(t)\n  where len < 13\n', '--count', timeout=60); dt = time.time() - t0
except subprocess.TimeoutExpired: r4, dt = None, time.time() - t0
check('--count with the conditions of the candidate on 10^12 candidates generated on the fly: an estimate in a few seconds', r4 is not None and re.search(r'^candidates: about \d+$', r4.stdout, re.M) and 'estimated on a sample' in r4.stderr and dt < 30, dt)
t0 = time.time()
try: r5 = run(E1, '--list', '1', '--quiet', timeout=120); dt = time.time() - t0
except subprocess.TimeoutExpired: r5, dt = None, time.time() - t0
check('--list 1 on 10^12 candidates generated on the fly: the first one at once', r5 is not None and r5.stdout.split('\n')[0] == 'e0e0e0e0' and dt < 10, dt)

# ---- B3: the estimates look at the whole of a set generated on the fly, and say an error that contains the number
c = re.search(r'about ([\d.e+]+) candidates.*error about (\d+)%', r4.stderr if r4 else '', re.S); n4 = int(re.search(r'^candidates: (?:about |fewer than )?(\d+)$', r4.stdout, re.M).group(1)) if r4 else 0
check('B3: the estimate of the 10^12 on the fly, with its error, contains the exact number (1561600000; before: 310000000, error about 6%)', c is not None and abs(n4 - 1561600000) <= n4 * int(c.group(2)) / 100, (r4.stderr[-300:] if r4 else None))
Z1 = '[a] {' + ', '.join('a%d' % i for i in range(1, 61)) + '}\n[b] {' + ', '.join('b%d' % i for i in range(1, 61)) + '}\n[c] cross(a, b)\n  sep {"", "-"}\n  where len < 6 and a != "a1"\n'
nz = nlist(Z1 + '[candidate] cross(c)\n  where len >= 0\n')
cz, rz = count(Z1, '--ram-budget', '20k'); ez, rez = count(Z1, '--ram-budget', '20k', '--count-exact')
check('B3: a cross on the fly measured on all its elements: about the number of the list (1011; before: 1789)', nz == 1011 and cz is not None and abs(cz - 1011) <= 1011 * 0.05, (nz, cz, rz.stderr[-300:]))
check('B3: --count-exact composes the cross on the fly: exactly the number of the list', ez == 1011 and re.search(r'^1011 candidates', rez.stderr, re.M) is not None, (ez, rez.stderr[-300:]))
r = run('[a] {range(1, 300)}\n[y] {range(1, 300)}\n[c] cross(a, y)\n[e] {!}\n\n[candidate] cross(c, e)', '--count', '--ram-budget', '20k')
check('D10-b: --ram-budget 20k is 20 KB (a number of MB with its unit, as 512k and 2g): the cross does not fit and is generated on the fly', r.returncode == 0 and 'generated on the fly' in r.stderr, r.stderr[-300:])
c8, r8 = count('[a] {range(0, 99)}\n[b] {range(0, 99)}\n[s] {range(0, 249999)}\n\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n  where len < 5\n')
check('B3: no candidate of the sample passes: an upper bound that contains the number (38000; before: about 0, error about 100%)', c8 is not None and c8 >= 38000 and 'fewer than' in r8.stderr, (c8, r8.stderr[-300:]))
# ---- E24: the functions and the where lines of a set read from a file part after part are measured on a sample spread over all the file, and the error of that sample is in the
#      error of the count (they were measured on its first 4000 lines: on a sorted file the estimate was 50 times the number, with an error of 1 %); a file of at most 4000
#      lines is read whole and its count stays exact
w('big.txt', ''.join('w%d\n' % i for i in range(1, 200001)))
w('names.txt', 'anna\nbob\n'); w('years.txt', '1990\n2001\n')
n1, r1 = count('[w] file(big.txt) where len < 4\n[x] {range(1, 1000)}\n[candidate] cross(w, x)\n  where like "w%"\n', '--count-limit', '1', '--count-sample', '2000')
e1 = re.search(r'error about (\d+)%', r1.stderr); err = int(e1.group(1)) / 100 if e1 else 0
check('E24: a sorted file, after the conditions of the candidate: the estimate contains the exact number in the error it says (99000; before: about 4.95e6, error about 1%)', e1 is not None and n1 is not None and abs(n1 - 99000) <= 99000 * err, r1.stderr[-300:])
n2, r2 = count('[w] file(big.txt) where len < 4\n')
check('E24: the same file without the conditions of the candidate: about the exact number, inside the same error (99; before: about 4950)', n2 is not None and ('about %d candidates' % n2) in r2.stderr and abs(n2 - 99) <= 99 * err, (n2, r2.stderr[-300:]))
n3, r3 = count('[w] file(big.txt) where len < 4\n[n] file(names.txt)\n[y] file(years.txt)\n\n[candidate] cross(w, n, y)')
check('E24: with two files in memory beside it: about the exact number (396; before: about 19800)', n3 is not None and abs(n3 - 396) <= 396 * err, (n3, r3.stderr[-300:]))
open(os.path.join(WORK, 'crlf.txt'), 'wb').write(b'\xef\xbb\xbf' + b'abc\r\n' * 99999 + b'abc')
n4, r4 = count('[w] file(crlf.txt) where len = 3\n')
check('E24: \\r\\n, a BOM and a last line without its end: every line of the sample is whole, so the count is the lines (100000)', n4 == 100000, (n4, r4.stderr[-300:]))
w('long.txt', 'x' * 10000000 + '\n' + 'abc\n' * 4999)
t0 = time.time(); n5, r5 = count('[w] file(long.txt) where len = 3\n'); dt = time.time() - t0
check('E24: a line of 10 MB before 4999 short ones: about 4999, in a few seconds', n5 is not None and abs(n5 - 4999) <= 50 and dt < 20, (n5, dt, r5.stderr[-300:]))
w('small.txt', ''.join('w%d\n' % i for i in range(1, 4001)))
n6, r6 = count('[w] file(small.txt) where len < 4\n')
check('E24: a file of 4000 lines is read whole: the count is exact (99)', n6 == 99 and re.search(r'^99 candidates', r6.stderr, re.M) is not None and 'estimate' not in r6.stderr, (n6, r6.stderr[-300:]))
w('small2.txt', ''.join('w%d\n' % i for i in range(1, 4002)))
n7, r7 = count('[w] file(small2.txt) where len < 4\n')
check('E24: one line more and it is a sample: an estimate', n7 is not None and ('about %d candidates' % n7) in r7.stderr, (n7, r7.stderr[-300:]))
e2 = re.search(r'the count is an estimate, error about (\d+)%\)', r2.stderr)
check('E24-a: without conditions of the candidate the note says the error of the sample, and the exact number is inside it (99)', e2 is not None and n2 is not None and abs(n2 - 99) <= 99 * int(e2.group(1)) / 100, (n2, r2.stderr[-300:]))
w('one_long.txt', ''.join('w%05d\n' % i + ('a_line_that_is_long\n' if i == 5000 else '') for i in range(10000)))
n8, r8 = count('[w] file(one_long.txt) where len < 10\n'); x8, rx8 = count('[w] file(one_long.txt) where len < 10\n', '--count-exact')
check('E24-b: a where whose sample keeps every line (a mean of exactly 1): an estimate, not an exact number (10000; before: 10001 candidates, exact)', n8 == 10001 and 'about 10001 candidates' in r8.stderr, (n8, r8.stderr[-300:]))
check('E24-b: --count-exact composes it: 10000', x8 == 10000 and re.search(r'^10000 candidates', rx8.stderr, re.M) is not None, (x8, rx8.stderr[-300:]))
n9, r9 = count('[w] file(one_long.txt) capitalize only\n')
check('E24-c: without a where a mean of exactly 1 is an estimate too (capitalize only: about 10001; before: 10001 candidates, exact)', n9 == 10001 and 'about 10001 candidates' in r9.stderr, (n9, r9.stderr[-300:]))
w('upper.txt', ''.join('W%05d\n' % i + ('lower\n' if i == 5000 else '') for i in range(100001)))
n10, r10 = count('[w] file(upper.txt) uppercase\n'); x10, rx10 = count('[w] file(upper.txt) uppercase\n', '--count-exact')
check('E24-c: uppercase on 100001 uppercase lines and one that the sample passes by: about 100002, --count-exact composes 100003 (before: 100002, exact)', n10 == 100002 and 'about 100002 candidates' in r10.stderr
      and x10 == 100003, (n10, x10, r10.stderr[-300:]))

shutil.rmtree(WORK, ignore_errors=True)
print('\n%d checks, %d failed' % (ok + bad, bad)); sys.exit(1 if bad else 0)
