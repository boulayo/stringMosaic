#!/usr/bin/env python3
"""The statements of the C code of the module: the ';' outside comments, strings and the headers of 'for' loops (declarations count too).

    python3 tools/count_statements.py                         every file of src/, and the total
    python3 tools/count_statements.py FILE [FILE...]          those files
    python3 tools/count_statements.py --functions NAME...     the bodies of these functions (their definitions in src/), one line each and the sum
    python3 tools/count_statements.py --lines FILE A B        the lines A..B of FILE

The numbers of a change are counted on the code it removes and on the code it adds, before and after: the same count every time."""
import glob, os, re, sys

SRC = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src')


def clean(s):
    """the text without comments, the strings and characters emptied (the line breaks stay)"""
    out, i, n = [], 0, len(s)
    while i < n:
        if s.startswith('/*', i):
            j = s.find('*/', i + 2); j = n if j < 0 else j + 2; out.append('\n' * s.count('\n', i, j)); i = j
        elif s.startswith('//', i):
            j = s.find('\n', i); i = n if j < 0 else j
        elif s[i] in '"\'':
            q, j = s[i], i + 1
            while j < n and s[j] != q: j += 2 if s[j] == '\\' else 1
            out.append(q + q); i = j + 1
        else:
            out.append(s[i]); i += 1
    return ''.join(out)


def closing(t, j, op, cl):
    """the index of the bracket that closes the one at j"""
    d = 0
    while j < len(t):
        d += (t[j] == op) - (t[j] == cl)
        if d == 0: return j
        j += 1
    return len(t)


def count(t):
    """the statements of a text already cleaned"""
    k = t.count(';')
    for m in re.finditer(r'\bfor\s*\(', t): k -= t[m.end():closing(t, m.end() - 1, '(', ')')].count(';')
    return k


def functions(name):
    """(file, line, statements) of each definition of the function name in src/"""
    res = []
    for f in sorted(glob.glob(os.path.join(SRC, '*.h')) + glob.glob(os.path.join(SRC, '*.c'))):
        t = clean(open(f, encoding='utf-8').read())
        for m in re.finditer(r'^[^\n;{}]*\b' + re.escape(name) + r'\s*\(', t, re.M):
            k = closing(t, m.end() - 1, '(', ')') + 1
            while k < len(t) and t[k] in ' \t\n': k += 1
            if k < len(t) and t[k] == '{': res.append((os.path.basename(f), t.count('\n', 0, m.start()) + 1, count(t[k:closing(t, k, '{', '}') + 1])))
    return res


def main(a):
    if a[:1] == ['--functions']:
        tot = 0
        for nm in a[1:]:
            found = functions(nm)
            if not found: print('%-28s not found' % nm)
            for f, l, c in found: print('%-28s %s:%d  %d' % (nm, f, l, c)); tot += c
        print('total %d' % tot)
    elif a[:1] == ['--lines']:
        lines = open(a[1], encoding='utf-8').read().split('\n'); print(count(clean('\n'.join(lines[int(a[2]) - 1:int(a[3])]))))
    elif a[:1] in (['-h'], ['--help']):
        print(__doc__)
    else:
        files = a or sorted(glob.glob(os.path.join(SRC, '*.h')) + glob.glob(os.path.join(SRC, '*.c')))
        tot = 0
        for f in files:
            c = count(clean(open(f, encoding='utf-8').read())); tot += c
            if len(files) > 1: print('%6d  %s' % (c, os.path.relpath(f)))
        print('%6d  total' % tot)


if __name__ == '__main__':
    main(sys.argv[1:])
