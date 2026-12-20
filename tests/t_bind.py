#!/usr/bin/env python3
# Usage: python3 tests/t_bind.py <stringmosaic> [--regen]
# The binder (mosaic_bind.h) and the builder of the headers (mosaic_header.h), steps R3 and R4 of the restoration of the readers: the reader of the conditions since step R4a,
# the reader of the headers since step R4b. Hand-written sets files, each case accepted with the structures that --parse-dump prints recorded in tests/t_bind.golden (a digest
# per case: the structures the readers before R4a and R4b built, the decisions aside; --regen writes the file again after a change made on purpose), or refused with the
# message, at its line and at the column of the place (the '^' under the text of the condition or of the header):
#   1. every form of a condition: each function of the table (count, count(distinct), sum, max, min, groups, values, run, disjoint, pattern, first, last, adjacent, ascending,
#      descending, count_pairs; count(...), len(...), bytes(...) of a text), each level (a whole pick, an object, a pair, the joint of sep ... at, a piece, the text of an
#      element), each kind of text (where, the lines of a cross, the lines of the candidate, the where lines of a pick with per, sep ... at, classes, extract and drop, the numeric
#      arguments);
#   2. the decisions (RL1, RL5, RL6, RL9-RL12) and the defects of the readers before R4a (D1, D2, D4, D6, D8);
#   3. every row of the table of the words of a header (HC_FNS: the roles, only, the functions, the sources), the sets of their own (a set in parentheses, distinct,
#      a cross next to union, the pool of a pick), the checks of a header (also those that today's reader made after it), the decisions RL1, RL10, RL13, RL16, RL17.
import os, sys, re, glob, tempfile, shutil, subprocess, hashlib
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
PROG = os.path.abspath(sys.argv[1]); REGEN = '--regen' in sys.argv[2:]; GOLDEN = os.path.join(HERE, 't_bind.golden')
fails = []
def fail(msg): fails.append(msg)
WORK = tempfile.mkdtemp(prefix='t_bind_')
open(os.path.join(WORK, 'words.txt'), 'w', newline='').write('ab\ncd\n')           # the file of file(...) and text(...) (its bytes are in its signature)

def digest(s): return hashlib.sha1(s.encode('utf-8', 'replace')).hexdigest()[:16]
def dump_of(text):
    """--parse-dump of a sets text: the exit code, the dump and the first error message (its lines: the message, then the text of the condition and the '^')"""
    path = os.path.join(WORK, 'case.txt'); open(path, 'w', encoding='utf-8', newline='').write(text)
    r = subprocess.run([PROG, '--parse-dump', 'case.txt'], capture_output=True, text=True, errors='replace', cwd=WORK, timeout=120)   # (by its name: a relative path of file(...) is printed as written)
    msg = []
    for l in r.stdout.split('\n'):
        if l.startswith('message error'): 
            if msg: break
            msg.append(l.split(': ', 1)[-1])
        elif l.startswith('message +: ') and msg: msg.append(l[len('message +: '):])
        elif msg: break
    return r.returncode, r.stdout, msg
golden = {}
if os.path.exists(GOLDEN) and not REGEN:
    for l in open(GOLDEN, encoding='utf-8'):
        if l.strip() and not l.startswith('#'): k, v = l.split(); golden[k] = v
newgold = {}

# ---- the cases: (sets text, [(kind, the text of the unit, verdict, detail)])
#   'same'                       (kind: where, cross_where, union_where, filters, pick_where, sep_at, classes, counts, int, header): the file is accepted and its
#                                structures are those of tests/t_bind.golden
#   'err', (message, token, n)   refused with the message, at line n, the whole line of the file under it and the '^' under the place where token starts in the text of
#                                the unit (None: not checked); the text of a header is "[name]" and what follows it
CARDS = '[value] {A, K, Q}\n[suit] {h, s}\n[hand] pick 3 from cross(value, suit)\n'
NAMED = '[value] {A, K, Q}\n[suit] {h, s}\n[deck] cross(value, suit)\n[hand] pick 3 from deck\n'
PLAIN = '[deck] {As, Ks, Qh}\n[hand] pick 2 from deck\n'
WORDS = '[w] {ab, abc, xyz, a1, b2b}\n'
def pick(*lines, pool=CARDS): return pool + ''.join('  %s\n' % l for l in lines)
def where(cond, head='[x] w', base=WORDS): return base + '%s where(%s)\n' % (head, cond)
S = 'same'
C = []
def case(text, *exp): C.append((text, list(exp)))

# the conditions on the text of an element: where of a header
for cond in ['len > 2 and like "a%"', 'bytes <= 3', 'count(in vowels) = 1', 'count(in {a, b}) >= 2', 'count(in range(a, c)) >= 1', 'count(in digits or in vowels) >= 2',
             'count(pos % 2 = 1 and in vowels) >= 1', 'count(pos = n) >= 1', 'count(pos - 1 in {1, 2}) >= 1', 'in {ab, xyz}', 'not in {ab}', 'in {"ab"}', 'not in {"abc"}',
             'in w', 'matches "^a[0-9]"', 'len in {2, 3}', 'len not in {range(1, 2)}', 'case when len > 2 then 1 else 0 end = 1', 'case len when 2 then 5 when 3 then 7 end > 5',
             'true', 'not (len > 2 or len < 1)', '(len + 1) * 2 > 7 - 1', '-len < -2', '- 2 < len', 'len % 2 = 0', 'len / 2 = 1', 'LEN > 2 AND NOT LIKE "x%"']:
    case(where(cond), ('where', cond, S))
case(WORDS + '[x] {ab, abc} where(idx <= 1)\n', ('where', 'idx <= 1', S))
case(WORDS + '[x] w where len > 2\n', ('where', 'len > 2', S))
# its errors: today's message, at the place
case(where('len'), ('where', 'len', 'err', ('expected a condition (true or false) on the text of the variant', 'len', 2)))
case(where('pos > 1'), ('where', 'pos > 1', 'err', ('the condition can use only the text properties and predicates', 'pos', 2)))
case(where('foo > 1'), ('where', 'foo > 1', 'err', ("unknown name 'foo'", 'foo', 2)))
case(where('count(in foo) > 1'), ('where', 'count(in foo) > 1', 'err', ('"foo" is not a set or a class defined before', 'foo', 2)))
case(where('len + (in {"x"}) > 1'), ('where', 'len + (in {"x"}) > 1', S))                                # a condition is 1 or 0
case(where('len + {ab} > 1'), ('where', 'len + {ab} > 1', 'err', ('syntax error', '{', 2)))
case(where('name != abc'), ('where', 'name != abc', 'err', ("unknown name 'name'", 'name', 2)))                   # N3: name is a name like any other
case(where('len > 1 and 3'), ('where', 'len > 1 and 3', 'err', ("'and' expects a condition (true/false), not a number", '3', 2)))
case(where('not len'), ('where', 'not len', 'err', ("'not' expects a condition", 'not', 2)))
case(where('like = 1'), ('header', '[x] w where(like = 1)', 'err', ('syntax error', '=', 2)))     # A3: a syntax error, found when the header is read
case(where('in w2'), ('where', 'in w2', 'err', ("unknown name 'w2'", 'w2', 2)))
case(where('count(pos) > 1'), ('where', 'count(pos) > 1', 'err', ('a condition is expected, not a number', ')', 2)))
case(where('count(n + 1) > 1'), ('where', 'count(n + 1) > 1', 'err', ('a condition is expected, not a number', ') >', 2)))
case(where('like "\\u0001"'), ('where', 'like "\\u0001"', 'err', ('the characters 1 and 2 cannot be used in a like pattern', '"', 2)))
case(where('matches "a{3,1}"'), ('where', 'matches "a{3,1}"', 'err', ('matches "a{3,1}": invalid regular expression', '"', 2)))
case(where('len > 1 and matches "(a)\\1"'), ('where', 'len > 1 and matches "(a)\\1"', 'err', ('matches "(a)\\1": back-references are not supported', '"', 2)))     # E13
case(where('count(*) > 1'), ('where', 'count(*) > 1', 'err', ('count(): an argument is missing', '*', 2)))
case(WORDS + '[x] w uppercase where(idx <= 1)\n', ('where', 'idx <= 1', 'err', ('the condition can use only the text properties and predicates', 'idx', 2)))
case(where('case when len > 2 then red else blue end = red'), ('where', 'case when len > 2 then red else blue end = red', S))
case(where('case when len > 2 then red else blue end = green'),
     ('where', 'case when len > 2 then red else blue end = green', 'err', ("'green' is not a label of this case", 'green', 2)))
case(where('case when len > 2 then red else blue end + 1 > 0'),
     ('where', 'case when len > 2 then red else blue end + 1 > 0', 'err', ('a label (the result of case) is a name, not a number', '+', 2)))
case(where('case when len > 2 then red else blue end > red'),
     ('where', 'case when len > 2 then red else blue end > red', 'err', ('a label (the result of case) can only be compared with = or !=', '> red', 2)))
# the lines of a cross: the columns
CROSS = '[first] {ab, cd}\n[second] {1990, 2024}\n[c] cross(first, second)\n'
USE = '[top] cross(c, {.})\n'                                    # (a cross that another set uses: a set, its lines are those of a cross, not of the candidate)
for cond in ['first != second', 'len(first) = 2', 'bytes(second) = 4', 'count(first, in vowels) >= 1', 'first like "a%"', 'second >= 2000', 'first = "ab"', 'first in {ab}',
             'len = 6', 'count(in digits) = 4', 'second matches "^19"']:
    case(CROSS + '  where %s\n' % cond + USE, ('cross_where', cond, S))
case(CROSS + '  where count(third, in vowels) >= 1\n' + USE, ('cross_where', 'count(third, in vowels) >= 1', 'err', ("count(third, ...): 'third' is not a column of the cross", 'third', 4)))
case(CROSS + '  where len(c) = 6\n' + USE, ('cross_where', 'len(c) = 6', 'err', ('len(...) takes a column of the cross', 'len', 4)))          # L48: its own name is no column
case(CROSS + '  where count(c, in digits) = 4\n' + USE, ('cross_where', 'count(c, in digits) = 4', 'err', ("count(c, ...): 'c' is not a column of the cross", 'c, in', 4)))
case(CROSS + '  where len(third) > 1\n' + USE, ('cross_where', 'len(third) > 1', 'err', ('len(...) takes a column of the cross', 'len', 4)))
case(CROSS + '  where len > 4\n  where first = "ab"\n' + USE, ('cross_where', '(len > 4) and (first = "ab")', S))
case(WORDS + '[u] w union {zz}\n  where len > 2\n', ('union_where', 'len > 2', S))
# the candidate: the sets are the columns
case(WORDS + '[n] {1, 22}\n[candidate] cross(w, [n])\n  where len >= 3\n  where w in {ab}\n', ('filters', '(len >= 3) and (w in {ab})', S))
case(WORDS + '[n] {1, 22}\n[candidate] cross(w, [n])\n  where len(w) > 2 or count(n, in digits) = 1\n', ('filters', 'len(w) > 2 or count(n, in digits) = 1', S))
# a pick: the functions of the table, at the level of the whole pick
for cond in ['count(suit = "h") >= 1', 'count(distinct value) = 2', 'count(distinct suit, value = "A") <= 1', 'sum(1) = 3', 'sum(case value when "A" then 11 else 1 end, suit = "h") > 3',
             'max(idx) > 2', 'min(idx, suit = "s") < 4', 'groups(value, 2) >= 1', 'groups(suit, 2, value != "A") = 1', 'values(value, 1) = 3', 'run(value, 2)', 'run(value, 2, circular)',
             'run(value, 2, suit = "h", circular)', 'disjoint(suit = "h", value = "A")', 'disjoint(suit = "h", suit = "h")', 'disjoint(%s)' % ', '.join(['suit = "h"'] * 6 + ['value = "A"'] * 6), 'pattern((suit = "h") (suit = "s")+)',
             'pattern(. Ah* (value = "K"){1,2})', 'first(value = "A")', 'last(suit = "s")', 'adjacent(suit = "h", suit = "s")', 'ascending(value)', 'descending(value, suit, strict)',
             'ascending(value, segment)', 'ascending(idx, where suit = "h")', 'count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b)) = 0', 'count(x, y, suit(x) != suit(y) and pos(x) < pos(y)) >= 1',
             'count(a, b, pos(b) = pos(a) + 1 and a = b) = 0', 'n = 3', 'count(in {Ah, Kh}) >= 1', 'count(in {"Ah"}) = 0', 'count(in {Ah, Ks}) <= 1', 'count(value in {A, K}) = 2',
             'count(value = "A") >= 1', 'count(value >= "K") >= 1', 'count(len = 2) = 3', 'count(count(in vowels) = 0) = 3',
             'count(distinct case suit when "h" then red else black end) = 2', 'count(case suit when "h" then red else black end = red) >= 1',
             'count(case when value in {A, K} then high else low end in {high}) >= 1', 'count(case value when "A" then 1 when {K, Q} then 2 end = 2) >= 1',
             'count(not (suit = "h")) >= 1 or count(value = "A") = 0', 'COUNT(SUIT = "h") >= 1']:
    case(pick('where ' + cond), ('pick_where', cond, S))
# a where line of a pick: the parts about the whole string, per
case(pick('where len <= 6'), ('pick_where', 'len <= 6', S))
case(pick('where len <= 6 and count(suit = "h") >= 1 and like "A%"'), ('pick_where', 'len <= 6 and count(suit = "h") >= 1 and like "A%"', S))
case(pick('where count(value = "A") <= 1 per suit'), ('pick_where', 'count(value = "A") <= 1 per suit', S))
case(pick('where count(*) in {1, 2} per suit'), ('pick_where', 'count(*) in {1, 2} per suit', S))
case(pick('where sum(1) <= 2 and count(distinct value) >= 1 per suit'), ('pick_where', 'sum(1) <= 2 and count(distinct value) >= 1 per suit', S))
case(pick('where len <= 9 and count(value = "A") <= 1 per suit'), ('pick_where', 'len <= 9 and count(value = "A") <= 1 per suit', S))
case(pick('where count(value = "A") <= 1 per color'), ('pick_where', 'count(value = "A") <= 1 per color', 'err', ("'per color': 'color' is not an attribute of the pool", 'color', 4)))
case(pick('where max(idx) > 0 per suit'), ('pick_where', 'max(idx) > 0 per suit', 'err', ("'per suit': only count(...) and sum(...) can be repeated for each value (found max(...))", 'max', 4)))
case(pick('where n > 1 per suit'), ('pick_where', 'n > 1 per suit', 'err', ("'per suit' needs count(...) or sum(...) in the condition", 'suit', 4)))
case(pick('where value = "A"'), ('pick_where', 'value = "A"', 'err', ("'value' is a column of the pick: a condition without count(), sum()... is about the whole string", 'value', 4)))
case(pick('where count(value = "A") > len'), ('pick_where', 'count(value = "A") > len', 'err', ("'len' is about the whole string and count, sum... about the items of the pick: the two are joined only with 'and'", 'count', 4)))
# the errors of the functions: the table and its messages
for cond, msg, tok in [('count(len) >= 1', "count(): 'len' is a number, not a condition", 'len'), ('count(idx) >= 1', 'count(): a condition on the item is expected', 'idx'),
                       ('count(suit = "h", value = "A") > 0', 'count(): too many arguments', 'value'), ('count(*) > 0', 'count(): an argument is missing', ')'),
                       ('sum(case suit when "h" then red else black end) > 0', 'sum(): a case with labels gives names', 'case'),
                       ('groups(value) > 0', 'groups(): an argument is missing', ')'), ('groups(value, 9) > 0', 'groups(): the size goes from 1 to 8', '9'),
                       ('groups(pos, 2) > 0', 'groups(): a column of the pool or a text property (len, bytes) is expected', 'pos'),
                       ('run(len, 2)', 'run(): the first argument must be an attribute', 'len'), ('run(value, 9)', 'run(): the length goes from 2 to 3', '9'),
                       ('run(value, 2, suit = "h", value = "A")', 'run(): only one condition on the items is allowed', 'value = "A"'),
                       ('adjacent(suit = "h")', 'adjacent(): an argument is missing', ')'), ('disjoint(2*(suit = "h"))', 'disjoint(): a condition on the item is expected', '2'),
                       ('disjoint(%s)' % ', '.join(['true'] * 13), 'disjoint(): at most 12 items', 'true)'),
                       ('pattern()', 'pattern(): an argument is missing', ')'), ('pattern(idx)', 'pattern(): an element is not a condition on the item', 'idx'),
                       ('pattern(Ah{3,1})', 'pattern(): invalid repetition', 'Ah'), ('ascending()', 'ascending(): an argument is missing', ')'),
                       ('ascending(foo)', "ascending(): 'foo' is not a key", 'foo'), ('ascending(value, suit, idx, value)', 'ascending(): at most 3 keys', 'value)'),
                       ('count_pairs(near, a, b: a.value = b.value) > 0', 'line 4, column 31: syntax error', ': a.value'), ('count(a, b, a.value = b.value) > 0', 'line 4, column 20: syntax error', '.value ='),
                       ('count(a, value, pos(value) = pos(a) + 1 and suit(a) = suit(value)) > 0', 'the item names of the pair (a, value)', 'a,'),
                       ('count(a, b, value(a)) > 0', 'count(): a condition on the two items is expected', 'value(a)'),
                       ('count(a, b, pos = 1) > 0', "inside a pair 'pos' needs the item it is about", 'pos'),
                       ('count(a, b, value = "A") > 0', "inside a pair 'value' needs the item it is about", 'value'),
                       ('count(a, b, like "A%") > 0', 'like cannot be used inside a pair', 'like'),
                       ('count(a, b, count(in {x}) > 0) > 0', 'count() cannot be used inside a pair', 'count(in {x})'),
                       ('count(count(suit = "h") > 1) > 0', "'suit' is not a value", 'suit'), ('count(sum(1) > 1) > 0', 'sum() works on the whole pick', 'sum'),
                       ('count(pos = 1) >= 1 and n > idx', "'idx' describes the position of a single item", 'idx'), ('count(in foo) > 0', "'foo' is not a column, a set or an object of the pool", 'foo'),
                       ('count(value = 7) > 0', "'7' is not a value of value", '7'), ('count(value = suit) > 0', 'different attributes cannot be compared (value and suit)', '='),
                       ('count(a, b, a > b) > 0', 'an item can only be compared with = or !=', '>'), ('pairs(value) > 0', "unknown name 'pairs'", 'pairs'),
                       ('count(case suit when "h" then red else black end = blue) >= 1', "'blue' is not a label of this case", 'blue'),
                       ('count(distinct pos) = 1', 'count(distinct ...): the value cannot depend on the position of the object', 'pos'),
                       ('count(in {Zz}) > 0', '"Zz" is not an item of pool', '{Zz}'), ('n > 0 or in {Ah}', "'in' without a column refers to a single item", 'in')]:
    tok = tok if tok else cond.split('(')[0]
    case(pick('where ' + cond), ('pick_where', cond, 'err', (msg, tok, 4)))
case(pick('where count(suit = "h") >= 1', pool=NAMED), ('pick_where', 'count(suit = "h") >= 1', 'err', ("'suit' is not a value", 'suit', 5)))     # H1: a named cross has no columns
case(pick('where count(in deck) >= 1', pool=NAMED), ('pick_where', 'count(in deck) >= 1', S))           # I2: the cross is its concatenations
case(pick('where count(in {Ks}) >= 1', pool=PLAIN), ('pick_where', 'count(in {Ks}) >= 1', S))
case(pick('where count(in deck) >= 1', pool=PLAIN), ('pick_where', 'count(in deck) >= 1', S))
case(pick('where count(in {Ks}) >= 1 and count(not in deck) = 0', pool=PLAIN), ('pick_where', 'count(in {Ks}) >= 1 and count(not in deck) = 0', S))
# N4: a set alone is never a condition, membership is written with in: a list alone is a syntax error, a text alone is a text (where a number goes it is the number it
# writes, BG10a: here it is none), the name of a set or of an object is not a value
NOVAL = lambda tok: 'syntax error' if tok[0] == '{' else 'is a text: here a number or a condition goes' if tok[0] == '"' else "'%s' is not a value" % tok.strip('[]')
for cond, tok in [('count({Ah}) >= 1', '{Ah}'), ('count(Ah) >= 1', 'Ah'), ('count("Ah") >= 1', '"Ah"'), ('count(not {Ah, Kh}) = 2', '{Ah, Kh}'),
                  ('first(Ah)', 'Ah'), ('adjacent(Ah, value = "K")', 'Ah'), ('sum(1, {Ah}) = 1', '{Ah}'), ('pattern((Ah or Kh) .)', 'Ah')]:
    case(pick('where ' + cond), ('pick_where', cond, 'err', (NOVAL(tok), tok, 4)))
case(pick('where count(deck) >= 1', pool=PLAIN), ('pick_where', 'count(deck) >= 1', 'err', ("'deck' is not a value", 'deck', 3)))
case(pick('where pattern(Ks+ .)', pool=PLAIN), ('pick_where', 'pattern(Ks+ .)', S))                                                  # an object by its name is an element of pattern
case(where('count(range(a, c)) >= 1'), ('where', 'count(range(a, c)) >= 1', 'err', ("unknown name 'range'", 'range', 2)))     # a piece as the text of an element: range(...) alone is a call
for cond, tok in [('count(vowels) = 1', 'vowels'), ('count({a, b}) >= 2', '{a, b}'), ('count("ab") = 1', '"ab"'), ('count(not vowels or digits) = 1', 'vowels'), ('count(pos = 1 and [w]) = 0', '[w]'),
                  ('{ab}', '{ab}'), ('not "ab"', '"ab"'), ('w', 'w')]:
    case(where(cond), ('where', cond, 'err', (NOVAL(tok), tok, 2)))
case(CROSS + '  where count(first, vowels) >= 1\n' + USE, ('cross_where', 'count(first, vowels) >= 1', 'err', ("'vowels' is not a value", 'vowels', 4)))
# sep ... at: the joint
for at in ['pos = 1', 'pos % 2 = 0 and pos < n', 'n - pos > 1', 'pos in {1, 2}']: case(pick('sep {-} at ' + at), ('sep_at', at, S))
case(pick('sep {-} at {1, 2}'), ('sep_at', '{1, 2}', 'err', ('line 4, column 1: syntax error', '{', 4)))      # G5: a set alone is not a condition
case(pick('sep {-} at value = "A"'), ('sep_at', 'value = "A"', 'err', ('\'sep ... at\' allows only pos and n: "value" is not allowed', 'value', 4)))
case(pick('sep {-} at count(suit = "h") > 1'), ('sep_at', 'count(suit = "h") > 1', 'err', ("'sep ... at' allows only pos, n, numbers and operators: count() is not allowed here", 'count', 4)))
case(pick('sep {-} at like "A%"'), ('sep_at', 'like "A%"', 'err', ("'sep ... at' allows only pos, n, numbers and operators: like is not allowed here", 'like', 4)))
case(pick('sep {-} at pos + 1'), ('sep_at', 'pos + 1', 'err', ("'sep ... at' expects a condition on pos / n", 'pos', 4)))
case(CROSS + '  sep {/} at pos = 1\n' + USE, ('sep_at', 'pos = 1', S))
case(CROSS + '  sep {/} at pos in {1}\n' + USE, ('sep_at', 'pos in {1}', S))
# classes, extract, drop: the pieces
CLS = '[p] {abcab, eaaab}'
for cls in ['V = in {a, e}', 'V = in {a, e}, O = pos % 2 = 1', 'V = in vowels, W = pos - 1 in V', 'V = in range(a, c) and not in {b}', 'D = in digits or in symbols',
            'L = pos = n, F = pos = 1 or in L', 'X = pos not in {2, 3}', 'S = in {ab, e}', 'P = (pos + 1) / 2 = 1']:
    case('%s classes(%s)\n' % (CLS, cls), ('classes', cls, S))
case('%s classes(V = in {a}, V = in {b})\n' % CLS, ('classes', 'V = in {a}, V = in {b}', 'err', ('classes: class defined twice: V', 'V = in {b}', 1)))
case('%s classes(V = in W)\n' % CLS, ('classes', 'V = in W', 'err', ('classes: "W" is not a set or a class defined before', 'W', 1)))
case('%s classes(V = pos)\n' % CLS, ('classes', 'V = pos', 'err', ('classes: a condition is expected, not a number', None, 1)))
for cnt in ['count(in V) = 2', 'count(in V) >= 1 and count(in V) <= 2', 'count(in V) in {1, 2}', 'count(in V) = all', 'count(in V) > 0', 'count(in V) < 3', 'count(in V) = 1']:
    case('%s classes(V = in {a, e}) extract(%s)\n' % (CLS, cnt), ('counts', cnt, S))
case('%s classes(V = in {a, e}) drop(count(in V) = 1)\n' % CLS, ('counts', 'count(in V) = 1', S))
case('%s classes(V = in {a, e}) extract(count(in W) = 1)\n' % CLS, ('counts', 'count(in W) = 1', 'err', ("the class is not defined in 'classes(...)': W", 'W', 1)))
case('%s classes(V = in {a, e}) extract(count(in V) in {1, 3})\n' % CLS, ('counts', 'count(in V) in {1, 3}', 'err', ('count(in CLASS) in {...}: the numbers must be consecutive', '{', 1)))
case('%s classes(V = in {a, e}) extract(count(in V) < 0)\n' % CLS, ('counts', 'count(in V) < 0', 'err', ('count(in CLASS) < 0 can never hold: V', '0', 1)))
case('%s classes(V = in {a, e}) extract(count(in V) = all and count(in V) >= 1)\n' % CLS, ('counts', 'count(in V) = all and count(in V) >= 1', 'err', ('count(in CLASS) = all cannot be combined', 'count(in V) >=', 1)))
case('%s classes(V = in {a, e}) where(count(in V) = 2)\n' % CLS, ('where', 'count(in V) = 2', S))
# N4 among the pieces: the old forms, refused with the one message
case('%s classes(V = {a, e})\n' % CLS, ('classes', 'V = {a, e}', 'err', ('line 1, column 5: syntax error', '{a, e}', 1)))
case('%s classes(V = in {a, e}, N = not V or pos = 1)\n' % CLS, ('classes', 'V = in {a, e}, N = not V or pos = 1', 'err', ("classes: 'V' is not a value", 'V or', 1)))
case('%s classes(V = in {a, e}) extract(count(V) = 2)\n' % CLS, ('counts', 'count(V) = 2', 'err', ('line 1, column 1: syntax error', 'count', 1)))
case('%s classes(V = in {a, e}) where(count(V) = 2)\n' % CLS, ('where', 'count(V) = 2', 'err', ("'V' is not a value", 'V', 1)))
case('[w] {abcd, ef} left(len - count(not vowels))\n', ('int', 'len - count(not vowels)', 'err', ("'vowels' is not a value", 'vowels', 1)))
# the numeric arguments of the functions
for fn, arg in [('rotate', 'len / 2'), ('left', 'len - 1'), ('right', 'count(in vowels) + 1'), ('substring', '1, len - 2'), ('pad', '(len + 2), x'), ('repeat', '2, 1 + len')]:
    case('[w] {abcd, ef} %s(%s)\n' % (fn, arg), ('int', arg.split(', ')[-1] if fn in ('substring', 'repeat') else arg.split(', ')[0], S))
case('[w] {abcd, ef} rotate(pos)\n', ('int', 'pos', 'err', ('a number on the text of the element can use only its properties and predicates', 'pos', 1)))
case('[w] {abcd, ef} rotate(len > 2)\n', ('int', 'len > 2', 'err', ('a number is needed here, not a condition', '>', 1)))
case('[w] {abcd, ef} rotate(in {ab})\n', ('int', 'in {ab}', 'err', ('a number is needed here, and this is a condition (true or false)', 'in', 1)))
case('[w] {abcd, ef} rotate(len + (len > 2))\n', ('int', 'len + (len > 2)', S))
# the decisions and the defects of the readers before R4a
case('[bad words] {ab}\n' + where('count(in {"bad words"}) = 2'), ('where', 'count(in {"bad words"}) = 2', S))                 # RL1: the pieces "bad words"
case('[bad words] {ab}\n' + where('in "bad words"'), ('header', '[x] w where(in "bad words")', 'err', ('line 3, column 16: syntax error', '"', 3)))
case('[bad words] {ab}\n' + where('in [bad words]'), ('where', 'in [bad words]', S))
case('[x-y] {a}\n' + where('count(x-y) = 1'), ('where', 'count(x-y) = 1', 'err', ("'x' is not a value", 'x-y', 3)))    # RL5: the minus (x is the set of the where)
case(pick('where groups(value, 1+1) >= 1'), ('pick_where', 'groups(value, 1+1) >= 1', S))                                # D2
case('[w] {abcd, ef} rotate(+1)\n', ('int', '+1', S))
case('[w] {abcd, ef} left(len - count(not in vowels))\n', ('int', 'len - count(not in vowels)', S))
case(pick('where count(num in range(1, 2)) >= 1', pool='[num] {1, 2, 3}\n[suit] {h}\n[hand] pick 2 from cross(num, suit)\n'), ('pick_where', 'count(num in range(1, 2)) >= 1', S))   # D1
case(pick('where count(value in range(A, K)) >= 1'), ('pick_where', 'count(value in range(A, K)) >= 1', 'err', ("'B' is not a value of value", 'range', 4)))   # R4c: range is the characters A..K, as in a header
case(where('len in range(2, 3)'), ('where', 'len in range(2, 3)', S))
case(where('in {range(1, 3)}', base='[w] {1, 2, 5}\n'), ('where', 'in {range(1, 3)}', S))
case(where('in (cross({A}, {h})) or in (w uppercase)', base='[w] {Ah, Kd}\n'), ('where', 'in (cross({A}, {h})) or in (w uppercase)', S))   # I8: a set in parentheses is a set of its own
case(WORDS + '[n] {1, 22}\n[candidate] cross(w, [n])\n  where len >= 3\n\n  where bogus > 2\n', ('filters', 'bogus > 2', 'err', ("unknown name 'bogus'", 'bogus', 6)))   # D7; G8: the message shows the line, not the lines joined with and
case(WORDS + '[x] w\n  where len > 1\n  where bogus > 2\n', ('where', 'bogus > 2', 'err', ("unknown name 'bogus'", 'bogus', 4)))                      # G8: the line of the error and its text
case('[a] {x, yy}\n[c] cross(a, a) where(len > 0)\n  where len > 1\n  where   bogus = 2\n', ('cross_where', 'bogus = 2', 'err', ("unknown name 'bogus'", 'bogus', 4)))
# the set after in: a set in parentheses inside another (D1), a predefined set (G6), the same forms for an object of a pair
case('[b] {ab}\n[c] {xyz}\n' + where('in (b union (c union {a1}))'), ('where', 'in (b union (c union {a1}))', S))
case('[b] {ab}\n' + where('not in ((b) union {a1})'), ('where', 'not in ((b) union {a1})', S))
for cond in ['in vowels', 'not in digits', 'in (vowels union {xyz})']: case(where(cond, base='[w] {a, b, 1, xyz, ab}\n'), ('where', cond, S))
case('[vowels] {ab}\n' + where('in vowels'), ('where', 'in vowels', S))                                                       # a declared set wins
case(pick('where count(in uppercase) = 3', pool=PLAIN), ('pick_where', 'count(in uppercase) = 3', 'err', ('line 3, column 10: syntax error', 'uppercase', 3)))   # G6
case(pick('where count(in digits) = 1', pool='[d] {range(0, 9)}\n[hand] pick 2 from d\n'), ('pick_where', 'count(in digits) = 1', S))     # G6: the objects of a pick, as a declared set
case(pick('where count(in vowels) = 1', pool='[d] {a, b, e}\n[hand] pick 2 from d\n'), ('pick_where', 'count(in vowels) = 1', 'err', ('"i" (an element of the set) is not an item of pool', 'vowels', 3)))
case(pick('where count(a, b, pos(b) = pos(a) + 1 and a in (deck union {Ks}) and b in {Qh}) = 0', pool=PLAIN), ('pick_where', 'count(a, b, pos(b) = pos(a) + 1 and a in (deck union {Ks}) and b in {Qh}) = 0', S))
case(where('in (vowels {xyz})', base='[w] {a}\n'), ('header', '[x] w where(in (vowels {xyz}))', 'err', ('syntax error', '{', 2)))   # I8, G9-m2: found when the header is read
# RL9: the reserved words are never a name ([like] is the name); a function is the function only when '(' follows it (also after spaces), otherwise a name
RW = '[not] {x, y}\n[like] {p, q}\n[count] {1, 2}\n[c] cross(not, like, count)\n'
for cond in ['not in {xp1}', '[not] in {x}', '[like] = "q" and [not] != "y"', 'count = 1 and count != 2', 'count([not], in vowels) = 0', 'len (count) = 1']:
    case(RW + '  where %s\n' % cond + USE, ('cross_where', cond, S))
for cond, msg, tok in [('like = p', 'syntax error', '='), ('not = x', 'line 5, column 5: syntax error', '='), ('when = 1', 'line 5, column 1: syntax error', 'when'),
                       ('count = = 1', 'line 5, column 9: syntax error', '= 1')]:
    case(RW + '  where %s\n' % cond + USE, ('cross_where', cond, 'err', (msg, tok, 5)))
case('[count] {1, 2}\n[suit] {h, s}\n[hand] pick 2 from cross(count, suit)\n  where count(count = 1) = 1 and sum (count) >= 3\n',
     ('pick_where', 'count(count = 1) = 1 and sum (count) >= 3', S))                                                      # a column of a pool can be called count
case(pick('where count  ( suit = "h") >= 1 and max (idx) > 2'), ('pick_where', 'count  ( suit = "h") >= 1 and max (idx) > 2', S))
case(where('count (in vowels) = 1 and len (w) > 0', base='[w] {ab, ee}\n', head='[x] w'), ('where', 'count (in vowels) = 1 and len (w) > 0', 'err', ('line 2, column 32: syntax error', None, 2)))
case(pick('where count(pos, b, pos(b) = pos(pos) + 1 and value(b) = "A") = 0'), ('pick_where', 'count(pos, b, pos(b) = pos(pos) + 1 and value(b) = "A") = 0', 'err', ('the item names of the pair (pos, b)', 'pos', 4)))
# RL11: true and false are 1 and 0, also as the result of a case
case(pick('where sum(case when value = "A" then true else false end) = 1'), ('pick_where', 'sum(case when value = "A" then true else false end) = 1', S))
case(where('case when len > 2 then true else false end = 1'), ('where', 'case when len > 2 then true else false end = 1', S))
case(where('case when len > 2 then red else true end = red'), ('where', 'case when len > 2 then red else true end = red', S))
case(where('case when len > 2 then red else blue end = true'), ('where', 'case when len > 2 then red else blue end = true', 'err', ('a label is expected after the comparison', 'true', 2)))
# N2: after == a text is written in quotes, a bare word is a name: a column, or the error that says how to write the text (or the membership, for a set)
case('[moon] {zz}\n' + CROSS + '  where first = "moon"\n' + USE, ('cross_where', 'first = "moon"', S))
case('[moon] {zz}\n' + CROSS + '  where first = moon\n' + USE, ('cross_where', 'first = moon', 'err', ("'moon' is not a value", 'moon', 5)))
case(CROSS + '  where first != secnd\n' + USE, ('cross_where', 'first != secnd', 'err', ("'secnd' is not a value", 'secnd', 4)))
case(CROSS + '  where second = true\n' + USE, ('cross_where', 'second = true', 'err', ("'true' is not a value", 'true', 4)))
case(WORDS + '[candidate] cross(w)\n  where w = ab\n', ('filters', 'w = ab', 'err', ("'ab' is not a value", 'ab', 3)))
case(CROSS + '  where first != second or second = 1990\n' + USE, ('cross_where', 'first != second or second = 1990', S))
case(pick('where count(in {Ah} or not in {Ks}) >= 1'), ('pick_where', 'count(in {Ah} or not in {Ks}) >= 1', S))
case(pick('where count(in {zz}) >= 1'), ('pick_where', 'count(in {zz}) >= 1', 'err', ('"zz" is not an item of pool', '{zz}', 4)))
case(pick('where count(name = Ah) >= 1'), ('pick_where', 'count(name = Ah) >= 1', 'err', ("'name' is not a column, a set or an object of the pool", 'name', 4)))   # N3
case(pick('where count(name = "x") = 1', pool='[name] {x, y}\n[suit] {h}\n[hand] pick 1 from cross(name, suit)\n'), ('pick_where', 'count(name = "x") = 1', S))   # N3: a column called name
case(pick('where count(a, b, pos(b) = pos(a) + 1 and (a = b or a = "Ah")) = 0', pool=PLAIN), ('pick_where', 'count(a, b, pos(b) = pos(a) + 1 and (a = b or a = "Ah")) = 0', 'err', ('"Ah" is not an item of pool', '"Ah"', 3)))
# U: the same rule in a pick: a value of a column and an object of the pool are texts in quotes; a bare word is a name; a value that is a number is also a number
case(pick('where count(a, b, pos(b) = pos(a) + 1 and (a = b or a = "As")) = 0', pool=PLAIN), ('pick_where', 'count(a, b, pos(b) = pos(a) + 1 and (a = b or a = "As")) = 0', S))
case(pick('where count(a, b, pos(b) = pos(a) + 1 and a = As) = 0', pool=PLAIN), ('pick_where', 'count(a, b, pos(b) = pos(a) + 1 and a = As) = 0', 'err', ("'As' is not a value", 'As', 3)))
case('[faces] {K, Q}\n' + pick('where count(value = faces) >= 1'), ('pick_where', 'count(value = faces) >= 1', 'err', ("'faces' is not a value", 'faces', 5)))
for cond, w, tok in [('count(suit = h) >= 1', 'h', 'h)'), ('count(value >= K) >= 1', 'K', 'K)'), ('count(suit != s and value = "A") >= 1', 's', 's and'),
                     ('sum(case value when A then 11 else 1 end) > 3', 'A', 'A then'), ('count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b) and suit(b) = h) = 0', 'h', 'h)'),
                     ('first(value = A)', 'A', 'A)'), ('pattern((suit = h)+)', 'h', 'h)')]:
    case(pick('where ' + cond), ('pick_where', cond, 'err', ("'%s' is not a value" % w, tok, 4)))
case(pick('where count(value = "Z") >= 1'), ('pick_where', 'count(value = "Z") >= 1', 'err', ('"Z" is not a value of value', '"Z"', 4)))
case(pick('where count(value = true) >= 1'), ('pick_where', 'count(value = true) >= 1', 'err', ("'true' is not a value", 'true', 4)))       # (as under a cross: second == true)
NUMS = '[value] {2, 10, J}\n[suit] {h, s}\n[hand] pick 2 from cross(value, suit)\n'
for cond in ['count(value = 10) = 1', 'count(value = "10") = 1', 'count(value >= 10) = 2', 'sum(case value when 10 then 1 when "J" then 2 when {2} then 3 end) = 3']:
    case(pick('where ' + cond, pool=NUMS), ('pick_where', cond, S))
case(pick('where count(value = 11) = 1', pool=NUMS), ('pick_where', 'count(value = 11) = 1', 'err', ("'11' is not a value of value", '11', 4)))
case(pick('where sum(case value when 11 then 1 end) = 1', pool=NUMS), ('pick_where', 'sum(case value when 11 then 1 end) = 1', 'err', ("'11' is not a value of value", '11', 4)))
case(pick('where sum(case value when pos then 1 end) = 1', pool=NUMS), ('pick_where', 'sum(case value when pos then 1 end) = 1', 'err', ("case value: a value of value is expected after 'when'", 'pos t', 4)))
# RL10: in a list of a condition the empty text is written ""
case(where('in {ab, ""}'), ('where', 'in {ab, ""}', S))
for kind, text, unit in [('where', where('in {ab, }'), 'in {ab, }'), ('where', where('len in {2, } and in {ab}'), 'len in {2, } and in {ab}'), ('pick_where', pick('where count(in {Ah, }) >= 1'), 'count(in {Ah, }) >= 1'),
                         ('classes', '%s classes(V = in {a, })\n' % CLS, 'V = in {a, }'), ('sep_at', pick('sep {-} at pos in {1, }'), 'pos in {1, }')]:
    case(text, (kind, unit, 'err', ('syntax error', '}', 4 if kind in ('pick_where', 'sep_at') else 1 if kind == 'classes' else 2)))
# no fixed limit on the elements of a set cited in count(...) (D8)
case('[big] {%s}\n[x] {x0q, x4999q, xy} classes(B = in big) extract(count(in B) = 1)\n' % ', '.join('x%d' % i for i in range(5000)), ('classes', 'B = in big', S))
case('[big] {%s}\n[x] {x0, x4999, xy} where(count(in big) = 1)\n' % ', '.join('x%d' % i for i in range(5000)), ('where', 'count(in big) = 1', S))

# the headers (step R4b): every row of the table of the words (HC_FNS), every source, the signs, the sets of their own, the checks of the header, at the item
SETS = '[a] {x, y}\n[b] {zz}\n[c] {q, w}\n'
def hdr(h, base=SETS, under=''): return base + '[h] %s\n%s' % (h, under)
H = lambda h, *e: case(hdr(h), ('header', '[h] ' + h) + e)
for h in ['? a', '! a', 'a uppercase only', 'a lowercase capitalize mirror double deaccent', 'a sha256 md5 sha1 sha512 uppercase()',
          'a swapcase leet', 'a swapcase(1) leet(1, 2)', 'a leet(all) swapcase(all)', 'a rotate(1) rotate(all) rotate(len / 2) rotate (-2) rotate(+1)', 'a repeat(2) repeat(2, 3) repeat(2, len)',
          'a substring(2) substring(1, 3) left(2, all) right(1) left(len - 1)', 'a interleave(2, "-") interleave(len, *)', 'a pad(5, 0) pad(-3, x) pad(len + 2, "#")',
          'a remove(1) remove(0, 2) remove(all) remove(1, len)', 'a swap(1) swap(1, 2) swap(1, 2, 3) swap(1, 2, len)', 'a change(1, {0, 1}) change(1, 2, c) insert(1, {z, w}) insert(1, 2, c)',
          '{p, q} change(1, (c union {e}))', 'a replace({x => 1}) replace(1, {x => }) replace(all, {x => z, y => w}) replace(1, 2, {"x" => "a b"})',
          'a classes(V = in {x}, O = pos % 2 = 1) units("-") extract(count(in V) = 1) drop(count(in O) >= 1)',
          'cross(a, b?, floating(a), {p, q}, (a uppercase))', 'permute(a, b, {c})', 'cross(a, a?, a?)', 'cross(floating(a)?, b ?, floating( b ))',
          'range(1, 3)', 'range(a, e, 2)', 'range(08, 11)', 'range(01, 9) uppercase', 'range(-02, 01)', 'dates(2024-01-30, 2024-02-02, DD/MM)', 'dates(2024-01-01, 2024-01-15, {DD, D-MM}, 7)',
          'file(words.txt) uppercase', 'text(words.txt, max = 4, min = 2, boundaries = words, max_words = 2, views = {flow, exact})',
          'pick 2 from a', 'pick 2 from a with replacement', 'pick range(1, 2) from cross(a, b)', 'pick {1, 2} from (a union b)', 'pick 2 from a union b', 'pick 1 from distinct(a union a)',
          'pick 2 from a with replacement union b', 'pick 2 from (a uppercase) union b', 'pick 2 from(a union b)',
          'a union b', '{q, r} union a', 'a union cross(a, b)', 'cross(a, b) union a', 'distinct(a union b)', 'a union {z} union (b where len > 1)', 'distinct({p, p, q})',
          '(a union b) union (a uppercase)', '( a  union b )', 'a union(b)', 'a where(len > 1) uppercase', 'a where len > 1', 'a uppercase where(in {X}) reverse', '(a where(len > 1)) union b',
          '{p, q}', '{p} union {q}', 'a',
          '[a] union [b]', 'pick 2 from [a]', 'cross([a], [b]?)', 'a change(1, [c])',                                      # RL1: [name] is a name everywhere
          'pick 2 from {a, b, a, c}', 'cross({p, p, q}, a)', '{}', '{""}', 'cross(a, {})',                                 # RL13 (a list keeps what is written), RL10, RL15
          'pick range(1, 2) from a union b', '? (a)', 'a units("-") classes(V = in {x}) extract(count(in V) = 1)']:   # RL17
    H(h, S)
case(hdr('[reverse]', base=SETS + '[reverse] {q}\n'), ('header', '[h] [reverse]', S))                     # RL16: the set called like a function is written in brackets
case(hdr('[reverse] union a', base=SETS + '[reverse] {q}\n'), ('header', '[h] [reverse] union a', S))
case(hdr('reverse {ab}', base=SETS + '[reverse] {q}\n'), ('header', '[h] reverse {ab}', S))        # the word is the function, whatever is declared
case(hdr('a interleave(1, "#")'), ('header', '[h] a interleave(1, "#")', S))                                  # A4: a text argument is read as an element of a list
for h in ('cross(a, cross(b, a))', 'pick 2 from range(1, 3)', 'a union range(1, 3)', 'range(1, 3) union a', 'cross(dates(2024-01-01, 2024-01-02, DD), a)'):
    case(hdr(h), ('header', '[h] ' + h, S))                                                                 # I9: a call where a set goes is a set
# the checks of a header, at the item; also those that today's reader made after the header (two sources, extract without classes); tail and separator are
# no longer words of the header (L11): a name, so a second source
for h, msg, tok in [('a only', "'only' must come right after a function", 'only'), ('a where(len > 1) only', "'where' does not accept only", 'only'),
                    ('a uppercase only ONLY', "'only' is written once, right after the function", 'ONLY'), ('a uppercase(1)', "'uppercase' takes no arguments", 'uppercase'),
                    ('a floating(x)', 'syntax error', 'floating'), ('a leet(1, 2, 3)', "'leet': wrong number of arguments", 'leet'),
                    ('a rotate', "'rotate' takes its arguments in parentheses", 'rotate'), ('a rotate(0)', "'rotate': expected a nonzero integer", 'rotate'),
                    ('a rotate(1, 2)', "'rotate': wrong number of arguments", 'rotate'), ('a rotate(99999999999)', "'rotate': the number 99999999999 is too large", '9999'),
                    ('a repeat(1)', 'repeat: the number of repetitions must be from 2 to 100', 'repeat'), ('a repeat(3, 2)', 'repeat: the number of repetitions must be from 2 to 100', 'repeat'),
                    ('a substring(1, 2, 3)', "'substring': wrong number of arguments", 'substring'),
                    ('a left(0)', 'left: the length must be >= 1, and min <= max', 'left'), ('a right(3, 2)', 'right: the length must be >= 1, and min <= max', 'right'),
                    ('a left(1, 2, 3)', "'left': wrong number of arguments", 'left'), ('a interleave(1, "")', 'interleave(K, TEXT): TEXT must not be empty and K must be at least 1', 'interleave'),
                    ('a pad(5, ab)', 'pad(N, CHAR): CHAR must be exactly one character', 'pad'),
                    ('a pad(5000, 0)', 'pad(N, CHAR): N goes from 1 to 4096', 'pad'), ('a remove(0)', "'remove': the maximum number of changes must be at least 1 (found 0)", '0'),
                    ('a remove(3, 1)', "'remove': expected min <= max and max >= 1 (found 3, 1)", '3'), ('a remove(1, 2, 3)', "'remove': wrong number of arguments", 'remove'),
                    ('a swap(1, 2, 0)', 'swap: maxdistance must be >= 1', 'swap'), ('a change(1)', "'change': wrong number of arguments", 'change'),
                    ('a change(1, {ab})', "'change': each element of the list must be ONE character (found \"ab\")", 'ab}'), ('a insert(9, {z})', 'insert: at most 8 characters can be inserted', 'insert'),
                    ('a insert(1, all, {z})', "'insert': 'all' is not accepted", 'insert'), ('a replace(x)', 'line 4, column 15: syntax error', 'x)'),
                    ('a replace(1, 2, 3, {x => y})', "'replace': wrong number of arguments", 'replace'), ('a classes()', "'classes': wrong number of arguments", 'classes'),
                    ('cross()', "'cross': wrong number of arguments", 'cross'), ('cross(a, upper(b))', 'line 4, column 14: syntax error', 'upper(b'),
                    ('a cross(a, b)', 'syntax error', 'cross'),
                    ('cross(a, a) without replacement', 'syntax error', 'without'), ('range(3, 1)', "'range': the end is before the start", 'range'),
                    ('range(1, 2, foo = 1)', 'line 4, column 17: syntax error', 'foo'), ('range(1)', "'range': wrong number of arguments", 'range'),
                    ('range(1, 9, pad = 2)', 'line 4, column 17: syntax error', 'pad'),     # H6: no message of its own for the old form
                    ('range(ab, 3)', "'range': the bounds are two integers or two characters", 'range'), ('dates(2024-01-01, 2024-01-02)', "'dates': wrong number of arguments", 'dates'),
                    ('dates(2024-02-30, 2024-03-01, DD)', "'dates': a bound is not a date YYYY-MM-DD that exists", 'dates'), ('file(a.txt) file(b.txt)', 'syntax error', 'file(b'),
                    ('file(a, b)', "'file': wrong number of arguments", 'file'), ('text(a.txt)', "'text' has no max", 'text'), ('text(a.txt, max = 2, views = {fast})', 'line 4, column 35: syntax error', 'fast'),
                    ('file(a.txt) pick 2 from a', 'syntax error', 'pick'), ('pick 2 from a file(a.txt)', 'syntax error', 'file'),
                    ('union a', 'line 4, column 5: syntax error', 'union'), ('a union', 'line 4, column 7: syntax error', 'union'), ('a b', 'syntax error', 'b'),
                    ('a {z}', 'syntax error', '{'), ('{z} a', 'syntax error', 'a'),
                    ('foo(1)', 'line 4, column 5: syntax error', 'foo'), ('a d', 'syntax error', 'd'),
                    ('distinct', "'distinct' takes its arguments in parentheses", 'distinct'),
                    ('cross(a, b) file(a.txt)', 'syntax error', 'file'),
                    ('a extract(count(in V) = 1)', 'extract and drop need classes(...) in the same header', 'extract'), ('(a floating)', 'syntax error', 'floating'),
                    ('(a floating) union b', 'syntax error', 'floating'), ('cross(a, (a floating))', 'syntax error', 'floating'),
                    ('(b union (a ?))', 'line 4, column 17: syntax error', '?'), ('cross(a, b) range(1, 2)', 'syntax error', 'range'),
                    ('{x} pick 2 from a', 'syntax error', 'pick'), ('{x} tail', 'syntax error', 'tail'),
                    ('a separator', 'syntax error', 'separator'), ('a units("")', 'units: the separator is empty', 'units'),
                    ('{a, }', 'syntax error', '}'), ('pick 2 from crss(a)', 'line 4, column 17: syntax error', 'crss'),
                    ('"a" union b', 'syntax error', '"a"'),                    # RL1
                    ('pick 1 from "a"', 'syntax error', '"a"'), ('cross("a", b)', 'syntax error', '"a"'), ('a change(1, "b")', 'syntax error', '"b"'),
                    ('reverse union a', 'line 4, column 13: syntax error', 'union'), ('a union reverse', 'line 4, column 13: syntax error', 'reverse'),   # RL16
                    ('<1> uppercase', 'line 4, column 5: syntax error', '<1>'),
                    ('[<1>] uppercase', 'line 4, column 6: syntax error', '<1>]'), ('cross(a, [1a])', 'line 4, column 15: syntax error', '1a]'),      # M2a-c, M2b3-c
                    ('a change(1, <1>)', 'line 4, column 17: syntax error', '<1>'), ('a remove 1', "'remove' takes its arguments in parentheses", 'remove')]:
    case(hdr(h), ('header', '[h] ' + h, 'err', (msg, tok, 4)))
case(hdr('a remove(1,\n  2) uppercase(1)'), ('header', '[h] a remove(1, 2) uppercase(1)', 'err', ("'uppercase' takes no arguments", 'uppercase', 4)))   # a header on two lines: its first line

CONDS = ('where', 'cross_where', 'union_where', 'filters', 'pick_where', 'sep_at', 'classes', 'counts', 'int', 'header')
def check_cond(text, kind, unit, verdict, detail):
    rc, out, msg = dump_of(text); key = digest(text)
    if verdict == 'same':
        if rc != 0: fail('%s %r: expected it to be accepted, got %r' % (kind, unit, ' | '.join(msg) or rc)); return
        newgold[key] = digest(out)
        if not REGEN and golden.get(key) != newgold[key]: fail('%s %r: the structures are not those of %s (%s)' % (kind, unit, os.path.basename(GOLDEN), 'no digest' if key not in golden else 'another digest'))
        return
    m, tok, line = detail
    if rc == 0 or not msg: fail('%s %r: expected an error, the file is accepted' % (kind, unit)); return
    m = re.sub(r'^line \d+, column \d+: ', '', m)                                                        # (the place is checked below, with the token)
    if m not in '\n'.join(msg): fail('%s %r: the message %r does not say %r' % (kind, unit, msg, m))
    at = re.match(r'sets: line (\d+)(, column (\d+))?:', msg[0])                                       # A7: the line, and the column in the line of the file, shown whole under the message
    if not at or int(at.group(1)) != line: fail('%s %r: the message is not at line %d: %r' % (kind, unit, line, msg[0]))
    if tok is not None:
        mark = [i for i, l in enumerate(msg) if l.strip() == '^']
        shown = msg[mark[-1] - 1][2:] if mark and mark[-1] else None; whole = text.split('\n')[line - 1].replace('\t', ' ')
        if shown is None or unit not in shown or not shown.startswith(whole.rstrip()): fail('%s %r: the line of the file (%r) and its mark are not under the message: %r' % (kind, unit, whole, msg)); return
        col, want = msg[mark[-1]].index('^') - 1, shown.rfind(unit) + unit.find(tok) + 1
        if col != want or not at or not at.group(3) or int(at.group(3)) != want: fail('%s %r: the mark is at column %d (the message says %s), expected %d (%r)' % (kind, unit, col, at and at.group(3), want, tok))
def check_case(text, exp):
    for kind, unit, verdict, detail in [e + (None,) * (4 - len(e)) for e in exp]: check_cond(text, kind, unit, verdict, detail)
for text, exp in C: check_case(text, exp)
ncases = sum(len(e) for _, e in C)
if REGEN:
    with open(GOLDEN, 'w', encoding='utf-8') as f:
        f.write('# tests/t_bind.py: for every hand-written condition or header that is accepted, the digest of its sets text and the digest of what --parse-dump prints for it\n')
        for k in sorted(newgold): f.write('%s %s\n' % (k, newgold[k]))

shutil.rmtree(WORK, ignore_errors=True)

print('t_bind: %d hand-written expectations in %d files' % (ncases, len(C)))
for f in fails[:40]: print('FAIL ' + f)
if len(fails) > 40: print('... %d more' % (len(fails) - 40))
print('t_bind: %s (%d failures)' % ('OK' if not fails else 'FAILED', len(fails)))
sys.exit(1 if fails else 0)
