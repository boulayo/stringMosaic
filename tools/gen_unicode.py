#!/usr/bin/env python3
"""Generates src/mosaic_unicode.h: the Unicode tables of StringMosaic, derived from Python's unicodedata module (the version is written in the header of the generated file).

    python3 tools/gen_unicode.py            writes mosaic_unicode.h (next to the tools/ folder of the module)
    python3 tools/gen_unicode.py --check    exits with 1 if the file differs from what would be generated; SKIP (exit 0) if this Python has another Unicode than the file

What it contains (no dependency on the locale or on system libraries):
  - uni_class(c): the CLASSES of a character, for the predefined sets of the language (vowels, digits, lettersExt...: SET_PREDEF in mosaic_reader.h) and for the rest;
  - cp_upper(c), cp_lower(c): the SIMPLE uppercase and lowercase (a single letter), like the functions uppercase / lowercase / capitalize / swapcase;
  - cp_deaccent(c, out): the ASCII base letter of an accented letter ('e' for e', 'ss' for 'ss'), like the function deaccent and the text render.
The classes of the ASCII characters are the usual ones: digits, letters, space and tab are what you see; every other ASCII byte (control characters included) is a symbol.
"""
import sys, os, re, unicodedata

HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(os.path.dirname(HERE), 'src', 'mosaic_unicode.h')   # tools/ is inside the module folder
LETTER, UPPER, LOWER, DIGIT, SPACE, SYMBOL, VOWEL, MARK = 1, 2, 4, 8, 16, 32, 64, 128
BLK = 128                                                # characters per block of the two-level table

def klass(c):
    ch = chr(c); cat = unicodedata.category(ch); b = 0
    if cat[0] == 'L':
        b |= LETTER
        if cat == 'Lu': b |= UPPER
        elif cat == 'Ll': b |= LOWER
        base = unicodedata.normalize('NFD', ch)[0]
        if base in 'aeiouAEIOU': b |= VOWEL
    elif cat == 'Nd': b |= DIGIT
    elif cat in ('Zs', 'Zl', 'Zp'): b |= SPACE
    elif cat[0] in 'PS' or cat in ('Cc', 'Cf'): b |= SYMBOL
    elif cat[0] == 'M': b |= MARK
    return b

def ascii_class(c):
    ch = chr(c)
    if ch.isdigit() and c < 128: return DIGIT
    if 'a' <= ch <= 'z' or 'A' <= ch <= 'Z':
        return LETTER | (UPPER if ch.isupper() else LOWER) | (VOWEL if ch in 'aeiouAEIOU' else 0)
    if ch in ' \t': return SPACE
    return SYMBOL                                        # every other ASCII byte, controls included (the usual behaviour)

def simple_map(c, fn):
    # the SIMPLE case mapping of UnicodeData.txt, which Python does not give: str.upper / str.lower give the full one, and where that has several characters the
    # simple one is the titlecase letter (the Greek letters with ypogegrammeni: U+1F80 -> U+1F88) or, for U+0130 (a capital I with a dot above), i
    r = fn(chr(c))
    if len(r) != 1: r = chr(c).title() if fn is str.upper else 'i' if c == 0x130 else r
    return ord(r) if len(r) == 1 and r != chr(c) else None

def runs(pairs):
    """[(cp, to)] sorted -> [(lo, hi, delta, stride)]: sequences with the same difference and stride 1 or 2"""
    out = []
    for cp, to in pairs:
        d = to - cp
        if out:
            lo, hi, dd, st = out[-1]
            if dd == d and (cp - hi == st or (lo == hi and cp - hi in (1, 2))):
                if lo == hi: st = cp - hi
                out[-1] = (lo, cp, dd, st); continue
        out.append((cp, cp, d, 1))
    return out

# ---- deaccent
SPECIAL = {'ß': 'ss', 'æ': 'ae', 'Æ': 'AE', 'œ': 'oe', 'Œ': 'OE', 'ø': 'o', 'Ø': 'O', 'đ': 'd', 'Đ': 'D', 'ł': 'l', 'Ł': 'L',
           'ð': 'd', 'Ð': 'D', 'þ': 'th', 'Þ': 'TH', 'ı': 'i', 'ħ': 'h', 'Ħ': 'H', 'ŧ': 't', 'Ŧ': 'T', 'ẞ': 'SS'}
def deaccent_map():
    m = {}
    for c in list(range(0xC0, 0x250)) + list(range(0x1E00, 0x1F00)) + [0x2C60 + k for k in range(0, 0x20)]:
        ch = chr(c)
        if not unicodedata.category(ch).startswith('L'): continue
        if ch in SPECIAL: m[c] = SPECIAL[ch]; continue
        d = unicodedata.normalize('NFKD', ch)
        base = ''.join(x for x in d if unicodedata.category(x) != 'Mn')
        if base and all(x < '\x80' and x.isalpha() for x in base) and base != ch: m[c] = base
    for c in range(0x300, 0x370): m[c] = ''                # isolated combining accents (decomposed text): they are removed
    return m

def build():
    ver = unicodedata.unidata_version
    # classes: two-level table for the non-ASCII characters
    cls = [ascii_class(c) for c in range(128)] + [0 if 0xD800 <= c <= 0xDFFF else klass(c) for c in range(128, 0x110000)]
    blocks = []; index = []; seen = {}
    for b in range(0x110000 // BLK):
        blk = tuple(cls[b * BLK:(b + 1) * BLK])
        if blk not in seen: seen[blk] = len(blocks); blocks.append(blk)
        index.append(seen[blk])
    up = runs([(c, simple_map(c, str.upper)) for c in range(0x80, 0x110000) if not 0xD800 <= c <= 0xDFFF and simple_map(c, str.upper)])
    lo = runs([(c, simple_map(c, str.lower)) for c in range(0x80, 0x110000) if not 0xD800 <= c <= 0xDFFF and simple_map(c, str.lower)])
    dm = deaccent_map(); dcp = sorted(dm); pool = ''; off = []
    for c in dcp: off.append(len(pool)); pool += dm[c] + '\0'
    o = []
    A = o.append
    A('/* mosaic_unicode.h - GENERATED by tools/gen_unicode.py (Unicode %s): do not edit by hand. */' % ver)
    A('/* StringMosaic Unicode tables: character classes, simple uppercase and lowercase, base letters without accent. See tools/gen_unicode.py. */')
    A('#ifndef MOSAIC_UNICODE_H'); A('#define MOSAIC_UNICODE_H'); A('#include <stdint.h>'); A('')
    A('#define UC_LETTER %d' % LETTER); A('#define UC_UPPER %d' % UPPER); A('#define UC_LOWER %d' % LOWER); A('#define UC_DIGIT %d' % DIGIT)
    A('#define UC_SPACE %d' % SPACE); A('#define UC_SYMBOL %d' % SYMBOL); A('#define UC_VOWEL %d' % VOWEL); A('#define UC_MARK %d' % MARK); A('')
    A('#define UNI_BLK_SHIFT %d' % (BLK.bit_length() - 1)); A('')
    A('static const uint8_t UNI_ASCII[128] = {')
    for i in range(0, 128, 16): A('    ' + ','.join(str(x) for x in cls[i:i + 16]) + ',')
    A('};')
    A('static const uint16_t UNI_IDX[%d] = {' % len(index))
    for i in range(0, len(index), 24): A('    ' + ','.join(str(x) for x in index[i:i + 24]) + ',')
    A('};')
    A('static const uint8_t UNI_BLOCKS[%d][%d] = {' % (len(blocks), BLK))
    for blk in blocks: A('    {' + ','.join(str(x) for x in blk) + '},')
    A('};')
    for name, rr in (('UNI_UP', up), ('UNI_LOW', lo)):
        A('/* %s: {from, to, difference, stride}: c -> c + difference for c = from, from + stride, ... */' % name)
        A('static const struct { uint32_t lo, hi; int32_t d; uint8_t st; } %s[%d] = {' % (name, len(rr)))
        for i in range(0, len(rr), 4): A('    ' + ' '.join('{0x%X,0x%X,%d,%d},' % x for x in rr[i:i + 4]))
        A('};')
    A('static const uint32_t UNI_DEACC_CP[%d] = {' % len(dcp))
    for i in range(0, len(dcp), 12): A('    ' + ','.join('0x%X' % x for x in dcp[i:i + 12]) + ',')
    A('};')
    A('static const uint16_t UNI_DEACC_OFF[%d] = {' % len(dcp))
    for i in range(0, len(off), 16): A('    ' + ','.join(str(x) for x in off[i:i + 16]) + ',')
    A('};')
    A('static const char UNI_DEACC_POOL[] = "' + pool.replace('\0', '\\0') + '";')
    A(r'''
/* the classes (UC_*) of the code point c */
static inline unsigned uni_class(uint32_t c) {
    if (c < 128) return UNI_ASCII[c];
    if (c >= 0x110000) return 0;
    return UNI_BLOCKS[UNI_IDX[c >> UNI_BLK_SHIFT]][c & ((1u << UNI_BLK_SHIFT) - 1)];
}
#define UNI_MAPFN(NAME, TAB, N) \
static inline uint32_t NAME(uint32_t c) { \
    if (c < 0x80) return (TAB##_ASC)(c); \
    int a = 0, b = (N) - 1; \
    while (a <= b) { int m = (a + b) / 2; \
        if (c < TAB[m].lo) b = m - 1; else if (c > TAB[m].hi) a = m + 1; \
        else return ((c - TAB[m].lo) % TAB[m].st == 0) ? (uint32_t)((int64_t)c + TAB[m].d) : c; } \
    return c; }
static inline uint32_t UNI_UP_ASC(uint32_t c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static inline uint32_t UNI_LOW_ASC(uint32_t c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
UNI_MAPFN(cp_upper, UNI_UP, (int)(sizeof UNI_UP / sizeof UNI_UP[0]))
UNI_MAPFN(cp_lower, UNI_LOW, (int)(sizeof UNI_LOW / sizeof UNI_LOW[0]))
/* the base letter without accent of c: writes into out (at least 4 bytes, zero-terminated) and returns the length; returns -1 if c has no unaccented form (it stays as it is); 0 = an isolated
 * combining accent, which disappears */
static inline int cp_deaccent(uint32_t c, char *out) {
    int a = 0, b = (int)(sizeof UNI_DEACC_CP / sizeof UNI_DEACC_CP[0]) - 1;
    while (a <= b) { int m = (a + b) / 2;
        if (c < UNI_DEACC_CP[m]) b = m - 1; else if (c > UNI_DEACC_CP[m]) a = m + 1;
        else { const char *s = UNI_DEACC_POOL + UNI_DEACC_OFF[m]; int n = 0; while (s[n]) { out[n] = s[n]; n++; } out[n] = 0; return n; } }
    return -1;
}
#endif''')
    return '\n'.join(o) + '\n'

def main():
    text = build()
    if '--check' in sys.argv:
        cur = open(OUT, encoding='utf-8').read() if os.path.exists(OUT) else ''
        made = re.match(r'.*\(Unicode ([\d.]+)\)', cur)                    # the version of the file: another Python cannot generate the same tables
        if made and made.group(1) != unicodedata.unidata_version: print('SKIP: mosaic_unicode.h is Unicode %s, this Python has Unicode %s' % (made.group(1), unicodedata.unidata_version)); return 0
        if cur != text: print('mosaic_unicode.h is out of date (run tools/gen_unicode.py)'); return 1
        print('mosaic_unicode.h is up to date'); return 0
    open(OUT, 'w', encoding='utf-8', newline='\n').write(text); print('written', OUT, len(text), 'bytes (Unicode %s)' % unicodedata.unidata_version)
    return 0
if __name__ == '__main__': sys.exit(main())
