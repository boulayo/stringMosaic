#!/usr/bin/env python3
# Usage: python3 tests/t_functions9.py <stringmosaic> [seed] [cases]
# The functions substring(min, max), left / right (min, max), interleave(K, TEXT), pad(N, CHAR) and the hashes md5, sha1, sha256, sha512 on the single elements of a set (SETS_GUIDE § 3.3).
# For random words (also UTF-8) and random arguments, the candidates of --list of a set with the function (alone: the element and its results; with 'only'; or followed by uppercase) must coincide with a Python reference
# (hashlib for the digests); the errors of the arguments are checked by hand.
import os, sys, subprocess, tempfile, random, hashlib
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 150
WORK = tempfile.mkdtemp(prefix='func9_'); rnd = random.Random(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    if not cond: print('FAIL ' + name + (' - ' + str(note)[:600] if note else ''), flush=True)
    ok += bool(cond); bad += not cond
def lst(text):
    p = os.path.join(WORK, 'f.txt'); open(p, 'w', encoding='utf-8').write(text)
    r = subprocess.run([TOOL, '--sets', p, '--list', '1000000', '--quiet'], capture_output=True, text=True, errors='replace', timeout=300)
    return r, [unescape(l) for l in r.stdout.split('\n') if l]
def unescape(line):                       # --list writes the non-ASCII bytes as \xHH
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
ALPHA = 'abcdefghij0123èà♠'
def word(): return ''.join(rnd.choice(ALPHA) for _ in range(rnd.randint(1, 9)))

def sub_ref(w, lo, hi, start):
    """substring(lo, hi, start): start > 0 from the left to the right, start < 0 from the right to the left (start None: every position); from a start, a length
    beyond the element gives the whole rest (left and right: LEFT('anna', 5) of SQL is 'anna')"""
    L = len(w); out = []
    if start is None:
        for a in range(L):
            for ln in range(lo, (L - a if hi is None else min(hi, L - a)) + 1): out.append(w[a:a + ln])
        return out
    if start == 0: return out
    end = start if start > 0 else L + 1 + start
    if not 1 <= end <= L: return out
    maxlen = L - end + 1 if start > 0 else end
    top = maxlen if hi is None else min(hi, maxlen)
    for ln in range(min(lo, top), top + 1):
        out.append(w[end - 1:end - 1 + ln] if start > 0 else w[end - ln:end])
    return out
def inter_ref(w, text, k): return text.join(w[i:i + k] for i in range(0, len(w), k))
def pad_ref(w, n, ch):
    want = abs(n); fill = max(0, want - len(w))
    return w + ch * fill if n > 0 else ch * fill + w
HASH = {'md5': hashlib.md5, 'sha1': hashlib.sha1, 'sha256': hashlib.sha256, 'sha512': hashlib.sha512}

def run_case(words, fn, ref, mode):
    """mode: '' (the element stays: every function adds its results), 'only' or 'up' (followed by uppercase)"""
    tail = {'': '', 'only': ' only', 'up': ' uppercase'}[mode]
    r, got = lst('[a] %s%s\n{%s}\n' % (fn, tail, ', '.join(words)))
    exp = set()
    for w in words:
        outs = ref(w)
        base = [w] if mode in ('', 'up') else []
        cur = base + outs if True else []
        if mode == 'up': cur = cur + [x.upper() for x in cur]
        exp.update(x for x in cur if x)
    return r.returncode == 0 and sorted(got) == sorted(exp), (r.returncode, r.stderr[-200:], sorted(set(got) ^ exp)[:6], fn, mode, words)

for it in range(N):
    words = list(dict.fromkeys(word() for _ in range(rnd.randint(1, 4))))
    kind = rnd.choice(['sub', 'sub', 'sub', 'inter', 'pad', 'hash'])
    mode = rnd.choice(['', 'only', 'up']) if kind != 'sub' else rnd.choice(['', 'only'])
    if kind == 'sub':
        lo = rnd.randint(1, 3); hi = rnd.choice([None, lo, lo + rnd.randint(0, 3)])
        start = rnd.choice([None, 1, 2, 3, -1, -2, -3])
        if start not in (None, 1, -1): mode = 'only'                   # the two-step rewriting: both with only
        rng = '%d, %s' % (lo, 'all' if hi is None else hi)
        fn = ('substring(%s)' % rng if start is None else 'left(%s)' % rng if start == 1 else 'right(%s)' % rng if start == -1
              else 'right(len - %d) only left(%s)' % (start - 1, rng) if start > 1 else 'left(len - %d) only right(%s)' % (-start - 1, rng))
        def ref(w, lo=lo, hi=hi, start=start):
            return sub_ref(w, lo, hi, start)
        # like every function they add their results to the element (H5-u); with 'only' the element goes
        r, got = lst('[a] %s%s\n{%s}\n' % (fn, ' only' if mode == 'only' else '', ', '.join(words)))
        exp = set(x for w in words for x in ref(w) + ([w] if mode == '' else []))
        check('seed %d: %s %s' % (it, fn, mode), r.returncode == 0 and sorted(got) == sorted(exp), (r.stderr[-200:], sorted(set(got) ^ exp)[:6], words))
    elif kind == 'inter':
        text = rnd.choice([' ', '-', '--', '♠', '/']); k = rnd.randint(1, 4)
        c, info = run_case(words, 'interleave(%d, "%s")' % (k, text), lambda w: [inter_ref(w, text, k)], mode); check('seed %d: interleave %s %d %s' % (it, text, k, mode), c, info)
    elif kind == 'pad':
        n = rnd.choice([1, 3, 6, 9, -1, -3, -6, -9]); ch = rnd.choice(['0', 'x', '♠', '-'])
        c, info = run_case(words, 'pad(%d, "%s")' % (n, ch), lambda w: [pad_ref(w, n, ch)], mode); check('seed %d: pad %d %s %s' % (it, n, ch, mode), c, info)
    else:
        h = rnd.choice(sorted(HASH))
        c, info = run_case(words, h, lambda w: [HASH[h](w.encode()).hexdigest()], mode); check('seed %d: %s %s' % (it, h, mode), c, info)

# ---- by hand
r, got = lst('[a] left(1, 3) only {mary, al}\n');   check('prefixes 1..3', sorted(got) == sorted(['m', 'ma', 'mar', 'a', 'al']), got)
r, got = lst('[a] right(1, 3) only {mary, al}\n');  check('suffixes 1..3', sorted(got) == sorted(['y', 'ry', 'ary', 'l', 'al']), got)
r, got = lst('[a] left(1, 3) {mary, al}\n');        check('H5-u: prefixes 1..3 added to the element', got == ['mary', 'al', 'm', 'ma', 'mar', 'a'], got)
r, got = lst('[a] right(len - 1) only left(2, 2) only {mary}\n'); check('start 2 rewritten with len', got == ['ar'], got)
r, got = lst('[a] sha1 {abc}\n');                       check('sha1 of abc', 'a9993e364706816aba3e25717850c26c9cd0d89d' in got and 'abc' in got, got)
r, got = lst('[a] pad(-5, 0) only {7}\n');              check('pad on the left', got == ['00007'], got)
for name, txt, frag in (('the third argument of substring is gone: the error of too many arguments', '[a] substring(1, 2, 1) {ab}\n', "'substring': wrong number of arguments"),
                        ('interleave without a text', '[a] interleave(1, "") {ab}\n', 'must not be empty'),
                        ('interleave with K = 0', '[a] interleave(0, "-") {ab}\n', 'at least 1'),
                        ('pad with two characters', '[a] pad(4, xy) {ab}\n', 'exactly one character'),
                        ('pad with N = 0', '[a] pad(0, x) {ab}\n', 'N goes from 1 to 4096'),
                        ('md5 with arguments', '[a] md5(1) {ab}\n', 'md5')):
    r, _ = lst(txt); check('error: ' + name, r.returncode != 0 and frag in r.stderr, r.stderr[-200:])
print('functions 9: %d OK, %d FAIL' % (ok, bad)); sys.exit(1 if bad else 0)
