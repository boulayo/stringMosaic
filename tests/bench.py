#!/usr/bin/env python3
# Usage: python3 tests/bench.py STRINGMOSAIC [--runs N] [--only NAME[,NAME...]] [--out FILE.json] [--compare FILE.json] [--data DIR] [--threads N]
# The measures of StringMosaic: every case runs the tool on the same input (generated once with a fixed seed into --data, default
# <tmp>/bench_stringmosaic_data_<hash of the generating code>) and takes the best wall time of N runs (default 3). It also records a fingerprint of what the tool printed (counts,
# a hash of the listed candidates): a case whose fingerprint changes is reported as DIFFERENT, because a faster module that produces other candidates is a bug, not an optimization.
# --out saves the results; --compare prints the ratio to a saved run and flags the cases more than 10% slower (REGRESSION) or faster (faster).
# Cases (the NAME of --only):
#   read_sets      30 sets x 6000 elements with 4 functions: reading, expansion and memory plan (--count)
#   chain          2000 words with a chain of functions (leet, swapcase, replace, insert): expansion of the variants (--count)
#   cross_ram      cross of 3 sets: concatenations in memory (--count) and their generation (--list)
#   permute        permute of 5 small sets (--list)
#   file_count     a file set of 3 million lines (--count): streaming lines
#   file_list      the same file set with a function (--list 3 million)
#   file_prefix_list  a file of 3000 words with functions behind an optional set of 100 words (--list 20 million): the file is read once, not once per word of the set
#   text_index     a 4 MB text: index of the distinct substrings (--count) and listing (--list 1 million)
#   picks_count    a deck of 52 cards, 5 cards, five rules (--count: exact search with pruning)
#   picks_list     the same pick (--list 2 million)
#   product_list   product of 3 sets with tails: the hot loop of generation (--list 20 million)
#   cond_cross     cross of 5 letters (26^5) with  where like "ab%" and count(in vowels) == 2: the condition on every concatenation (--count, --list)
#   cond_filters   3 sets of 300 words (27 million candidates) with conditions of the candidate on the pieces and on the whole string (--count, exact; --list 3 million)
#   cond_lenarg    600000 words with left(len - 2) only right(len / 2 + 1) only: the arguments computed on every element (--count, --list)
#   cond_pick      5 cards of 52 with count(*) <= 2 per suit and a sum of case ... end points (--count, --list)
#   out_1, out_all every candidate of product_list (135 million lines, 1.3 GB) into a file with --out, with one thread and with --threads (default 0: all the CPUs)
#   out_file       every candidate of file_prefix_list (a streamed set: 12 million lines) into a file with --out and --threads
import os, sys, re, json, time, random, hashlib, subprocess, tempfile, shutil
args = sys.argv[1:]
def opt(name, default=None, flag=False):
    if name in args:
        i = args.index(name)
        if flag: del args[i]; return True
        v = args[i + 1]; del args[i:i + 2]; return v
    return False if flag else default
RUNS = int(opt('--runs', 3)); ONLY = (opt('--only') or '').split(','); OUT = opt('--out'); CMP = opt('--compare')
THREADS = opt('--threads', '0')
# the default folder carries a hash of the code that generates the data (from `rnd = ...` to `build_inputs()`): a change of the generator, so of the format of the data, makes another folder
_src = open(os.path.abspath(__file__), encoding='utf-8').read(); _gen = _src[_src.index('rnd = random.Random('):_src.index('\nbuild_inputs()\n')]
DATA = os.path.abspath(opt('--data', os.path.join(tempfile.gettempdir(), 'bench_stringmosaic_data_' + hashlib.sha1(_gen.encode('utf-8')).hexdigest()[:10])))
if len(args) != 1: sys.exit(open(os.path.abspath(__file__), encoding='utf-8').read().split('\nimport ')[0].replace('# ', ''))
TOOL = os.path.abspath(args[0]); os.makedirs(DATA, exist_ok=True)
def p(name): return os.path.join(DATA, name)
def write_once(name, make):
    f = p(name)
    if not os.path.exists(f):
        tmp = f + '.tmp'
        with open(tmp, 'w', encoding='utf-8') as fh: make(fh)
        os.replace(tmp, f)
    return f
rnd = random.Random(20260701)
SYL = ['ka', 'ro', 'mi', 'tu', 'sa', 'ne', 'lo', 'vi', 'da', 'pe', 'gu', 'zo', 'fa', 'bi', 'te', 'ho', 'ra', 'cu', 'ni', 'mo']
def word(r, lo=2, hi=4): return ''.join(r.choice(SYL) for _ in range(r.randint(lo, hi)))
def words_file(name, n, seed, lo=2, hi=4):
    def mk(fh):
        r = random.Random(seed)
        for _ in range(n): fh.write(word(r, lo, hi) + '\n')
    return write_once(name, mk)

def sets_file(name, body): return write_once(name, lambda fh: fh.write(body))
def words(r, n, lo=2, hi=4): return '{' + ', '.join(word(r, lo, hi) for _ in range(n)) + '}'
DECK = '[value] {range(2, 10), J, Q, K, A}\n[suit] {c, d, h, s}\n[hand] pick 5 from cross(value, suit)\n'
POINTS = 'sum(case value ' + ' '.join('when %s then %s' % (v, v) for v in range(2, 11)) + ' when "J" then 10 when "Q" then 10 when "K" then 10 when "A" then 11 else 0 end)'

# ---- the input files
def build_inputs():
    r = random.Random(1)
    sets_file('read_sets.txt', ''.join('[s%d] %s lowercase uppercase capitalize leet(0, 1)\n' % (i, words(r, 6000)) for i in range(30)) + '[c] cross(%s)\n' % ', '.join('s%d' % i for i in range(30)))
    sets_file('chain.txt', '[w] %s leet(1, 2) only swapcase(0, 1) replace(0, 1, {a => 4, e => 3, o => 0}) insert(0, 1, {!, 1})\n' % words(r, 2000, 2, 3))
    sets_file('cross_ram.txt', ''.join('[%s] %s\n' % (n, words(r, 200)) for n in 'abc') + '[x] cross(a, b, c)\n[c2] cross(x)\n')
    sets_file('permute.txt', ''.join('[%s] %s\n' % (n, words(r, 9, 1, 2)) for n in 'abcde') + '[p] permute(a, b, c, d, e)\n[c2] cross(p)\n')
    f = words_file('words3m.txt', 3000000, 7)
    sets_file('file_count.txt', '[w] file(%s)\n' % f)
    sets_file('file_list.txt', '[w] file(%s) capitalize\n' % f)
    def mk_text(fh):
        r2 = random.Random(3); size = 0
        vocab = [word(r2, 1, 3) for _ in range(3000)]
        while size < 4000000:
            line = ' '.join(r2.choice(vocab) for _ in range(r2.randint(6, 14))) + '\n'; fh.write(line); size += len(line)
    t = write_once('text4m.txt', mk_text)
    sets_file('text_index.txt', '[k] text(%s, max = 20, min = 6, max_words = 3)\n' % t)
    sets_file('picks.txt', DECK + '  sep {"", "-"}\n  where count(value in {J, Q, K}) >= 1\n  where %s in {range(30, 45)}\n  where groups(value, 2) >= 1\n'
              '  where ascending(idx, strict) or count(in {As}) >= 1\n  where count(suit = "h") <= 3\n' % POINTS)
    sets_file('product.txt', ''.join('[%s] %s\n' % (n, words(r, 300)) for n in 'abc') + '[d] cross(a, b, c)\n  tail {"", 1, 2, !, ?}\n')
    f = words_file('words3k.txt', 3000, 12)
    sets_file('file_prefix.txt', '[a] %s\n[f] file(%s) leet(1, 2) only swapcase(0, 1)\n[d] cross(a?, f)\n' % (words(r, 100), f))
    # the conditions evaluated string after string
    sets_file('cond_cross.txt', '[l] {range(a, z)}\n[w] cross(l, l, l, l, l)\n  where like "ab%" and count(in vowels) = 2\n[d] cross(w)\n')
    sets_file('cond_filters.txt', ''.join('[%s] %s\n' % (n, words(r, 300)) for n in 'abc') + '[d] cross(a, b, c)\n  where a like "%a" or b like "ka%"\n  where c != a and len(c) <= 6\n')
    sets_file('cond_lenarg.txt', '[w] %s left(len - 2) only right(len / 2 + 1) only\n' % words(r, 600000, 2, 5))
    sets_file('cond_pick.txt', DECK + '  where count(*) <= 2 per suit\n  where %s in {range(40, 50)}\n  where ascending(idx)\n' % POINTS)
build_inputs()

def sh(cmd):                              # the seconds of the tool alone: its stdout goes into a file, read after the clock stops. An error ends the measures
    o = p('stdout.txt')
    with open(o, 'wb') as fh:
        t0 = time.perf_counter(); r = subprocess.run(cmd, stdout=fh, stderr=subprocess.PIPE); dt = time.perf_counter() - t0
    if r.returncode: sys.exit('%s: exit code %d\n%s' % (' '.join(cmd), r.returncode, r.stderr.decode('utf-8', 'replace')[-600:]))
    with open(o, 'rb') as fh: b = fh.read()
    os.remove(o); return dt, b
def count_fp(b): return re.search(rb'^candidates: (?:about |fewer than )?(\d+)', b, re.M).group(1).decode()
def list_fp(b): return '%d:%s' % (b.count(b'\n'), hashlib.sha1(b).hexdigest()[:12])
Q = ['--quiet']
def case_count(f, extra=()): return lambda: (lambda t_r: (t_r[0], count_fp(t_r[1])))(sh([TOOL, '--sets', p(f), '--count'] + Q + list(extra)))
def case_list(f, n, extra=()): return lambda: (lambda t_r: (t_r[0], list_fp(t_r[1])))(sh([TOOL, '--sets', p(f), '--list', str(n)] + Q + list(extra)))
def two(*fs):
    def run():
        t = 0; fp = []
        for f in fs: dt, x = f(); t += dt; fp.append(x)
        return t, '|'.join(fp)
    return run
def case_out(f, threads):                 # every candidate into a file (--out): the fingerprint is the number of lines and of bytes, and with one thread (the order of --list) a hash
    def run():
        o = p('out.txt')
        try:
            dt, _ = sh([TOOL, '--sets', p(f), '--out', o, '--threads', threads] + Q)
            n = 0; h = hashlib.sha1()
            with open(o, 'rb') as fh:
                for b in iter(lambda: fh.read(1 << 22), b''):
                    n += b.count(b'\n')
                    if threads == '1': h.update(b)
            return dt, '%d:%d%s' % (n, os.path.getsize(o), ':' + h.hexdigest()[:12] if threads == '1' else '')
        finally:
            if os.path.exists(o): os.remove(o)
    return run
CASES = [
    ('read_sets', case_count('read_sets.txt')),
    ('chain', case_count('chain.txt')),
    ('cross_ram', two(case_count('cross_ram.txt'), case_list('cross_ram.txt', 3000000))),
    ('permute', case_list('permute.txt', 200000)),
    ('file_count', case_count('file_count.txt')),
    ('file_list', case_list('file_list.txt', 3000000)),
    ('file_prefix_list', case_list('file_prefix.txt', 20000000)),
    ('text_index', two(case_count('text_index.txt'), case_list('text_index.txt', 1000000))),
    ('picks_count', case_count('picks.txt')),
    ('picks_list', case_list('picks.txt', 2000000)),
    ('product_list', case_list('product.txt', 20000000)),
    ('cond_cross', two(case_count('cond_cross.txt'), case_list('cond_cross.txt', 1000000))),
    ('cond_filters', two(case_count('cond_filters.txt'), case_list('cond_filters.txt', 3000000))),
    ('cond_lenarg', two(case_count('cond_lenarg.txt'), case_list('cond_lenarg.txt', 3000000))),
    ('cond_pick', two(case_count('cond_pick.txt'), case_list('cond_pick.txt', 3000000))),
    ('out_1', case_out('product.txt', '1')), ('out_all', case_out('product.txt', THREADS)), ('out_file', case_out('file_prefix.txt', THREADS)),
]
res = {}
old = json.load(open(CMP)) if CMP and os.path.exists(CMP) else {}
print('%-14s %9s  %-10s %s' % ('case', 'seconds', 'vs saved', 'fingerprint'), flush=True)
for name, fn in CASES:
    if ONLY != [''] and name not in ONLY: continue
    best = None; fps = set()
    for _ in range(RUNS):
        dt, fp = fn(); fps.add(fp)
        best = dt if best is None else min(best, dt)
    fp = sorted(fps)[0] if len(fps) == 1 else 'UNSTABLE ' + ','.join(sorted(fps))
    if len(fp) > 48: fp = 'h:' + hashlib.sha1(fp.encode()).hexdigest()[:12]
    res[name] = {'seconds': round(best, 3), 'fp': fp}
    note = ''
    if name in old:
        ratio = best / old[name]['seconds'] if old[name]['seconds'] > 0 else 1.0
        note = '%.2fx' % ratio
        if old[name]['fp'] != fp: note += ' DIFFERENT'
        elif ratio > 1.10: note += ' REGRESSION'
        elif ratio < 0.90: note += ' faster'
    print('%-14s %9.3f  %-10s %s' % (name, best, note, fp), flush=True)
if OUT: json.dump(res, open(OUT, 'w'), indent=1)
