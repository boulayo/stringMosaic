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
DATA = opt('--data', os.path.join(tempfile.gettempdir(), 'bench_stringmosaic_data_' + hashlib.sha1(_gen.encode('utf-8')).hexdigest()[:10]))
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

# ---- the input files
def build_inputs():
    r = random.Random(1)
    s = '# 4.0\n'
    for i in range(30):
        s += '[s%d] lowercase uppercase capitalize leet(1)\n' % i + '{' + ', '.join(word(r) for _ in range(6000)) + '}\n' + '\n'
    sets_file('read_sets.txt', s)
    s = '# 4.0\n[w] leet(1, 2) only swapcase(1) replace({a => 4, e => 3, o => 0}) insert(1, {!, 1})\n' + '{' + ', '.join(word(r, 2, 3) for _ in range(2000)) + '}\n'
    sets_file('chain.txt', s)
    s = '# 4.0\n'
    for n in 'abc': s += '[%s]\n' % n + '{' + ', '.join(word(r) for _ in range(200)) + '}\n' + '\n'
    s += '[x] cross(a, b, c)\n[candidate] cross(x)\n'
    # the three ingredient sets are hidden by the composite
    sets_file('cross_ram.txt', s)
    s = '# 4.0\n'
    for n in 'abcde': s += '[%s]\n' % n + '{' + ', '.join(word(r, 1, 2) for _ in range(9)) + '}\n' + '\n'
    s += '[p] permute(a, b, c, d, e)\n[candidate] cross(p)\n'
    sets_file('permute.txt', s)
    f = words_file('words3m.txt', 3000000, 7)
    sets_file('file_count.txt', '# 4.0\n[w] file(%s)\n' % f)
    sets_file('file_list.txt', '# 4.0\n[w] capitalize file(%s)\n' % f)
    def mk_text(fh):
        r2 = random.Random(3); size = 0
        vocab = [word(r2, 1, 3) for _ in range(3000)]
        while size < 4000000:
            line = ' '.join(r2.choice(vocab) for _ in range(r2.randint(6, 14))) + '\n'; fh.write(line); size += len(line)
    t = write_once('text4m.txt', mk_text)
    sets_file('text_index.txt', '# 4.0\n[k] text(%s, max = 20, min = 6, boundaries = words, max_words = 3)\n' % t)
    deck = '[value] {range(2, 10), J, Q, K, A}\n[suit] {c, d, h, s}\n\n'
    points = 'case value ' + ' '.join('when %s then %s' % (v, v) for v in range(2, 11)) + ' when "J" then 10 when "Q" then 10 when "K" then 10 when "A" then 11 else 0 end'
    pick = ('[hand] pick 5 from cross(value, suit)\n  sep {"", "-"}\n  where count(value in {J, Q, K}) >= 1\n  where sum(%s) in {range(30, 45)}\n  where groups(value, 2) >= 1\n'
            '  where ascending(idx, strict) or count(in {As}) >= 1\n  where count(suit = "h") <= 3\n' % points)
    sets_file('picks.txt', '# 4.0\n' + deck + pick)
    s = '# 4.0\n[a]\n' + '{' + ', '.join(word(r) for _ in range(300)) + '}\n' + '\n[b]\n' + '{' + ', '.join(word(r) for _ in range(300)) + '}\n' + '\n[c]\n' + '{' + ', '.join(word(r) for _ in range(300)) + '}\n' + '\n'
    s += '[t] {1, 2, !, ?}\n\n[candidate] cross(a, b, c)\n  tail {""}\n  tail [t]\n'
    sets_file('product.txt', s)
build_inputs()
# (written after the generating code that names the data folder: adding a case does not make the data of the others be generated again)
def build_prefix_input():
    r = random.Random(11)
    f = words_file('words3k.txt', 3000, 12)
    sets_file('file_prefix.txt', '# 4.0\n[a]\n' + '{' + ', '.join(word(r) for _ in range(100)) + '}\n' + '\n[f] leet(1, 2) only swapcase(1) file(%s)\n[candidate] cross(a?, f)\n' % f)
build_prefix_input()
# the conditions evaluated string after string (they too after the code that names the data folder)
def build_cond_inputs():
    r = random.Random(13)
    sets_file('cond_cross.txt', '# 4.0\n[l] {range(a, z)}\n[w] cross(l, l, l, l, l)\n  where like "ab%" and count(in vowels) = 2\n[candidate] cross(w)\n')
    s = '# 4.0\n'
    for n in 'abc': s += '[%s]\n' % n + '{' + ', '.join(word(r) for _ in range(300)) + '}\n' + '\n'
    s += '[candidate] cross(a, b, c)\n  where a like "%a" or b like "ka%"\n  where c != a and len(c) <= 6\n'
    sets_file('cond_filters.txt', s)
    sets_file('cond_lenarg.txt', '# 4.0\n[w] left(len - 2) only right(len / 2 + 1) only\n' + '{' + ', '.join(word(r, 2, 5) for _ in range(600000)) + '}\n')
    deck = '[value] {range(2, 10), J, Q, K, A}\n[suit] {c, d, h, s}\n\n'
    points = 'case value ' + ' '.join('when %s then %s' % (v, v) for v in range(2, 11)) + ' when "J" then 10 when "Q" then 10 when "K" then 10 when "A" then 11 else 0 end'
    sets_file('cond_pick.txt', '# 4.0\n' + deck + '[hand] pick 5 from cross(value, suit)\n  where count(*) <= 2 per suit\n  where sum(%s) in {range(40, 50)}\n  where ascending(idx)\n'
              '\n' % points)
build_cond_inputs()

def sh(cmd, **kw):
    t0 = time.perf_counter()
    r = subprocess.run(cmd, capture_output=True, text=True, errors='replace', **kw)
    return time.perf_counter() - t0, r
def count_fp(r):
    m = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M)
    return m.group(1) if m else 'rc%d:%s' % (r.returncode, r.stderr.strip()[-80:])
def list_fp(r):
    return '%d:%s' % (r.stdout.count('\n'), hashlib.sha1(r.stdout.encode('utf-8', 'surrogateescape')).hexdigest()[:12])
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
            dt, r = sh([TOOL, '--sets', p(f), '--out', o, '--threads', threads] + Q)
            if r.returncode: return dt, 'rc%d' % r.returncode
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
        out = fn()
        if out is None: best = None; break
        dt, fp = out; fps.add(fp)
        best = dt if best is None else min(best, dt)
    if best is None: print('%-14s %9s' % (name, 'skipped')); continue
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
