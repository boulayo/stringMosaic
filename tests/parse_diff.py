#!/usr/bin/env python3
# Usage: python3 tests/parse_diff.py OLD NEW CORPUS [--candidates N] [--ignore-error-messages] [--ignore-messages] [--jobs N] [--lines N] [--show N] [--timeout S] [--ram-budget MB]
# The differential test of the readers of the sets file: OLD and NEW are two builds of the tool stringmosaic (for example before and after a change of the
# readers), CORPUS a folder of sets files (tests/collect_corpus.py fills one). For every CORPUS/*.sets it runs  stringmosaic --parse-dump FILE  with both
# builds, in parallel, and compares the two outputs (everything the readers built, the messages, the signatures: see mosaic_pdump.h) and the two exit codes.
# A sets file with data files (CORPUS/HASH.d: the files of its file(...) and text(...)) is run as a copy next to links to them, since the relative paths start next to
# the sets file; that folder is the current one, otherwise an empty folder.
# It prints every file that differs with the first lines of the difference (--lines, default 12; at most --show files, default 20) and a summary. A file that takes longer than
# --timeout with both builds is counted apart (too slow with both: not compared; tests/collect_corpus.py moves such files to CORPUS/slow/).
#   --candidates N            also  --list N  and  --count  with both builds: the first N candidates in their order, the count and the messages (not the memory limit
#                             of a note, which follows the free RAM of the moment)
#   --ignore-error-messages   the text and the line of the error messages do not count, only that there is an error and where the dump stops (for a step that improves the
#                             messages on purpose); warnings and notes still count
#   --ignore-messages         for a step that changes the texts of the messages on purpose: no text of a message counts (errors, warnings, notes), in the dump and in
#                             the runs of --candidates; what counts is everything the readers built, that there is an error and where the dump stops, the candidates,
#                             the counts and the exit codes
#   --jobs N                  runs at the same time (default: the CPUs)
#   --timeout S               seconds for one run (default 300): a run that takes longer only with one build counts as a failure, as a crash does
#   --ram-budget MB           passed to both builds (default: the 256 MB of --parse-dump)
# Exit code: 0 = the same output on every file (the files too slow with both builds aside); 1 = some file differs, or a run crashed, or took too long with one build only
# (with the same binary twice the answer must be 0); 2 = wrong usage.
import os, sys, subprocess, tempfile, shutil, difflib, glob
from concurrent.futures import ThreadPoolExecutor

def usage():                                                       # the comment at the top of this file
    for l in open(__file__, encoding='utf-8').read().split('\n')[1:]:
        if not l.startswith('#'): break
        print(l[2:])
    sys.exit(2)
args = sys.argv[1:]; pos = []; ignore_err = ignore_msg = False; jobs = os.cpu_count() or 4; nlines = 12; nshow = 20; timeout = 300; ram = None; ncand = 0
while args:
    a = args.pop(0)
    if a == '--ignore-error-messages': ignore_err = True
    elif a == '--ignore-messages': ignore_err = ignore_msg = True
    elif a in ('--jobs', '--lines', '--show', '--timeout', '--ram-budget', '--candidates') and args:
        v = args.pop(0)
        if a == '--jobs': jobs = max(1, int(v))
        elif a == '--lines': nlines = int(v)
        elif a == '--show': nshow = int(v)
        elif a == '--timeout': timeout = float(v)
        elif a == '--candidates': ncand = int(v)
        else: ram = v
    elif a.startswith('-'): usage()
    else: pos.append(a)
if len(pos) != 3: usage()
OLD, NEW, CORPUS = os.path.abspath(pos[0]), os.path.abspath(pos[1]), os.path.abspath(pos[2])
for b in (OLD, NEW):
    if not os.access(b, os.X_OK): print('not an executable: %s' % b); sys.exit(2)
files = sorted(glob.glob(os.path.join(CORPUS, '*.sets')))
if not files: print('no .sets file in %s' % CORPUS); sys.exit(2)
EMPTY = tempfile.mkdtemp(prefix='parse_diff_')                    # the current folder of the files without data: the same for both builds
PLACED = tempfile.mkdtemp(prefix='parse_diff_d_')                 # the files with data, next to their data (placed)

def placed(path, tmp, empty):                                        # the relative paths of file(...) and text(...) start next to the sets file: a file with data files
    d = path[:-len('.sets')] + '.d'                                  # (HASH.d) is run as a copy in a folder of tmp that links them (that folder is also the current one)
    if not os.path.isdir(d): return path, empty
    t = os.path.join(tmp, os.path.basename(d)); p = os.path.join(t, os.path.basename(path))
    if not os.path.exists(p):
        os.makedirs(t, exist_ok=True); shutil.copy(path, p)
        for e in os.listdir(d): os.symlink(os.path.join(d, e), os.path.join(t, e))
    return p, t
MODES = [['--parse-dump']] + ([['--list', str(ncand)], ['--count']] if ncand else [])
def run(binary, path):                                             # every mode in turn: the exit codes, the outputs one after the other, the last messages
    p, cwd = placed(path, PLACED, EMPTY); rc = 0; out = b''; err = b''
    for k, mode in enumerate(MODES):
        cmd = [binary] + mode + (['--ram-budget', ram] if ram and not k else []) + [p]
        try: r = subprocess.run(cmd, capture_output=True, cwd=cwd, timeout=timeout)
        except subprocess.TimeoutExpired: return None, b'', b'timeout'
        if r.returncode < 0: return r.returncode, out, r.stderr
        rc = rc * 256 + r.returncode; out += r.stdout; err = r.stderr
        if k and not ignore_msg: out += b''.join(l + b'\n' for l in r.stderr.split(b'\n') if b'against a limit of' not in l)
    return rc, out, err
def normalize(out):
    lines = out.decode('utf-8', 'replace').split('\n')
    if not ignore_err: return lines
    res = []; in_err = False
    for l in lines:
        if l.startswith('message +: '):
            if not in_err and not ignore_msg: res.append(l)
            continue
        in_err = l.startswith('message error ')
        if ignore_msg and l.startswith('message ') and not in_err: continue
        res.append('message error' if in_err else l)
    return res
def compare(path):
    ro, oo, eo = run(OLD, path); rn, on, en = run(NEW, path)
    bad = None
    if ro is None and rn is None: return path, True, 'slow', []
    if ro is None or rn is None: bad = 'timeout (%s)' % ('old' if ro is None else 'new')
    elif ro < 0 or rn < 0: bad = 'crash (exit code old %s, new %s)' % (ro, rn)
    lo, ln = normalize(oo), normalize(on)
    same = ro == rn and lo == ln
    diff = [] if same else list(difflib.unified_diff(lo, ln, 'old', 'new', n=1, lineterm=''))
    if not same and ro != rn: diff.insert(0, 'exit code: old %s, new %s' % (ro, rn))
    if bad and (eo or en): diff.append('stderr: ' + (eo or en).decode('utf-8', 'replace').strip()[-300:])
    return path, same, bad, diff

ndiff = nbad = nsame = nslow = 0; shown = 0
with ThreadPoolExecutor(max_workers=jobs) as ex:
    for path, same, bad, diff in ex.map(compare, files):
        if bad == 'slow': nslow += 1; print('SLOW %s: more than %g s with both builds (not compared)' % (os.path.basename(path), timeout), flush=True); continue
        if same and not bad: nsame += 1; continue
        nbad += bool(bad); ndiff += not same
        if shown < nshow:
            shown += 1
            print('%s %s%s' % ('DIFF' if not same else 'FAIL', os.path.basename(path), (': ' + bad) if bad else ''))
            for l in diff[:nlines]: print('    ' + l[:200])
            if len(diff) > nlines: print('    ... (%d more lines)' % (len(diff) - nlines))
shutil.rmtree(EMPTY, ignore_errors=True); shutil.rmtree(PLACED, ignore_errors=True)
if shown < len(files) - nsame - nslow: print('... and %d more files (--show)' % (len(files) - nsame - nslow - shown))
print('\n%d files: %d the same, %d different, %d crashed or too slow with one build, %d too slow with both (not compared)%s'
      % (len(files), nsame, ndiff, nbad, nslow, ' (messages ignored)' if ignore_msg else ' (error messages ignored)' if ignore_err else ''))
sys.exit(1 if ndiff or nbad else 0)
