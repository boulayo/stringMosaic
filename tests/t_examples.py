#!/usr/bin/env python3
# Usage: python3 tests/t_examples.py <stringmosaic> [FOLDER | FILE ...]      (without arguments: docs/LANGUAGE.md and docs/TOUR.md)
# Runs the examples of the guide of the module and of its tour (docs/LANGUAGE.md, docs/TOUR.md: every ```sets block with '#>' lines), and of the other documents (.md) and sets files (.txt, also
# every .txt of a FOLDER) named on the command line, and compares the results with those written in them: so the documentation cannot say one thing and the program do another.
# A .txt without '#>' lines is a data file (examples/word_list.txt, the texts of text(...)), not an example: it is skipped, and a folder with none is not an error.
#
# An example is a sets file with extra special comment lines that start with '#>':
#     #> elements: ab | AB | ax        the candidates are EXACTLY these, in this order (the order of --list; entries separated by " | ")
#     #> order: any                    the order of '#> elements' is not part of the contract (the substrings of a text): only the set is compared
#     #>+ ax | xb                      continues the previous line
#     #> contains: a b0p               this candidate is there (can be repeated)
#     #> not contains: abc             this candidate is not there (can be repeated)
#     #> count: 281892                 number of distinct candidates
#     #> options: --threads 1          extra options for the program
#     #> error: text                   the program must FAIL and the message must contain this text
#     #> warning: text                 the message on stderr must contain this text (and the program succeeds)
# It is run as:  stringmosaic --sets FILE --list 100000000 --quiet  (plus the options of the example): the file is exactly what is read, with no additions
# (in 3.0 there are no hidden separators, tails or directions: the file says them). The relative paths of file(...) start next to the sets file: FILE is written in a folder
# with a copy of the examples/ of the folder of the document (for the guide in docs/ and the files in examples/: the folder that contains examples/), so that
# 'file examples/word_list.txt' is found as in the documentation; that folder is also the current one. In the documents (.md) the ```sets code blocks that contain '#>' lines are checked.
import os, sys, re, glob, shlex, subprocess, tempfile, shutil
TOOL = os.path.abspath(sys.argv[1])
MOD = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')       # the module: its guide and its examples/
ARGS = sys.argv[2:] or [os.path.join(MOD, 'docs', 'LANGUAGE.md'), os.path.join(MOD, 'docs', 'TOUR.md')]
TMPD = tempfile.mkdtemp(prefix='examples_')      # the sets files of the examples are written here, not next to the guide: nothing untracked appears in the repository
def place(cwd):                                   # the folder of the sets files of the examples of cwd: a copy of cwd/examples is in it (the relative paths of file(...) start there)
    t = os.path.join(TMPD, '%x' % (hash(cwd) & 0xFFFFFFFF))
    if not os.path.isdir(t):
        os.makedirs(t)
        if os.path.isdir(os.path.join(cwd, 'examples')): shutil.copytree(os.path.join(cwd, 'examples'), os.path.join(t, 'examples'))
    return t
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:900] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def unesc(line):                       # --list prints \\ \n \r \t and \xHH for non-printable or non-ASCII bytes
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
def parse(text):
    d = {'elements': None, 'contains': [], 'not contains': [], 'count': None, 'options': [], 'error': None, 'warning': None, 'order': True}; last = None
    for l in text.split('\n'):
        l = l.rstrip('\r')
        m = re.match(r'#>\+ ?(.*)$', l)
        if m and last == 'elements': d['elements'] += ' | ' + m.group(1).strip(); continue
        m = re.match(r'#> ?(elements|contains|not contains|count|options|error|warning|order):[ ]?(.*)$', l)
        if not m: continue
        if m.group(1) == 'order': d['order'] = not m.group(2).strip().startswith('any'); last = None; continue
        k, v = {'elements': 'elements', 'contains': 'contains', 'not contains': 'not contains', 'count': 'count', 'options': 'options', 'error': 'error', 'warning': 'warning'}[m.group(1)], m.group(2); last = k
        if k == 'elements': d['elements'] = v.strip()
        elif k in ('contains', 'not contains'): d[k].append(v)
        elif k == 'count': d['count'] = int(v)
        elif k == 'options': d['options'] += shlex.split(v)
        else: d[k] = v.strip()
    return d
def run_example(name, text, cwd):
    d = parse(text)
    if d['elements'] is None and not d['contains'] and not d['not contains'] and d['count'] is None and d['error'] is None and d['warning'] is None:
        check(name + ': it has at least one #> line (otherwise it checks nothing)', False); return
    tmp = tempfile.NamedTemporaryFile('w', suffix='.txt', dir=place(cwd), delete=False, encoding='utf-8'); tmp.write(text); tmp.close()
    try:
        args = [TOOL, '--sets', tmp.name, '--list', '100000000', '--quiet'] + d['options']
        r = subprocess.run(args, capture_output=True, text=True, errors='replace', cwd=cwd, timeout=900)
    finally: os.unlink(tmp.name)
    sane = r.returncode >= 0 and 'ERRORE FATALE' not in r.stderr and 'Sanitizer' not in r.stderr
    if d['error'] is not None:
        check(name + ': expected error "%s"' % d['error'], sane and r.returncode != 0 and d['error'] in r.stderr, 'rc=%d %s' % (r.returncode, r.stderr[-300:])); return
    lines = [unesc(l) for l in r.stdout.split('\n')[:-1]]; got = set(lines)                  # (an empty line: the empty text, written "" in #> elements: B4b-5)
    good = sane and r.returncode == 0
    why = '' if good else 'rc=%d %s' % (r.returncode, r.stderr[-300:])
    if good and d['warning'] is not None and d['warning'] not in r.stderr: good = False; why = 'missing warning "%s": %s' % (d['warning'], r.stderr[-300:])
    if good and d['elements'] is not None:
        expl = [x if x != '""' else '' for x in d['elements'].split(' | ')] if d['elements'] else []; exp = set(expl)
        if got != exp: good = False; why = 'missing %s | extra %s' % (sorted(exp - got)[:8], sorted(got - exp)[:8])
        elif d['order'] and lines != expl: good = False; why = 'same candidates in another order (or repeated): %s' % ' | '.join(lines)[:600]
    if good and d['count'] is not None and len(got) != d['count']: good = False; why = 'count %d instead of %d' % (len(got), d['count'])
    if good:
        for x in d['contains']:
            if x not in got: good = False; why = 'it does not contain "%s" (%d candidates)' % (x, len(got)); break
        for x in d['not contains']:
            if x in got: good = False; why = 'it contains "%s" but should not' % x; break
    check(name, good, why)
files = []
for a in ARGS:
    if os.path.isdir(a): files += sorted(glob.glob(os.path.join(a, '*.txt')))
    else: files.append(a)
for f in files:
    f = os.path.abspath(f); text = open(f, encoding='utf-8').read(); cwd = os.path.dirname(f)
    if os.path.basename(cwd) in ('examples', 'docs') and os.path.isdir(os.path.join(os.path.dirname(cwd), 'examples')): cwd = os.path.dirname(cwd)   # launched from the folder that contains examples/ (the paths 'examples/word_list.txt' presuppose it)
    if f.endswith('.md'):
        for i, m in enumerate(re.finditer(r'^```sets[^\n]*\n(.*?)^```', text, re.M | re.S), 1):
            if '#>' in m.group(1): run_example('%s block %d (line %d)' % (os.path.basename(f), i, text[:m.start()].count('\n') + 1), m.group(1), cwd)
    elif '#>' in text: run_example(os.path.basename(f), text, cwd)
shutil.rmtree(TMPD, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
