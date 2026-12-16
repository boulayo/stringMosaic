"""The machinery shared by the mutation scripts (tests/mut_*.py): the "tests of the tests".

A mutation is (name, file, old, new, suites, env): in a COPY of the module the text `old` (it must appear exactly once in `file`, a file of src/ or of
include/stringmosaic/, or with file None in exactly one file of the two folders) becomes `new`; the tool stringmosaic is built from the copy and the suites (tests
of tests/run_tests.py, run from the copy, with their arguments) run on it: at least one must fail ("found"). A mutation that no suite notices "survives": the tests
have a hole (or the mutation is equivalent: then it is removed from the list with the reason written next to it).

Before the mutations: every text is looked for (all the stale ones are listed at once) and the suites are run on the UNCHANGED module: if they fail there, the
results would mean nothing and the run stops. The suites of a mutation are tried from the fastest (as timed on the unchanged module) and the first that fails
stops the mutation; the mutants run side by side, one every two cores.
"""
import os, sys, shutil, subprocess, tempfile, time, concurrent.futures
HERE = os.path.dirname(os.path.abspath(__file__)); MOD = os.path.dirname(HERE); sys.path.insert(0, HERE)
from run_tests import CATALOG
KIND = {n: k for n, _, k, _ in CATALOG}
DIRS = (os.path.join('src', ''), os.path.join('include', 'stringmosaic', ''))


def _find(mod, fn, old):                                   # the file of the module that has `old` exactly once: the file named, otherwise the only one of src/ and include/ that has it
    def n(f): p = os.path.join(mod, f); return open(p, encoding='utf-8').read().count(old) if os.path.exists(p) else 0
    named = [d + fn for d in DIRS if fn and n(d + fn) == 1]
    if named: return named[0]
    hits = [d + x for d in DIRS for x in sorted(os.listdir(os.path.join(mod, d))) if x.endswith(('.h', '.c')) and n(d + x)]
    return hits[0] if len(hits) == 1 and n(hits[0]) == 1 else None


def _build(d):                                             # the tool stringmosaic of the copy d
    exe = os.path.join(d, 'stringmosaic' + ('.exe' if os.name == 'nt' else ''))
    c = subprocess.run(['cc', '-O1', '-std=gnu11', '-w', '-I' + os.path.join(d, 'include'), '-o', exe, os.path.join(d, 'src', 'stringmosaic_cli.c'), os.path.join(d, 'src', 'stringmosaic.c'),
                        '-lm', '-lpthread'], capture_output=True, text=True)
    return (exe, '') if c.returncode == 0 else (None, (c.stderr.strip().splitlines() or ['?'])[-1][:150])


def _suite(d, su, exe, args, env, timeout):
    cmd = [sys.executable, os.path.join(d, 'tests', su + '.py')] + ([exe] if KIND.get(su) != 'none' else []) + list(args)
    tmp = tempfile.mkdtemp(prefix='mut_' + su + '_')
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, errors='replace', timeout=timeout, cwd=d, env=dict(os.environ, TMPDIR=tmp, **(env or {})))
        return r.returncode == 0, ((r.stdout + r.stderr).strip().splitlines() or [''])[-1][:110]
    except subprocess.TimeoutExpired:
        return False, 'timeout'
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def _copy(src, d):
    shutil.copytree(src, d, ignore=shutil.ignore_patterns('build*', '.git', '__pycache__'))


def run(mutations, args, only=(), timeout=1800):
    """mutations: list of (name, file, old, new, suites, env); args: {suite: [arguments]}. Exit code 0 if every mutation is found."""
    if only: mutations = [m for m in mutations if m[0] in only]
    unknown = sorted({su for m in mutations for su in m[4]} - set(KIND))
    if unknown: print('UNKNOWN SUITES: %s' % ', '.join(unknown)); sys.exit(2)
    stale = [m[0] for m in mutations if not _find(MOD, m[1], m[2])]
    if stale: print('STALE MUTATIONS (the text is not in the sources exactly once): %s\n  update the script' % ', '.join(stale)); sys.exit(2)
    work = tempfile.mkdtemp(prefix='mut_'); snap = os.path.join(work, 'module'); _copy(MOD, snap)      # (a snapshot: the module may change while the mutants run)
    try:
        base = os.path.join(work, 'base'); _copy(snap, base); exe, err = _build(base)
        if not exe: print('the unchanged module does not build: ' + err); sys.exit(2)
        took = {}
        for su, env in sorted({(su, tuple(sorted((m[5] or {}).items()))) for m in mutations for su in m[4]}):
            t0 = time.time(); ok, last = _suite(base, su, exe, args.get(su, []), dict(env), timeout); took[su] = max(took.get(su, 0), time.time() - t0)
            print('baseline   %-16s %s' % (su, 'ok (%.0f s)' % took[su] if ok else 'FAILS: ' + last), flush=True)
            if not ok: print('the tests fail on the unchanged module: fix them first'); sys.exit(2)
        shutil.rmtree(base)
        def one(m):
            (name, fn, old, new, suites, env) = m
            d = os.path.join(work, name); found = None
            try:
                _copy(snap, d); p = os.path.join(d, _find(d, fn, old))
                s = open(p, encoding='utf-8').read(); open(p, 'w', encoding='utf-8').write(s.replace(old, new))
                exe, err = _build(d)
                if not exe: return name, False, 'BROKEN     %s - the mutated module does not build (%s)' % (name, err)
                for su in sorted(suites, key=lambda x: took[x]):
                    ok, last = _suite(d, su, exe, args.get(su, []), env, timeout)
                    if not ok: found = su + ': ' + last; break
                return name, bool(found), ('found      ' if found else 'SURVIVED   ') + name + (' - ' + found if found else '')
            finally:
                shutil.rmtree(d, ignore_errors=True)
        survived = []
        with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:      # one mutant every two cores: the suites use threads too
            for name, ok, line in pool.map(one, mutations):
                print(line, flush=True)
                if not ok: survived.append(name)
        print('\n%d mutations, %d found, %d survived %s' % (len(mutations), len(mutations) - len(survived), len(survived), survived or ''))
        sys.exit(1 if survived else 0)
    finally:
        shutil.rmtree(work, ignore_errors=True)
