#!/usr/bin/env python3
"""The tests of StringMosaic, run on its tool stringmosaic.

Usage:  python3 tests/run_tests.py [quick|full|slow|mut] [--only NAME,NAME] [--tool STRINGMOSAIC]          (or, in this folder: make test, make test-full, make SAN=asan test)

  quick  (default, ~4 minutes)  the language suites, the tool, the documents, the examples, the module built alone: run it before every commit
  full   quick + the slow and random suites
  slow   how often the estimates of the picks exceed the error they declare, on many seeds (tests/README.md): about 20 minutes
  mut    the mutation scripts (tests/README.md): about an hour

The tool is built once with the Makefile of the module in a private folder; --tool uses an existing one (make test passes the one it built, also with SAN=asan).
Every test runs with its own temporary folder (TMPDIR), deleted at the end even if the test fails; a test that needs a missing tool (objdump, make) is reported as SKIP.
Exit code 0 only if no test failed.

The language suites (kind 'lang' below) take as their first argument any program that reads a sets file with the options of the tool that they use (--sets, --list N,
--count, --count-exact, --count-limit, --count-sample, --quiet, --explain, --ram-budget, --threads and the knobs of the picks --pick-*): a host program runs them on
itself through a small script that translates what it reads differently.
"""
import os, sys, shutil, subprocess, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))

# (name, tier, kind, what it needs)    kind: lang = a language suite (the tool, or a host that reads the same options); tool = the tool itself; none = no program
CATALOG = [
    ('t_syntax',         'quick', 'lang', []),
    ('t_functions_random', 'quick', 'lang', []),
    ('t_onefn',          'quick', 'lang', []),
    ('t_lenargs',        'quick', 'lang', []),
    ('t_alt_stream',     'quick', 'lang', []),
    ('t_functions9',     'quick', 'lang', []),
    ('t_unicode',        'quick', 'lang', []),
    ('t_examples',       'quick', 'lang', []),
    ('t_regex',          'quick', 'lang', []),
    ('t_list',           'quick', 'lang', []),
    ('t_list_stream',    'quick', 'lang', []),
    ('t_robust',         'quick', 'lang', []),
    ('t_win',            'quick', 'lang', []),
    ('t_pick_guess',     'quick', 'lang', []),
    ('t_like',           'quick', 'lang', []),
    ('t_count',          'quick', 'lang', []),
    ('t_count_filters',  'quick', 'lang', []),
    ('t_estimate',       'quick', 'lang', []),
    ('t_cond',           'quick', 'lang', []),
    ('t_filters_pieces', 'quick', 'lang', []),
    ('t_names',          'quick', 'lang', []),
    ('t_classes',        'quick', 'lang', []),
    ('t_pickset',        'quick', 'lang', []),
    ('t_pushdown',       'quick', 'lang', []),
    ('fuzz_picks',       'quick', 'lang', []),
    ('t_stringmosaic',   'quick', 'tool', []),
    ('fuzz_text',        'quick', 'tool', []),
    ('t_readers',        'quick', 'tool', []),
    ('t_ast',            'quick', 'tool', []),
    ('t_bind',           'quick', 'tool', []),
    ('t_canon',          'quick', 'tool', []),
    ('t_nostate',        'quick', 'none', ['objdump', 'make']),
    ('t_module_docs',    'quick', 'none', []),
    ('t_integration',    'quick', 'none', []),
    ('t_api',            'quick', 'none', []),
    ('t_guide',          'quick', 'none', []),
    ('t_utf8',           'full',  'lang', []),
    ('t_partitions',     'full',  'lang', []),
    ('t_bridge',         'full',  'lang', []),
    ('t_replace',        'full',  'lang', []),
    ('t_picks_random',   'full',  'lang', []),
    ('t_pick_words',     'full',  'lang', []),
    ('fuzz_pickrules',   'full',  'lang', []),
    ('fuzz_cross',       'full',  'lang', []),
    ('t_picks_doc',      'full',  'lang', []),
    ('t_estimate_seeds', 'slow',  'tool', []),
    ('mut_sets',         'mut',   'none', []),
    ('mut_pickset',      'mut',   'none', []),
    ('mut_picks',        'mut',   'none', []),
    ('mut_partitions',   'mut',   'none', []),
]
TIERS = {'quick': ['quick'], 'full': ['quick', 'full'], 'slow': ['slow'], 'mut': ['mut']}


def run(tests, root, cwd, live=()):
    """tests: [(name, cmd, env, why)]: each runs in cwd with its own TMPDIR under root (why: the reason of a SKIP, or None); one line per test, and after a failed
    one the end of its log without the OK lines (a CI runner does not keep the log). Returns the failed ones."""
    res = []; t0 = time.time()
    for name, cmd, env, why in tests:
        if why: res.append((name, 'SKIP')); print('%-18s SKIP   %s' % (name, why), flush=True); continue
        tmp = os.path.join(root, 'tmp_' + name); os.makedirs(tmp); env = dict(env, TMPDIR=tmp); s = time.time()
        p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', cwd=cwd, env=env)
        lines = []; dog = threading.Timer(7200, p.kill); dog.start()           # a test that hangs is stopped after two hours
        for ln in p.stdout:
            lines.append(ln)
            if name in live: print('    ' + ln.rstrip()[:150], flush=True)
        p.wait(); dog.cancel()
        out = ''.join(lines); last = (out.strip().splitlines() or [''])[-1][:100]; st = 'PASS' if p.returncode == 0 else 'FAIL'
        if st == 'FAIL':
            logp = os.path.join(root, name + '.log'); open(logp, 'w').write(out); last += '   (log: %s)' % logp
        shutil.rmtree(tmp, ignore_errors=True)
        res.append((name, st)); print('%-18s %-5s %5.0fs  %s' % (name, st, time.time() - s, last), flush=True)
        if st == 'FAIL': print('\n'.join('    | ' + ln.rstrip() for ln in [ln for ln in lines if not ln.startswith('OK ')][-100:]), flush=True)
    bad = [n for n, st in res if st == 'FAIL']; skip = sum(st == 'SKIP' for _, st in res)
    print('\n%d tests: %d passed, %d failed, %d skipped, %.0f s' % (len(res), len(res) - len(bad) - skip, len(bad), skip, time.time() - t0))
    if bad: print('the logs of the failed tests are in %s' % root)
    return bad


def main():
    a = sys.argv[1:]; tier = 'quick'; only = None; tool = None
    while a:
        x = a.pop(0)
        if x in TIERS: tier = x
        elif x == '--only': only = a.pop(0).split(',')
        elif x == '--tool': tool = os.path.abspath(a.pop(0))
        else: print(__doc__); sys.exit(2)
    tests = [t for t in CATALOG if (t[0] in only if only else t[1] in TIERS[tier])]
    if only and len(tests) != len(only): print('unknown tests: %s' % ', '.join(set(only) - {t[0] for t in tests})); sys.exit(2)
    root = tempfile.mkdtemp(prefix='smtests_')
    if not tool:
        tool = os.path.join(root, 'bin', 'stringmosaic'); print('building stringmosaic ...', flush=True)
        c = subprocess.run(['make', '-s', '-f', os.path.join(HERE, '..', 'Makefile'), 'tool', 'BUILD=' + os.path.dirname(tool)], capture_output=True, text=True)
        if c.returncode: print('build of stringmosaic failed:\n' + c.stdout + c.stderr); sys.exit(2)
    bad = run([(n, [sys.executable, os.path.join(HERE, n + '.py')] + ([tool] if k != 'none' else []), os.environ,
                'missing ' + ', '.join(x for x in need if not shutil.which(x)) if any(not shutil.which(x) for x in need) else None) for n, _, k, need in tests], root, os.path.dirname(HERE))
    if not bad: shutil.rmtree(root, ignore_errors=True)
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
