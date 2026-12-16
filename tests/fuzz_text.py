#!/usr/bin/env python3
# Usage: python3 tests/fuzz_text.py <stringmosaic> [trials] [seed]     (stringmosaic: make, then build/stringmosaic)
# Random trials of the text(...) source: made-up texts (letters, accents, digits, spaces, newlines, dashes, apostrophes, symbols, cards), random parameters (max, min, boundaries, max_words,
# renders, one or two files), compared with the reference of ref_text.py. With --text-mode 2 (positional mode) it checks that the set of distinct strings is the same, with --text-mode 1 the sorted index.
import os, random, subprocess, sys, tempfile
CLI = os.path.abspath(sys.argv[1]); N = int(sys.argv[2]) if len(sys.argv) > 2 else 300; SEED = int(sys.argv[3]) if len(sys.argv) > 3 else 1
WORK = tempfile.mkdtemp(prefix='fuzz_testo_')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from ref_text import reference, spec
def unescape(line):
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]; out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
rnd = random.Random(SEED)
ALPHA = ['a', 'b', 'c', 'a', 'b', 'e', 'E', 'A', 'B', '1', '2', ' ', ' ', ' ', '\n', '\r\n', '\t', ',', '.', "'", '’', '-', '--', '—', 'é', 'è', 'ü', 'ß', 'æ', 'é',
         '♠', '♥', 'K', 'Q', 'α', 'Α', '"', '(', ')', ' ']
def text():
    n = rnd.randint(1, 400); return ''.join(rnd.choice(ALPHA) for _ in range(n))
bad = 0
for it in range(N):
    files = []
    for k in range(rnd.choice([1, 1, 1, 2])):
        f = 'f%d.txt' % k; open(os.path.join(WORK, f), 'w', encoding='utf-8', newline='').write(text()); files.append(f)
    maxc = rnd.randint(1, 14); minc = rnd.randint(1, maxc); words = rnd.random() < 0.5; maxwords = rnd.randint(1, 4) if words and rnd.random() < 0.6 else 0
    views = rnd.sample(['flow', 'flow_accents', 'exact'], rnd.randint(1, 3))
    sp = spec(files, maxc, minc, words, maxwords, views)
    open(os.path.join(WORK, 's.txt'), 'w').write('# 4.0\n[a] ' + sp + '\n')
    ref = reference(WORK, files, maxc, minc, words, maxwords, tuple(views))
    for extra in ([], ['--text-mode', '2'], ['--text-mode', '1']):
        r = subprocess.run([CLI, '--dump'] + extra + [os.path.join(WORK, 's.txt')], capture_output=True, text=True, errors='surrogateescape', cwd=WORK)
        if not ref:
            ok = r.returncode == 2 and 'produces no substring' in r.stderr
        else:
            lines = r.stdout.split('\n')[1:]
            try: got = [unescape(l) for l in lines if l != '']
            except Exception: got = None; print(r.stderr[:1500])
            ok = got is not None and r.returncode == 0 and set(got) == ref and (len(got) == len(ref) if extra != ['--text-mode', '2'] else len(got) >= len(ref))
        if not ok:
            bad += 1; print('FAIL seed %d iter %d %s %s' % (SEED, it, sp, extra), (r.returncode, r.stderr[-200:]), flush=True)
            os.system('cp -r %s %s/fail_%d_%d' % (WORK, tempfile.gettempdir(), SEED, it)); break
print('=== %d trials, %d FAIL ===' % (N, bad)); sys.exit(1 if bad else 0)
