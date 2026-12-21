#!/usr/bin/env python3
# Usage: python3 tests/fuzz_cross.py STRINGMOSAIC [N] [SEED]
# Random crosses (optional, repeated and floating components, lists in braces, sep, 'sep ... at', tail, directions, functions of the header, where lines on the
# columns, on sep and tail, on n and on the whole text), each run three ways that must give the same strings: as the candidate, as a set that another set uses
# ([z] cross(c)), and as that set generated on the fly (a memory limit too small to hold it). A set keeps each string once, the candidate may give it more times:
# the strings are compared without their order and without repetitions. If one way gives an error, the others must give the same error.
import os, sys, random, subprocess, tempfile

TOOL = os.path.abspath(sys.argv[1]); N = int(sys.argv[2]) if len(sys.argv) > 2 else 300; SEED = int(sys.argv[3]) if len(sys.argv) > 3 else 20261221
WORK = tempfile.mkdtemp(prefix='fuzz_cross_'); ok = bad = 0


def run(text, *extra):
    p = os.path.join(WORK, 'c.txt'); open(p, 'w', encoding='utf-8').write(text)
    r = subprocess.run([TOOL, '--list', '100000000', '--quiet', '--threads', '1'] + list(extra) + [p], capture_output=True, text=True, errors='replace', timeout=120)
    err = [l for l in r.stderr.split('\n') if l.startswith('sets:')]
    return r.returncode, (sorted(set(r.stdout.split('\n')[:-1])) if r.returncode == 0 else err[:1])


def make(rng):
    names = ['a', 'b', 'k'][:rng.randint(1, 3)]; items = []
    for _ in range(rng.randint(1, 4)):
        r = rng.random()
        if r < 0.15: items.append(rng.choice(['{p, q}', '{.}', '{x, "-"}']))
        else:
            n = rng.choice(names); f = rng.random()
            items.append(('floating(%s)' % n if f < 0.25 else n) + ('?' if rng.random() < 0.35 else ''))
    names = [n for n in names if any(it.split('(')[-1].rstrip(')?') == n for it in items)]             # (only the sets the cross uses: the others would be pieces of the candidate too)
    sets = ''.join('[%s] {%s}\n' % (n, ', '.join(rng.sample(['x', 'y', 'xy', 'yx', '1', '12', ''], rng.randint(1, 3)))) for n in names)
    head = 'cross(%s)' % ', '.join(items)
    if rng.random() < 0.15: head += ' ' + rng.choice(['uppercase', 'reverse', 'left(3)'])
    cols = [n for n in names if sum(1 for it in items if it.split('(')[-1].rstrip(')?') == n) == 1]
    lines = ''
    if rng.random() < 0.5: lines += '  sep {%s}\n' % ', '.join(rng.sample(['""', '"-"', '"."'], rng.randint(1, 2)))
    if rng.random() < 0.15: lines += '  sep {/} at pos = 1\n'
    if rng.random() < 0.3: lines += '  tail {"", "!"}\n'
    if rng.random() < 0.2: lines += '  directions both\n'
    if rng.random() < 0.7:
        atoms = ['len > %d' % rng.randint(1, 5), 'len <= %d' % rng.randint(2, 7), 'n = %d' % rng.randint(1, 3), 'sep = "-"', 'tail = "!"', 'like "x%"']
        for c in cols: atoms += ['%s = "x"' % c, '%s != "y"' % c, '%s like "%%y"' % c, 'len(%s) = 1' % c]
        if len(cols) > 1: atoms.append('%s != %s' % (cols[0], cols[1]))
        cond = rng.choice(atoms)
        for _ in range(rng.randint(0, 2)): cond = '(%s) %s %s' % (cond, rng.choice(['and', 'or']), ('not ' if rng.random() < 0.2 else '') + rng.choice(atoms))
        lines += '  where %s\n' % cond
    return sets + '[c] ' + head + '\n' + lines


rng = random.Random(SEED)
for i in range(N):
    text = make(rng)
    cand = run(text); used = run(text + '[z] cross(c)\n'); fly = run(text + '[z] cross(c)\n', '--ram-budget', '0.00001')
    if fly[0] != 0 and fly[1] and 'would give about' in fly[1][0]: fly = used                 # (it cannot be generated on the fly: functions applied while it is composed)
    if cand[0] != 0 and 'contains itself' in ' '.join(cand[1]): continue
    same = cand == used == fly
    if same: ok += 1
    else:
        bad += 1
        if bad <= 10: print('FAIL case %d\n%s--- candidate %r\n--- as a set %r\n--- on the fly %r\n' % (i, text, cand, used, fly))
print('crosses three ways: %d cases, %d OK, %d FAIL' % (N, ok, bad))
import shutil; shutil.rmtree(WORK, ignore_errors=True)
sys.exit(1 if bad else 0)
