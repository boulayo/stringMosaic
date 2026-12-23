#!/usr/bin/env python3
# Usage: python3 tests/t_pick_guess.py <stringmosaic>
# A pick whose count is huge (or only a guess: no random probe reaches a valid pick) must NOT be collected in memory: the collection walks the whole
# space, which is endless (10 cards out of 52, with a queen of diamonds, 3 kings, a jack, 2 spades and the two groups of five in descending order: 3.6e9 candidates, 11e12 hands to visit).
# It is generated on the fly instead: the first candidates arrive in seconds and all of them satisfy the rules.
import os, sys, subprocess, tempfile, codecs
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='pick_guess_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond

SETS = '''[value] {range(2, 10), J, Q, K, A}
[suit] {♠, ♥, ♦, ♣}
[hand] pick 10 from cross(value, suit)
  sep {" "}
  sep {" / "} at pieces = 10 and pos = 5
  where count(in {Q♦}) >= 1
  where count(value = "K") >= 3
  where count(value = "J") >= 1
  where count(suit = "♠") >= 2
  where descending(value, suit, segment)
'''
p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(SETS)
try:
    r = subprocess.run([TOOL, '--sets', p, '--list', '300'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=180)
except subprocess.TimeoutExpired:
    check('the first candidates arrive (no endless collection in memory)', False, 'timeout'); print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1)
lines = [l for l in r.stdout.split('\n') if l]
check('the first candidates arrive (no endless collection in memory)', r.returncode == 0 and len(lines) == 300, (r.returncode, len(lines), r.stderr[-300:]))
check('the set is generated on the fly', 'generated on the fly' in r.stderr or 'on-the-fly' in r.stderr, r.stderr[-300:])
import re
m = re.search(r'about (\d+) candidates', r.stderr); mer = re.search(r'error about (\d+)%', r.stderr)
# since the look-ahead of the counts the estimate of this case is accurate (3.6e9 exactly: the program says about 4.5e9, error 26%); a guess must still be declared. Either the estimate is declared unreliable, or it is of the right size
check('the count is declared unreliable, or it is an estimate of the right size with its error', 'UNRELIABLE ESTIMATE' in r.stderr or (m is not None and mer is not None and abs(int(m.group(1)) - 3.6e9) <= max(0.3 * 3.6e9, 3 * int(mer.group(1)) / 100.0 * 3.6e9)), r.stderr[-300:])
V = ['2', '3', '4', '5', '6', '7', '8', '9', '10', 'J', 'Q', 'K', 'A']; ORD = {v: i for i, v in enumerate(V)}; SU = ['♠', '♥', '♦', '♣']
def dec(l): return codecs.escape_decode(l.encode('utf-8'))[0].decode('utf-8')
def valid(line):
    g = dec(line).split(' / ')
    if len(g) != 2: return False
    cards = []
    for grp in g:
        cs = grp.split(' ')
        if len(cs) != 5: return False
        keys = [(ORD[c[:-1]], SU.index(c[-1])) for c in cs]
        if not all(keys[i] > keys[i + 1] for i in range(4)): return False
        cards += cs
    return (len(set(cards)) == 10 and 'Q♦' in cards and sum(c[:-1] == 'K' for c in cards) >= 3 and any(c[:-1] == 'J' for c in cards) and sum(c[-1] == '♠' for c in cards) >= 2)
check('every candidate listed satisfies the rules', len(lines) > 0 and all(valid(l) for l in lines), [l for l in lines if not valid(l)][:2])
check('the candidates listed are all different', len(set(lines)) == len(lines))
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
