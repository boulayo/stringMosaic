#!/usr/bin/env python3
# Usage: python3 tests/t_replace.py <stringmosaic>
# Test of 'replace({a => pi, b => ci})' (every occurrence) and 'replace(all, {...})' (each subset of the occurrences) in the sets: for random elements and lists of
# rules, also combined with remove(1), leet, lowercase uppercase and reverse (in this order), the candidates printed by --list must coincide EXACTLY with a Python reference.
import os, sys, subprocess, tempfile, random, itertools
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='subst_'); random.seed(31)
LEET = {'a': '4', 'e': '3', 'i': '1', 'o': '0', 's': '5', 't': '7'}
def subst_all(s, rules):
    out = ''; i = 0
    while i < len(s):
        best = None
        for l, r in rules:
            if s.startswith(l, i) and (best is None or len(l) >= len(best[0])): best = (l, r)      # the longest left side; among equal ones, the last (E14)
        if best: out += best[1]; i += len(best[0])
        else: out += s[i]; i += 1
    return out
def subst_each(s, rules):
    res = set()
    def rec(i, acc):
        if i == len(s): res.add(acc); return
        best = None
        for l, r in rules:
            if s.startswith(l, i) and (best is None or len(l) >= len(best[0])): best = (l, r)      # the longest left side; among equal ones, the last (E14)
        rec(i + 1, acc + s[i])
        if best: rec(i + len(best[0]), acc + best[1])
    rec(0, ''); return res
def subseqs(s, k):
    res = set()
    def rec(i, acc, b):
        if i == len(s): res.add(acc); return
        rec(i + 1, acc + s[i], b)
        if b > 0: rec(i + 1, acc, b - 1)
    rec(0, '', k); return res
def leet(s):
    res = set()
    def rec(i, acc):
        if i == len(s): res.add(acc); return
        rec(i + 1, acc + s[i])
        if s[i].lower() in LEET: rec(i + 1, acc + LEET[s[i].lower()])
    rec(0, ''); return res
def reference(elems, lists, remove, dleet, dcase, drev):
    cur = set(elems)
    for each, rules in lists:
        for s in list(cur): cur |= (subst_each(s, rules) if each else {subst_all(s, rules)})
    if remove: cur = set().union(*[subseqs(s, remove) for s in cur])
    if dleet: cur = set().union(*[leet(s) for s in cur])
    if dcase: cur |= {s.lower() for s in cur} | {s.upper() for s in cur}
    if drev: cur |= {s[::-1] for s in cur}
    cur.discard('')
    return cur
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + note if note else ''), flush=True); ok += bool(cond); bad += not cond
def run(header, elems):
    p = os.path.join(WORK, 'sets.txt'); open(p, 'w').write('[x] {%s} %s\n' % (', '.join(elems), header))
    r = subprocess.run([TOOL, '--sets', p, '--list', '200000', '--quiet'], capture_output=True, text=True, errors='replace')
    lines = r.stdout.split('\n'); return {l for l in lines if l}, r
ALF = 'abeiost'
n_ok = 0
for t in range(60):
    elems = list({''.join(random.choice(ALF) for _ in range(random.randint(2, 6))) for _ in range(random.randint(1, 3))})
    lists = []
    for _ in range(random.randint(1, 2)):
        rules = []
        for _ in range(random.randint(1, 3)):
            l = ''.join(random.choice('abeiost') for _ in range(random.randint(1, 2)))
            if rules and random.random() < 0.25: l = random.choice(rules)[0]                    # the same left side again: the last rule wins (E14)
            rules.append((l, random.choice(['', 'pi', 'ci', 'X', '3', 'zz'])))
        lists.append((random.random() < 0.4, rules))
    remove = random.choice([0, 0, 1]); dl = random.random() < 0.3; dc = random.random() < 0.4; dr = random.random() < 0.3
    hdr = ' '.join('replace(' + ('0, 1000, ' if e else '') + '{' + ', '.join('%s => %s' % (l, r if r else '""') for l, r in rules) + '})' for e, rules in lists)
    hdr += (' remove(%d)' % remove if remove else '') + (' leet(0, 1000)' if dl else '') + (' lowercase uppercase' if dc else '') + (' reverse' if dr else '')
    got, r = run(hdr, elems)
    # the header lines printed by the program are not candidates: I remove the known ones
    cand = {g for g in got if not g.startswith(('sets', ' ', 'order')) and 'candidate' not in g}
    exp = reference(elems, lists, remove, dl, dc, dr)
    good = cand == exp
    if good: n_ok += 1
    else: check('case %d: %s | %s' % (t, hdr, elems), False, 'missing %s, extra %s' % (sorted(exp - cand)[:3], sorted(cand - exp)[:3]))
check('60 random cases (replace, replace(0, 1000, ..), two lists, with remove/leet/case/reverse): the set is identical to the reference', n_ok == 60, '%d of 60' % n_ok)
got, _ = run('replace({a => 0, a => 1})', ['sea']); check('E14: of two rules with the same left side the last one wins (sea, se1)', got == {'sea', 'se1'}, str(sorted(got)))
# the example of the manual
got, _ = run('replace({a => pi, b => ci})', ['baby'])
check('"baby" with replace({a => pi, b => ci}) -> the original and "cipiciy"', {'baby', 'cipiciy'} <= got)
# syntax errors
for hdr, frag in (('replace', 'takes its arguments in parentheses'), ('replace({a=pi})', 'line 1, column 20: syntax error'), ('replace({=>x})', 'line 1, column 20: syntax error'), ('replace({a=>b', 'line 1, column 19: syntax error')):
    _, r = run(hdr, ['abc']); check('wrong header "%s" refused' % hdr, r.returncode != 0 and frag in r.stderr, r.stderr.strip()[-80:])
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
