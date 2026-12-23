#!/usr/bin/env python3
# Usage: python3 tests/t_alt_stream.py <stringmosaic>
# Streams (file / text) as alternatives inside an 'alt' group: the members of the group are alternatives, so the streamed set is their sources one after the other.
# Every case compares the program with the SAME group written with ordinary (in memory) members: the candidates must be exactly the same.
# L30, several 'file' sets: the piece with a text, otherwise the one that reads the most bytes (a lone file or a union of files), not floating, is read part after part, the
# others and the files that other sets use (a component, a pool, a list of values) are read into memory, within the memory limit; the order, the count and the summary say
# which one is streamed.
import os, sys, subprocess, tempfile, re, shutil
TOOL = os.path.abspath(sys.argv[1]); WORK = tempfile.mkdtemp(prefix='alt_stream_')
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:600] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def sh(args, **kw): return subprocess.run(args, capture_output=True, text=True, errors='replace', cwd=WORK, **kw)
def w(name, text): p = os.path.join(WORK, name); open(p, 'w').write(text); return p
def cands(text, extra=()):
    r = sh([TOOL, '--sets', w('s.txt', text), '--list', '10000000', '--quiet'] + list(extra))
    return sorted(l for l in r.stdout.split('\n') if l), r
def same(name, streamed, memory, extra=()):
    a, ra = cands(streamed, extra); b, rb = cands(memory, extra)
    check(name, a == b and ra.returncode == 0 and len(a) > 0, (ra.returncode, ra.stderr[-300:], len(a), len(b), [x for x in a if x not in b][:6], [x for x in b if x not in a][:6]))

w('one.txt', 'one\ntwo\n'); w('three.txt', 'three\n'); w('four.txt', 'four\nfive\nsix\n'); w('abc.txt', 'abcab\n')
TAIL = '[z] {-x}\n'

same('two files', '[g] a union b\n[a] file("one.txt")\n[b] file("three.txt")\n' + TAIL, '[g] a union b\n[a] {one, two}\n[b] {three}\n' + TAIL)
same('three files, one with several lines', '[g] a union b union c\n[a] file("one.txt")\n[b] file("three.txt")\n[c] file("four.txt")\n' + TAIL,
     '[g] a union b union c\n[a] {one, two}\n[b] {three}\n[c] {four, five, six}\n' + TAIL)
same('each member with its own functions', '[g] a union b union c\n[a] file("one.txt") uppercase\n[b] file("three.txt") reverse\n[c] file("four.txt") remove(0, 1)\n' + TAIL,
     '[g] a union b union c\n[a] {one, two} uppercase\n[b] {three} reverse\n[c] {four, five, six} remove(0, 1)' + TAIL)
same('a file and an ordinary member (the first one)', '[g] a union b\n[a] {mem1, mem2}\n[b] file("one.txt") capitalize\n' + TAIL, '[g] a union b\n[a] {mem1, mem2}\n[b] {one, two} capitalize' + TAIL)
same('a file and an ordinary member (the last one)', '[g] a union b\n[a] file("one.txt")\n[b] {mem1} leet(0, 1000)' + TAIL, '[g] a union b\n[a] {one, two}\n[b] {mem1} leet(0, 1000)' + TAIL)
same('a file and a text', '[g] a union b\n[a] file("one.txt")\n[b] text("abc.txt", min = 2, max = 2)\n' + TAIL, '[g] a union b\n[a] {one, two}\n[b] {ab, bc, ca}\n' + TAIL)
same('two texts', '[g] a union b\n[a] text("abc.txt", min = 2, max = 2)\n[b] text("abc.txt", min = 3, max = 3) uppercase\n' + TAIL,
     '[g] a union b\n[a] {ab, bc, ca}\n[b] {abc, bca, cab} uppercase' + TAIL)
same('required member: the group is required', '[g] a union b\n[a] file("one.txt")\n[b] file("three.txt")\n' + TAIL, '[g] a union b\n[a] {one, two}\n[b] {three}\n' + TAIL)
same('an off member is ignored', '[g] a\n[a] file("one.txt")\n[b]! file("three.txt")\n' + TAIL, '[g] a\n[a] {one, two}\n' + TAIL)
same('the group in the middle of other sets', '[x] {x1, x2}\n[g] a union b\n[a] file("one.txt")\n[b] file("three.txt")\n[y] {y1}\n' + TAIL, '[x] {x1, x2}\n[g] a union b\n[a] {one, two}\n[b] {three}\n[y] {y1}\n' + TAIL)
same('two groups, only one of them streamed', '[g] a union b\n[a] file("one.txt")\n[b] file("three.txt")\n[h] c union d\n[c] {c1}\n[d] {d1}\n' + TAIL, '[g] a union b\n[a] {one, two}\n[b] {three}\n[h] c union d\n[c] {c1}\n[d] {d1}\n' + TAIL)

# S-K2: a function that cites another set (insert/change with a NAME) on an INTERMEDIATE union (written in parentheses) of a union read part after part is resolved too:
# the candidates are those of the same sets with the file written out in memory, in every form
SYM = '[sym] {!, ?}\n'
for name, streamed, memory in (
    ('insert(K, NAME) on a union in parentheses', SYM + '[w] file("one.txt")\n[y] {zz}\n[u] (w insert(0, 1, sym)) union y\n', SYM + '[w] {one, two}\n[y] {zz}\n[u] (w insert(0, 1, sym)) union y\n'),
    ('change(K, NAME) on a union in parentheses', SYM + '[w] file("one.txt")\n[y] {zz}\n[u] (w change(0, 1, sym)) union y\n', SYM + '[w] {one, two}\n[y] {zz}\n[u] (w change(0, 1, sym)) union y\n'),
    ('change on a union of two parts, the file first', SYM + '[a] file("one.txt")\n[b] {bb}\n[c] {cc}\n[u] (a union b change(0, 1, sym)) union c\n', SYM + '[a] {one, two}\n[b] {bb}\n[c] {cc}\n[u] (a union b change(0, 1, sym)) union c\n'),
    ('insert on a union of two parts, the file last', SYM + '[a] {aa}\n[b] file("three.txt")\n[c] {cc}\n[u] (a union b insert(0, 2, sym)) union c\n', SYM + '[a] {aa}\n[b] {three}\n[c] {cc}\n[u] (a union b insert(0, 2, sym)) union c\n'),
    ('a union nested two levels, a function that cites a set at each level', SYM + '[a] file("one.txt")\n[b] {bb}\n[c] {cc}\n[d] {dd}\n[u] ((a insert(0, 1, sym)) union b change(0, 1, sym)) union (c union d insert(0, 1, sym))\n',
                                                                                       SYM + '[a] {one, two}\n[b] {bb}\n[c] {cc}\n[d] {dd}\n[u] ((a insert(0, 1, sym)) union b change(0, 1, sym)) union (c union d insert(0, 1, sym))\n'),
    ('the leading union has the function itself', SYM + '[a] file("one.txt")\n[b] {bb}\n[u] a union b insert(0, 1, sym)\n', SYM + '[a] {one, two}\n[b] {bb}\n[u] a union b insert(0, 1, sym)\n'),
):
    same(name, streamed + TAIL, memory + TAIL)
# the same, the union read part after part because of a tiny memory limit (parts in memory, then generated on the fly)
for name, text in (
    ('on the fly: insert on a union in parentheses', SYM + '[w] {one, two}\n[y] {zz}\n[u] (w insert(0, 1, sym)) union y\n'),
    ('on the fly: change on a nested union', SYM + '[a] {one, two}\n[b] {bb}\n[c] {cc}\n[u] (a union b change(0, 1, sym)) union c\n'),
):
    a, ra = cands(text + TAIL, ['--ram-budget', '0.000001']); b, rb = cands(text + TAIL)
    check(name, a == b and ra.returncode == 0 and len(a) > 0, (ra.returncode, ra.stderr[-300:], len(a), len(b), [x for x in a if x not in b][:6], [x for x in b if x not in a][:6]))

# the count announced is the number of candidates listed
r = sh([TOOL, '--sets', w('c.txt', '[g] a union b union c\n[a] file("one.txt")\n[b] file("three.txt")\n[c] file("four.txt")\n' + TAIL), '--count', '--quiet'])
n = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M); l, _ = cands('[g] a union b union c\n[a] file("one.txt")\n[b] file("three.txt")\n[c] file("four.txt")\n' + TAIL)
check('--count = the candidates listed', n and int(n.group(1)) == len(l) and len(l) > 0, (r.stdout[-200:], len(l)))

big = w('big.txt', ''.join('line%015d\n' % k for k in range(100000)))
for k in (1, 2): w('m%d.txt' % k, ''.join('m%d-%011d\n' % (k, i) for i in range(10000)))         # 10000 elements of 15 bytes: each one fits in 1 MB, the two together do not
# errors
for name, text, msg in (
    ('two texts, both pieces', '[a] text("abc.txt", max = 2)\n[b] text("abc.txt", max = 1)\n\n[candidate] cross(a, b)', "only one 'file' or 'text' set is allowed"),
    ('a floating text', '[t] text("abc.txt", max = 2)\n[z] {q}\n[candidate] cross(z, floating(t))\n', "'t' with 'text' cannot be 'floating'"),
    ('L30: a file used as a component that does not fit in the memory limit', '[n] file("big.txt")\n[c] cross(n, {-})\n[d] cross(c, {x})\n', "sets: 'n': the file %s does not fit in the memory limit (1 MB)" % big),
    ('L30: two files read into memory that do not fit in it together', '[a] file("m1.txt")\n[b] file("m2.txt")\n[p] pick 1 from a\n[q] pick 1 from b\n\n[candidate] cross(p, q)', "sets: 'b': the file %s does not fit in the memory limit (1 MB)" % os.path.join(WORK, 'm2.txt')),
):
    r = sh([TOOL, '--sets', w('e.txt', text), '--count', '--quiet', '--ram-budget', '1'])
    check('error: ' + name, r.returncode == 2 and msg in r.stderr, (r.returncode, r.stderr[-300:]))

# L30: several 'file' sets, in the order of --list (as in memory: the last component varies first) and with the summary of --count
def lst(text, extra=()):
    r = sh([TOOL, '--sets', w('l.txt', text), '--list', '1000', '--quiet'] + list(extra)); return [l for l in r.stdout.split('\n') if l], r
def summary(text, extra=()):
    r = sh([TOOL, '--sets', w('l.txt', text), '--count'] + list(extra)); n = re.search(r'^candidates: (?:about |fewer than )?(\d+)', r.stdout, re.M)
    return r.stderr, int(n.group(1)) if n else -1
w('x.txt', 'x\n')
for name, text, want, streamed in (
    ('two files: the bigger one (one.txt) is streamed', '[a] file("one.txt")\n[b] file("three.txt")\n\n[candidate] cross(a, b)', ['onethree', 'twothree'], r'^  a +\d+  streamed from a file'),
    ('two files: the bigger one (four.txt) is streamed', '[a] file("one.txt")\n[b] file("four.txt")\n\n[candidate] cross(a, b)',
     ['onefour', 'onefive', 'onesix', 'twofour', 'twofive', 'twosix'], r'^  b +\d+  streamed from a file'),
    ('a union of files and a file: the union reads the most bytes, it is read part after part', '[g] a union b\n[a] file("one.txt")\n[b] file("three.txt")\n[c] file("x.txt")\n\n[candidate] cross(g, c)',
     ['onex', 'twox', 'threex'], r'^  g +\d+  streamed: 2 sources \(2 files'),
    ('a union of files and a bigger file: the file is streamed, the union read into memory', '[g] a union b\n[a] file("one.txt")\n[b] file("x.txt")\n[c] file("four.txt")\n\n[candidate] cross(g, c)',
     ['onefour', 'onefive', 'onesix', 'twofour', 'twofive', 'twosix', 'xfour', 'xfive', 'xsix'], r'^  c +\d+  streamed from a file'),
    ('the same number of bytes: the first one is streamed', '[g] a union b\n[a] file("one.txt")\n[b] file("three.txt")\n[c] file("four.txt")\n\n[candidate] cross(g, c)',
     ['onefour', 'onefive', 'onesix', 'twofour', 'twofive', 'twosix', 'threefour', 'threefive', 'threesix'], r'^  g +\d+  streamed: 2 sources'),
    ('two unions with files: the bigger one is streamed', '[g] a union b\n[a] file("one.txt")\n[b] {x}\n[h] c union d\n[c] file("three.txt")\n[d] {y}\n\n[candidate] cross(g, h)',
     ['onethree', 'oney', 'twothree', 'twoy', 'xthree', 'xy'], r'^  g +\d+  streamed: 2 sources \(1 file, 0 texts, 1 set\)'),
    ('a file off is not opened, also if it is missing', '[m]! file("missing.txt")\n[a] file("one.txt")\n[b] file("three.txt")\n\n[candidate] cross(a, b)', ['onethree', 'twothree'], r'^  a +\d+  streamed from a file'),
    ('a file as a component of a cross', '[n] file("one.txt")\n[c] cross(n, {-}, n)\n[d] {.}\n\n[candidate] cross(c, d)', ['one-one.', 'one-two.', 'two-one.', 'two-two.'], r'^  n +\d+  ingredient of c'),
    ('a file in a union and in a cross: the union is built in memory', '[a] file("one.txt")\n[g] a union {z}\n[c] cross(a, {-})\n\n[candidate] cross(g, c)',
     ['oneone-', 'onetwo-', 'twoone-', 'twotwo-', 'zone-', 'ztwo-'], r'^  g +\d+  union'),          # (no set streamed: the order of the units, the last set the inner loop)
    ('a list in a union with a file and in the candidate: the union is built in memory', '[a] file("one.txt")\n[b] {z}\n[g] a union b\n[candidate] cross(g, b)', ['onez', 'twoz', 'zz'], r'^  g +\d+  union'),
    ('a list in a union with a file and in a cross', '[a] file("one.txt")\n[b] {z}\n[g] a union b\n[c] cross(b, {-})\n[candidate] cross(g, c)', ['onez-', 'twoz-', 'zz-'], r'^  g +\d+  union'),
    ('a file as the pool of a pick', '[n] file("one.txt")\n[p] pick 2 from n\n', ['onetwo', 'twoone'], r'^  n +\d+  off'),
    ('a file as a component of a cross with conditions, and another file streamed', '[n] file("four.txt")\n[y] file("one.txt")\n[c] cross(n, {-}, y)\n  where len >= 8\n[z] file("three.txt")\n\n[candidate] cross(c, z)',
     ['four-onethree', 'four-twothree', 'five-onethree', 'five-twothree'], r'^  z +\d+  streamed from a file'),
    ('L30-a: a text and a file, both pieces: the text is streamed, the file read into memory', '[a] text("abc.txt", min = 2, max = 2)\n[b] file("one.txt")\n\n[candidate] cross(a, b)',
     ['abone', 'abtwo', 'bcone', 'bctwo', 'caone', 'catwo'], r'^  a +\d+  text'),
    ('L30-a: a union with a text and a file, and a bigger file: the union is streamed', '[g] t union a\n[t] text("abc.txt", min = 2, max = 2)\n[a] file("one.txt")\n[b] file("four.txt")\n\n[candidate] cross(g, b)',
     ['abfour', 'abfive', 'absix', 'bcfour', 'bcfive', 'bcsix', 'cafour', 'cafive', 'casix', 'onefour', 'onefive', 'onesix', 'twofour', 'twofive', 'twosix'], r'^  g +\d+  streamed: 2 sources \(1 file, 1 text'),
    ('L30-b: a floating file and a bigger one: the floating file is read into memory', '[a] file("one.txt")\n[b] file("four.txt")\n[candidate] cross(b, floating(a))\n',
     ['onefour', 'fourone', 'twofour', 'fourtwo', 'onefive', 'fiveone', 'twofive', 'fivetwo', 'onesix', 'sixone', 'twosix', 'sixtwo'], r'^  b +\d+  streamed from a file'),
    ('L30-b: a floating file and a smaller one: the one in its place is streamed', '[a] file("four.txt")\n[b] file("one.txt")\n[candidate] cross(b, floating(a))\n',
     ['fourone', 'onefour', 'fiveone', 'onefive', 'sixone', 'onesix', 'fourtwo', 'twofour', 'fivetwo', 'twofive', 'sixtwo', 'twosix'], r'^  b +\d+  streamed from a file'),
    ('L30-b: a floating union with a file: read into memory', '[g] a union b\n[a] file("one.txt")\n[b] {x}\n[z] {q}\n\n[candidate] cross(z, floating(g))\n',
     ['oneq', 'qone', 'twoq', 'qtwo', 'xq', 'qx'], r'^  g +\d+  floating, union'),
    ('a text streamed and a file as a component', '[t] text("abc.txt", min = 2, max = 2)\n[n] file("one.txt")\n[c] cross(n, {-})\n\n[candidate] cross(t, c)',
     ['abone-', 'abtwo-', 'bcone-', 'bctwo-', 'caone-', 'catwo-'], r'^  t +\d+  text'),
):
    got, r = lst(text); err, n = summary(text)
    check('L30: ' + name, got == want and r.returncode == 0, (r.returncode, r.stderr[-300:], got))
    check('L30: ' + name + ' (--count and the summary)', n == len(want) and re.search(streamed, err, re.M) is not None, (n, err[-500:]))
got, r = lst('[n] file("big.txt")\n[c] {-}\n\n[candidate] cross(n, c)', ['--ram-budget', '1'])
check('L30: the same big file alone is streamed within the same memory limit', r.returncode == 0 and len(got) == 1000 and got[0] == 'line000000000000000-', (r.returncode, r.stderr[-300:], got[:3]))
got, r = lst('[n] file("big.txt")\n[c] cross(n, {-})\n', ['--ram-budget', '1'])                       # L44: a component of the candidate written as a cross is a piece, streamed
check('L30: the same big file as a component of the candidate written as a cross is streamed', r.returncode == 0 and len(got) == 1000 and got[0] == 'line000000000000000-', (r.returncode, r.stderr[-300:], got[:3]))

# 'in NAME' over a file(...) set reads the lines with the rules of the stream: the BOM, \r\n and the empty lines go, the rest is the element as written (no escapes, no comments)
fp = os.path.join(WORK, 'rules.txt'); open(fp, 'wb').write(b'\xef\xbb\xbfword\r\na\\,b\r\n\r\n# note\r\n')
a, ra = cands('[t] file(%s)\n' % fp)
b, rb = cands('[tried] file(%s)\n[w] {word, "a,b", other} where not in tried\n' % fp)
check("'not in' a file set removes exactly what the stream produces", ra.returncode == 0 and rb.returncode == 0 and a == ['# note', 'a\\\\,b', 'word'] and b == ['a,b', 'other'], (a, b, rb.stderr[-300:]))
# D1: a line of a word list is the element as written, also with a backslash or a '#' at its start (strings such as love\you, C:\new, #hashtag, \o/)
fp = os.path.join(WORK, 'wl.txt'); open(fp, 'wb').write(b'love\\you\nC:\\new\n#hashtag\n\\o/\n')
a, ra = cands('[t] file(%s)\n' % fp); a = sorted(x.replace('\\\\', '\\') for x in a)          # (--list writes a backslash as \\)
check('a word list with backslashes and #: four elements, the lines as written', ra.returncode == 0 and a == sorted(['love\\you', 'C:\\new', '#hashtag', '\\o/']), (a, ra.stderr[-300:]))
rc = sh([TOOL, '--sets', w('s.txt', '[t] file(%s)\n' % fp), '--count'])
check('--count of the word list counts the same four lines, also the one that starts with #', rc.returncode == 0 and 'candidates: 4' in rc.stdout + rc.stderr, (rc.stdout + rc.stderr)[-300:])
b, rb = cands('[tried] file(%s)\n[w] {"love\\\\you", "#hashtag", "o/"} where not in tried\n' % fp)
check("'not in' a word list compares the lines as written", rb.returncode == 0 and b == ['o/'], (b, rb.stderr[-300:]))
# E7: --count counts the lines of a streamed file with the rule of the reading: a line that starts with \r is an element, one with only \r is not, the BOM goes (before: the
# count looked at the first byte of the line only: \rtwo was not counted, the BOM line was)
for name, data, want in (('lines that start with \\r', b'one\n\rtwo\n\rthree\n', 3), ('a line of \\r only, a BOM line, no final end', b'\xef\xbb\xbf\r\nab\n\r\r\n\rz', 2)):
    open(os.path.join(WORK, 'e7.txt'), 'wb').write(data); a, ra = cands('[t] file(e7.txt)\n')
    rc = sh([TOOL, '--sets', w('s.txt', '[t] file(e7.txt)\n'), '--count'])
    check('--count of a file with %s: the lines of --list (%d)' % (name, want), len(a) == want and ('candidates: %d\n' % want) in rc.stdout, (a, rc.stdout[-200:]))
# a NUL byte (data that is no text), a folder, a file in UTF-16 or a missing one: the one message of a data file that is no text file, streamed or read into memory
open(os.path.join(WORK, 'e7.txt'), 'wb').write(b'one\ntw\x00o\n'); open(os.path.join(WORK, 'u16.txt'), 'wb').write(b'\xff\xfea\x00'); os.makedirs(os.path.join(WORK, 'dir'), exist_ok=True)
for path in ('e7.txt', 'u16.txt', 'dir', 'nosuch.txt'):
    for how, text in (('streamed', '[t] file(%s)\n'), ('read into memory', '[t] file(%s)\n[w] {x} where not in t\n'), ('a text', '[t] text(%s, max = 3)\n')):
        r = sh([TOOL, '--sets', w('s.txt', text % path)])
        check('%s, %s: text file not found' % (path, how), r.returncode == 2 and re.search(r'text file not found: .*' + re.escape(path) + r'\n', r.stderr), r.stderr[-300:])
# an empty file is a set without elements, as {}: a warning, not an error
open(os.path.join(WORK, 'empty.txt'), 'wb').write(b'')
for text, want, cands in (('[t] file(empty.txt)\n[b] {x}\n\n[candidate] cross(t?, b)', "it is as if the set were not there", ['x']), ('[t] file(empty.txt)\n[b] {x}\n\n[candidate] cross(t, b)', 'there is no candidate to try', []),
                          ('[t] {}\n[b] {x}\n\n[candidate] cross(t?, b)', "it is as if the set were not there", ['x'])):
    r = sh([TOOL, '--sets', w('s.txt', text), '--list', '100'])          # (--list: a host program runs this suite too)
    check('an empty set (%s): a warning' % text.split('\n')[0], r.returncode == 0 and want in r.stderr and r.stdout.split() == cands, (r.stdout, r.stderr[-300:]))
open(os.path.join(WORK, 's.txt'), 'wb').write(b'[a] {x,\n  y\x00z}\n'); r = sh([TOOL, '--sets', os.path.join(WORK, 's.txt')])
check('a NUL byte in the sets file, also in a header over two lines: an error with its line, before any other', r.returncode == 2 and 'line 2: the line has a NUL byte' in r.stderr and 'syntax' not in r.stderr, r.stderr[-300:])

print('\n=== %d OK, %d FAIL ===' % (ok, bad)); shutil.rmtree(WORK, ignore_errors=True); sys.exit(1 if bad else 0)
