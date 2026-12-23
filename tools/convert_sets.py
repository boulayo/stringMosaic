#!/usr/bin/env python3
"""Rewrites a sets file of StringMosaic 0.17 in the language of 0.18: the same candidates, written with the new rules. It checks nothing: a file that the old version refused is
left as it is where it cannot be read.

    python3 tools/convert_sets.py FILE [FILE...]              the converted text on the standard output
    python3 tools/convert_sets.py --in-place FILE [FILE...]   each file rewritten (the old text in FILE.old)

What it changes:
  * the source comes first, then sep, tail and directions, then the functions and the conditions in the order in which they are applied;
  * the candidates are the elements of the last set: a [candidate] cross(...) is added when the old file did not write it, and a '?' goes there;
  * after in, sep, tail a set made of more than one operand goes in parentheses; a name with a hyphen in brackets;
  * one number is exact: remove(2) is remove(0, 2), leet is leet(0, 1000); 'all' is a big number, and extract(count(in V) = all) is extract(in V);
  * a '"' attached to a letter is written \\";
  * the labels of case are texts in quotes: then red ... end = red is then "red" ... end = "red";
  * in a pattern of matches a letter that is no escape goes without its backslash: "\\babc" is "babc" (and is reported);
  * the number of pieces, n, is pieces: pos = n becomes pos = pieces; a component called pieces, len or bytes is written in brackets in a condition: [len] = 2;
  * what pad and interleave add is a text in quotes: pad(6, 0) becomes pad(6, "0");
  * in a pick a column compared by its place in the list (value >= 10) becomes value in {...}, sum(value) the sum of the places.
What it cannot rewrite is reported on the standard error."""
import re, sys

NAME = re.compile(r'[\w\u0080-\U0010ffff][\w#\u0080-\U0010ffff]*')
SETNAME = re.compile(r'[\w\u0080-\U0010ffff][\w#\u0080-\U0010ffff]*(?:-[\w\u0080-\U0010ffff][\w#\u0080-\U0010ffff]*)*')
TRIVIA = re.compile(r'(?:[ \t\r\n]+|(?:(?<![^ \t\n])|\A)#[^\n]*)*')
SOURCES = {'range', 'dates', 'file', 'text', 'cross', 'permute', 'distinct', 'pick'}
STEPS = set('only uppercase lowercase capitalize swapcase deaccent trim reverse rotate leet md5 sha1 sha256 sha512 interleave pad remove swap change insert replace repeat mirror '
            'double substring left right classes units extract drop where'.split())
EDITS = {'remove': 1, 'swap': 1, 'change': 2, 'insert': 2, 'leet': 1, 'swapcase': 1, 'replace': 2}      # with this number of arguments the count is one number: a maximum
NUMBERS = set('left right substring rotate pad interleave repeat remove swap change insert replace leet swapcase'.split())
COMPUTED = re.compile(r'(?i)(?<![\w"])(len|bytes|count|case)\b')
MANY = '1000'
NOLABEL = {'true', 'false', 'pos', 'n', 'pieces', 'idx', 'len', 'bytes', 'seg', 'spos', 'sn', 'nseg'}      # after then and else: a number, not a label
EVERY = re.compile(r'(?i)count\s*\(\s*(in\s+(?:\[[^\]\n]*\]|[\w\u0080-\U0010ffff#]+))\s*\)\s*=\s*all(?![\w#])')      # in extract and drop: every piece of a class
TEXTUAL = re.compile(r'(?i)\bwhere\b.*\bcount\s*\(', re.S)      # after a pick in its header: a count of the pieces of the text, not of the objects


class Cannot(Exception):
    pass


def plain(raw):
    """an element of a list as a text"""
    r = raw[1:-1] if len(raw) > 1 and raw[0] == '"' and raw[-1] == '"' else raw
    return re.sub(r'\\(u\{([0-9a-fA-F]+)\}|u([0-9a-fA-F]{4})|.)', lambda m: chr(int(m[2] or m[3], 16)) if m[2] or m[3] else {'n': '\n', 'r': '\r', 't': '\t'}.get(m[1], m[1]), r)


def expand(items):
    """the elements of a list with its range(...) written out"""
    out = []
    for r in items:
        m = re.fullmatch(r'(?i)range\s*\(\s*([^\s,]+)\s*,\s*([^\s,]+)\s*(?:,\s*(\d+)\s*)?\)', r)
        if not m: out.append(r); continue
        a, b, k = m[1], m[2], int(m[3] or 1); num = re.fullmatch(r'-?\d+', a) and re.fullmatch(r'-?\d+', b)
        if num and abs(int(b) - int(a)) > 10000: return None
        w = len(a) if num and a[0] == '0' else 0
        if num: out += [str(x).zfill(w) for x in range(int(a), int(b) + 1, k)] if int(a) <= int(b) else [str(x) for x in range(int(a), int(b) - 1, -k)]
        elif len(a) == len(b) == 1: out += [chr(x) for x in range(ord(a), ord(b) + 1, k)]
    return out


class Reader:
    """one piece of the file, read from t at p; every method returns the converted text of what it reads"""

    def __init__(self, conv, t):
        self.c, self.t, self.p, self.cols = conv, t, 0, None
        self.labels = 0; self.comps = set()                            # the components of the crosses read (a component called n is that component, in the conditions of its cross)

    def ws(self):
        m = TRIVIA.match(self.t, self.p); self.p = m.end(); return m[0]

    def word(self):
        m = NAME.match(self.t, self.p); return m[0].lower() if m else ''

    def at(self, s):
        return self.t.startswith(s, self.p)

    def take(self, n):
        s = self.t[self.p:self.p + n]; self.p += n; return s

    def need(self, s):
        if not self.at(s): raise Cannot(self.t[self.p:self.p + 30])
        return self.take(len(s))

    def after(self, k):
        """the next character that is not a space, k characters ahead"""
        m = TRIVIA.match(self.t, self.p + k); return self.t[m.end():m.end() + 1]

    def quoted(self):
        q = self.p + 1
        while self.t[q:q + 1] != '"':
            if q >= len(self.t): raise Cannot('open quotes')
            q += 2 if self.t[q] == '\\' else 1
        return self.take(q + 1 - self.p)

    def pattern(self):
        def one(m):
            if m[1] in 'fv': return {'f': '\\u000c', 'v': '\\u000b'}[m[1]]
            if not re.match('[a-zA-Z0]', m[1]) or m[1] in 'nrtdwsDWS': return m[0]
            self.c.warn("matches: '%s' was the character '%s', and now it is written so" % (m[0], m[1])); return m[1]
        return re.sub(r'\\(.)', one, self.quoted(), flags=re.S)

    def opens(self):
        return self.at('"') and not (self.p and NAME.match(self.t[self.p - 1]))

    def raw(self, stops, esc=True):
        """the text up to a character of stops outside quotes and brackets; a '"' attached to a letter becomes \\" """
        o, d = '', 0
        while self.p < len(self.t):
            ch = self.t[self.p]
            if d == 0 and ch in stops: break
            if self.opens(): o += self.quoted(); continue
            if ch == '\\' and esc: o += self.take(2); continue
            if ch == '#' and (not self.p or self.t[self.p - 1] in ' \t\n'): o += self.ws(); continue
            d += (ch in '({[') - (ch in ')}]')
            o += '\\"' if ch == '"' else ch; self.p += 1
        return o

    def braces(self):
        """a list, or the table of replace; its elements (raw) in self.items"""
        o, items = [self.need('{')], []                                # (joined at the end: a list can have a million elements)
        while True:
            s = self.ws(), self.raw(',}'); o += s
            if s[1].strip(): items.append(re.split(r'\s#', s[1])[0].strip())
            if self.at('}'): break
            o.append(self.need(','))
        self.items = items
        return ''.join(o) + self.take(1)

    # ---- sets
    def cite(self, name):
        self.c.cited.add(name.strip().lower())

    def operand(self):
        """(text, columns of a pick or None)"""
        self.src = None
        if self.at('('):
            o = self.take(1) + self.ws() + self.set()[0] + self.ws() + self.need(')'); self.src = None; return o, None
        if self.at('{'):
            o = self.braces(); self.src = ('list', self.items); return o, None
        if self.at('['):
            m = re.compile(r'\[([^\]\n]*)\]').match(self.t, self.p)
            if not m: raise Cannot('[')
            self.cite(m[1]); self.src = ('name', m[1].strip().lower()); return self.take(len(m[0])), None
        w = self.word()
        if w == 'pick' and self.after(4) not in ('', ')'):
            o = self.take(4) + self.ws() + self.expr() + self.ws()
            if self.word() != 'from': raise Cannot('pick')
            o += self.take(4) + self.ws() + self.operand()[0]; cols = self.src[1] if self.src and self.src[0] == 'cross' else {}
            m = re.compile(r'\s+with\s+replacement\b', re.I).match(self.t, self.p)
            if m: o += self.take(len(m[0]))
            self.src = ('pick',); return o, cols
        if w in SOURCES and self.after(len(w)) == '(':
            return self.call(w), None
        if not w or w in STEPS or w in ('union', 'with'): raise Cannot(self.t[self.p:self.p + 30])
        m = SETNAME.match(self.t, self.p); self.take(len(m[0])); self.cite(m[0]); self.src = ('name', m[0].lower())
        return ('[%s]' % m[0] if '-' in m[0] else m[0]), None

    def set(self):
        """operand { union operand } { step }: (text, whether it is more than one operand)"""
        o, cols = self.operand(); more, q, src = 0, self.p, self.src
        while True:
            g = self.ws()
            if self.word() != 'union': break
            o += g + self.take(5) + self.ws() + self.operand()[0]; more, q, cols, src = 1, self.p, None, None
        self.p = q
        s = self.steps(cols)
        self.src = None if s else src
        return ('(' + o + ')' if cols is not None and TEXTUAL.search(s) else o) + s, more or s != ''

    def steps(self, cols=None):
        o, keep = '', self.cols
        while True:
            q = self.p; g = self.ws(); w = self.word()
            if w not in STEPS: self.p = q; break
            self.cols = cols; o += g + self.step(w)
        self.cols = keep
        return o

    def name(self, w):
        """the word w of a condition"""
        o = self.take(len(w)); mine = w == 'pieces' or w in ('len', 'bytes') and (w in self.comps or w in (self.cols or {}))
        return 'pieces' if w == 'n' and (self.cols is not None or w not in self.comps) else '[%s]' % o if mine else o

    def step(self, w):
        if w == 'where':
            return self.take(5) + self.ws() + self.expr()
        if self.after(len(w)) == '(': return self.call(w)
        o = self.take(len(w))
        return o + '(0, %s)' % MANY if w == 'leet' else o

    def closed(self):
        """a set after in, sep, tail: in parentheses when it is more than one operand"""
        s, more = self.set()
        return '(' + s + ')' if more else s

    def call(self, w):
        o = self.take(len(w)) + self.ws() + self.need('('); a, seps, cols, keep = [], [], {}, self.comps
        if w in STEPS: self.comps = set()
        while True:
            seps.append(self.ws())
            if self.at(')') and not a: break
            a.append(self.arg(w, len(a), cols)); seps[-1:] = [seps[-1]]
            t = self.ws()
            if self.at(')'): seps.append(t); break
            a[-1] += t + self.need(',')
        self.take(1); self.comps = keep
        if w == 'rotate' and [x.strip().lower() for x in a] == ['all']: a = ['0, ' + MANY]
        if w not in ('extract', 'drop', 'classes'): a = [re.sub(r'(?i)^all(?=\s*,?$)', MANY, x) for x in a]
        if w in NUMBERS and any(COMPUTED.search(x) for x in (a[:-1] if w in ('change', 'insert', 'replace') else a)):
            self.c.warn('%s with a computed number: where it is out of range (0, negative, too big) it now has its natural value, and an element that was left out can be there' % w)
        if w in ('extract', 'drop') and a:
            parts = re.split(r'(?i)\s+and\s+', a[0]); every = [m[1] for m in map(EVERY.fullmatch, parts) if m]; more = [p for p in parts if not EVERY.fullmatch(p)]
            if len(every) == 1: a[0] = EVERY.sub(r'\1', a[0])
            elif every: a[0] = ' and '.join([('(%s)' if more else '%s') % ' or '.join(every)] + more)
        if w in EDITS and len(a) == EDITS[w] and a: a[0] = '0, ' + a[0]
        elif w == 'leet' and not a: a = ['0, ' + MANY]; seps = ['', '']
        self.src = ('cross', cols) if w == 'cross' else None
        return o + ''.join(s + x for s, x in zip(seps, a)) + (seps[-1] if len(seps) > len(a) else '') + ')'

    def arg(self, w, i, cols):
        if w in ('cross', 'permute', 'floating'):
            if self.word() == 'floating' and self.after(8) == '(': o = self.call('floating')
            else:
                o = self.set()[0]; s = self.src
                if s and s[0] == 'name': self.comps.add(s[1]); cols[s[1]] = expand(self.c.lists[s[1]]) if s[1] in self.c.lists else None
            q = self.p; g = self.ws()
            if self.at('?'): return o + g + self.take(1)
            self.p = q; return o
        q = self.p
        if w == 'distinct': return self.set()[0]
        if w in ('range', 'dates', 'file', 'text'):
            s = self.raw(',)', esc=w not in ('file', 'text'))
            return re.sub(r'(?i)^(\s*max_words\s*=\s*)all(\s*)$', r'\g<1>' + MANY + r'\2', s)
        if w == 'replace' and self.at('{'): return self.braces()
        if w in ('pad', 'interleave') and i == 1:
            s = self.raw(',)'); x = s.strip(); return s if not x or x[0] == '"' else s.replace(x, '"%s"' % x, 1)
        if w in ('change', 'insert'):
            r = Reader(self.c, self.t); r.p = self.p; r.raw(',)')
            if r.at(')'): return self.set()[0]
        m = re.compile(r'(%s)(\s*=\s*)' % SETNAME.pattern).match(self.t, self.p) if w == 'classes' else None
        head = ('[%s]' % m[1] if '-' in m[1] else m[1]) + m[2] if m else ''; self.p += len(m[0]) if m else 0
        try:
            o = self.expr(); e = self.p; self.ws()
            if self.t[self.p:self.p + 1] not in (',', ')'): raise Cannot('')
            self.p = e; return head + o
        except Cannot:
            self.p = q; return self.raw(',)')

    # ---- conditions and numbers
    def expr(self):
        """the longest expression from here: an operand, an operator, an operand..."""
        v = []                                                         # [kind, text, value]: 'x' operand, 'o' operator, 's' spaces
        while True:
            v += self.prefix(); q = self.p; g = self.ws(); w = self.word()
            m = re.compile(r'(?i)(?:not\s+)?(in|like|matches)(?![\w#])').match(self.t, self.p)
            if m:
                k = m[1].lower(); v += [['s', g, None], ['o', self.take(len(m[0])) + self.ws(), k], ['x', self.closed() if k == 'in' else self.pattern() if k == 'matches' else self.quoted(), None]]
                q = self.p; g = self.ws(); w = self.word()
            m = re.compile(r'<=|>=|!=|==|[=<>+\-*/%^]').match(self.t, self.p)
            if w in ('and', 'or'): op = self.take(len(w))
            elif m and not self.at('=>'): op = self.take(len(m[0]))
            else: self.p = q; break
            v += [['s', g, None], ['o', op, op.lower()], ['s', self.ws(), None]]
        self.places(v)
        return ''.join(x[1] for x in v)

    def prefix(self):
        """an operand with the signs before it"""
        v = []
        while True:
            m = re.compile(r'(?i)(in|like|matches)(?![\w#])').match(self.t, self.p)
            if m:
                k = m[1].lower(); return v + [['o', self.take(len(k)) + self.ws(), k], ['x', self.closed() if k == 'in' else self.pattern() if k == 'matches' else self.quoted(), None]]
            if self.word() == 'not': v.append(['o', self.take(3), 'not'])
            elif self.at('-') or self.at('+'): v.append(['o', self.take(1), 'sign'])
            else: break
            v.append(['s', self.ws(), None])
        return v + [self.primary()]

    def primary(self):
        if self.at('('): return ['x', self.take(1) + self.ws() + self.expr() + self.ws() + self.need(')'), None]
        if self.opens(): s = self.quoted(); return ['x', s, ('text', plain(s))]
        if self.at('{'): return ['x', self.braces(), None]
        if self.at('.'): return ['x', self.take(1), None]
        if self.at('['):
            m = re.compile(r'\[([^\]\n]*)\]').match(self.t, self.p)
            if m: return ['x', self.take(len(m[0])), ('name', m[1].strip().lower())]
        w = self.word()
        if not w or w in ('and', 'or', 'then', 'when', 'else', 'end', 'union', 'where', 'distinct'): raise Cannot(self.t[self.p:self.p + 30])
        if w == 'case':
            o = self.take(4) + self.ws(); labels = self.labels; self.labels = 0
            if self.word() != 'when': o += self.expr() + self.ws()
            while self.word() == 'when':
                o += self.take(4) + self.ws() + self.expr() + self.ws()
                if self.word() != 'then': raise Cannot('case')
                o += self.take(4) + self.ws() + self.result() + self.ws()
            if self.word() == 'else': o += self.take(4) + self.ws() + self.result() + self.ws()
            if self.word() != 'end': raise Cannot('case')
            mine = self.labels; self.labels += labels
            return ['x', o + self.take(3), ('labels', None) if mine else None]
        if self.after(len(w)) != '(' or w.isdigit():
            o = self.name(w); return ['x', o, ('number' if w.isdigit() else 'name', o.lower().strip('[]'))]
        if w == 'range': return ['x', self.call(w), None]
        o = (self.take(len(w)) if w in ('len', 'bytes') and w not in (self.cols or {}) else self.name(w)) + self.ws() + self.take(1) + self.ws(); a, keep = self.p, self.comps
        if w == 'count' and not (self.word() == 'n' and self.after(1) == ','): self.comps = set()
        while not self.at(')'):
            if w == 'count' and self.at('*'): o += self.take(1) + self.ws(); continue
            if self.word() in ('distinct', 'where') and self.after(len(self.word())) not in ('=', ')', ','): o += self.take(len(self.word())) + self.ws()
            o += (''.join(x[1] for x in self.prefix()) if w == 'pattern' else self.expr()) + self.ws()
            if w == 'pattern':
                m = re.compile(r'[?*+]|\{[\d\s,]*\}').match(self.t, self.p); o += (self.take(len(m[0])) if m else '') + self.ws()
                if self.at(','): o += self.take(1) + self.ws()
            elif self.at(','): o += self.take(1) + self.ws()
            elif not self.at(')'): raise Cannot(self.t[self.p:self.p + 30])
        x = self.t[a:self.p].split(',')[0].strip().strip('[]').strip().lower(); one = ',' not in self.t[a:self.p]; self.take(1); self.comps = keep
        if self.cols and x in self.cols and w in ('sum', 'max', 'min'):
            l = self.cols[x]; n = [plain(r) for r in l or []]
            if l is None or w != 'sum' or not one: self.c.warn('%s(%s): it was the place in the list, now it is the number' % (w, x))
            elif n != [str(i + 1) for i in range(len(n))]:
                return ['x', 'sum(case %s %s end)' % (self.t[a:self.p - 1].strip(), ' '.join('when %s then %d' % (quote(r), i + 1) for i, r in enumerate(l))), None]
        return ['x', o + ')', ('name', w) if self.cols and w in self.cols else None]

    def value(self):
        o = self.expr()
        if self.odd(('name', o.strip().lower())): self.c.warn("'%s' as a number: the place in the list, now the number" % o.strip())
        return o

    def result(self):
        """after then and else: a label becomes a text in quotes"""
        o = self.value(); w = o.strip()
        if not NAME.fullmatch(w) or w[0].isdigit() or w.lower() in NOLABEL or w.lower() in (self.cols or {}): return o
        self.labels += 1; return o.replace(w, '"%s"' % w.lower())

    def odd(self, x):
        """x is a column of the pick whose places are not its numbers"""
        if not self.cols or not x or x[0] != 'name' or x[1] not in self.cols: return 0
        l = self.cols[x[1]]; return l is None or [plain(r) for r in l] != [str(i + 1) for i in range(len(l))]

    def places(self, v):
        """in a pick: COLUMN < VALUE, by the place in the list, becomes COLUMN in {...}"""
        k = [i for i in range(len(v)) if v[i][0] != 's']
        for a, op, b in zip(k, k[1:], k[2:]):                          # what is compared with a case with labels
            if v[a][0] == 'x' and v[a][2] and v[a][2][0] == 'labels':
                if v[op][2] == 'in': v[b][1] = v[b][1].lower()
                elif v[b][2] and v[b][2][0] == 'name': v[b][1], v[b][2] = '"%s"' % v[b][2][1], None
        for j in range(len(k)):
            if self.odd(v[k[j]][2] if v[k[j]][0] == 'x' else None) and any(0 <= i < len(k) and v[k[i]][0] == 'o' and v[k[i]][1].strip() in '+-*/%^' for i in (j - 1, j + 1)):
                self.c.warn("'%s' in a calculation: the place in the list, now the number" % v[k[j]][1])
        for j in range(1, len(k) - 1):
            a, op, b = v[k[j - 1]], v[k[j]], v[k[j + 1]]
            if op[0] == 'o' and op[2] in ('<', '<=', '>', '>=', '=', '!=') and ((self.odd(a[2]) and not b[2]) or (self.odd(b[2]) and not a[2])): self.c.warn("'%s %s %s': the place in the list, now the value" % (a[1], op[1], b[1]))
            if op[0] != 'o' or op[2] not in ('<', '<=', '>', '>=') or not a[2] or not b[2] or not self.cols: continue
            if (j > 1 and v[k[j - 2]][2] not in ('and', 'or', 'not')) or (j + 2 < len(k) and v[k[j + 2]][2] not in ('and', 'or')): continue
            o = op[2]
            if a[2][0] != 'name' or a[2][1] not in self.cols: a, b, o = b, a, {'<': '>', '>': '<'}[o[0]] + o[1:]
            if a[2][0] != 'name' or a[2][1] not in self.cols: continue
            l = self.cols[a[2][1]]; n = [plain(r) for r in l or []]
            if b[2][0] == 'name' and b[2][1] in self.cols: self.c.warn("'%s %s %s': the places in the lists, now the values" % (a[1], o, b[1])); continue
            at = [i for i, x in enumerate(n) if x == b[2][1] or (b[2][0] == 'name' and x.lower() == b[2][1])]
            if not at: self.c.warn("'%s %s %s': the place in the list, now the value" % (a[1], o, b[1])); continue
            if b[2][0] == 'number' and all(x.isdigit() for x in n) and [int(x) for x in n] == sorted(int(x) for x in n): continue
            i = at[0]; keep = {'<': l[:i], '<=': l[:i + 1], '>': l[i + 1:], '>=': l[i:]}[o]
            v[k[j - 1]][1], op[1], v[k[j + 1]][1] = a[1], 'in', '{' + ', '.join(keep) + '}'


def quote(raw):
    return raw if raw[0] == '"' else '"' + raw.replace('"', '\\"') + '"' if not raw.isdigit() else raw


class Converter:
    def __init__(self, text, name='sets', whole=True):
        self.text, self.name, self.whole, self.lists, self.warned = text, name, whole, {}, set()        # whole: the text is a whole file (its candidates are written too)

    def warn(self, msg):
        if (self.name, msg) not in self.warned: self.warned.add((self.name, msg)); self.msgs.append('%s: %s' % (self.name, msg))

    def scan(self, p, clause):
        """the end of what begins at p: a declaration's header (up to a line that starts with '[' or with a clause word) or a clause (its line), outside brackets"""
        t, d = self.text, 0
        while p < len(t):
            ch = t[p]
            if ch == '\n':
                if d == 0:
                    if clause: return p
                    m = re.compile(r'\n(?:[ \t\r]*(?:#[^\n]*)?\n)*[ \t\r]*(\[|(?:where|sep|tail|directions)(?![\w#-]))', re.I).match(t, p)
                    if m: return p
            elif ch == '#' and (p == 0 or t[p - 1] in ' \t\n'):
                while p < len(t) and t[p] != '\n': p += 1
                continue
            elif ch == '\\': p += 2; continue
            elif ch == '"' and not (p and NAME.match(t[p - 1])):
                p += 1
                while p < len(t) and t[p] not in '"\n': p += 2 if t[p] == '\\' else 1
            else: d += (ch in '({[') - (ch in ')}]')
            p += 1
        return len(t)

    def blocks(self):
        """the pieces of the file: ['text', s], ['set', name, signs, header, clauses], ['renders', head, body]"""
        t, p, out = self.text, 0, []
        lead = re.compile(r'(?:[ \t\r]*(?:#[^\n]*)?\n)*[ \t\r]*(?:#[^\n]*\Z)?'); decl = re.compile(r'\[([^\]\n]*)\]((?:[ \t]*[?!])*)')
        while p < len(t):
            m = lead.match(t, p)
            if m[0]: out.append(['text', m[0]]); p = m.end(); continue
            m = decl.match(t, p)
            if not m: raise Cannot(t[p:p + 30])
            p = m.end()
            if m[1].strip().lower() == '@renders':
                e = re.compile(r'\n[ \t]*\[').search(t, p); e = e.start() + 1 if e else len(t); out.append(['renders', m[0], t[p:e]]); p = e; continue
            e = self.scan(p, 0); b = ['set', m[1].strip(), re.sub(r'\s', '', m[2]), t[p:e], []]; p = e
            while True:
                m = re.compile(r'\n((?:[ \t\r]*(?:#[^\n]*)?\n)*[ \t\r]*)(?=(where|sep|tail|directions)(?![\w#-]))', re.I).match(t, p)
                if not m: break
                e = self.scan(m.end(), 1); b[4].append([m[2].lower(), m[1], t[m.end():e]]); p = e
            out.append(b)
        return out

    def header(self, h):
        """the header: (its spaces, the source, its comment, the steps before it, the steps after it, the columns of a pick, whether it is in its old order, all of it converted)"""
        r = Reader(self, h); src, steps, first, cols, items, kind = None, [], 1, None, None, None
        o = lead = r.ws(); note = ''
        while r.p < len(h):
            w = r.word()
            if w in STEPS:
                if src is None: first = 0
                s = r.step(w)
            elif w == 'with':
                m = re.compile(r'with\s+replacement\b', re.I).match(h, r.p)
                if not m or src is None: raise Cannot(h[r.p:])
                r.take(len(m[0])); src += ' with replacement'; s = ''; first = 0
            elif src is not None: raise Cannot(h[r.p:])
            else:
                src, cols = r.operand(); items = r.items if r.src and r.src[0] == 'list' else None; kind = 'pick' if cols is not None else None
                while True:
                    q = r.p; g = r.ws()
                    if r.word() != 'union': r.p = q; break
                    src += g + r.take(5) + r.ws() + r.operand()[0]; items = cols = kind = None
                s = src
            if s and s is not src: steps.append(s)
            g = r.ws(); o += s + g
            c = re.search(r'#[^\n]*', g)
            if c:
                if s is src and r.p < len(h): note = c[0]
                elif s is not src and r.p < len(h): steps[-1:] = [steps[-1] + '  ' + c[0] + '\n '] if steps else []
        self.elements = items if src is not None and not steps else None; self.comps = r.comps
        return lead, src, note, steps, cols, kind, first, o

    def one(self, b):
        """a declaration in the new order"""
        name, signs, h, clauses = b[1:]
        mine = self.cited; self.cited = set()
        lead, src, note, steps, cols, kind, first, whole = self.header(h)
        if self.elements is not None and not clauses: self.lists[name.lower()] = self.elements
        if src is None and self.whole: src = '{}'; whole = lead.rstrip('\n') + '{}' + (' ' + ' '.join(steps) if steps else '') + '\n' * lead.count('\n') if '#' not in lead else ' {} ' + whole
        parts, wheres = [], []; wrap = kind and TEXTUAL.search(' '.join(steps))
        for w, gap, t in clauses:
            r = Reader(self, t); r.cols = cols; o = r.take(len(w)) + r.ws()
            if w == 'where':
                r.comps = self.comps
                o += r.expr(); q = r.p; g = r.ws()
                if r.word() == 'per':
                    o += g + r.take(3) + r.ws(); m = SETNAME.match(t, r.p); o += r.take(len(m[0])) if m and '-' not in m[0] else '[%s]' % r.take(len(m[0])) if m else r.raw(' \n')
                else: r.p = q
            elif w == 'directions': o += r.take(len(r.word()))
            else:
                o += r.closed(); q = r.p; g = r.ws()
                if w == 'sep' and r.word() == 'at': o += g + r.take(2) + r.ws() + r.expr()
                else: r.p = q
            g = r.ws()
            if r.p < len(t): raise Cannot(t[r.p:])
            (wheres if w == 'where' else parts).append('\n' + gap + o + g.rstrip('\n'))
        cites, self.cited = self.cited, mine | (self.cited if '!' not in signs else set())
        ind = re.search(r'[^\n]*\Z', clauses[0][1])[0] if clauses else '  '
        if first and not (steps and (parts or kind and wheres)) and not wrap: text = whole
        elif wrap and not parts and not wheres: text = lead + '(' + src + ') ' + ' '.join(steps)
        else:
            last = re.search(r'\s#[^\n]*\s*\Z', whole); last = last[0].rstrip() if last and '#' in last[0] else ''
            fs = ' '.join(steps); text = (lead if '#' not in lead else ' ') + (src or '')
            if parts or (kind and wheres):
                text += ('  ' + note if note else last); fs = '\n' + ind + fs + (last if note else '') if fs else ''
                if wrap:
                    l = parts if not wheres else wheres; l[-1] += ('\n' + ind if '#' in l[-1] else '') + ')'; text = re.sub(r'(?=\S)', '(', text, count=1)
                if kind: wheres.append(fs)
                else: parts.append(fs)
            else: text += ('  ' + note + '\n  ' if note else ' ') + fs + last
        b[3], b[4] = text, ''.join(parts + wheres)
        return cites

    def convert(self):
        """the converted text"""
        bom = '\ufeff' * self.text.startswith('\ufeff'); self.text = self.text[len(bom):]
        for _ in (0, 1):                                               # the second time every list is known
            self.cited, self.msgs = set(), []; self.warned = set(); bl = self.blocks()
            for b in bl:
                if b[0] == 'set': self.one(b)
                elif b[0] == 'renders':
                    r = Reader(self, b[2]); o = ''
                    while True:
                        o += r.ws()
                        if r.p >= len(b[2]): break
                        w = r.word()
                        if not w: raise Cannot(b[2][r.p:])
                        o += r.step(w) if w in STEPS else r.take(len(w) + 2 * (r.t[r.p + len(w):][:2] == '()'))
                    b[2] = o
        sets = [b for b in bl if b[0] == 'set']; live = [b for b in sets if '!' not in b[2]]
        roots = [b for b in live if b[1].lower() not in self.cited]
        out = [''.join(b[1:]) if b[0] == 'renders' else b[1] if b[0] == 'text' else '[%s]%s%s%s' % (b[1], '!' * ('!' in b[2]), b[3], b[4]) for b in bl]
        end = max((i for i, b in enumerate(bl) if b[0] == 'set'), default=-1)
        if not roots or not self.whole: return bom + ''.join(out)
        if len(roots) == 1 and '?' not in roots[0][2]:
            i = bl.index(roots[0])
            if roots[0] is not live[-1]:                               # the candidates are the last set: its block goes to the end of the declarations, with the comment above it
                s = out[i]; out[i] = ''
                m = re.search(r'(?:[ \t]*#[^\n]*\n)+[ \t]*\Z', out[i - 1]) if i and bl[i - 1][0] == 'text' else None
                if m: s = m[0] + s; out[i - 1] = out[i - 1][:m.start()]
                out[end] += '\n\n' + s.rstrip()
        else:
            n = 'candidate'
            while n in {b[1].lower() for b in sets}: n += '2'
            a = ', '.join(('[%s]' % b[1] if not NAME.fullmatch(b[1]) or b[1].lower() in SOURCES | STEPS | {'union', 'floating', 'in', 'like', 'not', 'and', 'or', 'case', 'when', 'then', 'else', 'end',
                          'matches', 'true', 'false'} else b[1]) + '?' * ('?' in b[2]) for b in roots)
            out[end] = out[end].rstrip() + '\n\n[%s] cross(%s)' % (n, a)
        return bom + ''.join(out)


def convert(text, name='sets', msgs=None, whole=True):
    """the text in the new language; what could not be rewritten is added to msgs. Cannot: the text is not in the old language"""
    c = Converter(text, name, whole); o = c.convert()
    if msgs is not None: msgs += c.msgs
    return o


def main(argv):
    place = '--in-place' in argv; files = [a for a in argv if a != '--in-place']; bad = 0
    if not files or files[0].startswith('-'): print(__doc__); return 2
    for f in files:
        t = open(f, encoding='utf-8', newline='').read(); msgs = []
        try: o = convert(t, f, msgs)
        except Cannot as e: print("%s: not read, near '%s'" % (f, str(e).strip()[:40]), file=sys.stderr); bad = 1; continue
        for m in msgs: print(m, file=sys.stderr)
        if not place: sys.stdout.write(o)
        elif o != t: open(f + '.old', 'w', encoding='utf-8', newline='').write(t); open(f, 'w', encoding='utf-8', newline='').write(o)
    return bad


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
