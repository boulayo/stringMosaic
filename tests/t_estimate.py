#!/usr/bin/env python3
# Usage: python3 tests/t_estimate.py <stringmosaic>
# The estimate of the number of candidates of a pick (used when the exact count would take too long): every problem below is estimated (--pick-budget 1 skips the exact count) and compared with its
# exact count. The estimate must be within three times its own declared error (at least 12 %), and the error declared must be a small one: these rules prune well. The estimator is deterministic
# (fixed seeds). Then the case that cannot be estimated well (the rules cut only at the end) must say so.
import os, sys, subprocess, tempfile, re, math
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='estimate_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:400] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
DECK = '[suit] {h, d, c, s}\n[value] {A, K, Q, J, 10, 9, 8, 7}\n\n[candidate] cross(suit, value)'
POINTS = 'case value when "A" then 11 when "K" then 4 when "Q" then 3 when "J" then 2 else 0 end'
def pick(rules, size=5, repl='false', extra=''):
    return DECK + '[h] pick %s from cross(value, suit)%s\n  sep {" "}\n%s%s' % (size, ' with replacement' if repl == 'true' else '', extra, ''.join('  where %s\n' % r for r in rules))
PROBLEMS = [
 ('combinations with a king', pick(['ascending(idx, strict)', 'count(value = "K") >= 1'])),
 ('combinations, two spades and a pair of values', pick(['ascending(idx, strict)', 'count(suit = "s") >= 2', 'groups(value, 2) >= 1'])),
 ('arrangements with a bounded sum', pick(['sum(%s) <= 9' % POINTS], size=4)),
 ('arrangements, a flush', pick(['count(distinct suit) = 1'], size=4)),
 ('two ordered groups of three', pick(['ascending(idx, segment)', 'count(value = "K") >= 1'], size=6, extra='  sep {" / "} at pieces = 6 and pos = 3\n')),
 ('with replacement, bounded copies', pick(['count(value = "A") <= 2', 'count(suit = "s") >= 1'], size=4, repl='true')),
 ('a pattern', pick(['pattern((value = "K") . . (suit = "s")+)'], size=5)),
 ('an exact sum', pick(['sum(%s) = 11' % POINTS], size=3)),
]
def run(text, *knobs):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p, '--count'] + list(knobs), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=600)
for name, text in PROBLEMS:
    ex = run(text, '--pick-budget', '2000000000'); es = run(text, '--pick-budget', '1', '--pick-stats')
    m1 = re.search(r'^candidates: (?:about |fewer than )?(\d+)', ex.stdout, re.M); m2 = re.search(r'^candidates: (?:about |fewer than )?(\d+)', es.stdout, re.M); m3 = re.search(r'ESTIMATE (\d+) weighted leaves, error ([0-9.]+)%', es.stderr)
    if not (m1 and m3): check(name, False, (ex.stdout[-100:], es.stdout[-100:], es.stderr[-300:])); continue
    exact, est, err = int(m1.group(1)), int(m3.group(1)), float(m3.group(2)) / 100
    said = [l for l in es.stderr.split('\n') if re.search(r'\d candidates', l)]                         # E15: estimated, then collected in memory: the count is exact and says so
    check('%s: collected in memory, the count is the exact one and is not called an estimate' % name, m2 and int(m2.group(1)) == exact and said and 'about' not in said[0] and 'estimated' not in es.stderr, (m2 and m2.group(1), said, es.stderr[-200:]))
    dev = abs(est - exact) / exact if exact else abs(est)
    check('%s: exact %d, estimated %d (%.1f%%, declared error %.1f%%)' % (name, exact, est, 100 * dev, 100 * err), exact > 0 and dev <= max(0.12, 3 * err) and err <= 0.30, (exact, est, err))
# the two examples of the guide, in the SQL-like language, with their exact counts (computed by dynamic programming): the estimate is within three times its declared error
# (at least 15 %), and an error beyond 30 % is declared unreliable. With any seed: the error describes the estimate (tests/t_estimate_seeds.py: with 50 seeds the 10 cards are
# never beyond three times their error, and their error is beyond 30 % with 6 of them; 0.17.0 had chosen a seed with which the error it declared held)
CARDS = [v + s for v in 'A K Q J 10 9 8 7 6 5 4 3 2'.split() for s in '\u2665\u2666\u2663\u2660']
HAND = '[deck] {%s}\n[hand] pick 10 from deck\n  sep {" "}\n  sep {" / "} at pos in {3, 7}\n  where count(in {Q♦}) = 1\n  where count(like "K%%") >= 3\n  where count(like "J%%") >= 1\n  where count(like "%%♠") >= 2\n  where ascending(idx, segment)\n' % ', '.join(CARDS)
PAIRS7 = '[value] {A, K, Q, J, 10, 9, 8, 7, 6, 5, 4, 3, 2}\n[suit] {♥, ♦, ♣, ♠}\n[hand] pick 14 from cross(value, suit)\n  sep {" "}\n  sep {" / "} at pos % 2 = 0\n  where count(*) in {0, 2, 4} per value\n  where ascending(idx)\n'
for name, text, exact in (('10 cards of 52 with 4 conditions and 3-4-3 groups', HAND, 60749812200), ('7 pairs out of 52 cards (13 joint conditions)', PAIRS7, 563228952)):
    es = run(text, '--pick-budget', '1', '--pick-stats')
    m = re.search(r'ESTIMATE (\d+) weighted leaves, error ([0-9.]+)%', es.stderr)
    if not m: check(name, False, es.stderr[-300:]); continue
    est, err = int(m.group(1)), float(m.group(2)) / 100; dev = abs(est - exact) / exact
    check('%s: exact %d, estimated %d (%.1f%%, declared error %.1f%%)%s' % (name, exact, est, 100 * dev, 100 * err, ', declared unreliable' if err > 0.30 else ''),
          dev <= max(0.15, 3 * err) and (err <= 0.30) == ('UNRELIABLE' not in es.stderr), (exact, est, err, es.stderr[-200:]))
# the rules cut only at the end: the program says the estimate is unreliable (the pairs of the same value in two groups, with 13 conditions that look at the whole pick, are such a case)
vals = ['A', 'K', 'Q', 'J', '10', '9', '8', '7', '6', '5', '4', '3', '2']
hard = '[suit] {h, d, c, s}\n[value] {%s}\n[h] pick 14 from cross(value, suit)\n  sep {" "}\n  sep {" / "} at pieces = 14 and pos %% 2 = 0\n  where ascending(idx)\n%s' % (', '.join(vals), ''.join('  where count(value = "%s") in {0, 2, 4}\n' % v for v in vals))
r = run(hard)
check('rules that cut only at the end: declared unreliable (or accurate)', 'UNRELIABLE ESTIMATE' in r.stderr or re.search(r'error about [0-9]+%', r.stderr) is not None, r.stderr[-400:])
check('the count of that case finishes in reasonable time', r.returncode == 0)
# long picks (more than 32 objects: the stratified estimate). A plan whose first positions allow nothing has no leaves: an exact zero, not a crash (division by zero); the error declared
# comes from the variance of the probes: a rule that few random paths satisfy is declared unreliable, or is within three times its error
LONG = '[p] {a, b}\n[x] pick {33, 34} from p with replacement\n  where pieces = 33 or count(pos = 1 and idx = 1) + count(pos = 1 and idx = 2) = 0\n'
r = run(LONG)
m = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M)
check('a long pick with a plan that has no leaves: 2^33 candidates, no crash', r.returncode == 0 and m and int(m.group(1)) == 2 ** 33, (r.returncode, r.stdout[-100:], r.stderr[-300:]))
RUNS = '[p] {a, b, c}\n[x] pick 40 from p with replacement\n  where count(u, v, pos(v) = pos(u) + 1 and u = v) = 30\n'           # 10 runs: C(39, 9) * 3 * 2^9
exact = 211915132 * 3 * 2 ** 9
r = run(RUNS)
m = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M); e = re.search(r'error about (\d+)%', r.stderr)
dev = abs(int(m.group(1)) - exact) / exact if m else 1e9
check('a long pick whose rule few probes satisfy: the estimate is declared unreliable, or within three times its error (%.0f%% off)' % (100 * dev),
      r.returncode == 0 and m and ('UNRELIABLE' in r.stderr or (e and dev <= 3 * max(int(e.group(1)), 1) / 100.0)), (r.stdout[-100:], r.stderr[-300:]))
# RV-b: there the paths that weigh most are the rarest (the largest weights of the probes have a tail index below 2): declared unreliable with every seed (with seed 2 the
# variance of the probes said 26 %, and the estimate was 94 % below)
for seed in ('0', '1', '2'):
    r = run(RUNS, '--pick-seed', seed); check('RV-b: that pick with seed %s: declared unreliable' % seed, r.returncode == 0 and 'UNRELIABLE ESTIMATE' in r.stderr, r.stderr[-300:])
# the lookahead of the joint conditions (count(*) in {...} per KIND): with an order of the pool several kinds are open at once, and the objects they still need add up;
# the exact count of 3 cards in each of 2 suits (C(13, 3)^2 * C(4, 2) = 490776) must prune as much as today (14.0 million nodes; taking the largest need instead of
# the sum explores 19.5 million: mut_pickset.py, lookahead_need_not_summed, which the estimates found only by chance)
PS6 = '[value] {A, K, Q, J, 10, 9, 8, 7, 6, 5, 4, 3, 2}\n[suit] {h, d, c, s}\n[hand] pick 6 from cross(value, suit)\n  sep {" "}\n  where count(*) in {0, 3} per suit\n  where ascending(idx)\n'
r = run(PS6, '--pick-budget', '100000000', '--pick-stats'); m = re.search(r'(\d+) weighted leaves, (\d+) nodes explored', r.stderr)
check('the lookahead adds up what every open suit still needs: 490776 picks, at most 16 million nodes explored (%s)' % (m and m.group(2)), m and int(m.group(1)) == 490776 and int(m.group(2)) <= 16000000, r.stderr[-300:])
# V5-b: the replicas of a round of the estimate (and the probes of a long pick) run in parallel, each with its own generator: the estimate is the same with any number of threads;
# a set that is generated on the fly keeps the precision of the estimate (2 %), and one that is clearly collected in memory is counted exactly
def stats(text, *knobs):
    r = run(text, '--pick-budget', '1', '--pick-stats', *knobs)
    return r, [re.sub(r', [0-9.]+s,', ',', l) for l in r.stderr.split('\n') if l.startswith(('[est]', 'plan '))] + [l for l in r.stdout.split('\n') if l.startswith('candidates:')]   # (without the seconds)
for name, text in (('the sequential Monte Carlo of 5 cards', PROBLEMS[1][1]), ('the probes of a long pick', RUNS)):
    r1, s1 = stats(text, '--threads', '1'); r4, s4 = stats(text, '--threads', '4'); f1, g1 = stats(text, '--threads', '1', '--ram-budget', '1k'); f3, g3 = stats(text, '--threads', '3', '--ram-budget', '1k')
    check('V5-b: %s: the same estimate with 1 and 4 threads in memory, with 1 and 3 on the fly' % name, r1.returncode == r4.returncode == f1.returncode == f3.returncode == 0 and s1 == s4 and g1 == g3
          and 'ESTIMATE' in ''.join(s1) and 'ESTIMATE' in ''.join(g1), (s1[-2:], s4[-2:], g1[-2:], g3[-2:]))
FLY = pick(['count(value = "K") >= 1', 'count(suit = "s") >= 2'], size=5)
r = run(FLY, '--pick-budget', '1', '--pick-stats', '--ram-budget', '1k'); m = re.search(r'ESTIMATE \d+ weighted leaves, error ([0-9.]+)%', r.stderr); e = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M)
ex = run(FLY, '--pick-budget', '2000000000'); x = re.search(r'^candidates: (?:about |fewer than )?(\d+)', ex.stdout, re.M)
check('V5-b: a pick generated on the fly: the estimate keeps an error of at most 2%% (%s), and is near the exact count' % (m and m.group(1)), m and float(m.group(1)) <= 2.0 and e and x
      and abs(int(e.group(1)) - int(x.group(1))) <= 0.06 * int(x.group(1)), (r.stderr[-300:], r.stdout[-100:], ex.stdout[-100:]))
# the sample of the on-the-fly generation must not fall in step with the structure of a cross: 17576 concatenations of cross(l, l, l), those ending in z are 676 and the sample once saw none
def stream_count(text, budget='1k'):
    p = os.path.join(WORK, 'st.txt'); open(p, 'w', encoding='utf-8').write(text)
    r = subprocess.run([TOOL, '--sets', p, '--count', '--ram-budget', budget], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=600)
    m = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M); return (int(m.group(1)) if m else None), r
for cond, exact in (('like "%z"', 676), ('like "a%" or like "%z"', 1326)):
    c, r = stream_count('[l] {range(a, z)}\n[w] cross(l, l, l) where(%s)\n' % cond)
    check('a streamed cross(l, l, l) where(%s): estimated %s, exact %d' % (cond, c, exact), c is not None and 0.7 * exact <= c <= 1.4 * exact, (r.stdout[-200:], r.stderr[-200:]))
# EF11: a permute too big to compose: the sample takes a little of many units, and ends (it once walked all of the only unit)
c, r = stream_count('[w] permute(%s)\n  where like "%%ab%%"\n' % ', '.join('{%s}' % c for c in 'abcdefghijklmno'), '100'); m = re.search(r'error about (\d+)%', r.stdout + r.stderr); exact = math.factorial(14)
check('EF11: the estimate of a permute of 15 sets, within 3 times its error of the exact 14!', m and c and abs(c - exact) <= 3 * int(m.group(1)) / 100 * exact, (r.returncode, r.stdout[-200:], r.stderr[-200:]))
# RV-b: the error declared, recomputed from the rounds that --pick-stats prints (the particles N of each round and the estimates of its 8 replicas): the rounds after the
# first, weighted by N; the variance of a replica, the larger of that of the replicas and the one measured on their logarithms (e^v - 1, relative: an estimate of a replica
# is a product, close to lognormal); the variance of the mean grown by Birge's ratio when the means of the rounds (the first too) differ more than their errors say.
# tests/t_estimate_seeds.py measures on many seeds how often the exact count is beyond it
def declared(lines):
    rounds = [(int(m.group(1)), [float(x) for x in m.group(2).split()]) for m in (re.search(r' N=(\d+) .*replicas: (.*)', l) for l in lines) if m]
    R = 8; use = rounds[1:] if len(rounds) > 1 else rounds; mean = lambda e: sum(e) / R
    def var(e):
        v = sum((x - mean(e)) ** 2 for x in e) / (R - 1)
        if min(e) > 0: lm = sum(math.log(x) for x in e) / R; v = max(v, mean(e) ** 2 * math.expm1(sum((math.log(x) - lm) ** 2 for x in e) / (R - 1)))
        return v / R
    sw = sum(n for n, e in use); pm = sum(n * mean(e) for n, e in use) / sw; vp = sum(n * n * var(e) for n, e in use) / sw ** 2
    chi = sum((mean(e) - pm) ** 2 / (var(e) + vp) for n, e in rounds if mean(e) != pm)
    if len(rounds) > 1 and chi > len(rounds) - 1: vp *= chi / (len(rounds) - 1)
    err = math.sqrt(vp) / pm; dead = sum(x <= 0 for n, e in use for x in e)
    return pm, max(err, 0.5) if dead * 4 >= len(use) * R else err, len(rounds), chi > len(rounds) - 1
for name, text in (('the 10 cards of the guide', HAND), ('5 cards, two spades and a pair of values', PROBLEMS[1][1]), ('a pattern', PROBLEMS[6][1])):
    r, st = stats(text); m = re.search(r'ESTIMATE (\d+) weighted leaves, error ([0-9.]+)%', r.stderr)
    if not m: check('RV-b: %s: the estimate and its rounds' % name, False, r.stderr[-300:]); continue
    pm, err, nr, birge = declared(st)
    check('RV-b: %s: the error declared is the one of the rounds (%d round%s%s): %.4f%%, recomputed %.4f%%' % (name, nr, 's' if nr > 1 else '', ', Birge' if birge else '', float(m.group(2)), 100 * err),
          abs(int(m.group(1)) - pm) <= 1e-6 * pm + 1 and abs(float(m.group(2)) / 100 - err) <= 1e-3 * err + 5e-7, (m.group(0), pm, err, st[-3:]))
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
