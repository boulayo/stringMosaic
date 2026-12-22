#!/usr/bin/env python3
# Usage: python3 tests/t_ast.py <stringmosaic> [SEED] [N]
# The syntax tree of the sets language (mosaic_ast.h, the grammar of docs/LANGUAGE.md § A), through the hidden option  stringmosaic --parse-ast FILE :
#   1. hand-written texts, every form of the grammar: the tree (an S-expression) and the canonical text that the parser must give ('set': a set, given to the tool as the file [h] SET);
#   2. random trees (SEED, default 7; N trees, default 1500): each one is written with random spaces, capitals, quotes and extra parentheses, and the parser must give
#      back exactly that tree (the precedence of the operators, the prefixes, the calls with their special arguments, the lists, the sets in parentheses, the headers);
#   3. for every text accepted, the canonical text must read again as the same tree (the tool checks it: "roundtrip: ok");
#   4. syntax errors: the one message, its line and its column, the text and the '^' under the column.
import os, sys, random, subprocess, tempfile
PROG = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 7; NRAND = int(sys.argv[3]) if len(sys.argv) > 3 else 1500
fails = []
def fail(msg): fails.append(msg)

def run(cases):                                                     # cases: [(start, text)] -> one block per case: ('ok', tree, canon, rt) or ('error', [lines])
    work = tempfile.mkdtemp(prefix='t_ast_'); path = os.path.join(work, 'in.txt')
    with open(path, 'w', encoding='utf-8') as f:
        for st, tx in cases: f.write('file [h] %s\n' % tx if st == 'set' else '%s %s\n' % (st, tx))
    p = subprocess.run([PROG, '--parse-ast', path], capture_output=True)
    os.remove(path); os.rmdir(work)
    blocks = [b.split('\n') for b in p.stdout.decode('utf-8').replace('\r\n', '\n').split('\n\n') if b.strip()]   # (\r\n: the tool on Windows)
    if len(blocks) != len(cases): fail('--parse-ast gave %d blocks for %d texts (exit code %d)' % (len(blocks), len(cases), p.returncode)); return [None] * len(cases), p.returncode
    out = []
    for (st, tx), b in zip(cases, blocks):
        if b[0] == 'ok':
            tree, canon, rt = b[1][len('tree: '):], '\n'.join(b[2:-1])[len('canon: '):], b[-1][len('roundtrip: '):]
            if st == 'set' and tree.startswith('(file (decl [h] ') and canon.startswith('[h] '): tree, canon = tree[len('(file (decl [h] '):-2], canon[4:]
            out.append(('ok', tree, canon, rt))
        else: out.append(('error', b[1:]))
    return out, p.returncode

# ---- 1. hand-written: (start, text, tree, canonical text or None = the same text)
H = [
    # expressions: values, names, precedence, prefixes
    ('expr', '12', '#12', None),
    ('expr', '-2', '(neg #2)', None),
    ('expr', '+1', '#1', '1'),                                                                          # D2: +N is the number
    ('expr', 'len >= 4 and len <= 12', '(and (>= len #4) (<= len #12))', None),
    ('expr', 'len * 2 + 1 > 5', '(> (+ (* len #2) #1) #5)', None),
    ('expr', '(len + 1) * 2', '(* (+ len #1) #2)', None),
    ('expr', '(0 - len) / 2 = -2', '(= (/ (- #0 len) #2) (neg #2))', None),
    ('expr', 'a - b - c', '(- (- a b) c)', None),
    ('expr', 'a - (b - c)', '(- a (- b c))', None),
    ('expr', 'not len > 3 or like "a%"', '(or (not (> len #3)) (like - "a%"))', None),
    ('expr', 'not (a or b) and c', '(and (not (or a b)) c)', None),
    ('expr', 'NOT IN {x} AND LIKE "y%"', '(and (not (in - (list bare"x"))) (like - "y%"))', 'not in {x} and like "y%"'),     # D3: the words in any case
    ('expr', 'x = 1', '(= x #1)', 'x = 1'),
    ('expr', '(name = cat) * 5', '(* (= name cat) #5)', None),
    ('expr', '(a = b) = c', '(= (= a b) c)', None),
    ('expr', 'true and not false', '(and true (not false))', None),
    ('expr', 'value(a) = value(b)', '(= (call value a) (call value b))', None),
    ('expr', '-2 ^ 2 + 2 * 3 ^ 2 ^ len', '(+ (^ (neg #2) #2) (* #2 (^ (^ #3 #2) len)))', None),                  # L58: ^ above *, below the minus in front, left associative
    ('expr', 'x not in {a, b}', '(notin x (list bare"a" bare"b"))', None),
    ('expr', 'value in faces', '(in value faces)', None),
    ('expr', 'in [bad words]', '(in - [bad words])', None),                                            # RL1: [name] is a name
    ('expr', 'in a - 1', '(- (in - a) #1)', '(in a) - 1'),                                             # SL9: the hyphen is always the minus
    ('expr', 'len-1 > 0', '(> (- len #1) #0)', 'len - 1 > 0'),                                          # RL5: where a calculation goes it is the minus
    ('expr', 'in (b union (c union {z}))', '(in - (group (header b union (group (header c union (list bare"z"))))))', None),   # D1
    ('expr', 'in vowels', '(in - vowels)', None),
    ('expr', 'in (a union b uppercase) and len > 1', '(and (in - (group (header a union b uppercase))) (> len #1))', None),   # SL9: after in, one operand
    ('expr', 'count(in (letters uppercase)) >= 2', '(>= (call count (in - (group (header letters uppercase)))) #2)', None),
    ('expr', 'in (a where len > 1 and len < 4) or x', '(or (in - (group (header a (where (and (> len #1) (< len #4)))))) x)', None),
    ('expr', 'in (pick 2 from p union q)', '(in - (group (header (pick #2 p) union q)))', None),                                 # RL6: the binder knows the categories
    ('expr', 'in {range(7, 9)}', '(in - (list (call range #7 #9)))', None),                             # D1
    ('expr', 'pos in range(1, 3)', '(in pos (call range #1 #3))', None),
    ('expr', 'name like "a%" and name matches "^\\d+$"', '(and (like name "a%") (matches name "^\\d+$"))', None),
    ('expr', 'like "it\\\'s"', '(like - "it\\\'s")', None),
    ('expr', 'x = "say \\"hi\\""', '(= x "say \\"hi\\"")', None),
    ('expr', 'interleave = "#"', '(= interleave "#")', None),                                         # D5: '#' in quotes is a character
    ('expr', 'count([like] = 1) >= 1', '(>= (call count (= [like] #1)) #1)', None),                   # RL9: a reserved word is never a name, [like] is the name
    ('expr', 'count = 1 and sum + 1 > n', '(and (= count #1) (> (+ sum #1) n))', None),                # RL9: a function is the function only when '(' follows
    ('expr', 'count  ( in x) > len (y)', '(> (call count (in - x)) (call len y))', 'count(in x) > len(y)'),           # and spaces may come before the '(' (as in SQL)
    # calls and their special arguments
    ('expr', 'count(in vowels) = 1', '(= (call count (in - vowels)) #1)', None),
    ('expr', 'a not like "x%" and b not matches "^y"', '(and (notlike a "x%") (notmatches b "^y"))', None),                # L33
    ('expr', 'COUNT (IN x) > 0', '(> (call count (in - x)) #0)', 'count(in x) > 0'),
    ('expr', 'count(*) in {0, 2, 4}', '(in (call count) (list bare"0" bare"2" bare"4"))', None),
    ('expr', 'count(in {a, e} or in range(0, 9)) - count(not in vowels)', '(- (call count (or (in - (list bare"a" bare"e")) (in - (call range #0 #9)))) (call count (not (in - vowels))))', None),
    ('expr', 'count(DISTINCT value, suit = h) = 2', '(= (call count (distinct value) (= suit h)) #2)', 'count(distinct value, suit = h) = 2'),
    ('expr', 'sum(case value when J then 10 when Q then 10 else 0 end) <= 30', '(<= (call sum (case value (when J #10) (when Q #10) (else #0))) #30)', None),
    ('expr', 'CASE WHEN len > 2 THEN 1 ELSE 0 END = 1', '(= (case - (when (> len #2) #1) (else #0)) #1)', 'case when len > 2 then 1 else 0 end = 1'),
    ('expr', 'count(case suit when h then red else black end = red) = 2', '(= (call count (= (case suit (when h red) (else black)) red)) #2)', 'count(case suit when h then red else black end = red) = 2'),
    ('expr', 'count(a, b, pos(b) = pos(a) + 1 and value(a) = value(b)) = 0', '(= (call count a b (and (= (call pos b) (+ (call pos a) #1)) (= (call value a) (call value b)))) #0)', None),
    ('expr', 'ascending(value, segment, strict, where suit != b)', '(call ascending value segment strict (wherearg (!= suit b)))', None),
    ('expr', 'disjoint(value = 7, suit = c, suit = c)', '(call disjoint (= value #7) (= suit c) (= suit c))', None),
    ('expr', 'groups(value, 1+1) = 1', '(= (call groups value (+ #1 #1)) #1)', 'groups(value, 1 + 1) = 1'),     # D2
    ('expr', 'run(value, 3, circular)', '(call run value #3 circular)', None),
    ('expr', 'pattern(B+ R*)', '(call pattern (pat B +) (pat R *))', None),
    ('expr', 'pattern((value in {J, Q, K}) . . (value = A)?)', '(call pattern (pat (in value (list bare"J" bare"Q" bare"K"))) (pat .) (pat .) (pat (= value A) ?))', None),
    ('expr', 'pattern(.* x{1, 2} (y){2,})', '(call pattern (pat . *) (pat x {1,2}) (pat y {2,}))', 'pattern(.* x{1,2} y{2,})'),
    ('expr', 'pattern(..)', '(call pattern (pat .) (pat .))', 'pattern(. .)'),
    ('expr', 'len(name) + bytes(year) > 6 and count(name, in vowels) >= 2', '(and (> (+ (call len name) (call bytes year)) #6) (>= (call count name (in - vowels)) #2))', None),
    # lists: the elements are data
    ('expr', 'in {dark blue, "a,b", don\'t, \\,, range(01, 31, 2)}', '(in - (list bare"dark blue" "a,b" bare"don\'t" bare"\\," (call range #01 #31 #2)))', None),
    ('expr', 'in {A♥, 10♦, città}', '(in - (list bare"A♥" bare"10♦" bare"città"))', None),
    ('expr', 'in {a, ""}', '(in - (list bare"a" ""))', None),
    ('expr', 'count(in {}) = 0', '(= (call count (in - (list))) #0)', None),
    # the sets ('set': the text after [h] in a file; its tree is that of its header)
    ('set', '{a} uppercase remove(1) swap(0, 2, 1)', '(header (list bare"a") uppercase (call remove #1) (call swap #0 #2 #1))', None),
    ('set', '(word where(len <= 4) leet(1)) union (word where(len > 4) lowercase)', '(header (group (header word (where (<= len #4)) (call leet #1))) union (group (header word (where (> len #4)) lowercase)))', '(word where len <= 4 leet(1)) union (word where len > 4 lowercase)'),
    ('set', 'word where not like "x%" and len > 3', '(header word (where (and (not (like - "x%")) (> len #3))))', None),
    ('set', 'word where (len > 3) uppercase', '(header word (where (> len #3)) uppercase)', 'word where len > 3 uppercase'),
    ('set', 'a where(len < 3 or len > 4) and count(in letters) = len', '(header a (where (and (or (< len #3) (> len #4)) (= (call count (in - letters)) len))))', 'a where (len < 3 or len > 4) and count(in letters) = len'),
    ('set', 'a uppercase where len > 1 reverse where len < 9 and in b leet(1)', '(header a uppercase (where (> len #1)) reverse (where (and (< len #9) (in - b))) (call leet #1))', None),   # SL3: a step takes what precedes it
    ('set', 'cross(name, {-}, year?, floating(symbol)?)', '(header (call cross name (list bare"-") (optq year) (optq (call floating symbol))))', None),
    ('set', 'cross((value where not in {K}), suit)', '(header (call cross (group (header value (where (not (in - (list bare"K")))))) suit))', 'cross(value where not in {K}, suit)'),
    ('set', 'cross([v-a], s)', '(header (call cross [v-a] s))', None),                              # SL9
    ('set', 'cross(a uppercase, b union c?, {-})', '(header (call cross (group (header a uppercase)) (optq (group (header b union c))) (list bare"-")))', None),   # G9-m2
    ('set', 'cross(a where len > 1 uppercase, c)', '(header (call cross (group (header a (where (> len #1)) uppercase)) c))', None),
    ('set', '{x} change(1, a union b) insert(1, s where len = 1)', '(header (list bare"x") (call change #1 (group (header a union b))) (call insert #1 (group (header s (where (= len #1))))))', None),
    ('set', 'pick range(3, 4) from cross(value, suit) WITH REPLACEMENT uppercase', '(header (pick (call range #3 #4) (call cross value suit) replacement) uppercase)', 'pick range(3, 4) from cross(value, suit) with replacement uppercase'),
    ('set', 'pick {4, 6} from [my deck]', '(header (pick (list bare"4" bare"6") [my deck]))', None),
    ('set', 'pick 2 from (a union b)', '(header (pick #2 (group (header a union b))))', None),
    ('set', 'pick 2 from a union b', '(header (pick #2 a) union b)', None),                          # SL9: from takes one operand
    ('set', '{x} union file(C:\\my lists\\in.txt) remove(1)', '(header (list bare"x") union (call file raw"C:\\my lists\\in.txt") (call remove #1))', None),
    ('set', 'text("en.txt", max = 5, max_words = 3, views = {flow, exact})', '(header (call text raw"\\"en.txt\\"" (named max #5) (named max_words #3) (named views (list bare"flow" bare"exact"))))', None),
    ('set', 'dates(2024-02-28, 2024-03-01, {"DDMM", D/M})', '(header (call dates raw"2024-02-28" raw"2024-03-01" (list "DDMM" bare"D/M")))', 'dates(2024-02-28, 2024-03-01, {DDMM, D/M})'),   # R5a-a: no quotes where none are needed
    ('set', 'dates(2024-01-01, 2024-01-03, -, 2)', '(header (call dates raw"2024-01-01" raw"2024-01-03" bare"-" #2))', None),   # L56: the format and the step in their place
    ('set', 'x classes([v-a] = in {a}, [my v] = in V)', '(header x (call classes (named [v-a] (in - (list bare"a"))) (named [my v] (in - V))))', None),
    ('set', 'range(01, 31, 2) reverse', '(header (call range #01 #31 #2) reverse)', None),
    ('set', 'range(a, z) union range(!, ~)', '(header (call range a z) union (call range bare"!" bare"~"))', None),
    ('set', 'x classes(V = in {a, e}, N = not in V, A = pos - 1 in V) extract(count(in V) = 2 and count(in N) = all)', '(header x (call classes (named V (in - (list bare"a" bare"e"))) (named N (not (in - V))) (named A (in (- pos #1) V))) (call extract (and (= (call count (in - V)) #2) (= (call count (in - N)) all))))', 'x classes(V = in {a, e}, n = not in V, A = pos - 1 in V) extract(count(in V) = 2 and count(in n) = all)'),
    ('set', 'x classes(V = in vowels) units("-") drop(count(in V) = 1)', '(header x (call classes (named V (in - vowels))) (call units "-") (call drop (= (call count (in - V)) #1)))', None),
    ('set', 'x replace({a => 4, "ss" => ß, x => ""}) change(1, {0, 1}) insert(1, 2, (s union {y}))', '(header x (call replace (table (rule bare"a" bare"4") (rule "ss" bare"ß") (rule bare"x" ""))) (call change #1 (list bare"0" bare"1")) (call insert #1 #2 (group (header s union (list bare"y")))))', 'x replace({a => 4, "ss" => ß, x => ""}) change(1, {0, 1}) insert(1, 2, s union {y})'),
    ('set', 'x pad(5, -) interleave(1, " ") rotate (-1) left(len - count(in digits))', '(header x (call pad #5 bare"-") (call interleave #1 " ") (call rotate (neg #1)) (call left (- len (call count (in - digits)))))', 'x pad(5, -) interleave(1, " ") rotate(-1) left(len - count(in digits))'),
    ('set', 'distinct(a union b) union [bad words] union {x, y}', '(header (call distinct (group (header a union b))) union [bad words] union (list bare"x" bare"y"))', None),
    ('set', 'a union {x} where(len > 1) reverse', '(header a union (list bare"x") (where (> len #1)) reverse)', 'a union {x} where len > 1 reverse'),
    ('set', 'a union cross(a, b) uppercase only', '(header a union (call cross a b) uppercase only)', None),
    # the parts of a source, right after it and in any order; where ... per NAME; the classes
    ('set', 'pick 2 from a where count(*) in {0, 2, 4} per value', '(header (pick #2 a) (where (in (call count) (list bare"0" bare"2" bare"4")) per value))', None),
    ('set', 'pick 2 from a sep {-} with replacement where count(value in {J, Q, K}) >= 1 uppercase', '(header (pick #2 a (sep (list bare"-")) replacement) (where (>= (call count (in value (list bare"J" bare"Q" bare"K"))) #1)) uppercase)', 'pick 2 from a with replacement sep {-} where count(value in {J, Q, K}) >= 1 uppercase'),
    ('set', 'cross(a, b) sep {"", "-", "/"}', '(header (call cross a b (sep (list "" "-" "/"))))', 'cross(a, b) sep {"", -, "/"}'),
    ('set', 'cross(a, b) sep {" / "} at pos in {3, 7} directions both tail {!} reverse', '(header (call cross a b (sep (list " / ") at (in pos (list bare"3" bare"7"))) (directions) (tail (list bare"!"))) reverse)', None),
    ('set', 'cross(a, b) sep {"|"} at pos % 2 = 0 union c', '(header (call cross a b (sep (list "|") at (= (% pos #2) #0))) union c)', None),
    ('set', 'permute(a, b) sep [my seps] at n = 6 and pos = 3', '(header (call permute a b (sep [my seps] at (and (= n #6) (= pos #3)))))', None),
    ('set', 'cross(a, b) sep (s union {"."} uppercase)', '(header (call cross a b (sep (group (header s union (list ".") uppercase)))))', 'cross(a, b) sep (s union {.} uppercase)'),       # G1: a set is written as everywhere
    ('set', 'cross(a, b) sep range(1, 2) at pos = 1', '(header (call cross a b (sep (call range #1 #2) at (= pos #1))))', None),                                          # M1-d
    ('set', 'x classes(V = vowels, O = pos % 2 = 1, [my v] = {a})', '(header x (call classes (named V vowels) (named O (= (% pos #2) #1)) (named [my v] (list bare"a"))))', None),   # G4: NAME = value as in every call
    # a file: a line break (\n) is a space; a name in brackets begins the next set where one is complete, and is the name of a set elsewhere
    ('file', '[a] {x}\\n uppercase\\n\\n[b]! cross(a,\\n[a b])\\n sep [a b]\\n[a b] {-}', '(file (decl [a] (header (list bare"x") uppercase)) (decl! [b] (header (call cross a [a b] (sep [a b])))) (decl [a b] (header (list bare"-"))))', '[a] {x} uppercase\n[b]! cross(a, [a b]) sep [a b]\n[a b] {-}'),
    ('file', '[a] {x} # a comment\\n[@renders]\\nraw\\nsha256 uppercase, base64\\n[b] a', '(file (decl [a] (header (list bare"x"))) (renders (header raw) (header sha256 uppercase) (header base64)) (decl [b] (header a)))', '[a] {x}\n[@renders] raw, sha256 uppercase, base64\n[b] a'),
    # a list of renders (R4c): the functions of a set, and the names of sets
    ('renders', 'sha256 uppercase', '(renders (header sha256 uppercase))', None),
    ('renders', 'raw, rotate (1) interleave(1, "#")', '(renders (header raw) (header (call rotate #1) (call interleave #1 "#")))', 'raw, rotate(1) interleave(1, "#")'),     # D7: a space before '(' as in a set
    ('renders', 'on x', '(renders (header on x))', None),
]
# errors: (start, text, column): the one message of a text that does not follow the grammar, at the place where the reading stops (a bracket or a quote
# never closed: where it opens)
E = [
    ('expr', 'a = b = c', 7),
    ('expr', 'x && y', 3),                                     # no message of its own for an old form
    ('expr', 'x || y', 3),
    ('expr', '!x', 1),
    ('expr', 'if len > 3 then 1', 4),                        # if is a name like any other
    ('expr', 'len > ', 7),
    ('expr', 'count(x', 6),                                                                     # a bracket never closed: where it opens
    ('expr', 'in "bad words"', 4),       # RL1
    ('expr', 'like x', 6),
    ('expr', 'x like y', 8),
    ('expr', 'count(like = 1) >= 1', 12),                       # RL9: like is reserved
    ('expr', 'case = 1', 6),
    ('expr', 'end > 1 or where = 2', 1),
    ('expr', 'x = distinct', 5),
    ('expr', 'in {a, , b}', 8),
    ('expr', 'in {"a"b}', 8),
    ('expr', 'x = "a\\qb"', 7),
    ('expr', 'x = "abc', 5),
    ('expr', 'case when x then 1', 19),
    ('expr', 'a +', 4),
    ('expr', 'città =', 8),                                         # the column counts characters, not bytes
    ('expr', '(' * 210 + 'x' + ')' * 210, 201),
    ('expr', 'in a union b', 6),                                                                # SL9: a set of more words after in is written in parentheses
    ('expr', 'in {a,}', 7),                                                                     # SL20: the empty text is written ""
    ('set', '"bad words" union other', 1),                # RL1
    ('set', 'a | b', 3),
    ('set', '<1> uppercase', 1),                                          # D4: the internal name of a set in parentheses cannot be written
    ('set', 'pick 2 x', 8),
    ('set', 'pick 2 from a uppercase sep {-}', 25),        # SL3: the parts of a source come right after it
    ('set', 'cross(a b, c)', 9),          # RL1/RL7: [a b]
    ('set', 'cross(v-a, s)', 8),          # SL9: [v-a]
    ('set', 'cross(a uppercase union b, c)', 19),   # G9-m2
    ('set', 'where', 1),
    ('set', 'uppercase {a}', 1),            # SL3: the source comes first
    ('set', 'cross(p, p) without replacement', 13),        # without is a name like any other
    ('set', '(a uppercase', 1),
    ('set', '(a {b})', 4),
    ('set', '{x} {y}', 5),                                # G2-b
    ('set', '{x} ?', 5),                                                # SL11: ? is of the components of a cross
    ('set', '{x} uppercase !', 15),
    ('set', 'cross(a, b) uppercase cross(b, a)', 23),
    ('set', 'a reverse union b', 11),
    ('set', 'cross(a) sep -', 14),                                   # L32: a text is written in quotes
    ('set', 'cross(a) sep my seps', 17),
    ('expr', 'in {cross(a, b), x}', 5),     # L43
    ('set', 'range(1, step = 2, 5)', 10),
    ('set', 'x rotate(step = 2) pad(5, n = -)', 10),                                           # G4: a name that is not one of the arguments of the word
    ('set', 'x pad(5, n = -)', 10),
    # A3: the parser stops at the first error, also inside the condition of where, classes(...) and the condition after at
    ('set', 'x where(len > ) uppercase', 15),
    ('set', 'x classes(V = ) reverse', 11),
    ('set', 'x classes(V = in vowels and) reverse', 28),
    ('set', 'x reverse where len > 3 y', 25),
    ('set', 'cross(a) sep {-} at pos =', 26),
    ('set', 'pick 1 from a where count(*) = 1 per', 37),
    ('set', 'cross(a) sep {"-"} x', 20),
    ('file', '{a}', 1),
    ('file', '[a] {x} b', 9),
    ('file', '[a] {x} [@nothing] raw', 9),
    ('renders', 'uppercase on "bad w"', 14),             # RL1
]
cases = [(st, tx) for st, tx, _, _ in H] + [(st, tx) for st, tx, _ in E]
res, rc = run(cases)
i = 0
for st, tx, tree, canon in H:
    r = res[i]; i += 1
    if not r or r[0] != 'ok': fail('%s %r: expected the tree %s, got %s' % (st, tx, tree, r and r[1])); continue
    if r[1] != tree: fail('%s %r: tree\n    expected %s\n    got      %s' % (st, tx, tree, r[1]))
    if r[2] != (canon if canon is not None else tx): fail('%s %r: canonical text %r, expected %r' % (st, tx, r[2], canon if canon is not None else tx))
    if r[3] != 'ok': fail('%s %r: the canonical text %r does not read again as the same tree' % (st, tx, r[2]))
for st, tx, col in E:
    r = res[i]; i += 1
    if not r or r[0] != 'error': fail('%s %r: expected an error, got %s' % (st, tx, r and r[1:3])); continue
    lines = r[1]
    if st == 'set': tx, col = '[h] ' + tx, col + 4
    head = 'line %d, column %d: syntax error' % (i if st == 'expr' else 1, col)
    if lines[0] != head: fail('%s %r: expected "%s", got %r' % (st, tx, head, lines[0]))
    a = col - 60 if col > 90 else 1                                                  # a long text is shown from 60 characters before the place, 100 characters (lx_mark)
    shown = ('  ...' if a > 1 else '  ') + tx[a - 1:a + 99] + ('...' if len(tx) > a + 99 else ''), '  ' + ' ' * (col - a + (3 if a > 1 else 0)) + '^'
    if len(lines) < 3 or tuple(lines[-2:]) != shown: fail('%s %r: the text and the mark under column %d are wrong: %r' % (st, tx, col, lines[-2:]))     # (a message can have more lines)
nhand = i

# ---- 2. random trees, written at random and read back
R = random.Random(SEED)
NAMES = ['x', 'y', 'value', 'suit', 'len', 'pos', 'n', 'a1', 'b_2', 'città', 'K♥', 'Value']
FUNCS = ['count', 'sum', 'groups', 'len', 'max', 'first', 'foo']
KW = lambda w: R.choice([w, w.upper(), w.capitalize()]) if R.random() < 0.3 else w
PREC = {'or': 1, 'and': 2, 'not': 3, 'test': 4, '+': 5, '-': 5, '*': 6, '/': 6, '%': 6, 'neg': 7}
TESTS = ['=', '!=', '<', '<=', '>', '>=']
def text_item():
    c = ''.join(R.choice('abc xyz,{}#') for _ in range(R.randint(0, 5)))
    return ('"%s"' % c, '"%s"' % c)                                                  # (as written, canonical)
def g_name(): return R.choice(NAMES)
def g_set(d):                                                                       # a set where a set goes: (text tokens, dump)
    k = R.random()
    if k < 0.35: n = g_name(); return [n], n
    if k < 0.5: n = R.choice(['bad words', 'a-b', 'x']); return ['[%s]' % n], '[%s]' % n
    if k < 0.75 or d <= 0: return g_list()
    a, da = g_set(d - 1); b, db = g_set(d - 1)
    return ['('] + a + [KW('union')] + b + [')'], '(group (header %s union %s))' % (da, db)
def g_list():
    items = []; dumps = []
    for _ in range(R.randint(0, 3)):
        k = R.random()
        if k < 0.4: w = R.choice(['a', 'dark blue', 'J', '10♦', 'x_1']); items.append(w); dumps.append('bare"%s"' % w)
        elif k < 0.8: t, c = text_item(); items.append(t); dumps.append(c)
        else: a, b = R.randint(0, 9), R.randint(10, 20); items.append('range(%d, %d)' % (a, b)); dumps.append('(call range #%d #%d)' % (a, b))
    return ['{' + ', '.join(items) + '}'], '(list%s)' % ''.join(' ' + x for x in dumps)
def g_expr(d):                                                                      # (precedence, tokens, dump)
    k = R.random()
    if d <= 0 or k < 0.2:
        c = R.random()
        if c < 0.3: v = R.randint(0, 99); return 8, [str(v)], '#%d' % v
        if c < 0.6: n = g_name(); return 8, [n], n
        if c < 0.7: t, cn = text_item(); return 8, [t], cn
        if c < 0.8: b = R.choice(['true', 'false']); return 8, [KW(b)], b
        if c < 0.9: n = g_name(); m = R.choice(['value', 'pos', 'suit']); return 8, [(KW(m) if m == 'pos' else m) + '(', n, ')'], '(call %s %s)' % (m, n)     # L9: value(a), pos(a)
        l, dl = g_list(); return 8, l, dl
    if k < 0.45:
        op = R.choice(['or', 'and', '+', '-', '*', '/', '%'] + TESTS); p = PREC.get(op, 4)
        a = g_expr(d - 1); b = g_expr(d - 1)
        lt = wrap(a, 5 if p == 4 else p); rt = wrap(b, 5 if p == 4 else p + 1)
        return p, lt + [KW(op) if op in ('or', 'and') else R.choice(['=', '='] if op == '=' else [op])] + rt, '(%s %s %s)' % (op, a[2], b[2])
    if k < 0.52: a = g_expr(d - 1); return 3, [KW('not')] + wrap(a, 3), '(not %s)' % a[2]
    if k < 0.58: a = g_expr(d - 1); return 7, ['-'] + wrap(a, 7), '(neg %s)' % a[2]
    if k < 0.68:
        s, ds = g_set(d - 1)
        if R.random() < 0.4: return 4, [KW('in')] + s, '(in - %s)' % ds
        a = g_expr(d - 1); neg = R.random() < 0.4
        return 4, wrap(a, 5) + ([KW('not'), KW('in')] if neg else [KW('in')]) + s, '(%s %s %s)' % ('notin' if neg else 'in', a[2], ds)
    if k < 0.73:
        w = R.choice(['like', 'matches']); t, c = text_item()
        if R.random() < 0.5: return 4, [KW(w), t], '(%s - %s)' % (w, c)
        a = g_expr(d - 1); return 4, wrap(a, 5) + [KW(w), t], '(%s %s %s)' % (w, a[2], c)
    if k < 0.88:
        f = R.choice(FUNCS); args = []; dumps = []; n = R.randint(0, 3)
        if not n and f == 'count': return 8, [KW(f) + '(', '*', ')'], '(call count)'           # L36: count(*), the only call without arguments
        for _ in range(n):
            a = g_expr(d - 1); c = R.random()
            if c < 0.15: args.append([KW('distinct')] + a[1]); dumps.append('(distinct %s)' % a[2])
            elif c < 0.25: args.append([KW('where')] + a[1]); dumps.append('(wherearg %s)' % a[2])
            else: args.append(a[1]); dumps.append(a[2])
        toks = [(KW(f) if f != 'foo' else f) + R.choice(['(', ' ('])]
        for j, a in enumerate(args): toks += ([','] if j else []) + a
        return 8, toks + [')'], '(call %s%s)' % (f, ''.join(' ' + x for x in dumps))
    if k < 0.94:
        subj = R.random() < 0.5; toks = [KW('case')]; dump = '(case'
        if subj:
            s = g_expr(d - 1)
            while s[1][0].lower() == 'in': s = g_expr(d - 1)                       # (case in ...: case would be a name)
            toks += s[1]; dump += ' ' + s[2]
        else: dump += ' -'
        for _ in range(R.randint(1, 2)):
            c = g_expr(d - 1); r = g_expr(d - 1); toks += [KW('when')] + c[1] + [KW('then')] + r[1]; dump += ' (when %s %s)' % (c[2], r[2])
        if R.random() < 0.5: e = g_expr(d - 1); toks += [KW('else')] + e[1]; dump += ' (else %s)' % e[2]
        return 8, toks + [KW('end')], dump + ')'
    els = []; dumps = []
    for _ in range(R.randint(1, 3)):
        c = R.random()
        if c < 0.3: e, de = '.', '.'
        elif c < 0.7: e = de = R.choice(['B', 'R', 'x'])
        else: a = g_expr(d - 1); e = '(' + ' '.join(a[1]) + ')'; de = a[2]
        rep = R.choice(['', '?', '*', '+', '{2}', '{1,3}', '{2,}'])
        els.append(e + rep); dumps.append('(pat %s%s)' % (de, ' ' + rep if rep else ''))
    return 8, [KW('pattern') + '(' + ' '.join(els) + ')'], '(call pattern%s)' % ''.join(' ' + x for x in dumps)
def wrap(e, minp):                                                                  # the tokens of e, in parentheses when its precedence needs them (or at random)
    p, toks, _ = e
    return ['('] + toks + [')'] if p < minp or R.random() < 0.08 else toks
def join(toks):                                                                     # the tokens with random spaces (a space where two words would join)
    out = ''
    for t in toks:
        need = out and (out[-1].isalnum() or out[-1] in '_.♥♦"\'' or ord(out[-1]) > 127) and (t[0].isalnum() or t[0] in '_[{("\'' or ord(t[0]) > 127)
        need = need or (out and out[-1] in '=<>!' and t[0] in '=<>') or (out and out[-1] == '-' and t[0] == '-')
        out += (' ' * R.choice([1, 1, 2]) if need else ' ' * R.choice([0, 0, 1, 2])) + t
    return out.strip()
rcases = []; rwant = []
for _ in range(NRAND):
    if R.random() < 0.8:
        p, toks, dump = g_expr(R.randint(1, 4)); rcases.append(('expr', join(toks))); rwant.append(dump)
    else:                                                                           # a set: the operands joined by union, then the steps
        toks = []; dumps = []
        def item():
            c = R.random()
            if c < 0.3: w = R.choice(['uppercase', 'reverse']); return [w], w
            if c < 0.5: w = 'lowercase'; return [w], w
            if c < 0.75: e = g_expr(2); return [KW('where'), '('] + e[1] + [')'], '(where %s)' % e[2]
            v = R.randint(1, 9); return ['remove(%d)' % v], '(call remove #%d)' % v
        for j in range(R.randint(1, 3)):
            c = R.random()
            if c < 0.3: w = R.choice(['word', '[my-set]']); t, d = [w], w
            elif c < 0.6: t, d = g_list()
            else:
                st, ds = g_set(2)
                t, d = (st, ds) if st[0] == '(' else (['('] + st + [')'], '(group (header %s))' % ds)
            if j: toks.append(KW('union')); dumps.append('union')
            toks += t; dumps.append(d)
        for _ in range(R.randint(0, 2)): t, d = item(); toks += t; dumps.append(d)
        rcases.append(('set', join(toks))); rwant.append('(header %s)' % ' '.join(dumps))
rres, rrc = run(rcases)
nrand_ok = 0
for (st, tx), want, r in zip(rcases, rwant, rres):
    if not r or r[0] != 'ok': fail('random %s %r: refused: %s' % (st, tx, r and r[1])); continue
    if want is not None and r[1] != want: fail('random %s %r:\n    expected %s\n    got      %s' % (st, tx, want, r[1])); continue
    if r[3] != 'ok': fail('random %s %r: the canonical text %r does not read again as the same tree' % (st, tx, r[2])); continue
    nrand_ok += 1
if rc or rrc: fail('--parse-ast exit codes %d %d (a round trip failed)' % (rc, rrc))
for m in fails[:30]: print('FAIL ' + m)
print('t_ast: %d hand-written texts, %d random trees (seed %d): %s' % (nhand, len(rcases), SEED, 'ok' if not fails else '%d failures' % len(fails)))
sys.exit(1 if fails else 0)
