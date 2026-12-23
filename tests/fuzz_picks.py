#!/usr/bin/env python3
# Usage: python3 tests/fuzz_picks.py <stringmosaic> [seed] [number_of_cases]
# Fuzz of the picks in the sets file: valid files (the pools and picks of the tests, in the language of today) randomly corrupted
# (characters removed/inserted/swapped, lines duplicated or cut, words of the new language inserted). The program must ALWAYS answer cleanly: 0 (valid file)
# or 2 (error reported), with no crash, no sanitizer report and no hang. With a program built with -fsanitize=address,undefined it also finds invalid memory accesses.
import os, sys, random, subprocess, tempfile, importlib.util
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 300
W = tempfile.mkdtemp(prefix='fuzz_picks_'); rng = random.Random(SEED)
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
sys.argv = ['x', TOOL]
import t_picks_random as T
bases = []
BASE = """[value] {range(2, 10), J, Q, K, A}
[suit] {c, d, h, s}
[one] pick range(2, 3) from cross(value, suit)
  sep {"", "-"}
  sep {"|", "/"} at pieces = 3 and pos in {1, 2}
  where count(value in {J, Q, K}) >= 1
  where sum(case value when "J" then 10 when "Q" then 10 when "K" then 10 when "A" then 11 else value end) >= 20
  where ascending(idx)
[two] pick 2 from cross(value, suit) with replacement
  sep {+}
  where count(in {As}) >= 1
[candidates] one union two
[candidate] cross(candidates)
  tail {"", x1}
"""
bases.append(BASE)                                                   # the picks of a hand-written case with every kind of rule
for sd in range(40):
    cs = T.build_case(sd * 7 + 1)
    if cs: bases.append(T.case_text(*cs))
for (D, E) in T.special_cases()[:60:6]: bases.append(T.case_text(D, E))
ALF = list('()[]{}:=,.<>!%*/+-"#|&\\ \t\n') + list('abcdefghij0123456789') + ['not ', 'and ', 'or ', 'in ', 'if ', 'then ', 'else ', 'count(', 'every(', '=> ', '..', 'pieces', 'pos', 'a.', 'b.',
       'range(', 'cross(', 'union ', 'from ', 'pick ', 'with replacement', 'where ', 'sep ', ' at ', 'ascending(', 'case ', ' when ', ' end', 'segment', 'true', 'false', 'run(', 'file(', 'distinct ']
def mutate(t):
    t = list(t)
    for _ in range(rng.randint(1, 4)):
        op = rng.randrange(6); p = rng.randrange(len(t)) if t else 0
        if op == 0 and t: del t[p]
        elif op == 1: t.insert(p, rng.choice(ALF))
        elif op == 2 and t: t[p] = rng.choice(ALF)
        elif op == 3:
            s = ''.join(t); ls = s.split('\n'); q = rng.randrange(len(ls)); ls.insert(q, ls[rng.randrange(len(ls))]); t = list('\n'.join(ls))
        elif op == 4:
            s = ''.join(t); ls = s.split('\n'); q = rng.randrange(len(ls)); ls[q] = ls[q][:rng.randrange(len(ls[q]) + 1)]; t = list('\n'.join(ls))
        elif op == 5 and len(t) > 10: a = rng.randrange(len(t) - 5); b = a + rng.randrange(1, 5); t[a:b] = t[a:b][::-1]
    return ''.join(t)
bad = 0; nok = 0; nerr = 0
env = dict(os.environ); env['ASAN_OPTIONS'] = 'detect_leaks=0'
for n in range(N):
    txt = mutate(rng.choice(bases)); p = os.path.join(W, 'f%d.txt' % n); open(p, 'w', encoding='utf-8').write(txt)
    try:
        r = subprocess.run([TOOL, '--sets', p, '--count', '--quiet', '--pick-budget', '200000'] + (['--ram-budget', '0.000001'] if n % 3 == 0 else []), capture_output=True, text=True, errors='replace', timeout=60, env=env)
    except subprocess.TimeoutExpired:
        print('HUNG', p); bad += 1; continue
    if r.returncode not in (0, 2) or 'Sanitizer' in r.stderr or 'runtime error' in r.stderr:
        print('BAD code %d: %s\n%s' % (r.returncode, p, r.stderr[-600:])); bad += 1
    elif r.returncode == 0: nok += 1
    else: nerr += 1
print('fuzz picks: %d files, %d valid, %d with a reported error, %d BAD' % (N, nok, nerr, bad)); sys.exit(1 if bad else 0)
