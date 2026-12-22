#!/usr/bin/env python3
# Usage: python3 tests/t_estimate_seeds.py <stringmosaic> [SEEDS]     (SEEDS: how many seeds per pick, default 50; several minutes)
# Whether the error that the estimate of a pick declares describes it: hard picks whose exact count is known are estimated with SEEDS different seeds (--pick-seed), and
# the script counts how often |estimate - exact| exceeds 1, 2 and 3 times the declared error (the one of --pick-stats, also when the estimate is declared unreliable, above
# 30 %). For a normal error that is about 32 %, 5 % and less than 1 %. The pick of 40 objects whose rule cuts only at the end must always be declared unreliable, and it is
# left out of the total (its error says only that it cannot be measured).
import os, sys, subprocess, tempfile, re, math, shutil
TOOL = os.path.abspath(sys.argv[1]); SEEDS = int(sys.argv[2]) if len(sys.argv) > 2 else 50; WORK = tempfile.mkdtemp(prefix='seeds_')
DECK = '[suit] {h, d, c, s}\n[value] {A, K, Q, J, 10, 9, 8, 7}\n\n[candidate] cross(suit, value)'
def pick(rules, size=5):
    return DECK + '[h] pick %s from cross(value, suit)\n  sep {" "}\n%s' % (size, ''.join('  where %s\n' % r for r in rules))
CARDS = ', '.join(v + s for v in 'A K Q J 10 9 8 7 6 5 4 3 2'.split() for s in '\u2665\u2666\u2663\u2660')
RUNS = '[p] {a, b, c}\n[x] pick %d from p with replacement\n  where count(u, v, pos(v) = pos(u) + 1 and u = v) = %d\n'       # n objects, k neighbours equal: C(n - 1, k) * 3 * 2^(n - 1 - k)
PICKS = [   # (name, sets file, exact count, declared unreliable: always, never, or None: either)
 ('10 cards of 52, 4 conditions, 3-4-3 groups (the guide)', '[deck] {%s}\n[hand] pick 10 from deck\n  sep {" "}\n  sep {" / "} at pos in {3, 7}\n  where count(in {Q♦}) = 1\n  where count(like "K%%") >= 3\n'
                                                            '  where count(like "J%%") >= 1\n  where count(like "%%♠") >= 2\n  where ascending(idx, segment)\n' % CARDS, 60749812200, None),
 ('7 pairs out of 52 cards (the guide, section 6.10)', '[value] {A, K, Q, J, 10, 9, 8, 7, 6, 5, 4, 3, 2}\n[suit] {♥, ♦, ♣, ♠}\n[hand] pick 14 from cross(value, suit)\n  sep {" "}\n  sep {" / "} at pos % 2 = 0\n'
                                                       '  where count(*) in {0, 2, 4} per value\n  where ascending(idx)\n', 563228952, False),
 ('30 objects, 22 neighbours equal (a rule that cuts only at the end)', RUNS % (30, 22), math.comb(29, 22) * 3 * 2 ** 7, None),
 ('40 objects, 30 neighbours equal (the probes of a long pick)', RUNS % (40, 30), math.comb(39, 30) * 3 * 2 ** 9, True),
 ('5 cards, two spades and a pair of values (collected in memory)', pick(['ascending(idx, strict)', 'count(suit = "s") >= 2', 'groups(value, 2) >= 1']), 52808, False),
 ('5 cards, a pattern (collected in memory)', pick(['pattern((value = "K") . . (suit = "s")+)']), 170520, False),
]
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:500] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
print('pick: over 1, 2, 3 times the declared error; declared unreliable; deviation from the exact count: mean, standard; declared error: median', flush=True)
tot = [0, 0, 0, 0]
for name, text, exact, unreliable in PICKS:
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    over, unrel, devs, errs = [0, 0, 0], 0, [], []
    for s in range(1, SEEDS + 1):
        r = subprocess.run([TOOL, '--sets', p, '--count', '--pick-budget', '1', '--pick-stats', '--pick-seed', str(s)], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=600)
        m = re.findall(r'ESTIMATE (\d+) weighted leaves, error ([0-9.]+)%', r.stderr)
        if r.returncode != 0 or len(m) != 1: check('%s, seed %d: one estimate' % (name, s), False, r.stderr[-300:]); continue
        est, err = int(m[0][0]), float(m[0][1]) / 100; dev = (est - exact) / exact
        devs.append(dev); errs.append(err); unrel += 'UNRELIABLE' in r.stderr; over = [o + (abs(dev) > k * err) for o, k in zip(over, (1, 2, 3))]
    n = len(devs); pc = [100.0 * o / max(n, 1) for o in over]
    print('  %s: %s; unreliable %d of %d; deviation %+.1f%%, %.1f%%; error %.2f%%' % (name, ', '.join('%.0f%%' % x for x in pc), unrel, n, 100 * sum(devs) / max(n, 1),
          100 * math.sqrt(sum(d * d for d in devs) / max(n, 1)), 100 * sorted(errs)[n // 2] if n else 0), flush=True)
    if unreliable: check('%s: declared unreliable with every seed' % name, unrel == n == SEEDS, (unrel, n)); continue
    check('%s: %s3 times the error exceeded at most once' % (name, 'never declared unreliable, ' if unreliable is False else ''), (unreliable is None or unrel == 0) and over[2] <= 1, (unrel, over))
    tot = [t + x for t, x in zip(tot, over + [n])]
pc = [100.0 * x / max(tot[3], 1) for x in tot[:3]]
print('all the estimates but those of the 40 objects (%d): over 1, 2, 3 times the error %.1f%%, %.1f%%, %.1f%%' % (tot[3], *pc))
check('all together: 2 times the error exceeded at most a little more often than for a normal error (5%%, here at most 8%%), 3 times at most 1%% (%.1f%%, %.1f%%)' % (pc[1], pc[2]),
      tot[3] > 0 and pc[1] <= 8 and pc[2] <= 1, pc)
shutil.rmtree(WORK, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
