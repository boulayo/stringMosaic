"""The reference of the source text(...), written in Python and independent of the C (tests/fuzz_text.py; a host may use it in its own tests of text(...)).

reference(folder, files, max, min, words, max_words, views): the substrings that text(...) gives of the files (names relative to folder); spec(...): how the same
source is written in a sets file. mkview gives the views flow, flow_accents and exact of a text, with the indices in characters of the starts and the ends of the words."""
import os, unicodedata
SPECIAL = {'ß': 'ss', 'æ': 'ae', 'Æ': 'AE'}
def deacc(c):
    if c in SPECIAL: return SPECIAL[c]
    d = unicodedata.normalize('NFD', c); return ''.join(x for x in d if not unicodedata.category(x).startswith('M'))
def mkview(text, kind):
    """kind: 'flow', 'flow_accents', 'exact'. Returns (string, words_that_start, words_that_end) with the indices in characters.
    A word = characters without spaces (neither long dashes nor a double '-'); in exact, consecutive spaces become one."""
    if text.startswith('\ufeff'): text = text[1:]
    out = []; ws = set(); we = set(); inw = False; lastsp = False; prevc = ''; i = 0; n = len(text)
    while i < n:
        c = text[i]; i += 1
        if c in '\x00\ufeff\x7f': continue
        if ord(c) < 0x20 and c not in '\t\r\n': continue
        sp = c.isspace()
        sep = sp or c in '\u2012\u2013\u2014\u2015' or (c == '-' and ((i < n and text[i] == '-') or prevc == '-'))
        prevc = c
        if not sep and not inw: ws.add(len(out))
        elif sep and inw: we.add(len(out))
        inw = not sep
        if kind == 'exact':
            if sp:
                if not lastsp: out.append(' ')
                lastsp = True
            else: out.append(c); lastsp = False
        else:
            cat = unicodedata.category(c)
            if cat[0] in 'LN':
                lo = c.lower()
                if kind == 'flow': out.extend(deacc(lo))
                else: out.append(lo)
            elif cat[0] == 'M' and kind == 'flow_accents': out.append(c)
    if inw: we.add(len(out))
    return ''.join(out), ws, we
def reference(folder, files, maxc, minc=1, words=False, maxwords=0, views=('flow',)):
    res = set()
    for f in files:
        raw = open(os.path.join(folder, f), 'rb').read().decode('utf-8', 'ignore')
        for kind in views:
            v, ws, we = mkview(raw, kind); n = len(v)
            for p in range(n):
                if words and p not in ws: continue
                if v[p] == ' ': continue
                wc = 0
                for l in range(1, min(maxc, n - p) + 1):
                    if words and (p + l - 1) in ws: wc += 1
                    if words and maxwords and wc > maxwords: break
                    if l >= minc and (not words or (p + l) in we): res.add(v[p:p + l])
    return res
def spec(files, maxc, minc=1, words=False, maxwords=0, views=None):
    a = ', '.join('"%s"' % f for f in files) + ', max = %d' % maxc
    if minc != 1: a += ', min = %d' % minc
    if words: a += ', boundaries = words'
    if maxwords: a += ', max_words = %d' % maxwords
    if views: a += ', views = {%s}' % ', '.join(views)
    return 'text(' + a + ')'
