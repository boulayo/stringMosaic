#!/usr/bin/env python3
# Usage: python3 tests/t_expr.py <stringmosaic> [SEED] [N]
# The grammar of docs/LANGUAGE.md § A, on what it means:
#   1. random conditions (SEED, default 7; N, default 1500) on the text of an element: the precedence of the operators, the signs, the calculations, case, in, like, count; each one is
#      written with random spaces, capitals and extra parentheses, and must keep the words that a Python model of the same expression keeps;
#   2. syntax errors: the one message, its line and its column, the text and the '^' under the column.
import concurrent.futures, math, os, random, re, subprocess, sys, tempfile
PROG = os.path.abspath(sys.argv[1]); SEED = int(sys.argv[2]) if len(sys.argv) > 2 else 7; NRAND = int(sys.argv[3]) if len(sys.argv) > 3 else 1500
fails = []; WORK = tempfile.TemporaryDirectory(prefix='t_expr_')
def run(k, text):                                                   # the file k: (exit code, the candidates, the lines of the messages)
    p = os.path.join(WORK.name, '%d.txt' % k); open(p, 'w', encoding='utf-8').write(text)
    r = subprocess.run([PROG, p, '--list', '1000', '--quiet', '--threads', '1'], capture_output=True, text=True, encoding='utf-8', timeout=100); os.remove(p)
    return r.returncode, r.stdout.split('\n')[:-1], r.stderr.split('\n')[:-1]
def run_all(texts):
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 1) as ex: return list(ex.map(run, range(len(texts)), texts))

# ---- 1. random conditions: an expression is (precedence, its tokens, its value on the word w as a Python function); a condition is worth 1 or 0
R = random.Random(SEED); WORDS = ['a', 'b7', 'abc', 'Kab', 'x-y-z', 'aaaaaaa', '12', 'ba9c8d7e6f5']
KW = lambda w: R.choice([w, w.upper(), w.capitalize()]) if R.random() < 0.3 else w
MAXV = 10 ** 15
def cap(v): return max(-MAXV, min(MAXV, v))
def div(a, b): return 0 if b == 0 else int(math.copysign(abs(a) // abs(b), a * b)) if a else 0
def power(a, b):
    if b < 0: return 0 if abs(a) != 1 else 1 if a == 1 or b % 2 == 0 else -1
    return cap(a ** (b if b < 60 else 60 + b % 2)) if abs(a) > 1 else a ** b
ARITH = {'+': (5, lambda a, b: cap(a + b)), '-': (5, lambda a, b: cap(a - b)), '*': (6, lambda a, b: cap(a * b)), '/': (6, div), '%': (6, lambda a, b: a - div(a, b) * b if b else 0), '^': (7, power)}
TESTS = {'=': lambda a, b: a == b, '!=': lambda a, b: a != b, '<': lambda a, b: a < b, '<=': lambda a, b: a <= b, '>': lambda a, b: a > b, '>=': lambda a, b: a >= b}
SETS = [('{a, b}', 'ab'), ('digits', '0123456789'), ('{range(0, 7)}', '01234567'), ('range(a, c)', 'abc'), ('(digits union {x})', '0123456789x'), ('vowels', 'aeiou')]
def paren(e, minp): return ['('] + e[1] + [')'] if e[0] < minp or R.random() < 0.08 else e[1]
def calc(d): e = number(d); return e if len(e) == 3 else (5, e[1] + ['+', '0'], e[2])         # after case, then and else: a number, not a condition alone
def number(d):
    k = R.random()
    if d <= 0 or k < 0.3:
        if R.random() < 0.5: v = R.randint(0, 12); return 9, [str(v)], lambda w: v
        c = R.random()
        if c < 0.6: return 9, [KW('len')], len
        s, cs = R.choice(SETS); neg = R.random() < 0.2
        return 9, [KW('count') + '('] + ([KW('not')] if neg else []) + [KW('in'), s, ')'], lambda w: sum((c in cs) != neg for c in w)
    if k < 0.75:
        o = R.choice(list(ARITH)); p, f = ARITH[o]; a, b = number(d - 1), number(d - 1)
        return p, paren(a, p) + [o] + paren(b, p + 1), lambda w: f(a[2](w), b[2](w))
    if k < 0.85: a = number(d - 1); return 8, ['-'] + paren(a, 8), lambda w: -a[2](w)
    if k < 0.9: a = number(d - 1); return 9, [KW('abs') + '('] + a[1] + [')'], lambda w: abs(a[2](w))
    if R.random() < 0.5: c = cond(d - 1); return 9, ['('] + c[1] + [')'], lambda w: int(c[2](w)), 1                                # a condition is a number
    c, a, b = cond(d - 1), calc(d - 1), calc(d - 1)
    if R.random() < 0.6: return 9, [KW('case'), KW('when')] + c[1] + [KW('then')] + a[1] + [KW('else')] + b[1] + [KW('end')], lambda w: a[2](w) if c[2](w) else b[2](w)
    x, v = calc(d - 1), R.randint(0, 4)
    return 9, [KW('case')] + x[1] + [KW('when'), str(v), KW('then')] + a[1] + [KW('else')] + b[1] + [KW('end')], lambda w: a[2](w) if x[2](w) == v else b[2](w)
def cond(d):
    k = R.random()
    if d > 0 and k < 0.4:
        o = R.choice(['or', 'and']); p = 1 if o == 'or' else 2; a, b = cond(d - 1), cond(d - 1)
        return p, paren(a, p) + [KW(o)] + paren(b, p + 1), (lambda w: a[2](w) or b[2](w)) if o == 'or' else (lambda w: a[2](w) and b[2](w))
    if d > 0 and k < 0.55: a = cond(d - 1); return 3, [KW('not')] + paren(a, 3), lambda w: not a[2](w)
    if k < 0.85: o = R.choice(list(TESTS)); f = TESTS[o]; a, b = number(d - 1), number(d - 1); return 4, paren(a, 5) + [o] + paren(b, 5), lambda w: f(a[2](w), b[2](w))
    if k < 0.92:
        a = number(d - 1); v = R.sample(range(13), 3); neg = R.random() < 0.4
        return 4, paren(a, 5) + ([KW('not')] if neg else []) + [KW('in'), '{%d, %d, %d}' % tuple(v)], lambda w: (a[2](w) in v) != neg
    if k < 0.97: q = R.choice(['a%', '%b%', '_', '%7%', '%']); r = re.compile(q.replace('%', '.*').replace('_', '.')); return 4, [KW('like'), '"%s"' % q], lambda w: bool(r.fullmatch(w))
    b = R.random() < 0.5; return 9, [KW('true' if b else 'false')], lambda w: b
def join(toks):                                                                     # with random spaces: at least one where two words would join, or two signs
    out = ''
    for t in toks:
        need = out and ((out[-1].isalnum() or out[-1] == '"') and (t[0].isalnum() or t[0] == '"') or out[-1] in '=<>!' and t[0] in '=<>')
        out += ' ' * R.choice([1, 1, 2] if need else [0, 0, 1, 2]) + t
    return out.strip()
rnd = [cond(R.randint(1, 4)) for _ in range(NRAND)]; texts = ['[w] {%s} where %s\n' % (', '.join(WORDS), join(c[1])) for c in rnd]; some = 0
for c, t, (rc, got, msg) in zip(rnd, texts, run_all(texts)):
    want = [w for w in WORDS if c[2](w)]; some += 0 < len(want) < len(WORDS)
    if rc or got != want: fails.append('%s\n    expected %s\n    got      %s %s' % (t.strip(), want, got, msg[:1]))

# ---- 2. syntax errors: (start, text, column): the one message of a text that does not follow the grammar, at the place where the reading stops (a bracket or a quote never closed:
# where it opens). 'expr': a condition after where; 'set': the text after [h]; 'renders': a line of [@renders]
E = [
    ('expr', 'a = b = c', 7),
    ('expr', 'x && y', 3),                                     # no message of its own for an old form
    ('expr', 'x || y', 3),
    ('expr', '!x', 1),
    ('expr', 'if len > 3 then 1', 4),                        # if is a name like any other
    ('expr', 'len >', 6),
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
HEAD = {'expr': '[h] w where ', 'set': '[h] ', 'renders': '', 'file': ''}; BEFORE = {'renders': '[a] {x}\n[@renders]\n', 'expr': '[w] {x}\n'}
texts = [BEFORE.get(st, '') + HEAD[st] + tx + '\n' for st, tx, _ in E]
for (st, tx, col), t, (rc, _, msg) in zip(E, texts, run_all(texts)):
    line = HEAD[st] + tx; col += len(HEAD[st]); nl = t.count('\n')
    a = col - 60 if col > 90 else 1                                                  # a long text is shown from 60 characters before the place, 100 characters (lx_mark)
    want = ['sets: line %d, column %d: syntax error' % (nl, col), ('  ...' if a > 1 else '  ') + line[a - 1:a + 99] + ('...' if len(line) > a + 99 else ''), '  ' + ' ' * (col - a + (3 if a > 1 else 0)) + '^']
    if rc != 2 or msg != want: fails.append('%s %r:\n    expected %s\n    got      %s' % (st, tx, want, msg))
for m in fails[:30]: print('FAIL ' + m)
print('t_expr: %d random conditions (seed %d; %d keep some words and not others), %d syntax errors: %s' % (len(rnd), SEED, some, len(E), 'ok' if not fails else '%d failures' % len(fails)))
sys.exit(1 if fails else 0)
