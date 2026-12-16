#!/usr/bin/env python3
# Usage: python3 tests/collect_corpus.py [OUT] [--tier full|quick|none] [--only NAME,NAME] [--seeds 2,3] [--add PATH ...] [--slow S] [--keep-duplicates]
# Collects the corpus of the differential test (tests/parse_diff.py): every sets text that the module reads while its tests and its examples run, one file per distinct text.
# With the variable MOSAIC_DUMP_CORPUS=OUT the tool stringmosaic makes every context of the module (MosaicTestOptions.dump_corpus) copy the sets text it reads to OUT/HASH.sets
# (HASH: the first 24 hexadecimal digits of its SHA-256, so a text is kept once) and the files that its file(...) and text(...) name with a relative path to OUT/HASH.d/ (see
# src/mosaic_pdump.h); a program that passes the variable to the module in the same way makes a corpus of its own sets files. The script sets the variable and reads:
#   1. every ```sets block of the guide (docs/LANGUAGE.md) and of the documents at the root of the module, written next to a link to examples/ (as tests/t_examples.py does
#      with a copy), also the blocks without '#>' lines;
#   2. the sets files of examples/, and those of every --add PATH: a sets file, or a folder whose *.sets and *.txt files that have a line starting with '[' are read (a
#      corpus of a program, with its HASH.d folders; the sets files of a program);
#   3. the battery tests/run_tests.py TIER (default full, ~30 minutes; --only to run some tests; none: skip it): the language suites, the examples, the random tests and the
#      fuzzers with their fixed seeds;
#   4. with --seeds, the random tests and the fuzzers once more with each of those seeds (a bigger corpus).
# At the end every new file is read once with  stringmosaic --parse-dump  and the files that take more than --slow seconds (default 60: a set that explodes on purpose, a test of
# the limits) are moved to OUT/slow/, which tests/parse_diff.py does not read.
# Then the files that test the same thing twice are moved to OUT/dup/, which tests/parse_diff.py does not read either (--keep-duplicates: they stay): of the files that the
# readers accept, one for each pair of signatures (the configuration and the content: two files that differ only in their form are one); of the files with an error, one for
# each message and each shape of the line up to the place of the error (the names, the numbers and the texts do not count).
# OUT (default: TMPDIR/mosaic_corpus) must be outside the module: the corpus is big and is not committed. At the end it prints how many files it holds and how big it is.
import os, sys, re, glob, subprocess, tempfile, shutil, time
HERE = os.path.dirname(os.path.abspath(__file__)); MOD = os.path.dirname(HERE)

# the random tests and the fuzzers, and how each one takes a seed (after the program)
SEEDED = [('fuzz_picks', lambda s: [str(s)]), ('fuzz_pickrules', lambda s: [str(s)]), ('fuzz_text', lambda s: ['300', str(s)]), ('t_functions_random', lambda s: [str(s)]),
          ('t_filters_pieces', lambda s: [str(s)]), ('t_classes', lambda s: [str(s)]), ('t_pickset', lambda s: [str(s)]), ('t_picks_random', lambda s: [str(s)])]

def usage():
    for l in open(__file__, encoding='utf-8').read().split('\n')[1:]:
        if not l.startswith('#'): break
        print(l[2:])
    sys.exit(2)
args = sys.argv[1:]; out = None; tier = 'full'; only = None; seeds = []; slow = 60.0; dedup = True; adds = []
while args:
    a = args.pop(0)
    if a == '--tier' and args: tier = args.pop(0)
    elif a == '--only' and args: only = args.pop(0)
    elif a == '--seeds' and args: seeds = [int(x) for x in args.pop(0).split(',') if x]
    elif a == '--slow' and args: slow = float(args.pop(0))
    elif a == '--keep-duplicates': dedup = False
    elif a == '--add' and args: adds.append(os.path.abspath(args.pop(0)))
    elif a.startswith('-'): usage()
    else: out = a
if tier not in ('full', 'quick', 'none'): usage()
OUT = os.path.abspath(out or os.path.join(tempfile.gettempdir(), 'mosaic_corpus'))
if OUT == MOD or OUT.startswith(MOD + os.sep): print('the corpus goes outside the module (%s)' % MOD); sys.exit(2)
os.makedirs(OUT, exist_ok=True)
ENV = dict(os.environ, MOSAIC_DUMP_CORPUS=OUT)
def count():
    return len(glob.glob(os.path.join(OUT, '*.sets')))
t0 = time.time(); n0 = count(); before = set(glob.glob(os.path.join(OUT, '*.sets')))
work = tempfile.mkdtemp(prefix='corpus_')
print('building the tool ...', flush=True)
TOOL = os.path.join(work, 'bin', 'stringmosaic')
c = subprocess.run(['make', '-s', '-f', os.path.join(MOD, 'Makefile'), 'tool', 'BUILD=' + os.path.dirname(TOOL)], capture_output=True, text=True)
if c.returncode: print('build of stringmosaic failed:\n' + c.stdout + c.stderr); sys.exit(2)

def placed(path, tmp, empty):                                        # the relative paths of file(...) and text(...) start next to the sets file: a file with data files
    d = path[:-len('.sets')] + '.d'                                  # (HASH.d) is run as a copy in a folder of tmp that links them (that folder is also the current one)
    if not os.path.isdir(d): return path, empty
    t = os.path.join(tmp, os.path.basename(d)); p = os.path.join(t, os.path.basename(path))
    if not os.path.exists(p):
        os.makedirs(t, exist_ok=True); shutil.copy(path, p)
        for e in os.listdir(d): os.symlink(os.path.join(d, e), os.path.join(t, e))
    return p, t
def read(path, cwd):                                                 # the tool reads the file: the module copies it (and its data files) into the corpus
    subprocess.run([TOOL, '--parse-dump', path], cwd=cwd, env=ENV, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
# 1. the blocks of the guide and of the documents at the root
docs = [os.path.join(MOD, 'docs', 'LANGUAGE.md')] + sorted(glob.glob(os.path.join(MOD, '*.md')))
nb = 0; os.symlink(os.path.join(MOD, 'examples'), os.path.join(work, 'examples'))   # (the paths 'examples/word_list.txt' of the blocks start next to them)
for d in docs:
    text = open(d, encoding='utf-8').read()
    for m in re.finditer(r'^```sets[^\n]*\n(.*?)^```', text, re.M | re.S):
        p = os.path.join(work, 'block.txt'); open(p, 'w', encoding='utf-8').write(m.group(1)); read(p, MOD); nb += 1
print('the sets blocks of the guide and of the documents: %d (corpus: %d files)' % (nb, count()), flush=True)
# 2. the sets files of the examples and those added
def sets_files(d): return [f for f in sorted(glob.glob(os.path.join(d, '*.sets')) + glob.glob(os.path.join(d, '*.txt'))) if any(l.startswith('[') for l in open(f, encoding='utf-8', errors='replace'))]
for f in sets_files(os.path.join(MOD, 'examples')): read(f, MOD)
for a in adds:
    for f in (sets_files(a) if os.path.isdir(a) else [a]):
        p, cwd = placed(f, os.path.join(work, 'placed'), os.path.dirname(f)); read(p, cwd)
print('the examples%s (corpus: %d files)' % (''.join(', ' + a for a in adds), count()), flush=True)
# 3. the battery
if tier != 'none':
    cmd = [sys.executable, os.path.join(HERE, 'run_tests.py'), tier, '--tool', TOOL] + (['--only', only] if only else [])
    print('running %s (it can take ~30 minutes for full) ...' % ' '.join(cmd[1:]), flush=True)
    r = subprocess.run(cmd, cwd=MOD, env=ENV, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    tail = r.stdout.strip().splitlines()[-1:] if r.stdout.strip() else ['']
    print('  %s (exit code %d; the corpus does not need the tests to pass) (corpus: %d files)' % (tail[0], r.returncode, count()), flush=True)
# 4. more seeds
for s in seeds:
    for name, sa in SEEDED:
        tmp = tempfile.mkdtemp(dir=work)
        r = subprocess.run([sys.executable, os.path.join(HERE, name + '.py'), TOOL] + sa(s), cwd=MOD, env=dict(ENV, TMPDIR=tmp), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        shutil.rmtree(tmp, ignore_errors=True)
        print('  %s seed %d: exit code %d (corpus: %d files)' % (name, s, r.returncode, count()), flush=True)
# 5. the files too slow for the differential test
from concurrent.futures import ThreadPoolExecutor
def timed(path):
    p, cwd = placed(path, os.path.join(work, 'placed'), work)
    try: subprocess.run([TOOL, '--parse-dump', p], cwd=cwd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=slow); return None
    except subprocess.TimeoutExpired: return path
new = sorted(set(glob.glob(os.path.join(OUT, '*.sets'))) - before)
with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex: too_slow = [p for p in ex.map(timed, new) if p]
if too_slow:
    os.makedirs(os.path.join(OUT, 'slow'), exist_ok=True)
    for p in too_slow:
        for q in (p, p[:-len('.sets')] + '.d'):
            if os.path.exists(q): shutil.move(q, os.path.join(OUT, 'slow', os.path.basename(q)))
print('more than %g s for --parse-dump, moved to %s: %d files' % (slow, os.path.join(OUT, 'slow'), len(too_slow)), flush=True)
# 6. the files that test the same thing twice
def shape(s):                                                        # a line without what does not change how it is read: the names, the numbers, the texts
    for pat, to in ((r'"[^"]*"', '"s"'), (r"'[^']*'", "'s'"), (r'[^\W\d]+', 'a'), (r'\d+', '0'), (r'\s+', ' ')): s = re.sub(pat, to, s)
    return s
def key(path):
    p, cwd = placed(path, os.path.join(work, 'placed'), work)
    r = subprocess.run([TOOL, '--parse-dump', p], cwd=cwd, capture_output=True)
    o = (r.stdout + r.stderr).decode('utf-8', 'replace')
    sig = re.findall(r'^(?:content )?signature: (\w+)', o, re.M)
    if r.returncode == 0 and len(sig) == 2: return path, ('ok',) + tuple(sig)
    m = re.search(r'^message error [^:]*: (.*)\n(?:message \+: (.*)\n)?(?:message \+: ( *)\^)?', o, re.M)
    if not m: return path, ('other', path)                              # (kept: nothing to compare it with)
    line = (m.group(2) or '')[:len(m.group(3) or '') + 12] if m.group(3) is not None else ''
    return path, ('error', shape(re.sub(r'line \d+(, column \d+)?', 'line', m.group(1))), shape(line))
ndup = 0
if dedup:
    seen = set(); os.makedirs(os.path.join(OUT, 'dup'), exist_ok=True)
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
        for p, k in ex.map(key, sorted(glob.glob(os.path.join(OUT, '*.sets')))):
            if k not in seen: seen.add(k); continue
            ndup += 1
            for q in (p, p[:-len('.sets')] + '.d'):
                if os.path.exists(q): shutil.move(q, os.path.join(OUT, 'dup', os.path.basename(q)))
    print('files that test what another one tests, moved to %s: %d' % (os.path.join(OUT, 'dup'), ndup), flush=True)
shutil.rmtree(work, ignore_errors=True)
size = sum(os.path.getsize(os.path.join(dp, f)) for dp, _, fs in os.walk(OUT) for f in fs if os.path.basename(dp) != 'dup' and os.sep + 'dup' + os.sep not in dp + os.sep)
nd = len(glob.glob(os.path.join(OUT, '*.d')))
print('\ncorpus %s: %d sets files (%d new), %d with data files, %.1f MB, %.0f s' % (OUT, count(), count() - n0, nd, size / 1e6, time.time() - t0))
