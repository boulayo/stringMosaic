#!/usr/bin/env python3
# Usage: python3 tests/t_stringmosaic.py <stringmosaic>      (stringmosaic: make [SAN=asan], then build/stringmosaic or build-asan/stringmosaic)
# Tests the tool of the module, and the module through it: the examples of the guide, the ```sets blocks of docs/LANGUAGE.md (same '#>' syntax as t_examples.py).
#   - every example that expects an error ('#> error:') must fail with that message; every other must succeed (code 0), with no crash or sanitizer errors;
#   - if the example has ONE SINGLE visible set (not off) and says '#> elements:', the elements of that set must be exactly those;
#   - '#> count:' likewise on the number of elements of the single visible set.
# With stringmosaic built with SAN=asan the memory of the module alone is checked too, leaks included (every example frees its context).
import os, sys, re, subprocess, tempfile
CLI = os.path.abspath(sys.argv[1])
MOD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')     # the guide of the module (its blocks read the data files of examples/)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:700] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def unesc(line):                        # stringmosaic --dump writes \\ \n \r as escapes
    return re.sub(r'\\(.)', lambda m: {'n': '\n', 'r': '\r', '\\': '\\'}.get(m.group(1), m.group(0)), line)
def parse(text):
    d = {'elements': None, 'count': None, 'error': None, 'options': False}; last = None
    for l in text.split('\n'):
        l = l.rstrip('\r')
        m = re.match(r'#>\+ ?(.*)$', l)
        if m and last == 'elements': d['elements'] += ' | ' + m.group(1).strip(); continue
        m = re.match(r'#> ?(elements|contains|not contains|count|options|error|warning):[ ]?(.*)$', l)
        if not m: continue
        k, v = {'elements': 'elements', 'contains': 'contains', 'not contains': 'not contains', 'count': 'count', 'options': 'options', 'error': 'error', 'warning': 'warning'}[m.group(1)], m.group(2); last = k
        if k == 'elements': d['elements'] = v.strip()
        elif k == 'count': d['count'] = int(v)
        elif k == 'error': d['error'] = v.strip()
        elif k == 'options': d['options'] = True
    return d
def run(name, text, cwd):
    d = parse(text)
    if '#>' not in text: return                                  # a data file (word list), not an example
    if d['options']: return                                    # an example with options of its own is t_examples.py's
    tmp = tempfile.NamedTemporaryFile('w', suffix='.txt', dir=cwd, delete=False, encoding='utf-8'); tmp.write(text); tmp.close()
    try:
        env = dict(os.environ, ASAN_OPTIONS='detect_leaks=1', UBSAN_OPTIONS='print_stacktrace=1')
        r = subprocess.run([CLI, '--dump', tmp.name], capture_output=True, text=True, errors='replace', cwd=cwd, timeout=300, env=env)
        r2 = subprocess.run([CLI, '--dump', '--contexts', '4', tmp.name], capture_output=True, text=True, errors='replace', cwd=cwd, timeout=300, env=env) if r.returncode == 0 else None
    finally: os.unlink(tmp.name)
    sane = r.returncode >= 0 and 'FATAL ERROR' not in r.stderr and 'Sanitizer' not in r.stderr and 'runtime error' not in r.stderr
    if d['error'] is not None:
        check(name + ': expected error', sane and r.returncode != 0 and d['error'] in r.stderr, 'rc=%d %s' % (r.returncode, r.stderr[-300:])); return
    if r2 is not None and (r2.returncode != 0 or r2.stdout != r.stdout or 'ThreadSanitizer' in r2.stderr):    # several contexts in the same process, in different threads: same result (and, with mosaic_cli tsan, no race)
        check(name + ' (4 contexts in 4 threads)', False, 'rc=%d %s' % (r2.returncode, r2.stderr[-300:])); return
    if r.returncode != 0 or not sane:
        check(name, False, 'rc=%d %s' % (r.returncode, r.stderr[-300:])); return
    # sets of the output: "[name] [role] elements: N" followed by the N elements (if streamed: none)
    sets = []; lines = r.stdout.split('\n'); i = 0
    while i < len(lines):
        m = re.match(r'\[(.*?)\](.*?)  elements: (\d+)(  \((?:from|generated).*)?$', lines[i])
        if m:
            n = int(m.group(3)); strm = bool(m.group(4)); els = [unesc(x) for x in lines[i + 1:i + 1 + (0 if strm else n)]]
            sets.append((m.group(1), m.group(2), n, els, strm)); i += 1 + (0 if strm else n)
        else: i += 1
    vis = [s for s in sets if '[off]' not in s[1] and '[merged' not in s[1]]
    sets_only = not re.search(r'(?m)^\[@(?!rules)|^\s*(sep|tail|directions)\b|^\[[^\]]*\]\s*(cross|permute)\(.*(\n[ \t].*)*\n\s*where\b', text)   # sections and the lines of a cross
                                                                 # (of the candidate written as one): they change the candidates, not the sets
    if sets_only and len(vis) == 1 and not vis[0][4] and (d['elements'] is not None or d['count'] is not None):
        if d['elements'] is not None:
            exp = set('' if x == '""' else x for x in d['elements'].split(' | ')) if d['elements'] else set(); got = set(vis[0][3])     # ("" is the empty text)
            check(name, got == exp, 'missing %s | extra %s' % (sorted(exp - got)[:8], sorted(got - exp)[:8]))
        else:
            check(name, vis[0][2] == d['count'], 'count %d instead of %d' % (vis[0][2], d['count']))
    else:
        check(name + ' (processing only)', True)
# ---- L17: --set NAME shows one set alone (its elements after its functions), without composing the candidate
W = tempfile.mkdtemp(prefix='set_')
def tool(text, *args):
    p = os.path.join(W, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([CLI] + list(args) + [p], capture_output=True, text=True, errors='replace', cwd=W, timeout=120)
open(os.path.join(W, 'names.txt'), 'w').write('anna\nbob\n')
SETS = '[name] {anna, bob}\n[year] {1990}\n[word] {x} uppercase\n[candidate] cross(name, year, [word])\n  sep {"", "-"}\n  where len > 50\n'
r = tool(SETS, '--set', 'word', '--list', '10', '--quiet'); check('L17: --set word --list 10: the set alone, after its functions', r.returncode == 0 and r.stdout.split() == ['x', 'X'], (r.returncode, r.stdout, r.stderr[-200:]))
r = tool(SETS, '--set', 'WORD', '--count'); check('L17: --set with --count (a name in any case)', r.returncode == 0 and 'candidates: 2' in r.stdout, (r.stdout, r.stderr[-200:]))
r = tool(SETS, '--set', 'nothing', '--list', '10'); check('L17: --set with a name that is no set: the error', r.returncode == 2 and 'there is no set named "nothing"' in r.stderr, (r.returncode, r.stderr[-200:]))
r = tool('[c] {a, b}\n[w] pick 2 from c\n  sep {-}\n[x] {z}\n', '--set', 'w', '--list', '10', '--quiet'); check('L17: --set on a pick: its picks', r.returncode == 0 and sorted(r.stdout.split()) == ['a-b', 'b-a'], (r.stdout, r.stderr[-200:]))
r = tool('[n] file(names.txt) uppercase\n[x] {z}\n', '--set', 'n', '--list', '10', '--quiet'); check('L17: --set on a set read from a file: its lines after its functions', r.returncode == 0 and r.stdout.split() == ['anna', 'ANNA', 'bob', 'BOB'], (r.stdout, r.stderr[-200:]))
r = tool('[a]! {p, q}\n[c] cross(a, {1})\n', '--set', 'a', '--list', '10', '--quiet'); check('L17: --set on a set switched off and used as an ingredient', r.returncode == 0 and r.stdout.split() == ['p', 'q'], (r.stdout, r.stderr[-200:]))
r = tool('[a] {p}\n[b] {q}\n\n[candidate] cross(b, floating(a?))\n', '--set', 'a', '--list', '10', '--quiet'); check('L17: --set on an optional floating set: its elements', r.returncode == 0 and r.stdout.split() == ['p'], (r.stdout, r.stderr[-200:]))
# E33: the candidate written as a cross with functions: --set on one of its components is that set alone (not after the functions of the candidate), --set with its name the candidates
E33 = '[l] {a, b}\n[m] {1}\n[c] cross(l, m) uppercase\n'
r = tool(E33, '--set', 'l', '--list', '10'); check('E33: --set on a component of the candidate: its elements, without the functions of the candidate', r.returncode == 0 and r.stdout.split() == ['a', 'b'] and r.stderr.endswith('2 candidates\n'), (r.stdout, r.stderr[-200:]))
want = tool(E33, '--list', '10').stdout
for name in ('c', 'C'): r = tool(E33, '--set', name, '--list', '10'); check('E33: --set %s, the name of the candidate written as a cross: the candidates' % name, r.returncode == 0 and r.stdout == want and want.split()[-4:] == ['a1', 'A1', 'b1', 'B1'], (r.stdout, r.stderr[-200:]))
r = tool(E33.replace(' uppercase', ''), '--set', 'c', '--list', '10', '--quiet'); check('E33: --set with the name of the candidate also without functions', r.returncode == 0 and r.stdout.split() == ['a1', 'b1'], (r.stdout, r.stderr[-200:]))
r = tool('[w] {"a\\tb\\u0001c", "A♥"}\n', '--dump'); check('D3: --dump prints the elements with the rule of --list (A♥ as it is, a tab and a control character as escapes)', r.returncode == 0 and 'a\\tb\\x01c\nA♥\n' in r.stdout, (r.stdout[:200], r.stderr[-200:]))
# Y15: --help lists the options for who uses the tool (exit code 0), --help-tests those for the tests (SM-i), and the README files of the module name every option of
# --help and no other one; every option with a value says so when the value is missing
r = subprocess.run([CLI, '--help'], capture_output=True, text=True); names = main_names = set(re.findall(r'(?<![\w-])--[a-z][\w-]*', r.stdout))
rt = subprocess.run([CLI, '--help-tests'], capture_output=True, text=True); test_names = set(re.findall(r'(?<![\w-])--[a-z][\w-]*', rt.stdout))
check('SM-i: --help names --help-tests and no option of the tests; --help-tests lists them', r.returncode == rt.returncode == 0 and '--help-tests' in names and not (test_names & names - {'--list', '--count', '--dump'})
      and {'--text-mode', '--pick-budget', '--twice', '--contexts', '--parse-dump', '--parse-ast'} <= test_names, (sorted(names), sorted(test_names)))
for doc in ('README.md', 'README.it.md'):
    got = set(re.findall(r'(?<![\w-])--[a-z][\w-]*', open(os.path.join(MOD, doc), encoding='utf-8').read()))
    check('Y15: %s names every option of --help that is not for the tests, and only options of --help' % doc, r.returncode == 0 and len(main_names) > 12 and main_names <= got <= names,
          (r.returncode, sorted(main_names - got), sorted(got - names)))
valued = re.findall(r'(--[a-z][\w-]*) (?:N|X|FILE|NAME|MB|1\|2)\b', r.stdout + rt.stdout)
wrong = [n for n in valued if (lambda q: q.returncode != 2 or 'option %s is missing its value' % n not in q.stderr)(subprocess.run([CLI, n], capture_output=True, text=True))]
check('Y15: every option of --help that takes a value (%d): "option --X is missing its value" without it' % len(valued), len(valued) >= 10 and not wrong, wrong)
r = subprocess.run([CLI, '--bogus'], capture_output=True, text=True); check('Y15: an unknown option: exit code 2, and where the options are', r.returncode == 2 and 'stringmosaic --help' in r.stderr, (r.returncode, r.stderr))
# SM-i: the sets file alone: every candidate on stdout (with --threads 1 the lines of --list in their order, with more threads the same lines), the summary on stderr
# (--quiet: only the count); no sets file: a short message and the usage, exit code 2
hello = os.path.join(MOD, 'examples', 'hello.txt')
def plain(*args):
    q = subprocess.run([CLI] + list(args), capture_output=True, timeout=300); q.stdout = q.stdout.replace(b'\r\n', b'\n'); return q
want = plain('--list', '1000', hello).stdout; r1 = plain('--threads', '1', hello); r4 = plain('--threads', '4', hello); rq = plain('--quiet', hello)
check('SM-i: the sets file alone, --threads 1: every candidate on stdout, the lines of --list in their order', r1.returncode == 0 and r1.stdout == want and want.count(b'\n') == 16, (r1.returncode, r1.stdout[:200]))
check('SM-i: the sets file alone, --threads 4: the same lines', r4.returncode == 0 and sorted(r4.stdout.split(b'\n')) == sorted(want.split(b'\n')), r4.stdout[:200])
check('SM-i: the summary of the sets on stderr; --quiet leaves only the count', re.search(rb'(?m)^  name +4\b', r1.stderr) and b'20 candidates' in r1.stderr and rq.returncode == 0
      and sorted(rq.stdout.split(b'\n')) == sorted(want.split(b'\n')) and b'name' not in rq.stderr and b'20 candidates' in rq.stderr, (r1.stderr[-300:], rq.stderr[-300:]))
r = tool('[c] {a, b}\n[w] pick 2 from c\n  sep {-}\n[x] {z}\n', '--set', 'w', '--quiet'); check('SM-i: --set alone: the elements of the set on stdout', r.returncode == 0 and sorted(r.stdout.split()) == ['a-b', 'b-a'], (r.stdout, r.stderr[-200:]))
r = subprocess.run([CLI], capture_output=True, text=True); check('SM-i: no sets file: a short message, the usage, exit code 2', r.returncode == 2 and 'no sets file' in r.stderr and 'usage: stringmosaic' in r.stderr and not r.stdout, (r.returncode, r.stderr))
r = subprocess.run([CLI, '--quiet', '--threads', '2'], capture_output=True, text=True); check('SM-i: options without a sets file: the same message', r.returncode == 2 and 'no sets file' in r.stderr, (r.returncode, r.stderr))
r = subprocess.run([CLI, '--contexts', '2', hello], capture_output=True, text=True); check('SM-i: --contexts compares --list, --count or --dump: without them exit code 2', r.returncode == 2 and '--list, --count or --dump' in r.stderr, (r.returncode, r.stderr))
if os.path.exists('/dev/full'):
    with open('/dev/full', 'wb') as full: r = subprocess.run([CLI, hello], stdout=full, stderr=subprocess.PIPE, text=True)
    check('SM-i: every candidate on a full standard output: exit code 2, "cannot write the standard output"', r.returncode == 2 and 'cannot write the standard output' in r.stderr, (r.returncode, r.stderr[-200:]))
# Y13: the tool gives the variable MOSAIC_DUMP_CORPUS to the module (MosaicTestOptions.dump_corpus), which copies there the sets text it reads (tests/collect_corpus.py)
cd = os.path.join(W, 'corpus'); p = os.path.join(W, 'c.txt'); open(p, 'w').write('[a] {x}\n')
r = subprocess.run([CLI, '--list', '1', p], capture_output=True, text=True, env=dict(os.environ, MOSAIC_DUMP_CORPUS=cd))
if sys.platform != 'win32':                                       # (on Windows the module writes no corpus: mosaic_pdump.h)
    check('Y13: MOSAIC_DUMP_CORPUS: the sets text copied into the folder', r.returncode == 0 and os.path.isdir(cd) and [open(os.path.join(cd, f)).read() for f in os.listdir(cd)] == ['[a] {x}\n'], (r.returncode, r.stderr[-200:]))
md = open(os.path.join(MOD, 'docs', 'LANGUAGE.md'), encoding='utf-8').read()
for k, m in enumerate(re.finditer(r'```sets\n(.*?)```', md, flags=re.S)):
    if '#>' in m.group(1): run('LANGUAGE.md block %d' % k, m.group(1), MOD)
# ---- --out FILE (mosaic_compose_to_file): with --threads 1 the lines of --list in their order; with more threads the same lines, each once, the blocks in the order they finish
def listed(*args, cwd=W):                                         # the lines of --list (on Windows its standard output ends a line with \r\n, the file of --out with \n)
    r = subprocess.run([CLI, '--quiet'] + list(args), capture_output=True, cwd=cwd, timeout=300); r.stdout = r.stdout.replace(b'\r\n', b'\n'); return r
def out_lines(path, *args, cwd=W):
    o = os.path.join(W, 'out.txt'); r = subprocess.run([CLI, '--out', o, '--quiet'] + list(args) + [path], capture_output=True, cwd=cwd, timeout=300)
    return r, (open(o, 'rb').read() if os.path.exists(o) else b'')
def out_same(name, path, cwd=W):
    want = listed('--list', '1000000000000000000', path, cwd=cwd)
    r1, one = out_lines(path, '--threads', '1', cwd=cwd); r4, four = out_lines(path, '--threads', '4', cwd=cwd)
    good = want.returncode == r1.returncode == r4.returncode and (want.returncode != 0 or (one == want.stdout and sorted(four.split(b'\n')) == sorted(one.split(b'\n'))))
    check('--out %s: --threads 1 the lines of --list, --threads 4 the same lines' % name, good, (want.returncode, r1.returncode, r4.returncode, len(want.stdout), len(one), len(four), r4.stderr[-200:]))
    return want.stdout
blocks = [m.group(1) for m in re.finditer(r'```sets\n(.*?)```', md, flags=re.S) if '#>' in m.group(1) and '#> options' not in m.group(1)]
bad0 = bad
for k, text in enumerate(blocks):                                 # every block of the guide (quietly: one line at the end)
    p = os.path.join(MOD, 'out_block.txt'); open(p, 'w', encoding='utf-8').write(text)
    try:
        want = listed('--list', '1000000000000000000', p, cwd=MOD); r1, one = out_lines(p, '--threads', '1', cwd=MOD); r4, four = out_lines(p, '--threads', '3', cwd=MOD)
    finally: os.unlink(p)
    if not (want.returncode == r1.returncode == r4.returncode and (want.returncode != 0 or (one == want.stdout and sorted(four.split(b'\n')) == sorted(one.split(b'\n'))))):
        check('--out on LANGUAGE.md block %d' % k, False, (want.returncode, r1.returncode, r4.returncode, want.stdout[:100], one[:100], four[:100]))
check('--out on the %d checked blocks of the guide: --threads 1 as --list, --threads 3 the same lines' % len(blocks), bad == bad0 and len(blocks) > 150)
words = ['w%05d' % i for i in range(60000)]
open(os.path.join(W, 'words.txt'), 'w').write('\n'.join(words) + '\n')
big = os.path.join(W, 'big.txt'); open(big, 'w').write('[a] {x, "y\\tz", A♥}\n[b] file(words.txt) uppercase\n[c] {"", 1, 22}\n[candidate] cross(a?, b, c)\n')
want = out_same('a streamed file set with an optional set (more than one block per thread)', big)
check('--out: the streamed case has the lines it should (escapes included)', want.count(b'\n') == 4 * 60000 * 2 * 3 and b'y\\tzW00001\n' in want and 'A♥w59999'.encode() + b'22\n' in want, want.count(b'\n'))
mem = os.path.join(W, 'mem.txt'); open(mem, 'w').write('[a] {range(0, 99)}\n[b] {range(0, 99)}\n[c] {a, b, c, d}\n[candidate] cross(a, b, c?)\n  sep {"", "-"}\n  directions both\n  where len <= 6\n')
out_same('sets in memory, both directions, two separators and a condition', mem)
r, o = out_lines(mem, '--threads', '0'); check('--out --threads 0 (all the CPUs): every line, and the message on stderr without --quiet', r.returncode == 0 and o.count(b'\n') > 100000, (r.returncode, r.stderr[-200:]))
r = subprocess.run([CLI, '--out', os.path.join(W, 'm.txt'), mem], capture_output=True, text=True, cwd=W); check('--out: "N candidates written to FILE" on stderr', r.returncode == 0 and re.search(r'^\d+ candidates written to .*m\.txt$', r.stderr, re.M), r.stderr[-300:])
r, o = out_lines(mem, '--list', '5'); check('--out with --list 5: the first 5 lines of --list into the file', r.returncode == 0 and o == listed('--list', '5', mem).stdout, o)
r = subprocess.run([CLI, '--out', os.path.join(W, 'no', 'such', 'folder', 'x.txt'), mem], capture_output=True, text=True); check('--out into a folder that does not exist: exit code 2 and the message', r.returncode == 2 and 'cannot open' in r.stderr, (r.returncode, r.stderr))
r = subprocess.run([CLI, '--out', os.path.join(W, 'c.txt'), '--contexts', '2', mem], capture_output=True, text=True); check('--out with --contexts: exit code 2', r.returncode == 2, (r.returncode, r.stderr))
if os.path.exists('/dev/full'):
    r = subprocess.run([CLI, '--out', '/dev/full', mem], capture_output=True, text=True); check('--out on a full disk (/dev/full): exit code 2, "cannot write"', r.returncode == 2 and 'cannot write' in r.stderr, (r.returncode, r.stderr[-200:]))
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
