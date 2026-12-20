#!/usr/bin/env python3
# Usage: python3 tests/t_win.py <stringmosaic>
# Numbers beyond 2^31: on Windows 'long' is 32 bits, on Linux 64. These cases went unnoticed as long as the tests ran only on Linux:
# here they run both on the Linux build (quick level) and on the exe under wine (win level of run_tests.py).
import os, sys, subprocess, tempfile, re
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='win_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:300] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def run(text, *args):
    p = os.path.join(WORK, 's.txt'); open(p, 'w').write(text)
    return subprocess.run([TOOL, '--sets', p, '--quiet'] + list(args), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=300)
def listed(r): return sorted(l for l in r.stdout.replace('\r', '').split('\n') if l)

# swap at any distance: the loop limit was p + 1 + INT_MAX in 'long'
r = run('[a] swap(1) {abc}\n', '--list', '100')
check('swap(1) on abc: swaps at any distance', listed(r) == ['abc', 'acb', 'bac', 'cba'], listed(r))
r = run('[a] swap(2, 2) {abcd}\n', '--list', '1000')
check('swap(2, 2) on abcd: produces swaps', len(listed(r)) > 10, listed(r))

# a composite generated on the fly with more than 2^31 concatenations: the number of elements was a 'long'
big = ''.join('[%s] {' % n + ', '.join('%s%d' % (n, i) for i in range(1300)) + '}\n' for n in 'abc') + '[t] cross(a, b, c)\n'
r = run(big, '--count', '--ram-budget', '64')
out = r.stdout + r.stderr
check('a cross of 1300^3 = 2197000000 on the fly: the count is exact', 'candidates: 2197000000' in out or '2197000000 candidates' in out, out[-300:])

# range() with a step that exceeds the end: a single entry (with a 32-bit 'long' v + step could become negative and loop forever)
r = run('[n] range(500000000, 999999999, 1700000000)\n', '--list', '10')
check('a range with a step bigger than the interval: one entry', listed(r) == ['500000000'], (r.returncode, listed(r), r.stderr[-200:]))

# E8: the units of work (direction, separator, prefix of the sets) stay below 2^31: with 250 001 separators the prefix of 10 000 gave 2.5e9 units, a negative 'long' on Windows, and the
# count after the conditions was the count before (2500010000); now the units are the same as on Linux and the count after the filters is an estimate on a sample
r = run('[a] {range(0, 99)}\n[b] {range(0, 99)}\n[s] {range(0, 249999)}\n\n[candidate] cross(a, b)\n  sep {""}\n  sep [s]\n  where len < 5\n', '--count')
out = r.stdout + r.stderr
check('250 001 separators and a condition of the candidate: the count after the filters is estimated, not the count before', r.returncode == 0 and re.search(r'^candidates: (about|fewer than) ', r.stdout, re.M) and 'candidates: 2500010000' not in out, out[-300:])

# paths and arguments with characters outside ASCII (Windows reads them in the ANSI code page unless the program converts them): the folder has a letter with an accent and the euro sign,
# the sets file reads a file(...) inside it, in memory and streamed (a tiny --ram-budget), and --dir creates a folder inside it
DIR = os.path.join(WORK, 'citt\u00e0_\u20ac'); os.makedirs(DIR, exist_ok=True)
open(os.path.join(DIR, 'words.txt'), 'w', encoding='utf-8').write('one\ntwo\n')
sp = os.path.join(DIR, 'sets.txt'); open(sp, 'w', encoding='utf-8').write('[w] file(%s)\n' % os.path.join(DIR, 'words.txt').replace('\\', '/'))
for how, extra in (('in memory', []), ('streamed', ['--ram-budget', '0.000001'])):
    r = subprocess.run([TOOL, '--sets', sp, '--list', '10', '--quiet'] + extra, capture_output=True, text=True, errors='replace', cwd=WORK, timeout=300)
    check('a sets file and a file(...) in a folder with non-ASCII characters, %s' % how, r.returncode == 0 and listed(r) == ['one', 'two'], (r.returncode, listed(r), r.stderr[-200:]))
# the path of a file that the sets file names, in the messages, with the separator of the system: on Windows the folder of the sets file has \ and the file writes sub/w.txt
# (it said Z:\...\sub/w.txt). On Windows the path of the sets file has \ already; the program under wine reads it as Z:\... too; on Linux that path does
# not exist and the folder has /
os.makedirs(os.path.join(DIR, 'sub'), exist_ok=True); open(os.path.join(DIR, 'sub', 'w.txt'), 'w').write('one\ntwo\n')
sp = os.path.join(DIR, 'sub_sets.txt'); open(sp, 'w', encoding='utf-8').write('[w] file("sub/w.txt")\n')
for p, sep in ([(sp, '\\')] if os.sep == '\\' else [('Z:' + sp.replace('/', '\\'), '\\'), (sp, '/')]):
    r = subprocess.run([TOOL, '--sets', p, '--list', '10', '--ram-budget', '0.000001'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=300)
    if r.returncode == 0: break
m = re.search(r'streaming: (.*) = \d+ bytes', r.stderr); shown = m.group(1) if m else ''
check('the path of a file read part after part: with the separator of the system only (%s)' % sep, shown.endswith(sep + 'sub' + sep + 'w.txt') and ('/' if sep == '\\' else '\\') not in shown,
      (r.returncode, r.stderr[-300:]))

print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
