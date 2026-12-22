#!/usr/bin/env python3
# Usage: python3 tests/t_bridge.py <stringmosaic>
# Test of the BRIDGE pick -> set: a set whose source is 'pick N from POOL' is filled with the strings of the pick, which then go through
# the functions of the set and the product with the other sets like any other set (also when another set copies it and adds functions).
# Reference: the picks and the product between sets redone here in Python.
import os, sys, subprocess, tempfile, itertools, collections
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='bridge_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + note[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def product(sets):
    out = collections.Counter()
    for mask in range(1, 1 << len(sets)):
        pick = [sets[i] for i in range(len(sets)) if (mask >> i) & 1]
        for t in itertools.product(*pick): out[''.join(t)] += 1
    return out
def sets_list(text, extra=()):
    p = os.path.join(WORK, 'sets.txt'); open(p, 'w').write(text)
    r = subprocess.run([TOOL, '--sets', p, '--list', '10000000', '--quiet'] + list(extra),
                       capture_output=True, text=True, errors='replace', cwd=WORK, timeout=600)
    return r, collections.Counter(l for l in r.stdout.split('\n') if l)
def upper(s): return ''.join(c.upper() if 'a' <= c <= 'z' else c for c in s)
def lower(s): return ''.join(c.lower() if 'A' <= c <= 'Z' else c for c in s)
def capitalize_first(s): return (upper(s[0]) + lower(s[1:])) if s else s

VALUES = ['2', '3', '4', '5', '6', '7', '8', '9', '10', 'J', 'Q', 'K', 'A']; SUITS = ['c', 'd', 'h', 's']
CARDS = [(v, s) for v in VALUES for s in SUITS]                      # the order of cross(value, suit)
DECK = '[value] {%s}\n[suit] {%s}\n' % (', '.join(VALUES), ', '.join(SUITS))          # the picks write the cross: pick N from cross(value, suit) (its columns are visible there)
def picks(n, cond, seps, ordered):
    """the strings of 'pick n from cross(value, suit)' (without replacement): ordered = 'where ascending(idx)' (one order per subset)"""
    gen = itertools.combinations(range(len(CARDS)), n) if ordered else itertools.permutations(range(len(CARDS)), n)
    out = []
    for idx in gen:
        objs = [CARDS[i] for i in idx]
        if cond(objs):
            for sp in seps: out.append(sp.join(v + s for v, s in objs))
    return list(dict.fromkeys(out))
FACES = {'J', 'Q', 'K'}
PAIR = '[pair] pick 2 from cross(value, suit)\n  sep {"", "-"}\n  where count(value in {J, Q, K}) >= 1 and count(suit = "h") >= 1\n  where ascending(idx)%s\n'
E1 = picks(2, lambda o: any(v in FACES for v, s in o) and any(s == 'h' for v, s in o), ['', '-'], True)
check('the reference pick has candidates', len(E1) > 100, str(len(E1)))

# 1. set from a pick + normal set
r, got = sets_list(DECK + PAIR % '' + '[year] {1999, 2024}\n[c] cross(pair?, year?)\n')
check('bridge: product with a normal set', r.returncode == 0 and got == product([E1, ['1999', '2024']]), r.stderr[-300:])
# 2. functions on the strings of the pick: in the header of the pick and on a copy of it
for opts, fn in (('capitalize', lambda s: [s, capitalize_first(s)]), ('uppercase', lambda s: [s, upper(s)]), ('reverse', lambda s: [s, s[::-1]])):
    el = list(dict.fromkeys(x for s in E1 for x in fn(s)))
    r, got = sets_list(DECK + PAIR % (' ' + opts) + '[year] {1999}\n[c] cross(pair?, year?)\n')
    check('bridge + %s in the header of the pick' % opts, r.returncode == 0 and got == product([el, ['1999']]), r.stderr[-300:])
    r, got = sets_list(DECK + PAIR % '' + '[hand] pair %s\n[year] {1999}\n[c] cross(hand?, year?)\n' % opts)
    check('bridge + %s on a copy of the pick' % opts, r.returncode == 0 and got == product([el, ['1999']]), r.stderr[-300:])
# 3. where on the strings of the pick (a function of the set, after the pick)
r, got = sets_list(DECK + PAIR % '\n' + '[strings] pair where not like "%-%"\n[year] {1999}\n[c] cross(strings?, year?)\n')
check('bridge + where(...) on the strings', r.returncode == 0 and got == product([[s for s in E1 if '-' not in s], ['1999']]), r.stderr[-300:])
# 4. two sets from two picks of the same pool
ea = picks(1, lambda o: all(s == 'h' for v, s in o), [''], True)
eb = picks(2, lambda o: len({s for v, s in o}) == 1 and sum(VALUES.index(v) + 2 for v, s in o) >= 20, ['+'], True)
r, got = sets_list(DECK + '[x] pick 1 from cross(value, suit)\n  where count(suit = "h") = 1\n[y] pick 2 from cross(value, suit)\n  sep {+}\n'
                          '  where count(distinct suit) = 1 and count(value in {10, J, Q, K, A}) = 2\n  where ascending(idx)\n[c] cross(x?, y?)\n')
eb2 = picks(2, lambda o: len({s for v, s in o}) == 1 and all(v in {'10', 'J', 'Q', 'K', 'A'} for v, s in o), ['+'], True)
check('bridge: two sets from two picks of the same pool', r.returncode == 0 and got == product([ea, eb2]), r.stderr[-300:])
# 5. errors and limits
r, _ = sets_list('[x] pick 2 from nonexistent\n')
check('error: pool that does not exist', r.returncode != 0 and 'nonexistent' in r.stderr, r.stderr[-300:])
r, _ = sets_list(DECK + '[x] pick from cross(value, suit)\n')
check('error: pick without how many', r.returncode != 0, r.stderr[-300:])
EG = picks(3, lambda o: any(v in FACES for v, s in o) and any(s == 'h' for v, s in o), [''], False)
r, got = sets_list(DECK + '[x] pick 3 from cross(value, suit)\n  where count(value in {J, Q, K}) >= 1 and count(suit = "h") >= 1\n')
check('no cap: a set from a pick with more than 40000 elements (%d)' % len(EG), len(EG) > 40000 and r.returncode == 0 and got == product([EG]),
      '%d elements, rc=%d %s' % (len(EG), r.returncode, r.stderr[-200:]))
r, got = sets_list(DECK + '[x] pick 2 from cross(value, suit)\n  where count(suit = "h") = 2 and count(suit = "s") = 2\n[y] {ab}\n[c] cross(x?, y?)\n')
check('pick without candidates: clear error or empty set that does not block the others',
      (r.returncode != 0 and ('no ' in r.stderr or 'empty' in r.stderr)) or got == product([[], ['ab']]), r.stderr[-300:])
print('bridge: %d OK, %d FAIL' % (ok, bad))
sys.exit(1 if bad else 0)
