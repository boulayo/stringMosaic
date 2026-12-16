#!/usr/bin/env python3
# Usage: python3 tests/t_picks_doc.py <stringmosaic> [LANGUAGE.md]
# Every ```where block of the guide (the picks, § 6) must really work:
#   ```where   = a pick from the reference deck ([value], [suit]; the header '[hand] pick N from cross(value, suit)') and its lines; the program must accept it and
#                produce at least one candidate (unless the block declares '# empty'); if the block starts with '# each line below is an example on its own' every 'where' line is an example on its own,
#                with the header and the 'sep' lines in common;
#   ```sets    = a complete sets file: it is counted and listed.
import os, re, sys, subprocess, tempfile
TOOL = os.path.abspath(sys.argv[1]); HERE = os.path.dirname(os.path.abspath(__file__))
DOC = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, '..', 'docs', 'LANGUAGE.md')
W = tempfile.mkdtemp(prefix='picks_doc_')
REF = '''[value] {range(2, 10), J, Q, K, A}
[suit] {c, d, h, s}
'''
text = open(DOC, encoding='utf-8').read()
blocks = re.findall(r'```(where)\n(.*?)```', text, re.S)                 # (the ```sets blocks of the guide are checked by t_examples.py)
ok = bad = 0
def run(path, extra=()):
    return subprocess.run([TOOL, '--sets', path, '--quiet', '--pick-strict'] + list(extra), capture_output=True, text=True, errors='replace', timeout=300)
def run_case(i, kind, src, empty):
    global ok, bad
    p = os.path.join(W, 'b%s.txt' % i); open(p, 'w').write(src)
    r = run(p, ['--count'])
    m = re.search(r'^(about )?(\d+) candidates?(,|$)', r.stderr, re.M)       # "N candidates" (a host program may say more after a comma)
    good = r.returncode == 0 and m and (empty or int(m.group(2)) > 0)
    if good:
        r2 = run(p, ['--list', '5'])
        good = r2.returncode == 0 and (empty or len([l for l in r2.stdout.split('\n') if l]) > 0)
    print(('OK   ' if good else 'FAIL ') + 'block %s (%s): %s' % (i, kind, (m.group(2) + ' candidates') if m else r.stderr.strip()[-300:]), flush=True)
    if not good: print('--- source:\n' + src + '---'); bad += 1
    else: ok += 1
for i, (kind, body) in enumerate(blocks):
    if kind == 'sets': run_case(i, kind, body, '# empty' in body); continue
    lines = [l for l in body.split('\n') if l.strip() and not l.strip().startswith('#')]
    if re.match(r'#\s*each line below', body):               # alternatives: every 'where' line is an example on its own, with the header and the 'sep' lines in common
        head = [l for l in lines if not l.strip().startswith('where')]
        for j, l in enumerate([l for l in lines if l.strip().startswith('where')]): run_case('%d.%d' % (i, j), kind, REF + '\n'.join(head) + '\n' + l + '\n', '# empty' in l)
    else: run_case(i, kind, REF + body, '# empty' in body)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
