#!/usr/bin/env python3
# Usage: python3 tests/t_pickset.py <stringmosaic> [seed] [cases]
# The SQL-like picks:   [deck] {A, B, B}   [hand] pick 3 from deck [with replacement]   with the lines  where / sep [at],  and the pool made with cross(...) and  'COND per ATTRIBUTE'.
# The random cases are compared with a Python model that walks ALL the sequences of the pool (copies of an object = the same object written more than once), applies the conditions and writes the
# candidates with the separators; the hand-written cases are the examples of the guide (the urn, the cards, the pairs).
import os, sys, subprocess, tempfile, random, itertools
TOOL = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 1; N = int(sys.argv[3]) if len(sys.argv) > 3 else 150
WORK = tempfile.mkdtemp(prefix='pickset_'); rnd = random.Random(SEED)
ok = bad = 0
def check(name, cond, note=''):
    global ok, bad
    print(('OK   ' if cond else 'FAIL ') + name + (' - ' + str(note)[:900] if (note and not cond) else ''), flush=True); ok += bool(cond); bad += not cond
def unescape(line):
    out = bytearray(); i = 0
    while i < len(line):
        c = line[i]
        if c == '\\':
            n = line[i + 1]
            if n == 'x': out.append(int(line[i + 2:i + 4], 16)); i += 4; continue
            out += {'\\': b'\\', 'n': b'\n', 'r': b'\r', 't': b'\t'}[n]; i += 2; continue
        out += c.encode(); i += 1
    return bytes(out).decode('utf-8', 'surrogateescape')
def run(text, *extra, n=10000000):
    p = os.path.join(WORK, 's.txt'); open(p, 'w', encoding='utf-8').write(text)
    return subprocess.run([TOOL, '--sets', p, '--list', str(n), '--quiet'] + list(extra), capture_output=True, text=True, errors='replace', cwd=WORK, timeout=600)
def got(r): return sorted(unescape(l) for l in r.stdout.split('\n') if l)
def hand(name, text, want):
    r = run(text); g = got(r); check(name, r.returncode == 0 and g == sorted(want), (r.returncode, g[:8], sorted(want)[:8], r.stderr[-300:]))
def err(name, text, frag):
    r = run(text); check(name, r.returncode == 2 and frag in r.stderr, (r.returncode, r.stderr[-300:]))

# ---------------------------------------------------------------------------------------------- the model
def sequences(pool, m, repl):
    """pool: [(name, copies)]. All the ordered sequences of m objects (an object comes out at most `copies` times, unless repl)"""
    names = [n for n, _ in pool]; cap = {n: c for n, c in pool}
    for seq in itertools.product(names, repeat=m):
        if repl or all(seq.count(n) <= cap[n] for n in set(seq)): yield seq
def render(seq, simple, segsep, cuts):
    out = []
    for s in simple:
        t = ''
        for i, x in enumerate(seq):
            t += x
            if i + 1 < len(seq): t += segsep if (segsep is not None and (i + 1) in cuts) else s
        out.append(t)
    return out

# ---------------------------------------------------------------------------------------------- the examples
hand('the urn: 4 blue and 5 red, 5 draws with a hyphen: the 31 sequences', '[urn] {B, B, B, B, R, R, R, R, R}\n[draws] pick 5 from urn\n  sep {-}\n',
     ['-'.join(s) for s in itertools.product('BR', repeat=5) if s.count('B') <= 4])
hand('a list on the header line, one name per line below', '[s] {a, b, c}\n', ['a', 'b', 'c'])
hand('a header list that goes on in the next lines, with comments', '[s] {\n  a, b,   # the first two\n  c\n}\n', ['a', 'b', 'c'])
hand('a pool is not a candidate by itself', '[deck] {x, y}\n[h] pick 1 from deck\n', ['x', 'y'])
hand('the same object twice = two copies', '[deck] {x, x, y}\n[h] pick 2 from deck\n  sep {+}\n', ['x+x', 'x+y', 'y+x'])
hand('with replacement', '[deck] {x, y}\n[h] pick 2 from deck with replacement\n  sep {+}\n', ['x+x', 'x+y', 'y+x', 'y+y'])
hand('size as a range', '[deck] {x, y}\n[h] pick range(1, 2) from deck\n', ['x', 'y', 'xy', 'yx'])
hand('size as a list', '[deck] {x, y, z}\n[h] pick {1, 3} from deck\n  where ascending(idx)\n', ['x', 'y', 'z', 'xyz'])
hand('where: at least one of a set', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where count(in {a}) >= 1\n', ['ab', 'ac', 'ba', 'ca'])
hand('where: like on the names', '[deck] {A1, A2, B1}\n[h] pick 2 from deck\n  where count(like "A%") = 2\n  where ascending(idx)\n', ['A1A2'])
hand('two where lines are an and', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where count(in {a}) >= 1\n  where count(in {b}) >= 1\n', ['ab', 'ba'])
hand('where goes on in the next line when a bracket is open', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where count(in {a}) >= 1 and (count(in {b}) >= 1\n       or count(in {c}) >= 1)\n', ['ab', 'ba', 'ac', 'ca'])
hand('sep: a list tries each one', '[deck] {a, b}\n[h] pick 2 from deck\n  sep {"", "-"}\n', ['ab', 'ba', 'a-b', 'b-a'])
hand('sep at a set of points', '[deck] {a, b, c, d}\n[h] pick 4 from deck\n  sep {" "}\n  sep {" / "} at pos in {2}\n  where ascending(idx)\n', ['a b / c d'])
hand('sep at pos % 2 = 0', '[deck] {a, b, c, d}\n[h] pick 4 from deck\n  sep {" "}\n  sep {/} at pos % 2 = 0\n  where ascending(idx)\n', ['a b/c d'])
hand('descending(idx): the opposite order of the pool', '[deck] {a, b, c}\n[h] pick 3 from deck\n  where descending(idx)\n', ['cba'])
hand('ascending(idx, segment): the order inside each segment', '[deck] {a, b, c}\n[h] pick 3 from deck\n  sep {-} at pos in {1}\n  where ascending(idx, segment)\n', ['a-bc', 'b-ac', 'c-ab'])
hand('ascending(idx) without segment keeps the copies together', '[deck] {a, a, b}\n[h] pick 2 from deck\n  where ascending(idx)\n', ['aa', 'ab'])
hand('a pool with a space and a comma in the names', '[deck] {"a b", "c,d"}\n[h] pick 2 from deck\n  sep {+}\n', ['a b+c,d', 'c,d+a b'])
hand('three pairs from a small deck: the 13 conditions and the per value are the same list',
     '[value] {A, K, Q}\n[suit] {h, d}\n[h] pick 4 from cross(value, suit)\n  sep {" "}\n  where count(*) in {0, 2, 4} per value\n  where ascending(idx)\n',
     ['Ah Ad Kh Kd', 'Ah Ad Qh Qd', 'Kh Kd Qh Qd'])
hand('per suit with symbols', '[value] {A, K}\n[suit] {♥, ♦}\n[h] pick 2 from cross(value, suit)\n  sep {" "}\n  where count(*) in {0, 2} per suit\n  where ascending(idx)\n', ['A♥ K♥', 'A♦ K♦'])
hand('the functions of the attributes work on a cross pool', '[value] {A, K, Q}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where groups(value, 2) = 1\n  where ascending(idx)\n', ['AhAd', 'KhKd', 'QhQd'])
err('pairs() is gone: a name like any other (groups(A, 2) counts the pairs)', '[value] {A, K, Q}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where pairs(value) >= 1\n', "unknown name 'pairs'")
hand('pairs is no word of the language any more: a column can have that name', '[pairs] {A, K}\n[suit] {h}\n[h] pick 2 from cross(pairs, suit)\n  where count(pairs = "A") = 1\n', ['AhKh', 'KhAh'])
hand('a fixed text in the cross is part of the name', '[value] {A, K}\n[suit] {h, d}\n[h] pick 1 from cross(value, {-}, suit)\n', ['A-h', 'A-d', 'K-h', 'K-d'])
hand('ascending by an attribute', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where count(distinct value) = 2\n  where ascending(suit)\n', ['AhKh', 'KhAh', 'AdKd', 'KdAd', 'AhKd', 'KhAd'])
hand('RL20: a column whose name has a space, cited in brackets', '[v a] {a, b}\n[s] {x}\n[h] pick 2 from cross([v a], s)\n  where count([v a] = "a") >= 1 and count(s = "x") = 2\n  where ascending([v a])\n', ['axbx'])
hand('RL20: a column whose name has a comma', '[v,a] {a, b}\n[s] {x}\n[h] pick 2 from cross([v,a], s)\n  where count([v,a] = "b") = 1\n', ['axbx', 'bxax'])
hand('a pick from a cross written in the pick', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where count(suit = "h") = 2\n  where ascending(idx)\n', ['AhKh'])
hand('a pick with a separator', '[p] {a, b}\n[s] pick 2 from p\n  sep {-}\n', ['a-b', 'b-a'])
hand('a pick switched off is not made: its pool stays a piece, as the copy of the same set', '[deck] deck_src\n[deck_src] {x, y}\n[c] deck_src\n[h]! pick 1 from deck\n\n[candidate] cross(deck, c)', ['xx', 'xy', 'yx', 'yy'])

hand('element lines: a repeated line is a copy too', '[deck] {x, x, y}\n[h] pick 2 from deck\n  sep {+}\n', ['x+x', 'x+y', 'y+x'])
hand('copies written in the pool', '[p] {a, a, a, a, b, b}\n[h] pick 5 from p\n  where count(in {a}) = 4\n  where ascending(idx)\n', ['aaaab'])
hand('the capacity of the pool counts the copies', '[deck] {a, a, b}\n[h] pick 3 from deck\n  where ascending(idx)\n', ['aab'])
hand('a bound on the copies is respected by the counts', '[urn] {B, B, R}\n[h] pick 2 from urn\n  where count(in {B}) >= 2\n', ['BB'])
hand('per with sum: the sum of a case for each suit', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where sum(case value when "A" then 5 when "K" then 3 else 0 end) <= 5 per suit\n  where ascending(idx)\n',
     ['AdKh', 'AhAd', 'AhKd', 'KhKd'])
hand('a line goes on while a bracket is open', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where (count(in {a}) >= 1 and\n     count(in {b}) >= 1)\n', ['ab', 'ba'])
err('a line that ends with a backslash does not go on (G3)', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where count(in {a}) >= 1 and \\\n     count(in {b}) >= 1\n', 'line 3, column 32: syntax error')
hand('per a value with a space or a hyphen (written in quotes in the condition)', '[kind] {"a b", "c-d"}\n[size] {s, l}\n[h] pick 2 from cross(kind, size)\n  sep {+}\n  where count(*) in {0, 2} per kind\n  where ascending(idx)\n', ['a bs+a bl', 'c-ds+c-dl'])
# the messages name the set as written, not the internal identifier of its pool (pool1, pool2...): a long name, a name with characters that are not letters
err('message: a long set name is shown as written', '[deck_with_a_very_long_name_of_cards] {x, y}\n[h] pick 1 from deck_with_a_very_long_name_of_cards\n  where count(q) >= 1\n', "pool 'deck_with_a_very_long_name_of_cards'")
err('message: a set name with a hyphen is shown as written', '[deck-1] {x, y}\n[h] pick 1 from [deck-1]\n  where count(q) >= 1\n', "pool 'deck-1'")
err('message: a set name with accents is shown as written', '[mazzo_è_lungo_€_con_accento_forte] {x, y}\n[h] pick 1 from mazzo_è_lungo_€_con_accento_forte\n  where count(q) >= 1\n', "pool 'mazzo_è_lungo_€_con_accento_forte'")

err('an error in a line that goes on is at the first line', '[deck] {a, b}\n[h] pick 1 from deck\n  where (count(in zzz) >= 1\n   )\n', 'line 3')
hand('two sep lines are two alternatives', '[deck] {a, b}\n[h] pick 2 from deck\n  sep {-}\n  sep {+}\n', ['a-b', 'a+b', 'b-a', 'b+a'])
hand('L22: sep NAME: the elements of a declared set', '[s] {"-", "_"}\n[l] {a, b}\n[w] pick 2 from l\n  sep s\n', ['a-b', 'a_b', 'b-a', 'b_a'])
hand('L22: sep {NAME} is the text, also when a set has that name', '[s] {"-", "_"}\n[l] {a, b}\n[w] pick 2 from l\n  sep {s}\n\n[candidate] cross(s, w)\n', ['-asb', '-bsa', '_asb', '_bsa'])
hand('L22: sep NAME, the set declared after the pick', '[l] {a, b}\n\n[s] {"-", "_"}\n\n\n[w] pick 2 from l\n  sep s', ['a-b', 'a_b', 'b-a', 'b_a'])
hand('L22: sep NAME after its functions', '[s] {x} uppercase\n[l] {a, b}\n[w] pick 2 from l\n  sep s\n', ['axb', 'aXb', 'bxa', 'bXa'])
hand('L22: sep (s union {...})', '[s] {"-"}\n[l] {a, b}\n[w] pick 2 from l\n  sep (s union {"."})\n', ['a-b', 'a.b', 'b-a', 'b.a'])
hand('L22: sep NAME at COND, the segment separator', '[s] {"/"}\n[l] {a, b, c}\n[w] pick 3 from l\n  sep {""}\n  sep s at pos in {1}\n  where ascending(idx)\n', ['a/bc'])
err('L32: a word that is not a set is an error (a text is written in quotes)', '[l] {a, b}\n[w] pick 2 from l\n  sep x\n', "'x' is not the name of a set")
open(os.path.join(WORK, 'seps.txt'), 'w').write('-\n_\n')
hand('L30: a set read from a file gives the separators (it is read into memory)', '[s] file(seps.txt)\n[l] {a, b}\n[w] pick 2 from l\n  sep s\n', ['a-b', 'a_b', 'b-a', 'b_a'])
err('L22: a text cannot give the separators', '[s] text(seps.txt, max = 1)\n[l] {a, b}\n[w] pick 2 from l\n  sep s\n', "line 4: sep s under 'w': 's' reads from a text (streamed)\n")
err('L22: a pick cannot give the separators', '[l] {a, b}\n[p] pick 1 from l\n[w] pick 2 from l\n  sep p\n', 'takes its elements from a pick')
# H1 (step 1): a set used as a list of values (the pool, sep NAME, change / insert) has one check and one message, and the sources allowed in one place are allowed in all
open(os.path.join(WORK, 'xy.txt'), 'w').write('x\ny\n')
for use, txt in (('the pool', '[h] pick 1 from f\n'), ('sep NAME', '[l] {a, b}\n[h] pick 2 from l\n  sep f\n'), ('change', '[h] {ab} change(0, 1, f)\n')):
    err('H1: a text as %s: the one message' % use, '[f] text(xy.txt, max = 1)\n' + txt, "'f' reads from a text (streamed)\n")
    r = run('[f] file(xy.txt)\n' + txt); want = got(run('[f] {x, y}\n' + txt))
    check('L30: a set read from a file as %s: read into memory, as the same list written in braces' % use, r.returncode == 0 and got(r) == want and want, (r.returncode, got(r)[:6], want[:6], r.stderr[-300:]))
hand('H1: a declared component with functions in a cross pool: its values after them', '[v] {A, K} lowercase only\n[s] {h}\n[h] pick 2 from cross(v, s)\n', ['ahkh', 'khah'])
hand('H1: a cross gives its strings as separators', '[x] {-}\n[y] {1, 2}\n[t] cross(x, y)\n[l] {a, b}\n[h] pick 2 from l\n  sep t\n', ['a-1b', 'a-2b', 'b-1a', 'b-2a'])
err('H1: a pool off is the error of every ingredient off', '[l]! {a, b}\n[h] pick 2 from l\n', "'l' is switched off (!) but 'h' uses it as an ingredient")
hand('a backslash in the name of an object', '[deck] {"a\\\\b", c}\n[h] pick 2 from deck\n  sep {+}\n', ['a\\b+c', 'c+a\\b'])
err('an error of the pool is at the line of the pool', '# c\n\n[deck] {' + ', '.join('e%d' % i for i in range(70000)) + '}\n[h] pick 1 from deck\n', 'line 3')
# the problems found by the review: names, escapes, copies, comments, line numbers
hand('a pool whose name has a hyphen', '[my-deck] {a, b}\n[h] pick 2 from [my-deck]\n  sep {+}\n', ['a+b', 'b+a'])
err('the name of a pool begins with a letter (B4e-2)', '[#d] {a, b}\n[h] pick 2 from [#d]\n  sep {+}\n', 'line 1, column 1: syntax error')
hand('a separator in quotes has its escapes decoded', '[deck] {a, b}\n[h] pick 2 from deck\n  sep {"a\\,b"}\n  where ascending(idx)\n', ['aa,bb'])
hand('two pick-sets side by side', '[p] {x, y}\n[s] pick 1 from p\n[deck] {a, b}\n[h] pick 1 from deck\n\n[candidate] cross(s?, h?)', ['a', 'b', 'x', 'xa', 'xb', 'y', 'ya', 'yb'])
hand('many copies of many objects (not repeated in the list of the pool)', '[urn] {' + ', '.join('o%d' % i for i in range(520) for _ in range(127)) + '}\n[h] pick 1 from urn\n  where count(in {o1}) = 1\n', ['o1'])
hand('an object written twice is two copies', '[u] {B, B, R}\n[h] pick 2 from u\n  sep {-}\n', ['B-B', 'B-R', 'R-B'])
hand('as() copies the copies too', '[urn]! urn_src\n[urn_src] {B, B, R}\n[urn2] urn_src\n[h] pick 2 from urn2\n  sep {-}\n', ['B-B', 'B-R', 'R-B'])
hand('descending(idx) on a pool named in brackets', '[my deck] {a, b}\n[h] pick 2 from [my deck]\n  where descending(idx)\n', ['ba'])
hand('a comment with a bracket on a header line', '[deck] {a, b, c}\n[h] pick 2 from deck   # two objects (no repeats\n  sep {-}\n  where count(in {a}) = 1\n', ['a-b', 'a-c', 'b-a', 'c-a'])
hand('an escaped brace in a header list', '[deck] {a\\{b, c}\n[h] pick 1 from deck\n  where count(in {a\\{b}) = 1\n', ['a{b'])
hand('a separator that is a backslash does not make the line go on', '[deck] {a, b}\n[h] pick 2 from deck\n  sep {"\\\\"}\n  where ascending(idx)\n', ['a\\b'])
err('an error in a header on several lines is at its first line', '# c\n[s] bogusword {\n  a,\n  b\n}\n', 'line 2')
hand('a pool over several lines: a line inside the braces is an element, also one that starts with a clause word', '[deck] {\n  where,\n  sep, x\n}\n[h] pick 2 from deck\n  where ascending(idx)\n', ['wheresep', 'wherex', 'sepx'])
err('an unknown pool', '[h] pick 2 from nothing\n', "pick ... from nothing in 'h': 'nothing' is not the name of a set")
hand('a pool with functions: the spellings of the objects', '[deck] {a, b} uppercase\n[h] pick 1 from deck\n', ['a', 'A', 'b', 'B'])
r = run('[p] {sasasas} leet(0, 1000)\n[x] pick 1 from p\n', '--count'); check('a pool whose functions give many spellings of one object (128)', r.returncode == 0 and 'candidates: 128' in r.stdout, (r.returncode, r.stdout[-100:], r.stderr[-200:]))
hand('sep with a range of one-character values', '[p] {a, b}\n[x] pick 2 from p\n  sep {range(0, 9)}\n  where ascending(idx)\n', ['a%db' % d for d in range(10)])
err('a pool that is a pick', '[deck] {a, b}\n[p] pick 1 from deck\n[h] pick 1 from p\n', 'takes its elements from a pick')
err('more objects than the pool has', '[deck] {a, b}\n[h] pick 3 from deck\n', 'asks for more')
err('a line that is not a clause', '[deck] {a, b}\n[h] pick 1 from deck\n  banana\n', 'line 3, column 3: syntax error')
hand('H2: two lines on the order are two conditions: ascending and descending hold only for equal objects', '[deck] {a, a, b}\n[h] pick 2 from deck\n  where ascending(idx)\n  where descending(idx)\n', ['aa'])
# S15: the 'sep ... at' lines follow one rule under a pick and under a cross: alternative layouts, a list of separators, a line that cuts nowhere is no layout
for src in ('pick 4 from a with replacement', 'cross(a, a, a, a)'):
    hand('S15: two sep at lines, two layouts: ' + src, '[a] {x}\n[w] %s\n  sep {-}\n  sep {"/", "+"} at pos = 1\n  sep {"/", "+"} at pos = 3\n' % src, ['x/x-x-x', 'x+x-x-x', 'x-x-x/x', 'x-x-x+x'])
    hand('S15: a line that cuts nowhere is no layout: ' + src, '[a] {x}\n[w] %s\n  sep {-}\n  sep {/} at pos = 1\n  sep {/} at pos = 9\n' % src, ['x/x-x-x'])
    hand('S15: no line cuts: the simple separator: ' + src, '[a] {x}\n[w] %s\n  sep {-}\n  sep {/} at pos = 8\n  sep {/} at pos = 9\n' % src, ['x-x-x-x'])
err('sep at with different texts', '[deck] {a, b, c}\n[h] pick 3 from deck\n  sep {-} at pos in {1}\n  sep {+} at pos in {2}\n', "the 'sep ... at' lines have different texts (line 3 has another one)")
err('per a name that is not an attribute', '[deck] {a, b}\n[h] pick 1 from deck\n  where count(*) = 1 per foo\n', 'not an attribute')
hand('the where lines of a cross pool leave out objects', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from (cross(value, suit) where not in {Kd})\n  where ascending(idx)\n', ['AhAd', 'AhKh', 'AdKh'])
hand('the where of a cross pool looks at the whole name: {K} is no object, like "K%" are the kings', '[value] {A, K, Q}\n[suit] {h, d}\n[h] pick 2 from (cross(value, suit) where not in {K} and (not like "K%" and not like "Q%"))\n', ['AhAd', 'AdAh'])
err('where lines that leave no object', '[value] {A}\n[suit] {h}\n[h] pick 1 from (cross(value, suit) where len > 5)\n', 'has no elements')
hand('a union whose cross has no element left: the other objects', '[value] {A}\n[suit] {h}\n[h] pick 1 from ((cross(value, suit) where len > 5) union {J1, J2})\n', ['J1', 'J2'])
r = run('[value] {' + ', '.join('v%d' % i for i in range(200)) + '}\n[suit] {h, d}\n[h] pick 1 from (cross(value, suit) where not like "%d")\n', '--count'); check('a pool where that excludes hundreds of objects', r.returncode == 0 and 'candidates: 200' in r.stdout, (r.returncode, r.stdout[-200:], r.stderr[-200:]))
hand('= as a comparison, a column in a declared set and in a list', '[value] {A, K, Q, J}\n[suit] {h, d}\n[faces] {J, Q, K}\n[h] pick 2 from cross(value, suit)\n  where count(value in faces) = 2 and count(suit in {h}) = 2\n  where ascending(idx)\n', ['KhQh', 'KhJh', 'QhJh'])
hand('a named cross pool with a where in the header (N16: one column, the objects)', '[value] {A, K}\n[suit] {h, d}\n[deck] cross(value, suit) where(not in {Kd})\n[h] pick 2 from deck\n  where ascending(idx)\n', ['AhAd', 'AhKh', 'AdKh'])
hand('G2: a named cross pool has its columns', '[value] {A, K}\n[suit] {h, d}\n[deck] cross(value, suit)\n[h] pick 2 from deck\n  where groups(value, 2) = 1\n', ['AhAd', 'AdAh', 'KhKd', 'KdKh'])
hand('G2: ... after its functions too: the values are those of the components', '[value] {A, K}\n[suit] {h, d}\n[deck] cross(value, suit) lowercase only where not like "ad"\n[h] pick 2 from deck\n  where count(value = "A") = 1 and ascending(idx)\n', ['ahkh', 'ahkd'])
hand('H1: a named cross pool with sep lines: its strings are the objects', '[value] {A, K}\n[suit] {h}\n[deck] cross(value, suit)\n  sep {-}\n[h] pick 2 from deck\n', ['A-hK-h', 'K-hA-h'])
hand('G2: a named cross in a union pool has them too', '[value] {A, K}\n[suit] {h}\n[deck] cross(value, suit)\n[h] pick 2 from (deck union {J})\n  where count(value = "A") >= 1\n', ['AhKh', 'AhJ', 'KhAh', 'JAh'])
hand('G2: ... and a cross in parentheses in a named union pool', '[v] {a, K}\n[s] {h}\n[p] (cross(v, s)) union {jo}\n[h] pick 1 from p\n  where count(v = "a") = 1\n', ['ah'])
hand('H1: a named cross in a union pool: its strings, without columns', '[value] {A, K}\n[suit] {h}\n[deck] cross(value, suit)\n[h] pick 2 from (deck union {J})\n  where count(in {J}) = 1\n', ['AhJ', 'JAh', 'KhJ', 'JKh'])
hand('a pool made with union keeps the copies', '[urn] {B, R}\n[h] pick 2 from (urn union urn)\n  sep {-}\n', ['B-B', 'B-R', 'R-B', 'R-R'])
hand('distinct(...) removes the copies', '[urn] {B, R}\n[h] pick 2 from distinct(urn union urn)\n  sep {-}\n', ['B-R', 'R-B'])
hand('a pool in parentheses', '[urn] {B, R}\n[h] pick 2 from (urn union {B})\n  sep {-}\n', ['B-B', 'B-R', 'R-B'])
hand('the where of a union pool applies to the parts of a union nested in it', '[a] {x1, y1}\n[b] {x2, y2}\n[c] {x3, y3}\n[u] (a union b) union c\n  where like "x%"\n[k] pick 1 from u\n', ['x1', 'x2', 'x3'])
hand('...and the where of the nested union to its own parts only', '[a] {x1, y1}\n[b] {x2, y2}\n[u] (a union b where len = 2 and not like "y%") union {y3, zz}\n  where len = 2\n[k] pick 1 from u\n', ['x1', 'x2', 'y3', 'zz'])
hand('an item of a list part that names an object of the cross is a copy of it', '[value] {A, K}\n[suit] {h}\n[h] pick 2 from (cross(value, suit) union {Ah})\n', ['AhAh', 'AhKh', 'KhAh'])
hand('...with the columns of the cross', '[value] {A, K}\n[suit] {h}\n[h] pick 2 from (cross(value, suit) union {Ah} union {Ah})\n  where count(value = "A") = 2\n', ['AhAh'])
hand('...unless the where of the cross left that object out: then it is a plain object', '[value] {A, K}\n[suit] {h}\n[h] pick 2 from ((cross(value, suit) where value != "A") union {Ah})\n', ['AhKh', 'KhAh'])
hand('G2: two objects of a cross with the same name: the strings are the objects', '[v] {A, AB}\n[s] {B, BB}\n[h] pick 1 from cross(v, s)\n', ['AB', 'ABB', 'ABBB'])
err('G2: ... without columns, and the message says why', '[v] {A, AB}\n[s] {B, BB}\n[h] pick 1 from cross(v, s)\n  where count(v = "A") = 1\n', "'v' is not a value (the pool has no columns")
hand('case: points from the value, summed', '[value] {A, K, Q, 7}\n[suit] {h, s}\n[hand] pick 2 from cross(value, suit)\n  where sum(case value when "A" then 11 when "K" then 4 when "Q" then 3 else 0 end) >= 15\n  where ascending(idx)\n', ['AhAs', 'AhKh', 'AhKs', 'AsKh', 'AsKs'])
hand('case with texts and count(distinct ...)', '[value] {A, K}\n[suit] {h, d, s}\n[hand] pick 2 from cross(value, suit)\n  where count(distinct case suit when "h" then "red" when "d" then "red" else "black" end) = 1\n  where ascending(idx)\n', ['AhAd', 'AhKh', 'AhKd', 'AdKh', 'AdKd', 'AsKs', 'KhKd'])
hand('count(distinct idx): how many different objects', '[deck] {a, b, c}\n[h] pick 2 from deck with replacement\n  where count(distinct idx) = 1\n', ['aa', 'bb', 'cc'])
err('count(distinct pos): the value cannot depend on the position (its domain was computed once per object, with pos = 0)', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where count(distinct pos) = 2\n', 'cannot depend on the position')
err('count(distinct pos % 2) is refused too', '[deck] {a, b, c}\n[h] pick 3 from deck\n  where count(distinct pos % 2) = 1\n', 'cannot depend on the position')
err('count(distinct ... pieces ...) is refused', '[deck] {a, b, c}\n[h] pick 2 from deck\n  where count(distinct pieces) = 1\n', 'cannot depend on the position')
hand('count(distinct value) per suit', '[value] {A, K}\n[suit] {h, d}\n[hand] pick 2 from cross(value, suit)\n  where count(distinct value) = 1 per suit\n  where ascending(idx)\n', ['AhAd', 'AhKd', 'AdKh', 'KhKd'])
hand('a where line without count/sum talks about the whole string', '[deck] {a, bb, ccc}\n[h] pick 2 from deck\n  where len <= 4\n', ['abb', 'accc', 'bba', 'ccca'])
err('distinct(...) is not a function of the pick', '[value] {A}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where distinct(value) = 1\n', 'distinct')
err('per with a function that cannot be repeated', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where groups(value, 2) = 1 per suit\n', 'only count')
err('per without count', '[value] {A, K}\n[suit] {h, d}\n[h] pick 2 from cross(value, suit)\n  where len > 1 per suit\n', 'needs count')
err('an error in a where is at its line', '[deck] {a, b}\n\n[h] pick 1 from deck\n  where count(in zzz) >= 1\n', 'line 4')
err('pick without the size', '[deck] {a, b}\n[h] pick from deck\n', 'line 2, column 10: syntax error')
err('with without replacement', '[deck] {a, b}\n[h] pick 1 from deck with something\n', 'line 2, column 27: syntax error')
err('a list and a pick in the same header', '[deck] {a, b}\n[h] {c} pick 1 from deck\n', 'syntax error')
err('the pool names itself', '[h] pick 1 from h\n', "line 1: 'h' contains itself")
hand('H1: a named permute pool: its strings are the objects', '[a] {x, y}\n[b] {z, w}\n[deck] permute(a, b)\n[h] pick 1 from deck\n', ['xz', 'xw', 'yz', 'yw', 'zx', 'zy', 'wx', 'wy'])

# the cards of the guide: 10 cards, the queen of diamonds, at least 3 kings, a jack, 2 spades; groups of 3, 4 and 3 in the order of the deck
CARDS = '''[deck] {A♥, A♦, A♣, A♠, K♥, K♦, K♣, K♠, Q♥, Q♦, Q♣, Q♠, J♥, J♦, J♣, J♠, 10♥, 10♦, 10♣, 10♠, 9♥, 9♦, 9♣, 9♠, 8♥, 8♦, 8♣, 8♠, 7♥, 7♦, 7♣, 7♠,
         6♥, 6♦, 6♣, 6♠, 5♥, 5♦, 5♣, 5♠, 4♥, 4♦, 4♣, 4♠, 3♥, 3♦, 3♣, 3♠, 2♥, 2♦, 2♣, 2♠}
[hand] pick 10 from deck
  sep {" "}
  sep {" / "} at pos in {3, 7}
  where count(in {Q♦}) = 1
  where count(like "K%") >= 3
  where count(like "J%") >= 1
  where count(like "%♠") >= 2
  where ascending(idx, segment)
'''
r = run(CARDS, n=1500); rows = [unescape(l) for l in r.stdout.split('\n') if l]
order = [v + s for v in 'A K Q J 10 9 8 7 6 5 4 3 2'.split() for s in '♥♦♣♠']; pos = {c: i for i, c in enumerate(order)}
def valid(row):
    seg = row.split(' / ')
    if [len(x.split()) for x in seg] != [3, 4, 3]: return False
    cards = [c for x in seg for c in x.split()]
    if len(set(cards)) != 10 or any(c not in pos for c in cards): return False
    for x in seg:
        k = [pos[c] for c in x.split()]
        if k != sorted(k): return False
    return cards.count('Q♦') == 1 and sum(c[0] == 'K' for c in cards) >= 3 and sum(c[0] == 'J' for c in cards) >= 1 and sum(c[-1] == '♠' for c in cards) >= 2
check('the 52 cards: 1500 rows, every one satisfies the conditions and the layout 3-4-3', r.returncode == 0 and len(rows) == 1500 and all(valid(x) for x in rows), (r.returncode, len(rows), [x for x in rows if not valid(x)][:3], r.stderr[-200:]))
PAIRS = '[value] {A, K, Q, J, 10, 9, 8, 7, 6, 5, 4, 3, 2}\n[suit] {♥, ♦, ♣, ♠}\n[hand] pick 6 from cross(value, suit)\n  sep {" "}\n  sep {" / "} at pos % 2 = 0\n  where count(*) in {0, 2, 4} per value\n  where ascending(idx)\n'
r = run(PAIRS); rows = [unescape(l) for l in r.stdout.split('\n') if l]
check('3 pairs out of 52 cards with the 13 conditions of per value: 13*12*6 + C(13,3)*6^3 = 62712 rows', r.returncode == 0 and len(rows) == 62712 == len(set(rows)), (r.returncode, len(rows), r.stderr[-200:]))
r2 = run(PAIRS.replace('  where count(*) in {0, 2, 4} per value\n', '  where groups(value, 2) = 3\n'))
rows2 = [unescape(l) for l in r2.stdout.split('\n') if l]
check('the same with groups(value, 2) = 3: the same list', r2.returncode == 0 and sorted(rows2) == sorted(rows), (r2.returncode, len(rows2), r2.stderr[-200:]))

# cross pools: values x suits, 'count(*) in S per ATTRIBUTE'
def xcase():
    vals = rnd.sample(['A', 'K', 'Q', 'J', '10'], rnd.randint(2, 3)); suits = rnd.sample(['h', 'd', 'c'], rnd.randint(2, 3)); m = rnd.randint(2, 4)
    deck = [v + s for v in vals for s in suits]; per_val = rnd.random() < 0.6; attr = 'value' if per_val else 'suit'
    allowed = sorted(rnd.sample(range(0, 5), rnd.randint(1, 3))); order = rnd.random() < 0.5
    text = '[value] {%s}\n[suit] {%s}\n[hand] pick %d from cross(value, suit)\n  sep {+}\n  where count(*) in {%s} per %s\n%s' % (', '.join(vals), ', '.join(suits), m, ', '.join(str(a) for a in allowed), attr, '  where ascending(idx)\n' if order else '')
    want = set()
    for seq in itertools.permutations(deck, m):
        key = (lambda c: c[:-1]) if per_val else (lambda c: c[-1])
        groups = vals if per_val else suits
        if not all(sum(key(c) == g for c in seq) in allowed for g in groups): continue
        if order and any(deck.index(seq[i]) > deck.index(seq[i + 1]) for i in range(m - 1)): continue
        want.add('+'.join(seq))
    return text, want
nfail = 0
for i in range(max(20, N // 3)):
    text, want = xcase(); r = run(text); g = set(got(r))
    if r.returncode != 0 or g != want:
        if r.returncode == 0 and not want and 'no elements left' in r.stderr: continue
        nfail += 1; check('random cross #%d' % i, False, 'rc=%d\n%s\nmissing: %s\nextra: %s\n%s' % (r.returncode, text, sorted(want - g)[:6], sorted(g - want)[:6], r.stderr[-300:]))
        if nfail >= 5: break
if nfail == 0: check('random: cross pools with count(*) in S per value / per suit equal to the model', True)

# ---------------------------------------------------------------------------------------------- random cases against the model
def rcase():
    nn = rnd.randint(2, 4); names = rnd.sample(['a', 'b', 'c', 'd', 'e', 'ab', 'B1', 'x y'], nn)
    mult = [rnd.choice([1, 1, 1, 2, 3]) for _ in names]; pool = list(zip(names, mult))
    repl = rnd.random() < 0.25; m = rnd.randint(1, 4)
    if not repl and m > sum(mult): m = sum(mult)
    lines = []; conds = []
    for _ in range(rnd.randint(0, 3)):
        sub = rnd.sample(names, rnd.randint(1, max(1, nn // 2) if rnd.random() < 0.6 else nn)); lo = rnd.randint(0, 2); op = rnd.choice(['>=', '<=', '=', 'in'])
        if rnd.random() < 0.3 and any(n[0] in 'aB' for n in names) and False: pass
        txt = 'in {%s}' % ', '.join('"%s"' % x if ' ' in x else x for x in sub)
        if op == 'in': hi = lo + rnd.randint(0, 2); cx = 'count(%s) in {%s}' % (txt, ', '.join(str(v) for v in range(lo, hi + 1))); fn = lambda s, sub=sub, lo=lo, hi=hi: lo <= sum(x in sub for x in s) <= hi
        else:
            cx = 'count(%s) %s %d' % (txt, op, lo)
            fn = {'>=': lambda s, sub=sub, lo=lo: sum(x in sub for x in s) >= lo, '<=': lambda s, sub=sub, lo=lo: sum(x in sub for x in s) <= lo, '=': lambda s, sub=sub, lo=lo: sum(x in sub for x in s) == lo}[op]
        lines.append('  where ' + cx); conds.append(fn)
    simple = rnd.choice([[''], [' '], ['-'], ['', '-']]); seps = []
    for s in simple: seps.append('  sep {"%s"}' % s)
    if len(simple) > 1: seps = ['  sep {%s}' % ', '.join('"%s"' % s for s in simple)]
    segsep = None; cuts = set()
    if m >= 2 and rnd.random() < 0.5:
        segsep = rnd.choice([' / ', '|']); kind = rnd.random()
        if kind < 0.5: cuts = set(rnd.sample(range(1, m), rnd.randint(1, m - 1))); seps.append('  sep {"%s"} at pos in {%s}' % (segsep, ', '.join(str(c) for c in sorted(cuts))))
        else: mod = rnd.randint(2, 3); cuts = {i for i in range(1, m) if i % mod == 0}; seps.append('  sep {"%s"} at pos %% %d = 0' % (segsep, mod))
        if not cuts: segsep = None; seps = seps[:-1]
    order = None
    if rnd.random() < 0.4:
        desc = rnd.random() < 0.3; ins = bool(cuts) and rnd.random() < 0.5; order = (desc, ins)
        lines.append('  where %s(idx%s)' % ('descending' if desc else 'ascending', ', segment' if ins else ''))
    idx = {n: i for i, n in enumerate(names)}
    def okseq(s):
        if not all(c(s) for c in conds): return False
        if order:
            desc, ins = order; groups = [list(s)]
            if ins:
                groups = []; cur = []
                for i, x in enumerate(s):
                    cur.append(x)
                    if (i + 1) in cuts: groups.append(cur); cur = []
                groups.append(cur)
            for g in groups:
                keys = [idx[x] for x in g]
                if (any(keys[i] < keys[i + 1] for i in range(len(keys) - 1)) if desc else any(keys[i] > keys[i + 1] for i in range(len(keys) - 1))): return False
        return True
    text = '[deck] {%s}\n[h] pick %d from deck%s\n%s\n' % (', '.join(('"%s"' % n if ' ' in n else n) for n, c in pool for _ in range(c)), m, ' with replacement' if repl else '', '\n'.join(seps + lines))
    want = set()
    for s in sequences(pool, m, repl):
        if okseq(s): want.update(render(s, simple, segsep, cuts))
    return text, want
nfail = 0
for i in range(N):
    text, want = rcase()
    r = run(text); g = set(got(r))
    if r.returncode != 0 or g != want:
        if r.returncode == 0 and not want and 'no elements left' in r.stderr: continue
        nfail += 1; check('random #%d' % i, False, 'rc=%d\n%s\nmissing: %s\nextra: %s\n%s' % (r.returncode, text, sorted(want - g)[:6], sorted(g - want)[:6], r.stderr[-300:]))
        if nfail >= 5: break
if nfail == 0: check('random: %d picks (copies, replacement, sep, sep at, ascending / descending, where) equal to the model' % N, True)

# ---- N3: the texts of case compared; N6: a where line that mixes the whole string and the items of the pick
hand('case: texts compared with =', '[value] {A, K}\n[suit] {h, d, s}\n[hand] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" when "d" then "red" else "black" end = "red") = 2\n  where ascending(idx)\n', ['AhAd', 'AhKh', 'AhKd', 'AdKh', 'AdKd', 'KhKd'])
hand('case: texts with in {...}', '[value] {A, K}\n[suit] {h, d, s}\n[hand] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" when "d" then "pink" else "black" end in {red, pink}) = 0\n  where ascending(idx)\n', ['AsKs'])
hand('case: a text that it never gives', '[value] {A, K}\n[suit] {h, s}\n[hand] pick 1 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end = "blue") = 0 and count(case suit when "h" then "red" else "black" end = "Red") = 0\n', ['Ah', 'As', 'Kh', 'Ks'])
err('case: a word without quotes is a name, after then', '[value] {A, K}\n[suit] {h, s}\n[hand] pick 1 from cross(value, suit)\n  where count(case suit when "h" then red else "black" end = "red") = 1\n', "'red' is not a column, a set or an object of the pool")
err('...and after the comparison', '[value] {A, K}\n[suit] {h, s}\n[hand] pick 1 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end = red) = 1\n', 'a text in quotes or a number is expected after a case that gives texts')
# the texts of a case are compared as texts, whatever the other cases give
hand('case: a text of another case', '[value] {A, K}\n[suit] {h, s}\n[x] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end = "red") >= 1\n[y] pick 2 from cross(value, suit)\n  where count(case value when "A" then "ace" else "other" end = "black") = 0\n', ['AhAs', 'AhKh', 'AhKs', 'AsAh', 'AsKh', 'AsKs', 'KhAh', 'KhAs', 'KhKs', 'KsAh', 'KsAs', 'KsKh'])
hand('case: a list with a text that it never gives', '[value] {A, K}\n[suit] {h, s}\n[x] pick 1 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end in {red, pink}) >= 1\n', ['Ah', 'Kh'])
err('case: texts cannot be summed', '[value] {A, K}\n[suit] {h, s}\n[y] pick 2 from cross(value, suit)\n  where sum(case suit when "h" then "red" else "black" end) > 0\n', 'gives texts, not numbers')
err('case: texts cannot enter a calculation', '[value] {A, K}\n[suit] {h, s}\n[y] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end + 1 > 0) = 0\n', 'cannot enter a calculation')
hand('case: texts and numbers together; a text that writes a number is that number', '[value] {A, K}\n[suit] {h, d, s}\n[y] pick 1 from cross(value, suit)\n  where count(case suit when "h" then "red" when "d" then "3" else 3 end = 3) = 1\n', ['Ad', 'As', 'Kd', 'Ks'])
err('case: a case that gives texts is not compared with a column', '[value] {A, K}\n[suit] {h, s}\n[y] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end = suit) = 0\n', 'a text in quotes or a number is expected')
err('case: texts have no order', '[value] {A, K}\n[suit] {h, s}\n[y] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end > "b") = 0\n', 'the texts of a case can only be compared with = or !=')
err('case: after in, a list', '[value] {A, K}\n[suit] {h, s}\n[c] {red}\n[y] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end in c) = 0\n', 'a list in braces is expected after a case that gives texts')
hand('case: the same text in two cases of one pick', '[value] {A, K}\n[suit] {h, s}\n[y] pick 2 from cross(value, suit)\n  where count(case suit when "h" then "red" else "black" end = "red") = 1 and count(case value when "A" then "red" else "black" end = "red") = 2\n  where ascending(idx)\n', ['AhAs'])
hand('a line with the whole string and the functions of the pick', '[value] {A, K}\n[suit] {h, d, s}\n[hand] pick 2 from cross(value, suit)\n  where like "A%" and count(value in {K}) = 1\n  where ascending(idx)\n', ['AhKh', 'AhKd', 'AhKs', 'AdKh', 'AdKd', 'AdKs', 'AsKh', 'AsKd', 'AsKs'])
hand('SL18: the whole string and the pick inside an or', '[value] {A, K}\n[suit] {h, s}\n[hand] pick 2 from cross(value, suit)\n  where (like "A%" or count(value in {K}) = 2) and ascending(idx)\n', ['AhAs', 'AhKh', 'AhKs', 'AsKh', 'AsKs', 'KhKs'])
W4 = ['ab', 'c', 'dd', 'e']
for k in (2, 3):                                                  # the length of the string is not that of the objects: the or decides on both
    for l in (3, 4, 5):
        c1 = lambda t: sum(x in ('c', 'e') for x in t) == 1 or len(''.join(t)) > l
        hand('SL18: the objects or the length of the string (%d of 4, len > %d)' % (k, l), '[p] {ab, c, dd, e}\n[h] pick %d from p\n  where count(in {c, e}) = 1 or len > %d\n' % (k, l), [''.join(t) for t in itertools.permutations(W4, k) if c1(t)])
        hand('SL18: ... with not', '[p] {ab, c, dd, e}\n[h] pick %d from p\n  where not (count(in {c, e}) = 1 or len > %d)\n' % (k, l), [''.join(t) for t in itertools.permutations(W4, k) if not c1(t)])
hand('after a function, the string and the pick joined by and: each on its own', '[p] {ab, c, dd}\n[h] pick 2 from p\n  uppercase only\n  where like "C%" and count(in {c}) = 1\n', ['CAB', 'CDD'])
err('too many rules: the line of the first one too many', '[p] {a, b}\n[h] pick 1 from p\n' + '  where count(in {a}) <= 1\n' * 70, 'line 67: too many rules (max 64)')
hand('the whole string and the pick joined by and', '[p] {a, b, c}\n[k] pick 2 from p\n  where like "a%" and count(in {b}) >= 1\n', ['ab'])
hand('a where line on the whole string that cites a declared set (in NAME)', '[p] {a, b}\n[names] {ab}\n[k] pick 2 from p\n  where in names\n', ['ab'])
hand('...a set with functions: its elements after them (the string of the pick is checked before the functions of the pick)', '[p] {a, b}\n[names] {AB} lowercase only\n[k] pick 2 from p\n  where in names\n  uppercase only\n', ['AB'])
err('a where line on the whole string cannot cite the pick itself', '[p] {a, b}\n[k] pick 2 from p\n  where in k\n', "'k' contains itself")
# a set cited by name in a condition on the objects is its elements after its functions (I1), also a union, a copy or a cross (I2); a pick cannot be cited
hand('count(in NAME): a union is its elements (I2)', '[s1] {a}\n[s2] {b}\n[both] s1 union s2\n[p] {a, b, c}\n[k] pick 2 from p\n  where count(in both) = 2\n', ['ab', 'ba'])
hand('count(in NAME): a copy is its elements (I2)', '[deck] {a, b}\n[cp] deck\n[p] {a, b, c}\n[k] pick 2 from p\n  where count(in cp) = 2\n', ['ab', 'ba'])
hand('count(in NAME): a cross is its concatenations: those that the pool has', '[l] {a, b}\n[m] {1, 2}\n[cr] cross(l, m)\n[p] {a1, b2, c}\n[k] pick 2 from p\n  where count(in cr) = 2\n', ['a1b2', 'b2a1'])
hand('count(in NAME): a cross whose concatenations are objects of the pool (I2)', '[l] {a, b}\n[m] {1, 2}\n[cr] cross(l, m)\n[p] {a1, a2, b1, b2, c}\n[k] pick 2 from p\n  where count(in cr) = 0\n', [])
for rule, want in (('count(in {x, zz}) = 1', ['xy', 'xz', 'yx', 'zx']), ('count(not in {zz}) = 2', ['xy', 'xz', 'yx', 'yz', 'zx', 'zy']), ('count(in vowels) = 0', ['xy', 'xz', 'yx', 'yz', 'zx', 'zy']), ('count(a, b, a = "zz") = 0 and count(a, b, a = "x") = 1', ['xy', 'xz'])):
    hand('an element that the pool does not have is never there: ' + rule, '[p] {x, y, z}\n[k] pick 2 from p\n  where %s\n' % rule, want)
err('count(in NAME): a pick cannot be cited', '[p] {a, b, c}\n[one] pick 1 from p\n[q] {a, b, c}\n[k] pick 2 from q\n  where count(in one) = 2\n', "'one' takes its elements from a pick")
hand('value in NAME: a union is its elements (I2)', '[f1] {K}\n[f2] {Q}\n[faces] f1 union f2\n[value] {A, K, Q}\n[suit] {h}\n[k] pick 1 from cross(value, suit)\n  where count(value in faces) = 1\n', ['Kh', 'Qh'])
hand('a set with functions cited by name: its elements after its functions (I1)', '[k] {kh} uppercase only\n[p] {kh, KH, x}\n[h] pick 1 from p\n  where count(in k) = 1\n', ['KH'])
err('a where line on the whole string cannot cite another pick', '[p] {a, b}\n[j] pick 1 from p\n[k] pick 2 from p\n  where in j\n', "'j' takes its elements from a pick, made after the conditions of the picks")
hand('and between three conditions on the whole string', '[p] {a, b, c}\n[k] pick 2 from p\n  where like "a%" and len = 2 and not like "%c"\n', ['ab'])

hand('a cross pool with the where on a column', '[value] {A, K}\n[suit] {h, s}\n[h] pick 2 from (cross(value, suit) where value != "K")\n  where ascending(idx)\n', ['AhAs'])
# the limits of a plan are clear errors (and, with a sanitizer build, leak nothing)
err('too many conditions in one pick', '[p] {a, b, c}\n[k] pick 2 from p\n  where ' + ' and '.join(['count(in {a}) >= 0'] * 70) + '\n', 'too many conditions to check')
err('too many functions in one pick', '[p] {a, b, c}\n[k] pick 2 from p\n  where ' + ' + '.join(['count(in {a})'] * 71) + ' >= 0\n', 'too many functions')
# a set written in parentheses and a union as components of the cross of a pick: the values of a column are the elements of that set after its functions and its where
# (compared with a Python enumeration of the ordered pairs of different objects); the column is named after the declared set inside the parentheses, or after the union
def cross_pairs(cols, cond, sep='-'):                  # the ordered pairs of different objects of the product of the columns (the first one the slowest) that pass cond(the two tuples)
    objs = list(itertools.product(*cols))
    return sorted(sep.join(''.join(objs[i]) for i in q) for q in itertools.permutations(range(len(objs)), 2) if cond([objs[i] for i in q]))
def col_has(k, v): return lambda items: any(o[k] == v for o in items)       # count(NAME == v) >= 1 for the column k
X3 = '[x] {a, b, c}\n[y] {p, q}\n\n[candidate] cross(x, y)'
for name, text, cols, cond in (
    ('a set in parentheses as a component of a cross in a pick (where not in): the column is named x', X3 + '[k] pick 2 from cross((x where not in {a}), y)\n  sep {-}\n  where count(x = "b") >= 1\n', [['b', 'c'], ['p', 'q']], col_has(0, 'b')),
    ('a set in parentheses with a function: x uppercase has the variants of x', X3 + '[k] pick 2 from cross((x uppercase), y)\n  sep {-}\n  where count(x = "A") >= 1\n', [['a', 'b', 'c', 'A', 'B', 'C'], ['p', 'q']], col_has(0, 'A')),
    ('a set in parentheses with a union inside: still named x', X3 + '[k] pick 2 from cross((x union {d}), y)\n  sep {-}\n  where count(x = "d") >= 1\n', [['a', 'b', 'c', 'd'], ['p', 'q']], col_has(0, 'd')),
    ('a set in parentheses in the second column', X3 + '[k] pick 2 from cross(y, (x where not in {a, c}))\n  sep {-}\n  where count(x = "b") >= 1\n', [['p', 'q'], ['b']], col_has(1, 'b')),
    ('a set in parentheses and a where under the cross (the columns keep their place)', X3 + '[k] pick 2 from (cross((x where not in {a}), y) where y != "p")\n  sep {-}\n  where count(x = "b") >= 1\n', [['b', 'c'], ['q']], col_has(0, 'b')),
    ('a declared union as a component: it is named u', X3 + '[u] x union y\n[k] pick 2 from cross(u, y)\n  sep {-}\n  where count(u = "a") >= 1\n', [['a', 'b', 'c', 'p', 'q'], ['p', 'q']], col_has(0, 'a')),
    ('a declared union as a component, with functions', X3 + '[u] x union y uppercase\n[k] pick 2 from cross(u, y)\n  sep {-}\n  where count(u = "P") >= 1\n', [['a', 'b', 'c', 'p', 'q', 'A', 'B', 'C', 'P', 'Q'], ['p', 'q']], col_has(0, 'P')),
):
    r = run(text); want = cross_pairs(cols, cond)
    check(name, r.returncode == 0 and got(r) == want and len(want) > 0, (r.returncode, got(r)[:6], want[:6], r.stderr[-300:]))
r = run('[y] {p, q}\n[k] pick 2 from cross(({p2, q2} uppercase), y)\n  sep {-}\n  where count(y = "p") >= 1\n')
want = cross_pairs([['p2', 'q2', 'P2', 'Q2'], ['p', 'q']], col_has(1, 'p'))
check('a set in parentheses that cites no declared set is a column without a name, usable in the pick', r.returncode == 0 and got(r) == want, (r.returncode, got(r)[:6], want[:6], r.stderr[-300:]))
r = run(X3 + '[k] pick 2 from cross(({p2, q2} uppercase), y)\n  where ascending(foo)\n')
check('... and a condition that tries to name it has the message of a name that is not a key', r.returncode == 2 and "ascending(): 'foo' is not a key" in r.stderr, r.stderr[-300:])
r = run(X3 + '[k] pick 2 from cross((x uppercase), x)\n')
check('G2: two columns with the same name: the strings are the objects', r.returncode == 0 and 'aaab' in got(r), r.stderr[-300:])
err('G2: ... without columns, and the message says why', X3 + '[k] pick 2 from cross((x uppercase), x) where count(x = "a") = 1\n', 'two components of the cross have the same name')
open(os.path.join(WORK, 'urn.txt'), 'w').write('B\nB\nR\n')
r = run('[urn] file(urn.txt)\n[h] pick 2 from urn\n'); want = got(run('[urn] {B, B, R}\n[h] pick 2 from urn\n'))
check('L30: a line written twice in a file read into memory is two copies, as in a list', r.returncode == 0 and got(r) == want and 'BB' in want, (r.returncode, got(r), want, r.stderr[-300:]))
r = run(X3 + '[f] file(xy.txt)\n[k] pick 2 from cross((f), y)\n'); want = got(run(X3 + '[f] {x, y}\n[k] pick 2 from cross((f), y)\n'))
check('L30: a set in parentheses that reads a file is a column, read into memory', r.returncode == 0 and got(r) == want and want, (r.returncode, got(r)[:6], want[:6], r.stderr[-300:]))
r = run(X3 + '[f] text(xy.txt, max = 1)\n[k] pick 2 from cross((f), y)\n')
check('a set in parentheses that reads a text is still an error', r.returncode == 2 and "'f' reads from a text (streamed)\n" in r.stderr, r.stderr[-300:])
r = run(X3 + '[k] pick 2 from cross(cross(x, y), y)\n')
check('G2: a cross inside a cross of a pick is one component', r.returncode == 0 and 'appaqp' in got(r), (r.stderr[-300:], got(r)[:9]))
r = run('[l] {a, b}\n[w] pick 2 from l\n  where ascending(foo)\n')
check('ascending(foo) keeps saying ascending()', r.returncode == 2 and "ascending(): 'foo' is not a key" in r.stderr, r.stderr[-300:])
for name, text, words in (('an object of the pool, in another case', '[l] {A, B, C}\n[w] pick 2 from l\n  where count(a, b, pos(b) = pos(a) + 1 and a = A) >= 1\n', ["count: 'a' is also the name of an object of the pool ('A')\n"]),
                          ('an object, written as the name of the second item', '[l] {ab, cd}\n[w] pick 2 from l\n  where count(AB, y, pos(y) = pos(AB) + 1 and ab = y) >= 1\n', ["'AB' is also the name of an object"]),
                          ('a declared set', '[l] {k, q, j}\n[x] {z}\n[w] pick 2 from l\n  where count(x, y, pos(y) = pos(x) + 1 and x = k) >= 1\n\n[candidate] cross(x, w)\n', ["'x' is also the name of a declared set", "count: 'x' is also the name of a declared set"]),
                          ('a column', '[v] {A, K}\n[s] {h, d}\n[w] pick 2 from cross(v, s)\n  where count(V, b, s(V) = s(b)) >= 1\n', ['must differ'])):
    r = run(text); check('count_pairs: a name of the pair that is %s is an error' % name, r.returncode == 2 and all(wd in r.stderr for wd in words), (r.returncode, r.stderr[-300:]))
hand('count_pairs: the names a, b are fine for a pool whose VALUES are A, K (a.v = "A" is a value, as in the guide)', '[v] {A, K}\n[s] {h}\n[w] pick 2 from cross(v, s)\n  where count(a, b, pos(b) = pos(a) + 1 and v(a) = "A" and v(b) = "K") >= 1\n', ['AhKh'])
hand('count_pairs with names that are nothing else still works', '[l] {A, B, C}\n[w] pick 2 from l\n  where count(x, y, pos(y) = pos(x) + 1 and x = "A") >= 1\n', ['AB', 'AC'])
# ---- U: one rule after a comparison (and after the 'when' of a case with a subject): a text is written in quotes, also a value of a column and an object of the pool; a bare
# word is a name, and one that is no name is the error that shows the quotes; a value that is a number is also written as a number; the lists stay as they are
DK = '[value] {2, 10, J}\n[suit] {h, d}\n[w] pick 2 from cross(value, suit)\n'
hand('U: a value in quotes after =', DK + '  where count(value = "J") = 2\n', ['JhJd', 'JdJh'])
hand('SL6: a value in quotes after >= is compared as text', DK + '  where count(value >= "2") = 2 and count(suit = "h") = 2\n', ['2hJh', 'Jh2h'])
hand('SL6: ... and a number as a number (J is none)', DK + '  where count(value >= 2) = 2 and count(suit = "h") = 2\n', ['2h10h', '10h2h'])
hand('U: a value that is a number, written as a number', DK + '  where count(value = 10) = 2\n', ['10h10d', '10d10h'])
hand('U: ...and in quotes', DK + '  where count(value = "10") = 2\n', ['10h10d', '10d10h'])
hand('U: case COLUMN when "V", when NUMBER, when {LIST}', DK + '  where sum(case value when "J" then 1 when 10 then 2 when {2} then 4 end) = 3 and count(suit = "h") = 2\n', ['10hJh', 'Jh10h'])
hand('U: the lists keep their bare values', DK + '  where count(value in {J, 10}) = 2 and count(suit in {h}) = 2\n', ['10hJh', 'Jh10h'])
hand('U: a value of a pair in quotes', DK + '  where count(a, b, pos(b) = pos(a) + 1 and value(a) = "J" and suit(b) != "h") = 1\n', ['Jh2d', 'Jh10d', 'JhJd', 'Jd2d', 'Jd10d'])
for name, cond, msg in (('after =', 'count(value = J) = 2', "'J' is not a value"),
                        ('after >=', 'count(value >= J) = 2', "'J' is not a value"),
                        ('after !=', 'count(suit != h) = 2', "'h' is not a value"),
                        ('after when', 'sum(case value when J then 1 else 0 end) = 2', "'J' is not a value"),
                        ('of a pair', 'count(a, b, pos(b) = pos(a) + 1 and value(a) = J) = 1', "'J' is not a value"),
                        ('of a pair, written like the name of the pair', 'count(j, k, pos(k) = pos(j) + 1 and value(j) = J) = 1', 'the comparison expects a number or a column on its right'),
                        ('inside pattern', 'pattern((suit = h)+)', "'h' is not a value")):
    err('U: a bare value %s is the error that shows the quotes' % name, DK + '  where ' + cond + '\n', msg)
err('U: a bare word that is a declared set: the message shows the membership too', '[faces] {J}\n' + DK + '  where count(value = faces) = 2\n', "'faces' is not a value")
hand('SL6: a text that is not a value of the column is equal to none', DK + '  where count(value = "Z") = 0 and count(value = "J") = 2\n', ['JhJd', 'JdJh'])
hand('SL6: ... and a number', DK + '  where count(value = 11) = 0 and count(value = 2) = 2\n', ['2h2d', '2d2h'])
# M2b3-b: a negative number with the minus attached is the value written so, as 10 is
NG = '[value] {-1, 1, 10}\n[suit] {h}\n[w] pick 1 from cross(value, suit)\n'
hand('M2b3-b: value = -1 is the value -1', NG + '  where count(value = -1) = 1\n', ['-1h'])
hand('M2b3-b: ...after when too', NG + '  where sum(case value when -1 then 1 else 0 end) = 1\n', ['-1h'])
hand('M2b3-b: ...and as 10 is', NG + '  where count(value = 10) = 1\n', ['10h'])
hand('M2b3-b: a negative number that is not a value', NG + '  where count(value > -2) = 1\n', ['-1h', '1h', '10h'])
hand('M2b3-b: the minus written apart is the minus of 1', NG + '  where count(value = - 1) = 1\n', ['-1h'])
TF = '[value] {true, K}\n[suit] {h}\n[w] pick 1 from cross(value, suit)\n'
hand('U: true after a column is true, not the text', TF + '  where count(value = true) = 0\n', ['trueh', 'Kh'])
hand('U: ... which is written in quotes', TF + '  where count(value = "true") = 1\n', ['trueh'])
hand('U: ...also after when', TF + '  where sum(case value when "true" then 1 else 0 end) = 1\n', ['trueh'])
hand('U: ...and the value true is written in quotes', TF + '  where count(value = "true") = 1 and sum(case value when "true" then 1 else 0 end) = 1\n', ['trueh'])
err('U: a bare object of the pool after =', '[l] {A, B, C}\n[w] pick 2 from l\n  where count(x, y, pos(y) = pos(x) + 1 and x = A) >= 1\n', "'A' is not a value")
hand('U: an object that is a number, written as a number', '[l] {5, 6, A}\n[w] pick 2 from l\n  where count(x, y, pos(y) = pos(x) + 1 and x = 5) >= 1\n', ['56', '5A'])
hand('U: a value is a text, not a name: with a value PIECES, the word PIECES is still the number of pieces', '[value] {PIECES, S}\n[suit] {h}\n[w] pick 2 from cross(value, suit)\n  where count(pos = PIECES) = 1 and count(value = "PIECES") = 1\n  where ascending(idx)\n', ['PIECEShSh'])
# ---- B1: a set cited by another (in NAME, change(K, NAME), sep NAME, as the pool, as a part or a column of a pool) is its variants, the same as for a set of the header,
# wherever it is cited and whenever it is built (before R4e the cited set was empty in a where line of a pick, a cross in it stopped the program, a pool skipped its preparation)
L, BIG = '[l] {ab, abc}\n', '[big] l where(len > 2)\n'
for name, text, want in (
        ('a where line of a pick: not in a copy with where', L + BIG + '[p] pick 1 from l\n  where not in big\n', ['ab']),
        ('a where line of a pick: in a copy with where', L + BIG + '[p] pick 1 from l\n  where in big\n', ['abc']),
        ('a where line of a pick: in a copy', L + '[big] l\n[p] pick 1 from l\n  where in big\n', ['ab', 'abc']),
        ('a where line of a pick: in a union', L + '[big] l union {zz}\n[p] pick 1 from l\n  where in big\n', ['ab', 'abc']),
        ('a where line of a pick: in a cross (it stopped the program)', L + '[big] cross(l, {""})\n[p] pick 1 from l\n  where in big\n', ['ab', 'abc']),
        ('the candidate: in a copy with where', '[l] {ab, abc, x}\n' + BIG + '[w] {ab, abc, x}\n\n[candidate] cross(w)\n  where in big\n', ['abc']),
        ('the candidate: in a cross', L + '[big] cross(l, {""})\n[w] {ab, abc, x}\n\n[candidate] cross(w)\n  where in big\n', ['ab', 'abc']),
        ('the where of a pool: in', '[ok] {Ah, Kd}\n[pool] {Ah, Ad, Kd} where in ok\n[p] pick 1 from pool\n', ['Ah', 'Kd']),
        ('the where of a pool: not in', '[ok] {Ah, Kd}\n[pool] {Ah, Ad, Kd} where not in ok\n[p] pick 1 from pool\n', ['Ad']),
        ('a pool with change(1, NAME)', '[ch] {x}\n[pool] {ab} change(0, 1, ch)\n[p] pick 1 from pool\n', ['ab', 'ax', 'xb']),
        ('a pool with where idx', '[pool] {a, b, c} where idx > 1\n[p] pick 1 from pool\n', ['b', 'c']),
        ('a part of a pool with where idx', '[a] {a, b, c} where idx > 1\n[pool] a union {z}\n[p] pick 1 from pool\n', ['b', 'c', 'z']),
        ('a part of a pool with where in', '[ok] {Ah, Kd}\n[a] {Ah, Ad} where in ok\n[b] {Kd, Kh}\n[pool] a union b\n[p] pick 1 from pool\n', ['Ah', 'Kd', 'Kh']),
        ('the where line of a cross pool: in', '[v] {A, K}\n[s] {h, d}\n[ok] {Ah, Kd}\n[pool] cross(v, s)\n  where in ok\n[p] pick 1 from pool\n', ['Ah', 'Kd']),
        ('the where line of a union pool: in', '[ok] {Ah, Kd}\n[a] {Ah, Ad}\n[b] {Kd, Kh}\n[pool] a union b\n  where in ok\n[p] pick 1 from pool\n', ['Ah', 'Kd']),
        ('sep NAME: a set with where in', '[ok] {"-"}\n[s] {"-", "_"} where in ok\n[a] {x, y}\n[c] cross(a, a)\n  sep s\n', ['x-x', 'x-y', 'y-x', 'y-y']),
        ('sep NAME: a set with where idx', '[s] {"-", "_", "."} where idx > 1\n[a] {x, y}\n[c] cross(a, a)\n  sep s\n', [a + t + b for t in '_.' for a in 'xy' for b in 'xy']),
        ('two sets cite the same copy with where (a cross line and a header)', L + BIG + '[m] {ab, abc, q}\n[c] cross(m)\n  where not in big\n[w] {ab, abc, q} where not in big\n[candidate] cross(c, w)\n', ['abab', 'abq', 'qab', 'qq']),
        ('a cross with a function and a line that cites a set: the function is applied, then the line (L47-b)', '[big] {abc}\n[m] {ab, abc, q}\n[c] cross(m) uppercase\n  where not in big\n[top] cross(c)\n', ['ab', 'q', 'AB', 'ABC', 'Q'])):
    hand('B1, ' + name, text, want)
# ---- E23: a set from a big pick is built on all the cores, unit after unit; the thread that merges the units, while it waited for the last one, went on counting units taken past
#      the end, and when the wait was longer than the window of the workers (4 units per thread + 8) they slept for ever and the program never ended. Here the pick has two
#      units: the first (first object 1000) has one arrangement, as it must end with 1000 1000, the second and last (first object z) has 2001 x 2001 to walk; the workers take
#      both while the other threads start, so the wait is long almost every time (it depends on the timing: five runs)
p = os.path.join(WORK, 'e23.txt'); open(p, 'w').write('[p] {range(1000, 2999), z}\n[w] pick 8 from p with replacement\n  where count(pos = 1 and not in {1000, z}) = 0\n'
                                                      '  where count(pos >= 2 and pos <= 6 and not in {1000}) = 0\n  where count(pos = 1 and in {z}) = 1 or count(pos >= 7 and in {1000}) = 2\n'
                                                      '  where like "%29_9"\n')
for k in range(5):
    try: r = subprocess.run([TOOL, '--sets', p, '--count', '--threads', '16'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=60); o = r.stdout
    except subprocess.TimeoutExpired: o = 'it did not end in 60 s'
    check('E23: a set from a pick whose last unit is long ends (%d of 5, 16 threads): z 1000 1000 1000 1000 1000, then 2001 x 10 endings' % (k + 1), 'candidates: 20010\n' in o, o[-300:])
    if 'candidates: 20010\n' not in o: break
print('\n=== %d OK, %d FAIL ===' % (ok, bad)); sys.exit(1 if bad else 0)
