#!/usr/bin/env python3
# Usage: python3 tests/t_readers.py <stringmosaic> [--expect-fixed] [--table]
# The cases of RESTAURO_LETTORI.md § 2, at db86b36 (the defects D1-D9 of the readers of the sets file) as a table FORM x PLACE: how a thing is written (a list with range, a set in
# parentheses, a category, a quoted name, a name in brackets, a name with a hyphen, a signed number, a keyword in capitals, a '#', ...) and where it is written (in, sep under a
# cross or a pick, change, cross, from, [@renders], the lines of the candidate, an argument, a line under a set...). Every case has the output of today and a label:
#   ok            the behaviour is right and must be kept
#   known-defect  the behaviour is wrong; 'fixed' is the right output after the restoration of the readers (the decisions of the language: [name] is always a
#                 name, "..." always a text; division rounds down; under a plain set every line is an element; '#' starts a comment at the start of a line or after a space;
#                 the hyphen is the minus where a calculation can be, a name with a hyphen needs no brackets where a set or a name goes; a category is a set; [a b] is a name;
#                 the words of the language in any case)
# By default the test passes when every case gives the output of today (so it is green before the restoration) and it prints how many known defects are still open; a defect that
# gives its right output is reported as FIXED (move it to 'ok' with that output). With --expect-fixed every known defect must give its right output instead (the steps of the
# restoration move the cases from 'known-defect' to 'ok'). --table prints the table of the cases (form, place, label, output of today, right output).
# An output is the candidates of  stringmosaic --list 1000 --quiet  joined by ' | ' (as --list prints them: a backslash is \\), or the first line of the error. A right output that is an
# error is checked by the words its message must contain, not by its whole text (the messages are not written yet).
# It also checks that the word table of the lexicon (mosaic_lex.h) is in alphabetical order, each word once: lx_kw searches it by halves.
import os, sys, subprocess, tempfile, shutil
PROG = os.path.abspath(sys.argv[1]); FIXED = '--expect-fixed' in sys.argv[2:]; TABLE = '--table' in sys.argv[2:]
WORK = tempfile.mkdtemp(prefix='readers_')
open(os.path.join(WORK, 'bom.txt'), 'wb').write(b'\xef\xbb\xbfword\na\\,b\n')      # D9: a file with the BOM and an escape
X600 = 'x' * 600
BIG = ', '.join('x%d' % i for i in range(5000))
def L(s): return ('list', s)                     # the candidates, joined by ' | ' ('' = none)
def E(s): return ('error', s)                    # an error whose first line is exactly this
def Ew(*w): return ('error~', list(w))           # an error whose message contains these words
OK, KD = 'ok', 'known-defect'
# (case, defect, form, place, sets file, output of today, label, right output)
CASES = [
    ('D1.1', 'D1', '{range()}', 'in', '[a] where(in {range(7, 9)}) {7, 8, 9, 10}\n', L('7 | 8 | 9'), OK, None),
    ('D1.2', 'D1', '{range()}', 'sep cross', '[x] {a}\n[c] cross(x, x)\n  sep {range(1, 5, 2)}\n', L('a1a | a3a | a5a'), OK, None),
    ('D1.3', 'D1', '{range()}', 'sep pick', '[x] {a, b}\n[c] pick 2 from x\n  sep {range(1, 5, 2)}\n  where ascending(idx)\n',
     L('a1b | a3b | a5b'), OK, None),                                                         # R4c: one rule of range in every list
    ('D1.12', 'D1', '{range()}', 'in', '[w] {-1, 0, 2} where in {range(-1, 1)}\n', L('-1 | 0'), OK, None),   # R4c: range as in a header; RL22: also negative
    ('D1.13', 'D1', '{range()}', 'pick where', '[value] {A, K, Q}\n[suit] {h}\n[p] pick 1 from cross(value, suit)\n  where count(value in {range(A, K)}) >= 1\n',
     Ew('line 4', "'B' is not a value of value"), OK, None),                                            # R4c: range(A, K) is the characters A..K, not the order of a column
    ('D1.4', 'D1', '(union)', 'header', '[b] {x}\n[c] {y}\n[a] (b union (c union {z}))\n', L('x | y | z'), OK, None),
    ('D1.5', 'D1', '(union)', 'in', '[b] {x}\n[c] {y}\n[a] where(in (b union (c union {z}))) {x, z, w}\n', L('x | z'), OK, None),
    ('D1.6', 'D1', 'category', 'count()', '[a] where(count(in vowels) = 1) {ab, ae, bc}\n', L('ab'), OK, None),
    ('D1.7', 'D1', 'category', 'in', '[a] where(in vowels) {a, b, e}\n', L('a | e'), OK, None),
    ('D1.8', 'D1', 'NAME', 'len in', '[sz] {2, 3}\n[a] where(len in sz) {ab, abc, abcd}\n', L('ab | abc'), OK, None),
    ('D1.9', 'D1', '(union)', 'change', '[s] {x}\n[a] change(1, (s union {y})) {ab}\n', L('ab | ax | ay | xb | yb'), OK, None),
    ('D1.10', 'D1', 'NAME', 'sep cross', '[s] {-}\n[x] {a}\n[c] cross(x, x)\n  sep s\n', L('a-a'), OK, None),
    ('D1.11', 'D1', '"text"', 'sep cross', '[x] {a}\n[c] cross(x, x)\n  sep {s}\n', L('asa'), OK, None),
    ('I8.1', 'I8', '(cross)', 'in', '[w] {Ah, Kd} where in (cross({A}, {h}))\n', L('Ah'), OK, None),        # I8: a set in parentheses after in is as its name
    ('I8.2', 'I8', '(set f)', 'in', '[a] {x}\n[w] {x, X, y} where in (a uppercase)\n', L('x | X'), OK, None),
    ('I8.3', 'I8', '(cross)', 'pick where', '[value] {A, K}\n[suit] {h, d}\n[p] pick 2 from cross(value, suit)\n  where count(value = "A") >= 1 and not in (cross({A}, {h}))\n  where ascending(idx)\n',
     L('AhAd | AhKh | AhKd | AdKh | AdKd'), OK, None),
    ('I8.4', 'I8', '(cross)', 'count()', '[value] {A, K}\n[suit] {h, d}\n[p] pick 2 from cross(value, suit)\n  where count(in (cross({A}, {h}))) = 0\n',
     L('AdKh | AdKd | KhAd | KhKd | KdAd | KdKh'), OK, None),   # I2: the cross is its concatenations, as for the name
    ('I8.5', 'I8', 'NAME', 'count()', '[value] {A, K}\n[suit] {h, d}\n[ah] cross({A}, {h})\n[p] pick 2 from cross(value, suit)\n  where count(in ah) = 0\n',
     L('AdKh | AdKd | KhAd | KhKd | KdAd | KdKh'), OK, None),
    ('D2.1', 'D2', '+N', 'argument', '[a] rotate(+1) {abc}\n', L('abc | bca'), OK, None),
    ('D2.2', 'D2', '+N', 'argument', '[a] remove(+1) {ab}\n', L('ab | a | b'), OK, None),
    ('D2.3', 'D2', 'N+M', 'argument', '[a] repeat(1+1) {ab}\n', L('ab | abab'), OK, None),
    ('D2.4', 'D2', 'N+M', 'argument', '[a] swap(0, 1, 1+0) {ab}\n', L('ab | ba'), OK, None),
    ('D2.5', 'D2', 'N+M', 'pick where', '[value] {A, K}\n[suit] {x, y}\n[h] pick 2 from cross(value, suit)\n  where groups(value, 1+1) = 1\n  where ascending(idx)\n', L('AxAy | KxKy'), OK, None),
    ('D2.6', 'D2', 'a / b', 'argument', '[a] rotate((0 - len) / 2) only {abc}\n', L('cab'), OK, None),                       # L58: -3 / 2 = -1 (toward zero), rotate(-1)
    ('D2.7', 'D2', 'a / b', 'where', '[a] where((0 - len) / 2 = -1) {abc, abcd}\n', L('abc'), OK, None),
    ('D2.8', 'D2', 'case, not', 'argument', '[a] left(case when len > 3 then 1 else 2 end) only {abcd, ab}\n', L('ab | a'), OK, None),
    ('D3.1', 'D3', 'CAPITALS', 'where', '[a] where(CASE WHEN len > 2 THEN 1 ELSE 0 END = 1) {ab, abc}\n', L('abc'), OK, None),
    ('D3.2', 'D3', 'CAPITALS', 'in', '[b] {x}\n[a] where(in (b UNION {y})) {x, y, z}\n', L('x | y'), OK, None),
    ('D3.3', 'D3', 'CAPITALS', 'pick where', '[value] {A, K}\n[suit] {x, y}\n[h] pick 2 from cross(value, suit)\n  where count(DISTINCT value) = 1\n  where ascending(idx)\n',
     L('AxAy | KxKy'), OK, None),
    ('D3.4', 'D3', 'CAPITALS', 'pick where', '[value] {A, K, Q}\n[suit] {x}\n[h] pick 2 from cross(value, suit)\n  where run(value, 2, CIRCULAR) = 1\n  where ascending(idx)\n',
     L('AxKx | AxQx | KxQx'), OK, None),
    ('D3.5', 'D3', 'CAPITALS', 'pick where', '[value] {A, K}\n[suit] {x, y}\n[h] pick 2 from cross(value, suit)\n  where count(*) in {0, 2} PER value\n  where ascending(idx)\n',
     L('AxAy | KxKy'), OK, None),
    ('D3.6', 'D3', 'CAPITALS', 'pick where', '[s] {a, b, c}\n[p] pick 2 from s\n  WHERE DESCENDING(IDX)\n', L('ba | ca | cb'), OK, None),
    ('D3.7', 'D3', 'CAPITALS', 'where', '[a] where(NOT IN {x} AND LIKE "y%") {x, yy, z}\n', L('yy'), OK, None),
    ('D3.8', 'D3', 'CAPITALS', 'header', '[b] {x}\n[c] {y}\n[a] b UNION c\n', L('x | y'), OK, None),
    ('D4.3', 'D4', '"name"', 'cross', '[bad w] {a}\n[s] {b}\n[c] cross("bad w", s)\n', Ew('line 3, column 11: syntax error'), OK, None),        # RL1 (R4b)
    ('D4.4', 'D4', '[name]', 'cross', '[bad w] {a}\n[s] {b}\n[c] cross([bad w], s)\n', L('ab'), OK, None),
    ('D4.5', 'D4', '"name"', 'from', '[bad w] {a, b}\n[p] pick 2 from "bad w"\n  where ascending(idx)\n', Ew('line 2, column 17: syntax error'), OK, None),
    ('D4.6', 'D4', '[name]', 'from', '[bad w] {a, b}\n[p] pick 2 from [bad w]\n  where ascending(idx)\n', L('ab'), OK, None),
    ('D4.7', 'D4', '"name"', 'in', '[bad w] {x}\n[a] where(in "bad w") {x, y}\n', Ew('line 2, column 14: syntax error'), OK, None),
    ('D4.8', 'D4', '[name]', 'in', '[bad w] {x}\n[a] where(in [bad w]) {x, y}\n', L('x'), OK, None),
    ('D4.9', 'D4', '"name"', 'change', '[bad w] {x}\n[a] change(1, "bad w") only {ab}\n', Ew('line 2, column 15: syntax error'), OK, None),
    ('D4.10', 'D4', '[name]', 'change', '[bad w] {x}\n[a] change(1, [bad w]) only {ab}\n', L('ab | ax | xb'), OK, None),
    ('D4.11', 'D4', 'name-hyphen', 'cross', '[v-a] {a, b}\n[s] {c}\n[p] cross(v-a, s)\n', L('ac | bc'), OK, None),
    ('D4.12', 'D4', 'name-hyphen', 'pick cross', '[v-a] {a, b}\n[s] {c}\n[p] pick 2 from cross(v-a, s)\n  where ascending(idx)\n', L('acbc'), OK, None),
    ('D4.13', 'D4', 'name-hyphen', 'in', '[bad-w] {x}\n[a] where(in bad-w) {x, y}\n', L('x'), OK, None),
    ('D4.14', 'D4', 'name-hyphen', 'from', '[v-a] {a, b}\n[p] pick 2 from v-a\n  where ascending(idx)\n', L('ab'), OK, None),
    ('D4.16', 'D4', 'name-hyphen', 'header', '[v-a] {a}\n[b] {b}\n[u] v-a union b\n', L('a | b'), OK, None),
    ('D4.17', 'D4', 'name-hyphen', 'where', '[len-1] {zz}\n[x] where(len-1 > 0) {a, ab}\n', L('zzab'), OK, None),       # RL5: the minus, whatever is declared (so the set len-1 is not cited: it is a piece of the candidates)
    ('D4.18', 'D4', '"name"', 'classes', '[a] classes("my v" = in {a, e}) extract(count(in "my v") = 1) {ab, ae}\n', Ew('line 1, column 13: syntax error'), OK, None),
    ('D4.19', 'D4', '[name]', 'classes', '[a] classes([my v] = in {a, e}) extract(count(in [my v]) = 1) only {ab, ae}\n', L('a | e'), OK, None),
    ('D4.20', 'D4', '[a b]', 'declaration', '[a b] {x}\n', L('x'), OK, None),                                          # RL7
    ('D4.21', 'D4', '"name"', 'declaration', '["bad w"] {x}\n', E('sets: line 1, column 2: syntax error'), OK, None),   # A8
    ('D4.22', 'D4', '[name]', 'declaration', '[=value] {x}\n', E('sets: line 1, column 2: syntax error'), OK, None),       # B4e-2
    ('D4.21', 'D4', '<N>', 'header', '[b] {x}\n[a] (b uppercase)\n[c] <1>\n', Ew('line 3', '<1>'), OK, None),   # R7: the internal names cannot be written
    ('D5.1', 'D5', '"#"', 'renders', '[a] {ab}\n[@renders]\ninterleave(1, "#")\n', L('ab'), OK, None),
    ('D5.3', 'D5', '"\\\\"', 'where', '[a] where(matches "\\\\") {a\\\\b, ab}\n', L('a\\\\b'), OK, None),
    ('D5.4', 'D5', ' #', 'where', '[a] where(len > 1 # c)\na\nab\n', E('sets: line 1, column 10: syntax error'), OK, None),   # RL4: '# c)' is a comment
    ('D5.5', 'D5', ' #', 'header', '[a] reverse {ab} # comment\n', L('ab | ba'), OK, None),
    ('D5.6', 'D5', 'word#', 'header', '[a] reverse#comment\nab\n', E('sets: line 1, column 21: syntax error'), OK, None),        # RL4: '#' inside a word is part of it: a name, so a copy (L57: the next line goes on with it, a second source)
    ('D5.7', 'D5', 'word#', 'element', '[a] {ab#c}\n', L('ab#c'), OK, None),
    ('D6.1', 'D6', 'where line', 'under a list', '[a] {ab, abcd}\nwhere len > 3\n', L('abcd'), OK, None),     # G3 (L31-a): a condition, as under every set
    ('D6.2', 'D6', 'where line', 'under a union', '[b] {ab, abcd}\n[a] b union {x}\nwhere len > 3\n', L('abcd'), OK, None),
    ('D6.3', 'D6', 'sep line', 'under a copy', '[reverse] {q}\n[x] [reverse]\nsep\n',
     E('sets: line 3, column 1: syntax error'), OK, None),
    ('D7.1', 'D7', 'where line', 'filters', '[a] {ab, abc}\n[candidate] cross(a)\n  where len > 1\n\n\n  where bogus > 2\n', Ew('line 6', 'bogus'), OK, None),
    ('D7.2', 'D7', 'NAME', 'change', '[b] change(1, nosuch) {ab}\n', Ew('line 1', 'nosuch'), OK, None),
    ('D7.3', 'D7', 'f (K)', 'header', '[a] rotate (1) {abc}\n', L('abc | bca'), OK, None),
    ('D7.4', 'D7', 'f (K)', 'renders', '[a] {abc}\n[@renders]\nrotate (1)\n', L('abc'), OK, None),                       # R4c: a chain is read as a header is
    ('D8.1', 'D8', 'long text', 'in', '[a] where(in {%s}) {%s, b}\n' % (X600, X600), L(X600), OK, None),
    ('D8.2', 'D8', 'long text', 'like', '[a] where(like "%s") {%s, b}\n' % (X600, X600), L(X600), OK, None),
    ('D8.3', 'D8', 'big set', 'count()', '[big] {%s}\n[a] where(count(in big) = 1) {x0, xy}\n' % BIG, L('x0'), OK, None),
    ('D9.1', 'D9', 'file BOM \\,', 'header', '[t] file(bom.txt)\n', L('word | a\\\\,b'), OK, None),                     # R4e, D1: a line of a data file is the element as written
    ('D9.2', 'D9', 'file BOM \\,', 'in', '[tried] file(bom.txt)\n[w] {word, a\\,b, other} where not in tried\n', L('a,b | other'), OK, None),
    # A3: the lines bound at the end of the file are read on their line: the first syntax error of the file is the one reported (here before the one of the header after them)
    ('A3.1', 'A3', 'syntax error', 'pick where', '[a] {x, y}\n[p] pick 2 from a\n  where (len > 1))\n[w] {ab} where(len >)\n', E('sets: line 3, column 18: syntax error'), OK, None),
    ('A3.3', 'A3', 'syntax error', 'where cross', '[a] {x, y}\n[c] cross(a, a)\n  where len > 1\n  where len <\n[w] {ab} where(len >)\n',
     E('sets: line 4, column 14: syntax error'), OK, None),                       # (its own line, no longer the first 'where' line)
    ('A3.4', 'A3', 'syntax error', 'where union', '[a] {x}\n[b] {y}\n[u] a union b\n  where len >\n[w] {ab} where(len >)\n',
     E('sets: line 4, column 14: syntax error'), OK, None),
    ('A3.5', 'A3', 'syntax error', 'filters', '[a] {x, y}\n[candidate] cross(a)\n  where len > 1\n  where len <\n[w] {ab} where(len >)\n',
     E('sets: line 4, column 14: syntax error'), OK, None),
    ('A3.6', 'A3', 'syntax error', 'renders', '[a] {x, y}\n[@renders]\n# a comment\n\nreverse\nraw(\n[w] {ab} where(len >)\n',
     E('sets: line 6, column 4: syntax error'), OK, None),
]

def run(text):
    p = os.path.join(WORK, 'sets.txt'); open(p, 'w', encoding='utf-8').write(text)
    r = subprocess.run([PROG, '--sets', p, '--list', '1000', '--quiet'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)
    return r.returncode, r.stdout.splitlines(), r.stderr
def show(o):
    if o is None: return '-'
    s = (o[1] if o[0] != 'error~' else 'error with ' + ' & '.join(repr(w) for w in o[1])) or '(no candidates)'
    return ('' if o[0] == 'list' else 'ERROR ' if o[0] == 'error' else '') + (s if len(s) <= 90 else s[:87] + '...')
def matches(o, rc, out, err):
    if o[0] == 'list': return rc == 0 and ' | '.join(out) == o[1]
    if rc in (0, None) or rc < 0: return False                                     # an error is an exit code > 0 (a crash is never an expected output)
    if o[0] == 'error': return (err.splitlines() or [''])[0] == o[1]
    return all(w in err for w in o[1])
def got_text(rc, out, err):
    if rc == 0: return ' | '.join(out)
    return 'rc=%d %s' % (rc, (err.splitlines() or [''])[0])

ok = bad = 0; still_open = 0; fixed_now = []
# the word table of the lexicon is in alphabetical order (lx_kw searches it by halves): a word added out of order would not be found
import re
LEX = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'mosaic_lex.h')
if os.path.exists(LEX):
    words = re.findall(r'X\(\w+, "([^"]+)",', open(LEX, encoding='utf-8').read().split('#define LX_WORDS(X)')[1].split('#define LX_WORD_ID')[0])
    good = len(words) > 50 and words == sorted(words, key=lambda w: w.encode()) and len(set(words)) == len(words)
    print(('OK   ' if good else 'FAIL ') + 'the word table of mosaic_lex.h: %d words in alphabetical order, each once' % len(words), flush=True)
    ok += good; bad += not good
for (cid, d, form, place, text, today, label, right) in CASES:
    rc, out, err = run(text)
    want = right if (FIXED and label == KD) else today
    good = matches(want, rc, out, err)
    note = ''
    if label == KD:
        if matches(right, rc, out, err): fixed_now.append(cid)
        else: still_open += 1
        if not FIXED and not good and matches(right, rc, out, err): note = ' (FIXED: it gives the right output now: move it to ok)'
    g = got_text(rc, out, err)
    print(('OK   ' if good else 'FAIL ') + '%-6s %-12s %-13s x %-13s%s' % (cid, label, form, place, note)
          + ('' if good else ' - expected: %s | got: %s' % (show(want), g if len(g) <= 300 else g[:297] + '...')), flush=True)
    ok += good; bad += not good
if TABLE:
    print('\n| case | form | place | label | output of today | right output |\n|---|---|---|---|---|---|')
    for (cid, d, form, place, text, today, label, right) in CASES:
        print('| %s | `%s` | %s | %s | %s | %s |' % (cid, form, place, label, show(today).replace('|', '\\|'), show(right).replace('|', '\\|')))
# the matrix: for every form (rows) and place (columns) the cases, o = ok, d = a defect still open, F = a defect that gives its right output
forms = []; places = []
for c in CASES:
    if c[2] not in forms: forms.append(c[2])
    if c[3] not in places: places.append(c[3])
cell = {}
for (cid, d, form, place, text, today, label, right) in CASES:
    mark = 'o' if label == OK else ('F' if cid in fixed_now else 'd')
    cell.setdefault((form, place), []).append(mark)
w = max(len(f) for f in forms)
print('\nform x place (o ok, d known defect open, F known defect that gives its right output):')
print('  %-*s %s' % (w, '', ' '.join('%-3d' % (k + 1) for k in range(len(places)))))
for f in forms: print('  %-*s %s' % (w, f, ' '.join('%-3s' % ''.join(cell.get((f, p), ['.'])) for p in places)))
print('  places: ' + ', '.join('%d %s' % (k + 1, p) for k, p in enumerate(places)))
nk = sum(1 for c in CASES if c[6] == KD)
print('\n%d cases: %d ok, %d known defects (%d still open%s)' % (len(CASES), len(CASES) - nk, nk, still_open, (', fixed: ' + ' '.join(fixed_now)) if fixed_now else ''))
shutil.rmtree(WORK, ignore_errors=True)
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
