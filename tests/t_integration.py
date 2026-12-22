#!/usr/bin/env python3
# Usage: python3 tests/t_integration.py          (needs a C compiler: $CC, or cc, gcc, clang; cmake for the CMake part, else that part is skipped)
# How a program uses the module, as docs/INTEGRATION.md says it:
#  - every example (examples/*.c) builds the shortest way,  cc -I include src/stringmosaic.c examples/X.c -lm -lpthread , with -Wall -Wextra and no warning, and does what it
#    says on a sets file with a streamed set, an optional set, separators and a condition: its candidates are those of the tool;
#  - every block of C code of README.md, README.it.md and docs/INTEGRATION.md is a piece of an example, line for line, so the code of the documents compiles and runs too;
#  - with cmake: the module builds with its CMakeLists.txt, and the examples build as a program that adds it with add_subdirectory (examples/CMakeLists.txt) and with FetchContent.
import os, re, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); MOD = os.path.dirname(HERE); EX = os.path.join(MOD, 'examples')
EXE = '.exe' if os.name == 'nt' else ''
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:900] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
CC = os.environ.get('CC') or next((c for c in ('cc', 'gcc', 'clang') if shutil.which(c)), None)
if not CC: print('SKIP: no C compiler'); sys.exit(0)
W = tempfile.mkdtemp(prefix='integration_')
def run(cmd, **kw): return subprocess.run(cmd, capture_output=True, text=True, errors='replace', timeout=600, **kw)
# the tool, the reference: built from the same sources
tool = os.path.join(W, 'stringmosaic' + EXE)
c = run([CC, '-O2', '-std=gnu11', '-DMOSAIC_TESTING', '-I', os.path.join(MOD, 'include'), '-o', tool, os.path.join(MOD, 'src', 'stringmosaic_cli.c'), os.path.join(MOD, 'src', 'stringmosaic.c'), '-lm', '-lpthread'] + (['-lshell32'] if os.name == 'nt' else []))
if c.returncode: print('FAIL: the tool does not build:', c.stderr[-800:]); sys.exit(1)
names = sorted(f[:-2] for f in os.listdir(EX) if f.endswith('.c'))
check('the examples are there: %s' % ', '.join(names), {'minimal', 'all_strings', 'count', 'units'} <= set(names))
bins = {}
for n in names:
    b = os.path.join(W, n + EXE)
    c = run([CC, '-O2', '-Wall', '-Wextra', '-I', os.path.join(MOD, 'include'), os.path.join(MOD, 'src', 'stringmosaic.c'), os.path.join(EX, n + '.c'), '-lm', '-lpthread', '-o', b])
    check('examples/%s.c builds the shortest way with -Wall -Wextra and no warning' % n, c.returncode == 0 and 'warning' not in c.stderr, c.stderr[-600:])
    if c.returncode == 0: bins[n] = b
# a sets file with a streamed set (a file of words), an optional set, two separators, a tail with an escape and a condition
open(os.path.join(W, 'words.txt'), 'w').write(''.join('w%04d\n' % i for i in range(3000)))
sets = os.path.join(W, 'sets.txt'); open(sets, 'w').write('[name] {anna, bob, "c\\td"}\n[w] file(words.txt) capitalize\n[year] {1990, 2001}\n[candidate] cross(name, w?, year)\n  sep {"", "-"}\n  where len <= 13\n')
want = run([tool, '--list', '100000000', '--quiet', sets], cwd=W).stdout
check('the sets file of the examples gives thousands of candidates, one with an escape', want.count('\n') > 10000 and 'c\\td' in want, want[:200])
def ex(n, *args): return run([bins[n]] + list(args), cwd=W) if n in bins else None
r = ex('minimal', sets); check('minimal: every candidate, in order (as the tool, without the escapes)', r and r.returncode == 0 and r.stdout == want.replace('c\\td', 'c\td'), r and r.stderr[-300:])
out = os.path.join(W, 'out.txt')
r = ex('all_strings', sets, out, '1'); check('all_strings with 1 thread: the lines of --list, in their order', r and r.returncode == 0 and open(out, encoding='utf-8').read() == want, r and r.stderr[-300:])
r = ex('all_strings', sets, out); got = open(out, encoding='utf-8').read() if os.path.exists(out) else ''
check('all_strings with all the CPUs: the same lines, each once, and their number on stderr', r and r.returncode == 0 and sorted(got.split('\n')) == sorted(want.split('\n')) and ('%d lines written' % want.count('\n')) in r.stderr, r and r.stderr[-300:])
r = ex('all_strings', sets, os.path.join(W, 'no', 'such', 'folder', 'x.txt')); check('all_strings into a folder that does not exist: exit code 2', r and r.returncode == 2, r and (r.returncode, r.stderr))
r = ex('count', sets); t = run([tool, '--count', '--quiet', sets], cwd=W)
n = re.search(r'^candidates: (?:about |fewer than )?(\d+)', t.stdout, re.M)
check('count: the number of the tool after the conditions, and the one before them', r and r.returncode == 0 and n and ('candidates: %s (after the conditions;' % n.group(1)) in r.stdout and 'before the conditions: ' in r.stdout, (r and r.stdout, t.stdout))
r = ex('count', os.path.join(W, 'missing.txt')); check('count on a file that does not exist: exit code 2 and the message through its callback', r and r.returncode == 2 and 'missing.txt' in r.stderr and '1 error(s)' in r.stderr, r and r.stderr)
bad_sets = os.path.join(W, 'bad.txt'); open(bad_sets, 'w').write('[a] {x}\n[b] {}\n\n[candidate] cross(a, b)')
r = ex('count', bad_sets); check('count: a warning goes through the callback and is counted', r and r.returncode == 0 and 'warnings: 1' in r.stdout, r and (r.stdout, r.stderr))
r = ex('units', sets); m = re.search(r'^units: (\d+)$', r.stdout if r else '', re.M)
check('units: the number of units and the two signatures', r and r.returncode == 0 and m and int(m.group(1)) >= 2 and 'content signature: ' in r.stdout, r and r.stdout)
if m:
    nu = int(m.group(1)); k = nu // 2
    parts = [ex('units', sets, str(a), str(b)) for a, b in ((0, k), (k, nu))]
    check('units: the units 0..%d and %d..%d, as two machines would compose them: together the lines of --list' % (k - 1, k, nu - 1), all(p and p.returncode == 0 for p in parts) and ''.join(p.stdout for p in parts) == want)
# the code of the documents: every ```c block is a piece of an example, line for line
lines = {n: [l.rstrip() for l in open(os.path.join(EX, n + '.c'), encoding='utf-8')] for n in names}
for doc in ('README.md', 'README.it.md', os.path.join('docs', 'INTEGRATION.md')):
    blocks = re.findall(r'^```c\n(.*?)^```', open(os.path.join(MOD, doc), encoding='utf-8').read(), re.M | re.S)
    for i, b in enumerate(blocks):
        bl = [l.rstrip() for l in b.rstrip('\n').split('\n')]
        where = [n for n, L in lines.items() if any(L[j:j + len(bl)] == bl for j in range(len(L) - len(bl) + 1))]
        check('%s, block of C %d: a piece of an example (%s)' % (doc, i + 1, ', '.join(where) or 'none'), where, bl[:3])
    if doc.endswith('INTEGRATION.md'): check('docs/INTEGRATION.md has blocks of C code', len(blocks) >= 5, len(blocks))
# CMake: the module alone, the examples with add_subdirectory and with FetchContent
if not shutil.which('cmake') or os.name == 'nt': print('SKIP the CMake part: no cmake%s' % (' (on Windows: the workflow builds with CMake on Linux)' if os.name == 'nt' else ''))
else:
    env = dict(os.environ, CC=CC)
    def cmake(src, b):
        c = run(['cmake', '-S', src, '-B', b], env=env)
        return c if c.returncode else run(['cmake', '--build', b], env=env)
    c = cmake(MOD, os.path.join(W, 'cm')); check('CMake: the library and the tool, with no warning', c.returncode == 0 and 'warning' not in c.stdout.lower(), (c.stdout + c.stderr)[-800:])
    c = cmake(EX, os.path.join(W, 'cmx')); check('CMake: the examples, with the module added by add_subdirectory', c.returncode == 0 and 'warning' not in c.stdout.lower(), (c.stdout + c.stderr)[-800:])
    r = run([os.path.join(W, 'cmx', 'all_strings' + EXE), sets, out, '1'], cwd=W) if c.returncode == 0 else None
    check('CMake: all_strings built with CMake gives the lines of --list', r and r.returncode == 0 and open(out, encoding='utf-8').read() == want, r and r.stderr[-300:])
    app = os.path.join(W, 'app'); os.makedirs(app); shutil.copy(os.path.join(EX, 'count.c'), app)
    open(os.path.join(app, 'CMakeLists.txt'), 'w').write('cmake_minimum_required(VERSION 3.21)\nproject(app LANGUAGES C)\ninclude(FetchContent)\n'
        'FetchContent_Declare(stringmosaic SOURCE_DIR "%s")\nFetchContent_MakeAvailable(stringmosaic)\nadd_executable(app count.c)\ntarget_link_libraries(app stringmosaic)\n' % MOD.replace('\\', '/'))
    c = cmake(app, os.path.join(W, 'cma')); r = run([os.path.join(W, 'cma', 'app' + EXE), sets], cwd=W) if c.returncode == 0 else None
    check('CMake: a program that takes the module with FetchContent and links it with target_link_libraries(app stringmosaic)', r and r.returncode == 0 and 'candidates: ' in r.stdout, (c.stdout + c.stderr)[-600:] + (r.stderr if r else ''))
shutil.rmtree(W, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
