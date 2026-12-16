#!/usr/bin/env python3
# Usage: python3 tests/t_partitions.py <stringmosaic> [SEED] [N] [quick]      ('quick' skips the size tests: it serves the tests of the tests, tests/mut_partitions.py)
# CLASSES OF PIECES. A set can divide the pieces of each element (characters, known strings, pieces separated by a text) into CLASSES, by what they are (range(a, d), {♠}, {ab}) or by
# the position they occupy (pos >= 1 and pos <= 5, pos >= n - 2, pos % 2 == 0), and then work by class:
#     classes(M = in range(a, d), F = in range(e, i) and not in M)    defines the classes (or / and / not; here each class excludes the previous ones, and 'other = not (in M or in F)' is the rest)
#     units("-")                                             the pieces are those separated by '-' (otherwise: the characters, or the strings of more than one character named in the classes)
#     substring(1, all) where(count(in M) == 7 and count(in F) == 20)   the contiguous substrings with EXACTLY 7 'M' and 20 'F'
#     extract(count(in M) == 2 and count(in F) == 1)               keeps 2 pieces of M and 1 of F (in the previous order) and throws away the rest;   drop(...): throws them away, keeps the rest
# The class functions (substring, extract, drop) add their results, like all functions, and with only they REPLACE the current variants (the cases here write only);
# like all functions they apply in the order in which they are written.
# Here we check: 1. by hand (example of the person who asked for the function, suits ♠♣♥♦, errors); 2. random against a separately written Python reference (which enumerates the subsets with itertools, while
# the program uses a search with pruning), in RAM and streamed ('file'), with functions mixed at random in the written order.
import os, sys, subprocess, tempfile, random, itertools
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 300
QUICK = len(sys.argv) > 4 and sys.argv[4] == 'quick'
WORK = tempfile.mkdtemp(prefix='part_'); rnd = random.Random(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def unescape(line):                       # --list prints \\ \n \r \t and \xHH for non-printable or non-ASCII bytes
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
DEF_TO = int(os.environ.get('PART_TIMEOUT', '600'))              # the tests of the tests lower it: a mutation that makes the search explode must not block the test for hours
def run_sets(text, extra=(), timeout=None):
    timeout = timeout or DEF_TO
    p = os.path.join(WORK, 'sets.txt'); open(p, 'w', encoding='utf-8').write(text)
    try:
        return subprocess.run([TOOL, '--sets', p, '--list', '10000000', '--quiet'] + list(extra), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=timeout)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess([TOOL], -9, '', 'TIMEOUT after %d s' % timeout)
def got(r): return [unescape(l) for l in r.stdout.split('\n') if l]
def sane(r): return r.returncode >= 0 and 'Sanitizer' not in r.stderr and 'runtime error' not in r.stderr and 'stack smashing' not in r.stderr and 'Segmentation' not in r.stderr

# ------------------------------------------------------------------------------------------------ reference
# classes: [(name, [entry]) ] ; entry = [atom] (all of them); atom = ('lit', s) | ('range', lo, hi) | ('pos', lo, hi|None) | ('even',) | ('odd',)
def units_of(s, classes, sep):
    if sep: return s.split(sep)
    toks = [a[1] for _, items in classes for it in items for a in it if a[0] == 'lit' and len(a[1]) > 1]
    out = []; i = 0
    while i < len(s):
        best = 0
        for t in toks:
            if len(t) > best and s.startswith(t, i): best = len(t)
        l = best or 1; out.append(s[i:i + l]); i += l
    return out
def atom_ok(a, u, p, n):
    if a[0] == 'lit': return u == a[1]
    if a[0] == 'range': return len(u) == 1 and a[1] <= ord(u) <= a[2]
    if a[0] == 'even': return p % 2 == 0
    if a[0] == 'odd': return p % 2 == 1
    lo = a[1] if a[1] > 0 else n + 1 + a[1]
    hi = n if a[2] is None else (a[2] if a[2] > 0 else n + 1 + a[2])
    return lo <= p <= hi
def class_of(units, classes):
    res = []; n = len(units)
    for k, u in enumerate(units):
        c = 'other'
        for name, items in classes:
            if any(all(atom_ok(a, u, k + 1, n) for a in it) for it in items): c = name; break
        res.append(c)
    return res
def resolve(cons, cls_of):
    """cons: [(class, spec)], spec = ('all',) | (lo, hi|None). Returns {class: (L, H)} or None if some count is not reachable."""
    res = {}
    for c, spec in cons:
        cn = cls_of.count(c)
        if spec[0] == 'all': L = H = cn
        else:
            L = spec[0]; H = cn if spec[1] is None else min(spec[1], cn)
        if L > cn or L > H: return None
        res[c] = (L, H)
    return res
def join(units, idx, sep): return (sep or '').join(units[i] for i in idx)
def apply_op(s, kind, cons, classes, sep):
    units = units_of(s, classes, sep); cls_of = class_of(units, classes)
    if kind == 'filter':                                               # keeps the string as it is if every named class has that number of pieces ('all' = all the pieces of the string)
        for c, spec in cons:
            cnt = cls_of.count(c); L, H = (len(units), len(units)) if spec[0] == 'all' else (spec[0], float('inf') if spec[1] is None else spec[1])
            if not (L <= cnt <= H): return set()
        return {s} - {''}
    rs = resolve(cons, cls_of); out = set()
    if rs is None: return out
    n = len(units)
    if kind == 'substring':
        for i in range(n):
            for j in range(i, n):
                w = cls_of[i:j + 1]
                if all(rs[c][0] <= w.count(c) <= rs[c][1] for c in rs): out.add(join(units, range(i, j + 1), sep))
    else:
        names = [c for c, _ in classes] + ['other']; per = []
        for c in names:
            ids = [i for i in range(n) if cls_of[i] == c]
            if c in rs: per.append([frozenset(cb) for k in range(rs[c][0], rs[c][1] + 1) for cb in itertools.combinations(ids, k)])
            else: per.append([frozenset()])
        for ch in itertools.product(*per):
            sel = set().union(*ch)
            keep = sorted(sel) if kind == 'extract' else [i for i in range(n) if i not in sel]
            out.add(join(units, keep, sep))
    out.discard('')
    return out
def f_remove(S, k):
    res = set()
    for s in S:
        def rec(i, acc, b):
            if i == len(s): res.add(acc); return
            rec(i + 1, acc + s[i], b)
            if b > 0: rec(i + 1, acc, b - 1)
        rec(0, '', k)
    res.discard(''); return res
def f_case(S): return S | {s.lower() for s in S} | {s.upper() for s in S}
def f_rev(S): return S | {s[::-1] for s in S}

# ------------------------------------------------------------------------------------------------ header text (the old partition: each class excludes the ones before it, 'other' is the rest)
def q(x): return '"%s"' % x.replace('\\', '\\\\').replace('"', '\\"')
def atom_txt(a):
    if a[0] == 'lit': return 'in {%s}' % q(a[1])
    if a[0] == 'range': return 'in range(%s, %s)' % (q(chr(a[1])), q(chr(a[2])))
    if a[0] == 'even': return 'pos % 2 = 0'
    if a[0] == 'odd': return 'pos % 2 = 1'
    def bound(v, op): return 'pos %s %d' % (op, v) if v > 0 else ('pos %s n' % op if v == -1 else 'pos %s n - %d' % (op, -v - 1))
    lo, hi = a[1], a[2]
    if hi == lo: return bound(lo, '=')
    return bound(lo, '>=') if hi is None else '(%s and %s)' % (bound(lo, '>='), bound(hi, '<='))
def classes_txt(classes):
    out = []; prev = []
    for name, items in classes:
        e = ' or '.join(' and '.join(atom_txt(a) for a in it) if len(it) == 1 else '(%s)' % ' and '.join(atom_txt(a) for a in it) for it in items)
        if prev: e = '%s and not (%s)' % ('(%s)' % e if len(items) > 1 else e, ' or '.join('in ' + p for p in prev))
        out.append('%s = %s' % (name, e)); prev.append(name)
    out.append('other = not (%s)' % ' or '.join('in ' + p for p in prev))
    return 'classes(%s)' % ', '.join(out)
def count_txt(c, spec, n_word):
    if spec[0] == 'all': return 'count(not in %s) = 0' % c if n_word == 'n' else 'count(in %s) = all' % c        # in a where: every piece is of that class
    lo, hi = spec
    if hi is None: return 'count(in %s) >= %d' % (c, lo)
    if lo == hi: return 'count(in %s) = %d' % (c, lo)
    return 'count(in %s) >= %d and count(in %s) <= %d' % (c, lo, c, hi)
def op_txt(kind, cons, classes, sep):
    if kind == 'filter': return 'where(%s)' % ' and '.join(count_txt(c, sp, 'n') for c, sp in cons)        # filter 'all' = all the pieces of the string are of that class
    conds = ' and '.join(count_txt(c, sp, 'all') for c, sp in cons)
    if kind == 'substring': return 'substring(1, all) where(%s)' % conds
    return '%s(%s) only' % ('extract' if kind == 'extract' else 'drop', conds)

def ref_stage(S, stage, classes, sep):
    for ops in [stage['ops']]:
        for kind, cons in ops:
            nxt = set()
            for s in S: nxt |= apply_op(s, kind, cons, classes, sep)
            S = nxt
    if stage.get('remove'): S = f_remove(S, stage['remove'])
    if stage.get('case'): S = f_case(S)
    if stage.get('rev'): S = f_rev(S)
    return S
def stage_txt(stage, classes, sep):
    words = [op_txt(k, c, classes, sep) for k, c in stage['ops']]          # written order: first the operations, then remove, case, reverse (as the reference applies them)
    words += (['remove(%d)' % stage['remove']] if stage.get('remove') else []) + (['lowercase uppercase'] if stage.get('case') else []) + (['reverse'] if stage.get('rev') else [])
    return ' '.join(words)

# ------------------------------------------------------------------------------------------------ 1. by hand
def hand(name, text, want, extra=(), dups=False):                # dups: a 'file' set expands each line on its own, so the same variant can appear several times
    r = run_sets(text, extra)
    check(name, sane(r) and r.returncode == 0 and set(got(r)) == set(want) and (dups or len(got(r)) == len(set(want))), 'rc=%d got=%s want=%s %s' % (r.returncode, sorted(got(r))[:12], sorted(want)[:12], r.stderr[-300:]))
def err(name, text, frag=None):
    r = run_sets(text)
    check(name, sane(r) and r.returncode != 0 and (frag is None or frag in r.stderr), 'rc=%d %s' % (r.returncode, r.stderr[-300:]))

D = 'difhccgihaeeihggegebgehhehhfafdhffcdbfcccgfeggecdcifffgigeeae'          # the example of the person who asked for the function: a,b,c,d male; e,f,g,h,i female
CL = [('M', [[('range', ord('a'), ord('d'))]]), ('F', [[('range', ord('e'), ord('i'))]])]
want = apply_op(D, 'substring', [('M', (7, 7)), ('F', (20, 20))], CL, None)
check('example: the given string has at least one substring with 7 M and 20 F', len(want) >= 1)
hand('example: substrings {M=7; F=20} on the given string', '[s] classes(M = in range(a, d), F = in range(e, i) and not in M) substring(1, all) where(count(in M) = 7 and count(in F) = 20) {%s}\n' % D, want)
hand('example: the same with the classes written as lists (a,b,c,d / e,f,g,h,i)', '[s] classes(M = in {a, b, c, d}, F = in {e, f, g, h, i} and not in M) substring(1, all) where(count(in M) = 7 and count(in F) = 20) {%s}\n' % D, want)
hand('filter: keeps only the strings with exactly 2 M and 1 F', '[s] classes(M = in range(a, d), F = in range(e, i) and not in M) where(count(in M) = 2 and count(in F) = 1) {abe, abce, aef, abcdef, aeb}\n', {'abe', 'aeb'})
hand('filter: all = all the pieces are of that class', '[s] classes(M = in range(a, d)) where(count(not in M) = 0) {abc, abz, z, dcb}\n', {'abc', 'dcb'})
hand('filter: open count and other', '[s] classes(M = in range(a, d), other = not in M) where(count(in M) >= 2 and count(in other) <= 1) {abz, abzz, abcz, zzaa}\n', {'abz', 'abcz'})
hand('filter: with the positions (the string must start with a letter of a..d: @1 and M)', '[s] classes(P = pos = 1 and in range(a, d)) where(count(in P) = 1) {abc, zbc}\n', {'abc'})
hand('example: the same, semicolon and comma interchangeable', '[s] classes(M = in range(a, d), F = in range(e, i) and not in M) substring(1, all) where(count(in M) = 7 and count(in F) = 20) {%s}\n' % D, want)
hand('example: every substring found really has 7 M and 20 F', '[s] classes(M = in range(a, d), F = in range(e, i) and not in M) substring(1, all) where(count(in M) = 7 and count(in F) = 20) {%s}\n' % D, want)
check('example: content checked by hand', all(sum(c in 'abcd' for c in x) == 7 and sum(c in 'efghi' for c in x) == 20 for x in want) and all(x in D for x in want))
hand('suits: extract one red and one black', '[s] classes(reds = in {♥, ♦}, blacks = in {♠, ♣} and not in reds) extract(count(in reds) = 1 and count(in blacks) = 1) only {♠♣♥♦}\n', {'♠♥', '♠♦', '♣♥', '♣♦'})
hand('suits: drop all the red ones', '[s] classes(reds = in {♥, ♦}) drop(count(in reds) = all) only {♠♥♣♦♠}\n', {'♠♣♠'})
hand('suits: substrings with one red and two black', '[s] classes(reds = in range(♥, ♦), blacks = in {♠, ♣} and not in reds) substring(1, all) where(count(in reds) = 1 and count(in blacks) = 2) {♠♣♥♦♠}\n', {'♠♣♥'})
hand('suits: position and character together (and)', '[s] classes(first = pos = 1, black = (in {♠} and pos % 2 = 0) and not in first) extract(count(in black) = 1 and count(in first) = 1) only {♠♠♣♠}\n', {'♠♠'})
hand('positions: the first two and the last two', '[s] classes(front = pos >= 1 and pos <= 2, back = (pos >= n - 1 and pos <= n) and not in front) extract(count(in front) = all and count(in back) = all) only {abcdef}\n', {'abef'})
hand('positions: odd ones dropped', '[s] classes(d = pos % 2 = 1) drop(count(in d) = all) only {abcdef}\n', {'bdf'})
hand('positions: open to the right @3..', '[s] classes(r = pos >= 3) extract(count(in r) = 2) only {abcde}\n', {'cd', 'ce', 'de'})
hand('strings as pieces: ab and 10 are whole pieces (the longest wins)', '[s] classes(x = in {ab}, y = in {10} and not in x, z = in {a} and not (in x or in y)) extract(count(in x) = 1 and count(in y) = 1) only {ab10a}\n', {'ab10'})
hand('strings as pieces: between two that match the longest wins', '[s] classes(x = in {ab}, y = in {abc} and not in x) extract(count(in x) = 1 and count(in y) = 1) only {abcab}\n', {'abcab'})
hand('strings as pieces: the longest wins even if it is written second', '[s] classes(y = in {abc}, x = in {ab} and not in y) extract(count(in x) = 1 and count(in y) = 1) only {abcab}\n', {'abcab'})
hand('strings as pieces: substrings of pieces', '[s] classes(x = in {ab}, y = in {10} and not in x) substring(1, all) where(count(in x) = 1 and count(in y) = 1) {ab10ab10}\n', {'ab10', '10ab'})
hand('units with a separator: extract two pieces', '[s] classes(x = in {aa}, y = in {bb} and not in x) units("-") extract(count(in x) = 1 and count(in y) = 1) only {aa-bb-aa-cc}\n', {'aa-bb', 'bb-aa'})
hand('units with a separator: drop and keep the others', '[s] classes(x = in {aa}) units("-") drop(count(in x) = 1) only {aa-bb-aa-cc}\n', {'bb-aa-cc', 'aa-bb-cc'})
hand('units with a separator: substrings keep the separators', '[s] classes(x = in {aa}) units("-") substring(1, all) where(count(in x) = 1) {aa-bb-aa-cc}\n', {'aa', 'aa-bb', 'bb-aa', 'aa-cc', 'bb-aa-cc'})
hand('units with the special separator \\s (space)', '[s] classes(x = in {a}) units(" ") extract(count(in x) = all) only {a b a c}\n', {'a a'})
hand('other: the implicit class', '[s] classes(x = in {a}, other = not in x) extract(count(in other) = 2) only {abcab}\n', {'bc', 'bb', 'cb'})
hand('other together with a named class', '[s] classes(x = in {a}, other = not in x) extract(count(in x) = 1 and count(in other) = 1) only {abca}\n', {'ab', 'ac', 'ba', 'ca'})
hand('count A..B', '[s] classes(x = in {a}) extract(count(in x) in {1, 2}) only {aaab}\n', {'a', 'aa'})
hand('count ..B (from zero)', '[s] classes(x = in {a}) drop(count(in x) in {0, 1}) only {aab}\n', {'aab', 'ab'})
hand('count A.. (open)', '[s] classes(x = in {a}) extract(count(in x) >= 2) only {aaab}\n', {'aa', 'aaa'})
hand('a count beyond how many there are: no variant', '[s] classes(x = in {a}) extract(count(in x) = 5) only {aaab}\n', set())
hand('count 0: extract nothing, and an empty result = no variant', '[s] classes(x = in {a}) extract(count(in x) = 0) only {aaab}\n', set())
hand('count 0 with a free class: substrings without x', '[s] classes(x = in {a}) substring(1, all) where(count(in x) = 0) {aab}\n', {'b'})
hand('substrings with no useful constraint (x=0..): all of them', '[s] classes(x = in {a}) substring(1, all) where(count(in x) >= 0) {ab}\n', {'a', 'b', 'ab'})
hand('classes in order: the first that matches wins', '[s] classes(x = in range(a, c), y = in {b} and not in x) extract(count(in y) = 1) only {ab}\n', set())
hand('classes: AND of position and character', '[s] classes(x = in {a} and pos = 1) extract(count(in x) = 1) only {aba}\n', {'a'})
hand('classes: a range with accents (è..ì)', '[s] classes(x = in range(è, ì)) extract(count(in x) = all) only {àèéìò}\n', {'èéì'})
hand('two operations in a row, in the written order: drop then extract', '[s] classes(x = in range(a, b), y = in {c} and not in x) drop(count(in y) = 1) only extract(count(in x) = 1) only {abcc}\n', {'a', 'b'})
hand('two operations in a row, in the written order: extract then drop (the other way gives nothing)', '[s] classes(x = in range(a, b), y = in {c} and not in x) extract(count(in x) = 1) only drop(count(in y) = 1) only {abcc}\n', set())
hand('extract and then drop in a row', '[s] classes(x = in {a}, y = in {b} and not in x) extract(count(in x) = 1 and count(in y) = 1) only drop(count(in x) = 1) only {aab}\n', {'b'})
hand('order: the position depends on what happened before (reverse extract)', '[s] classes(p = pos = 1) reverse extract(count(in p) = 1) only {ab}\n', {'a', 'b'})
hand('order: extract reverse', '[s] classes(p = pos = 1) extract(count(in p) = 1) only reverse {ab}\n', {'a'})
hand('order: drop then substrings (concatenated)', '[s] classes(x = in {a}, y = in {b} and not in x) drop(count(in x) = all) only substring(1, all) where(count(in y) = 2) {abcbab}\n', {'bcb', 'cbb', 'bb'})
hand('replace first, then the partition', '[s] replace({x => a}) classes(M = in {a}) extract(count(in M) = 2) only {xa}\n', {'aa'})
hand('remove after the partition', '[s] classes(x = in {a}) extract(count(in x) = 2) only remove(1) {aab}\n', {'aa', 'a'})
hand('case after the partition', '[s] classes(x = in {a}) extract(count(in x) = 1) only lowercase uppercase {ab}\n', {'a', 'A'})
hand('the partition after another step works on everything', '[s] lowercase uppercase classes(u = in range(A, Z)) drop(count(in u) = all) only {ab}\n', {'ab'} | set())
hand('several elements in the same set', '[s] classes(x = in {a}) extract(count(in x) = 1) only {aab, ba, bb}\n', {'a'})
hand('a set without the function does not change', '[s] classes(x = in {a}) {aab, ba}\n', {'aab', 'ba'})
hand('classes defined in two lists of the same set', '[s] classes(x = in {a}, y = in {b} and not in x)  extract(count(in x) = 1 and count(in y) = 1) only {ab}\n', {'ab'})
open(os.path.join(WORK, 'el.txt'), 'w').write('aab\nbba\n')
hand('a set from a file (streaming)', '[s] file(%s) classes(x = in {a}) extract(count(in x) = 1) only\n' % os.path.join(WORK, 'el.txt'), {'a'}, dups=True)
hand('a # preceded by a space INSIDE the braces of classes is not a comment (the replace after it holds)', '[s] classes(x = in {a, "#"}) extract(count(in x) = 1) only replace({b => c}) {ab#}\n', {'a', '#'})
hand('the word file INSIDE the braces of classes is not the keyword (the replace after it holds)', '[s] classes(doc = in {a, file, c}) units(",") extract(count(in doc) = 1) only replace({b => z}) {"file,b,a,c"}\n', {'file', 'a', 'c'})
hand('a # comment after the braces does no harm', '[s] classes(x = in {a}) extract(count(in x) = 1) only {ab} # extract {x=2}\n', {'a'})
# n is the number of pieces of the text: count(n >= 3) counts all the pieces of a text that has at least three, none of a shorter one
hand('count(n >= 3): n is the number of pieces of the text, not of the piece alone', '[s] where(count(n >= 3) = 3) {abc, ab}\n', {'abc'})
hand('count(n >= 3) in the other direction', '[s] where(count(n >= 3) = 0) {abc, ab}\n', {'ab'})
# the search prunes: impossible choices are not explored, and a run of EQUAL pieces does not multiply the choices (among equal adjacent pieces it does not matter which ones are kept)
r = run_sets('[s] classes(x = in {a}) extract(count(in x) = 29) only {%s}\n' % ('ab' * 30), timeout=20)
check('pruning: 29 a of 30 alternating with b (without pruning it would be 2^30 paths)', sane(r) and got(r) == ['a' * 29], (r.returncode, got(r)[:2], r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}) extract(count(in x) in {10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20}) only {%s}\n' % ('a' * 60), timeout=20)
check('a run of equal pieces with margin: extract 10 to 20 of 60 a = 11 variants (a^10..a^20), at once (without canonicalization it would be ~10^16 choices)', sane(r) and set(got(r)) == {'a' * k for k in range(10, 21)} and len(got(r)) == 11, (r.returncode, len(got(r)), r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a, b}) extract(count(in x) = 10) only {%s}\n' % ('a' * 30 + 'b' * 30), timeout=20)
check('two runs of equal pieces in the same class: extract 10 from 30 a + 30 b = a^j b^(10-j), j=0..10 (11 variants), at once', sane(r) and set(got(r)) == {'a' * j + 'b' * (10 - j) for j in range(11)} and len(got(r)) == 11, (r.returncode, len(got(r)), r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}) drop(count(in x) in {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20}) only {%s}\n' % ('a' * 60), timeout=20)
check('a run of equal pieces, drop 0 to 20 of 60 a = a^40..a^60 (21 variants), at once', sane(r) and set(got(r)) == {'a' * k for k in range(40, 61)} and len(got(r)) == 21, (r.returncode, len(got(r)), r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}) extract(count(in x) = 30) only {%s}\n' % ('ab' * 30), timeout=20)
check('pruning: keep ALL the 30 a (no margin to skip one) among 30 b: a single possible choice, at once (without the feasibility check it would be 2^30 paths)', sane(r) and got(r) == ['a' * 30], (r.returncode, got(r)[:2], r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}, y = in {c} and not in x) drop(count(in x) = 0 and count(in y) = 0) only {%s}\n' % ('acb' * 25), timeout=20)
check('pruning: drop 0 and 0 (drop nothing) on 75 characters: a single variant, at once', sane(r) and got(r) == ['acb' * 25], (r.returncode, got(r)[:2], r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}) extract(count(in x) = 30) only {%s}\n' % ('a' * 60), timeout=20)
check('a run of equal pieces: 30 a of 60 (C(60,30) choices, all equal) = a single variant, at once', sane(r) and got(r) == ['a' * 30], (r.returncode, got(r)[:2], r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}, y = in {b} and not in x) drop(count(in x) = 20 and count(in y) = 20) only {%s}\n' % ('a' * 40 + 'b' * 40), timeout=20)
check('runs of equal pieces, drop 20 and 20 from 40 and 40', sane(r) and got(r) == ['a' * 20 + 'b' * 20], (r.returncode, got(r)[:2], r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}) units("-") extract(count(in x) = 10) only {%s}\n' % '-'.join(['a'] * 40), timeout=20)
check('a run of equal pieces with a separator', sane(r) and got(r) == ['-'.join(['a'] * 10)], (r.returncode, got(r)[:2], r.stderr[-200:]))
hand('runs of equal pieces broken by another: aabaa, extract 2 a', '[s] classes(x = in {a}) extract(count(in x) = 2) only {aabaa}\n', {'aa'})
hand('broken runs of equal pieces: abaab, extract 2 a (the a out of the run are distinct pieces by position)', '[s] classes(x = in {a}, y = in {b} and not in x) extract(count(in x) = 2 and count(in y) = 1) only {abaab}\n', {'aab', 'aba', 'baa'})
# a non-UTF-8 byte is a piece on its own, not a character: it does not match a range of characters (before, a raw 0xE9 ended up in é..é as if it were Latin-1)
pb = os.path.join(WORK, 'inv.txt'); open(pb, 'wb').write(b'[s] classes(M = in range(\xc3\xa9, \xc3\xa9)) drop(count(in M) <= 1) only file(inv_d.txt)\n'); open(os.path.join(WORK, 'inv_d.txt'), 'wb').write(b'ab\xe9\xc3\xa9\n')
r = subprocess.run([TOOL, '--sets', pb, '--list', '1000', '--quiet'], capture_output=True, text=True, errors='surrogateescape', cwd=WORK, timeout=60)
check('a byte that is not UTF-8: it does not match a range (only the real accented e is dropped)', sane(r) and set(got(r)) == {'ab\udce9\u00e9', 'ab\udce9'}, (got(r), r.stderr[-200:]))
# the decided rest closes at once: extract 1 on an element of 300000 pieces (before: 49 s, quadratic time)
r = run_sets('[s] classes(M = in {a}) extract(count(in M) = 1) only {%s}\n' % '-'.join(['a'] * 150000), timeout=20)
check('extract 1 of 300000 pieces: at once (the decided rest is not walked piece by piece)', sane(r) and got(r) == ['a'], (r.returncode, got(r)[:2], r.stderr[-200:]))
# the warning looks at the real work: no false alarm for runs of equal pieces, a true warning for an explosive case
r = run_sets('[s] classes(M = in {a}) extract(count(in M) = 2) only {%s}\n' % ('a' * 300000), timeout=20)
check('no false warning on 300000 equal a (extract 2 is instant)', sane(r) and got(r) == ['aa'] and 'WARNING' not in r.stderr, (r.returncode, r.stderr[-200:]))
pw = os.path.join(WORK, 'explodes.txt'); open(pw, 'w').write('[s] classes(M = in {a}) extract(count(in M) = 20) only {%s}\n' % ('ab' * 40))
pr = subprocess.Popen([TOOL, '--sets', pw, '--list', '5', '--quiet'], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, cwd=WORK)
import select, time as _time
buf = b''; t0 = _time.time()
while _time.time() - t0 < 60 and b'WARNING' not in buf:
    rr, _, _ = select.select([pr.stderr], [], [], 1)
    if rr:
        chunk = os.read(pr.stderr.fileno(), 4096)
        if not chunk: break
        buf += chunk
pr.kill(); pr.wait()
check('a true warning on an explosive case (20 a of 40, alternating with b: C(40,20) choices)', b'WARNING' in buf and b'extract' in buf, buf[-200:])
def watch_warning(text, timeout=60):                                      # launches, waits for the warning (or the end) and stops the program: returns the stderr read
    pth = os.path.join(WORK, 'watch_warning.txt'); open(pth, 'w').write(text)
    pr = subprocess.Popen([TOOL, '--sets', pth, '--list', '5', '--quiet'], stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, cwd=WORK)
    out = b''; t0 = _time.time()
    while _time.time() - t0 < timeout and b'WARNING' not in out:
        rr, _, _ = select.select([pr.stderr], [], [], 1)
        if rr:
            ch = os.read(pr.stderr.fileno(), 4096)
            if not ch: break
            out += ch
    pr.kill(); pr.wait(); return out
import random as _random
_r = _random.Random(3)
hand('a range with accented ends in quotes (range("à", "è"))', '[s] classes(M = in range("à", "è")) extract(count(in M) = all) only {àbéè}\n', {'àè'})
r = run_sets('[s] }extract(count(in x) = 1) only {ab}\n')
check('one } too many before a keyword: a clear error, no control bytes in the message', sane(r) and r.returncode != 0 and "line 1, column 5: syntax error" in r.stderr and '\x02' not in r.stderr, repr(r.stderr[-200:]))
# errors
err('error: extract without classes', '[s] extract(count(in x) = 1) only {ab}\n', 'extract and drop need classes(...) in the same header')
err('error: an undefined class', '[s] classes(x = in {a}) extract(count(in y) = 1) only {ab}\n', 'the class is not defined')
err('error: a class defined twice', '[s] classes(x = in {a}, x = in {b} and not in x) extract(count(in x) = 1) only {ab}\n', 'defined twice')
err('error: the same class twice in the count', '[s] classes(x = in {a}) extract(count(in x) = 1 and count(in x) = 2) only {ab}\n', 'can never hold together')
hand('one comma too many between the entries is not an error', '[s] classes(x = in {a, b}) extract(count(in x) = 1) only {abc}\n', {'a', 'b'})
err('error: units with an empty separator', '[s] classes(x = in {a}) units("") extract(count(in x) = 1) only {ab}\n', 'the separator is empty')

# ------------------------------------------------------------------------------------------------ 2. random
ALPH = list('abcdeABC01') + ['♠', '♣', '♥', '♦', 'è']
def rand_atom(units_pool, ntok):
    k = rnd.choices(['lit', 'range', 'pos', 'even', 'odd'], [8, 3, 3, 1, 1])[0]
    if k == 'lit':
        if rnd.random() < 0.15 and ntok[0] < 2:
            ntok[0] += 1; return ('lit', rnd.choice(units_pool) + rnd.choice(units_pool))
        return ('lit', rnd.choice(units_pool))
    if k == 'range':
        a, b = sorted(rnd.sample([c for c in units_pool if len(c) == 1] * 1 + ['a', 'e'], 2) if len(units_pool) > 1 else ['a', 'e'])
        return ('range', ord(a), ord(b)) if a != b else ('range', ord(a), ord(a) + 1)
    if k == 'pos':
        lo = rnd.choice([1, 2, 3, -1, -2, -4]); hi = rnd.choice([None, lo, lo + rnd.randint(0, 3) if lo > 0 else lo + rnd.randint(0, 2) if lo + 3 <= -1 else -1])
        if hi is not None and lo > 0 and hi < lo: hi = lo
        return ('pos', lo, hi)
    return (k,)
def rand_classes(pool):
    ncls = rnd.randint(1, 3); names = ['A', 'B', 'C', 'xy'][:ncls]; rnd.shuffle(names); ntok = [0]; cls = []
    for nm in names:
        items = []
        for _ in range(rnd.randint(1, 3)):
            items.append([rand_atom(pool, ntok) for _ in range(rnd.choice([1, 1, 1, 2]))])
        cls.append((nm, items))
    return cls
def rand_cons(classes):
    names = [c for c, _ in classes] + (['other'] if rnd.random() < 0.3 else [])
    k = rnd.randint(1, len(names)); chosen = rnd.sample(names, k); cons = []
    for c in chosen:
        t = rnd.random()
        if t < 0.1: cons.append((c, ('all',)))
        elif t < 0.25: cons.append((c, (rnd.randint(0, 2), None)))
        elif t < 0.5: lo = rnd.randint(0, 2); cons.append((c, (lo, lo + rnd.randint(0, 2))))
        else: v = rnd.randint(0, 3); cons.append((c, (v, v)))
    return cons
def rand_stage(classes, last):
    st = {'ops': [], 'remove': 0, 'case': False, 'rev': False}
    t = rnd.random()
    if t < 0.75:
        poscls = any(a[0] in ('pos', 'even', 'odd') for _, items in classes for it in items for a in it)           # windows count on the text of the window: with classes by position (the position of the whole text) they are gone
        for _ in range(rnd.choice([1, 1, 1, 2])):
            kind = rnd.choice(['substring', 'extract', 'drop', 'filter']); cons = rand_cons(classes)
            if kind == 'substring' and (poscls or any(sp[0] == 'all' for _, sp in cons)): kind = 'extract'
            st['ops'].append((kind, cons))
        if rnd.random() < 0.2: st['remove'] = 1
        if rnd.random() < 0.2: st['case'] = True
        if rnd.random() < 0.2: st['rev'] = True
    else:
        w = rnd.choice(['remove', 'case', 'rev'])
        if w == 'remove': st['remove'] = 1
        else: st[w] = True
    return st
def one_case(streaming):
    sep = rnd.choice(['-', ':']) if rnd.random() < 0.25 else None
    pool = ALPH if rnd.random() < 0.5 else rnd.sample(ALPH, rnd.randint(2, 4))                 # small alphabets: many runs of equal pieces
    classes = rand_classes(pool if not sep else ['a', 'b', 'c', 'ab', 'e'])
    elems = []
    for _ in range(rnd.randint(1, 3)):
        if sep:
            e = sep.join(rnd.choice(['a', 'b', 'c', 'ab', 'e', 'è', '']) for _ in range(rnd.randint(1, 6)))
        else:
            toks = [a[1] for _, its in classes for it in its for a in it if a[0] == 'lit' and len(a[1]) > 1]
            e = ''.join(rnd.choice(pool + toks) for _ in range(rnd.randint(1, 8)))
        if e and e not in elems and not (sep and (e.startswith(sep) or e.endswith(sep) and False)): elems.append(e)
    if not elems: elems = ['ab']
    stages = [rand_stage(classes, i) for i in range(rnd.choice([1, 1, 2, 3]))]
    S = set(elems)
    for st in stages: S = ref_stage(S, st, classes, sep)
    funcs = classes_txt(classes) + (' units("%s")' % sep if sep else '')
    funcs = funcs if rnd.random() < 0.7 else (('units("%s") ' % sep) if sep else '') + classes_txt(classes)
    funcs += ' ' + ' '.join(stage_txt(st, classes, sep) for st in stages)
    if streaming:
        p = os.path.join(WORK, 'el.txt'); open(p, 'w', encoding='utf-8').write('\n'.join(elems) + '\n')
        text = '[s] file(%s) %s\n' % (p, funcs)
    else:
        text = '[s] ' + funcs + '\n{' + ', '.join('"%s"' % e for e in elems) + '}\n'
    r = run_sets(text)
    g = got(r); sg = set(g)
    return text, r, S, g, sg
nf = 0
for i in range(N):
    stream = rnd.random() < 0.2
    text, r, S, g, sg = one_case(stream)
    good = sane(r) and r.returncode in (0, 1, 2) and sg == S and (stream or len(g) == len(sg))
    if not good and not S and r.returncode != 0 and sane(r): good = True            # no variant: the program may stop saying so
    if not good:
        nf += 1; check('random #%d%s' % (i, ' (file)' if stream else ''), False, 'rc=%d\n%s\nmissing: %s\nextra: %s\n%s' % (r.returncode, text, sorted(S - sg)[:8], sorted(sg - S)[:8], r.stderr[-300:]))
        if nf >= 8: break
if nf == 0: check('random: %d cases (RAM and file) equal to the reference' % N, True)

# ------------------------------------------------------------------------------------------------ 3. sizes and robustness
big = 'ab' * 400
if not QUICK:
    r = run_sets('[s] classes(x = in {a}) extract(count(in x) = all) only {%s}\n' % big)
    check('extract all the 400 on a string of 800 (a single variant)', sane(r) and got(r) == ['a' * 400])
    r = run_sets('[s] classes(x = in {a}) drop(count(in x) = all) only {%s}\n' % big)
    check('drop all the 400 on a string of 800', sane(r) and got(r) == ['b' * 400])
    r = run_sets('[s] classes(x = in {a}, y = in {b} and not in x) substring(1, all) where(count(in x) = 100 and count(in y) = 100) {%s}\n' % big)
    check('substrings with 100 and 100 on a string of 800 (101 windows of equal length, all distinct)', sane(r) and len(got(r)) == 2 and all(len(x) in (199, 200, 200, 201) for x in got(r)), (len(got(r)), r.stderr[-200:]))
    r = run_sets('[s] classes(x = in {a}) extract(count(in x) = 2) only {%s}\n' % ('a' * 5000))
    check('extract 2 of 5000 equal: dedup -> one variant', sane(r) and got(r) == ['aa'])
    r = run_sets('[s] classes(x = in {a}) substring(1, all) where(count(in x) >= 0) {%s}\n' % ('b' * 1000 + 'a'))
    check('substrings on 1001 characters (500 thousand windows) without dying', sane(r) and r.returncode == 0 and len(got(r)) == 1001 + 1000, (r.returncode, len(got(r)), r.stderr[-200:]))
    r = run_sets('[s] classes(x = in {a}) extract(count(in x) = 1) only {%s}\n' % ('b' * 200000 + 'a'))
    check('an element of 200001 characters (deep recursion, no stack exhausted)', sane(r) and got(r) == ['a'], (r.returncode, r.stderr[-200:]))
    r = run_sets('[s] classes(x = in {a}) drop(count(in x) = 1) only {%s}\n' % ('b' * 200000 + 'a'))
    check('drop 1 from an element of 200001 characters', sane(r) and len(got(r)) == 1 and len(got(r)[0]) == 200000, (r.returncode, r.stderr[-200:]))
r = run_sets('[s] classes {%s} extract {c0=1} {abc}\n' % '; '.join('c%d=%s' % (i, chr(0x4e00 + i)) for i in range(3000)))
check('3000 classes', sane(r))
r = run_sets('[s] classes(x = in {%s}) extract(count(in x) = 1) only {abc}\n' % ','.join(chr(0x4e00 + i) for i in range(20000)))
check('a class with 20000 entries', sane(r))
r = run_sets('[s] classes(x = in {%s}) extract(count(in x) = 1) only {abc}\n' % ('a' * 5000 + ',' + 'b'))
check('an entry of 5000 characters', sane(r) and got(r) == ['b'], (got(r)[:3], r.stderr[-200:]))
r = run_sets('[s] classes(x = in {a}) %s {abc}\n' % ' '.join(['extract(count(in x) = 1) only'] * 300))
check('300 operations in a row', sane(r))
r = run_sets('[s] classes(x = in {a}) %s {abcab}\n' % ' '.join(['drop(count(in x) <= 1) only'] * 40))
check('40 drops in a row separated by |', sane(r) and r.returncode == 0)
# the words of the classes must not block other things: a file name or an element that contains them
open(os.path.join(WORK, 'extract.txt'), 'w').write('xyz\n')
r = run_sets('[s] lowercase uppercase file(%s)\n' % os.path.join(WORK, 'extract.txt'))
check('a file named extract.txt is still a file', sane(r) and set(got(r)) == {'xyz', 'XYZ'}, r.stderr[-200:])
os.makedirs(os.path.join(WORK, 'folder classes(x = {a}) extract(1) only'), exist_ok=True)
pth = os.path.join(WORK, 'folder classes(x = {a}) extract(1) only', 'words drop {x=2}.txt'); open(pth, 'w').write('abc\n')
r = run_sets('[s] lowercase uppercase file(%s)\n' % pth)
check('a path after file with spaces and keywords in braces is still a path', sane(r) and set(got(r)) == {'abc', 'ABC'}, (got(r), r.stderr[-200:]))
r = run_sets('[extract] {classes, drop}\n')
check('a set named extract and the elements classes/drop stay ordinary', sane(r) and set(got(r)) == {'classes', 'drop'}, (got(r), r.stderr[-200:]))
r = run_sets('[s] lowercase uppercase {ab} # classes(x = in {a}) extract(count(in x) == 1) only\n')
check('classes/extract inside a comment do not apply', sane(r) and set(got(r)) == {'ab', 'AB'}, (got(r), r.stderr[-200:]))
import shutil; shutil.rmtree(WORK, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
