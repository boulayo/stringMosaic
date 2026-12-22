/* mosaic_util.h - small text and file helpers of the module: allocations that cannot fail, UTF-8 (characters, case, accents),
 * reading lines, growing buffers. Everything is static: the module is one translation unit. */
#ifndef MOSAIC_UTIL_H
#define MOSAIC_UTIL_H
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
/* allocations that cannot fail: out of memory ends the program (there is nothing sensible to do). The message goes through the context in use (MosaicOptions.message) and its
 * on_oom is called first (mosaic_oom_report, mosaic_api.h) */
static void mosaic_oom_report(const char *what);
static void oom(void) { mosaic_oom_report("out of memory"); }
static void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p) oom(); return p; }
static void *xcalloc(size_t n, size_t sz) { void *p = calloc(n ? n : 1, sz ? sz : 1); if (!p) oom(); return p; }
static void *xrealloc(void *q, size_t n) { void *p = realloc(q, n ? n : 1); if (!p) oom(); return p; }
/* the memory that one thread writes for every candidate while the others read the plan (its composer): 64 bytes left free on each side, so that no cache line holds both
 * (false sharing: with 4 threads the same count took from 1 to 2.7 times as long, depending on where malloc had put the small chunks). Freed with own_free */
static void *own_realloc(void *q, size_t n) { char *p = (char *)realloc(q ? (char *)q - 64 : NULL, n + 128); if (!p) oom(); return p + 64; }
static void *own_calloc(size_t n) { return memset(own_realloc(NULL, n), 0, n); }
static void own_free(void *q) { if (q) free((char *)q - 64); }

typedef struct { char *s; size_t n, cap; } Sb;
static void sb_add(Sb *b, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); va_list ap2; va_copy(ap2, ap);
    int need = vsnprintf(NULL, 0, fmt, ap); va_end(ap);
    if (need < 0) { va_end(ap2); return; }
    if (b->n + (size_t)need + 1 > b->cap) { size_t nc = b->cap ? b->cap : 256; while (nc < b->n + (size_t)need + 1) nc *= 2; char *ns = (char *)xrealloc(b->s, nc); b->s = ns; b->cap = nc; }
    vsnprintf(b->s + b->n, b->cap - b->n, fmt, ap2); va_end(ap2); b->n += (size_t)need;
}
static char *xstrdup(const char *s) { size_t n = strlen(s) + 1; char *p = (char *)xmalloc(n); memcpy(p, s, n); return p; }
/* ---- UTF-8 (2.12) ----------------------------------------------------------------------------------------------------------------------------------------------------
 * The functions that MODIFY the text of an element (remove, swap, swapany, change, case, cap, reverse) work on CHARACTERS when the element contains bytes >= 0x80; on pure ASCII
 * the path and the result are the usual ones. An invalid sequence counts as one byte per character (never an error). The LENGTHS (len, [@length]) count CHARACTERS
 * (the bytes property counts bytes). Upper and lower case and character classes: the Unicode tables of mosaic_unicode.h (multi-character mappings, such as ß, stay as they are). */
static int ascii_only(const char *s) { for (; *s; s++) if ((unsigned char)*s & 0x80) return 0; return 1; }
static int u8_clen(const unsigned char *s, int rest) {          /* bytes of the character that starts at s (1 if the sequence is not valid) */
    unsigned char c = s[0]; int l = 1;
    if (c >= 0xC2 && c <= 0xDF) l = 2; else if (c >= 0xE0 && c <= 0xEF) l = 3; else if (c >= 0xF0 && c <= 0xF4) l = 4;
    if (l == 1 || l > rest) return 1;
    for (int k = 1; k < l; k++) if ((s[k] & 0xC0) != 0x80) return 1;
    if ((c == 0xE0 && s[1] < 0xA0) || (c == 0xED && s[1] >= 0xA0) || (c == 0xF0 && s[1] < 0x90) || (c == 0xF4 && s[1] >= 0x90)) return 1;   /* overlong forms (E0 80.., F0 80..), surrogates (ED A0..) and anything beyond U+10FFFF (F4 90..) are not characters */
    return l;
}
/* 8 bytes: 0 if they are all printable ASCII and no backslash, what u8_line copies as it is (the bits set: a byte below 32, 127, above 127, a backslash) */
static inline uint64_t u8_odd(uint64_t w) { const uint64_t one = 0x0101010101010101ULL; return ((w - one * 32) | (w + one) | w | ((w ^ one * '\\') - one)) & one << 7; }
/* THE TEXT OF A CANDIDATE on one line, as every program should print it (mosaic_print_text, mosaic_compose_parallel): the UTF-8 characters as they are; a backslash, \n \r \t,
 * the other control characters (C0, DEL, C1) and the bytes that are not UTF-8 as \\ \n \r \t \xHH. out has room for 4 * n bytes; returns the bytes written */
static size_t u8_line(char *out, const char *s, size_t n) {
    const unsigned char *p = (const unsigned char *)s, *e = p + n; char *o = out;
    while (p < e) {
        for (uint64_t w; e - p >= 8 && (memcpy(&w, p, 8), !u8_odd(w)); p += 8, o += 8) memcpy(o, &w, 8);
        if (p == e) break;
        if (*p >= 32 && *p < 127 && *p != '\\') { *o++ = (char)*p++; continue; }
        int l = *p >= 0x80 ? u8_clen(p, (int)(e - p)) : 1;
        if (l > 1 && !(p[0] == 0xC2 && p[1] < 0xA0)) { memcpy(o, p, (size_t)l); o += l; p += l; continue; }   /* a character (U+0080..U+009F are controls) */
        *o++ = '\\';
        if (*p == '\\' || *p == '\n' || *p == '\r' || *p == '\t') *o++ = *p == '\\' ? '\\' : *p == '\n' ? 'n' : *p == '\r' ? 'r' : 't';
        else { *o++ = 'x'; *o++ = "0123456789abcdef"[*p >> 4]; *o++ = "0123456789abcdef"[*p & 15]; }
        p++;
    }
    return (size_t)(o - out);
}
static int u8_bounds(const char *s, int n, int *bnd) { int k = 0, i = 0; while (i < n) { bnd[k++] = i; i += u8_clen((const unsigned char *)s + i, n - i); } bnd[k] = n; return k; }   /* bnd[0..k]: the k characters */
static uint32_t u8_dec(const unsigned char *s, int l) {
    if (l == 1) return s[0];
    if (l == 2) return ((uint32_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3Fu);
    if (l == 3) return ((uint32_t)(s[0] & 0x0F) << 12) | ((uint32_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3Fu);
    return ((uint32_t)(s[0] & 0x07) << 18) | ((uint32_t)(s[1] & 0x3F) << 12) | ((uint32_t)(s[2] & 0x3F) << 6) | (s[3] & 0x3Fu);
}
static int u8_enc(uint32_t c, char *o) {
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | (c >> 6)); o[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    if (c < 0x10000) { o[0] = (char)(0xE0 | (c >> 12)); o[1] = (char)(0x80 | ((c >> 6) & 0x3F)); o[2] = (char)(0x80 | (c & 0x3F)); return 3; }
    o[0] = (char)(0xF0 | (c >> 18)); o[1] = (char)(0x80 | ((c >> 12) & 0x3F)); o[2] = (char)(0x80 | ((c >> 6) & 0x3F)); o[3] = (char)(0x80 | (c & 0x3F)); return 4;
}
/* mode 0 = lower case, 1 = UPPER CASE, 2 = Capitalized (first character upper, the others lower), 3 = swapcase (upper <-> lower); out: at least 4*n+1 bytes. Returns the length. */
static int hc_utf8_ok(const char *s) {                                           /* 1 if s is well-formed UTF-8 */
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        int n = *p < 0x80 ? 1 : (*p & 0xE0) == 0xC0 ? 2 : (*p & 0xF0) == 0xE0 ? 3 : (*p & 0xF8) == 0xF0 ? 4 : 0;
        if (!n) return 0;
        for (int k = 1; k < n; k++) if ((p[k] & 0xC0) != 0x80) return 0;
        p += n;
    }
    return 1;
}
static int u8_case(const char *s, int n, char *out, int mode) {
    int m = 0, i = 0, first = 1;
    while (i < n) {
        const unsigned char *p = (const unsigned char *)s + i;
        if (p[0] < 0x80) {                                                                       /* ASCII: the fast way */
            unsigned char ch = p[0]; int lo = ch >= 'a' && ch <= 'z', up = mode == 3 ? lo : mode == 1 || (mode == 2 && first);
            out[m++] = (char)(up && lo ? ch - 32 : !up && ch >= 'A' && ch <= 'Z' ? ch + 32 : ch); i++; first = 0; continue;
        }
        int l = u8_clen(p, n - i);
        if (l == 1) { out[m++] = (char)p[0]; i++; first = 0; continue; }                          /* a byte that is not UTF-8: as it is */
        uint32_t c = u8_dec(p, l), r;
        if (mode == 3) { uint32_t u = cp_upper(c); r = u != c ? u : cp_lower(c); }                  /* swapcase: upper <-> lower */
        else r = (mode == 1 || (mode == 2 && first)) ? cp_upper(c) : cp_lower(c);
        if (r == c) { memcpy(out + m, p, (size_t)l); m += l; } else m += u8_enc(r, out + m);
        i += l; first = 0;
    }
    out[m] = 0; return m;
}
/* a small index string -> number (open addressing; the keys are not owned): it keeps the deduplications linear (the pools, the lists, the names of the sets) */
typedef struct PkHash { const char **k; int *v; size_t cap; int n; } PkHash;
static size_t pkh_slot(const PkHash *h, const char *s) {
    uint64_t x = 1469598103934665603ULL; for (const unsigned char *c = (const unsigned char *)s; *c; c++) x = (x ^ *c) * 1099511628211ULL;
    size_t i = (size_t)(x ^ (x >> 31)) & (h->cap - 1); while (h->k[i] && strcmp(h->k[i], s)) i = (i + 1) & (h->cap - 1); return i;
}
static int pkh_get(const PkHash *h, const char *s) { if (!h->cap) return -1; size_t i = pkh_slot(h, s); return h->k[i] ? h->v[i] : -1; }
static void pkh_put(PkHash *h, const char *s, int v) {
    if ((size_t)(h->n + 1) * 2 > h->cap) {
        PkHash g = { NULL, NULL, h->cap ? h->cap * 2 : 64, 0 }; g.k = (const char **)xcalloc(g.cap, sizeof(char *)); g.v = (int *)xmalloc(sizeof(int) * g.cap);
        for (size_t i = 0; i < h->cap; i++) if (h->k[i]) { size_t j = pkh_slot(&g, h->k[i]); g.k[j] = h->k[i]; g.v[j] = h->v[i]; g.n++; }
        free(h->k); free(h->v); *h = g;
    }
    size_t i = pkh_slot(h, s); if (!h->k[i]) { h->k[i] = s; h->n++; } h->v[i] = v;
}
static void pkh_free(PkHash *h) { free(h->k); free(h->v); memset(h, 0, sizeof *h); }
/* ---- the NAMES chosen by the user (sets, the columns of a cross, classes, the labels of case, the two items of a pair) do not distinguish upper and lower case, like the words
 * of the language (the rule of SQL for identifiers without quotes): [Names] and [names] are one set, in NAMES finds it. Two names are the same when their characters are the same after
 * the simple case mapping of Unicode (Città = CITTÀ, Σ = σ = ς); a byte that is not UTF-8 is compared as it is. Only the ELEMENTS (the strings, the objects of a pool, the values of a
 * column) keep their case: they are compared with strcmp. The names are compared while the file is read, never per candidate. */
static uint32_t name_char(const char **s) {                                      /* the character at *s as the names compare it; *s goes past it */
    const unsigned char *p = (const unsigned char *)*s; int l = u8_clen(p, 4);    /* (4 is safe: u8_clen stops at the terminating zero, which is not a continuation byte) */
    *s += l;
    if (l == 1 && p[0] >= 0x80) return 0x110000u + p[0];                          /* not UTF-8: only the same byte matches it */
    return cp_lower(cp_upper(u8_dec(p, l)));
}
/* the text t starts with the name nm: where it ends in t (NULL = it does not); for a name inside a longer text */
static const char *name_at(const char *t, const char *nm) { while (*nm) if (!*t || name_char(&t) != name_char(&nm)) return NULL; return t; }
/* a and b are the same name */
static int name_eq(const char *a, const char *b) { const char *e = name_at(a, b); return e && !*e; }
/* the letters without accent (e->e, ß->ss, æ->ae; a lone combining accent disappears); the other characters stay. out: at least 4*n+1 bytes. Returns the length. */
static int u8_deaccent(const char *s, int n, char *out) {
    int m = 0, i = 0;
    while (i < n) {
        const unsigned char *p = (const unsigned char *)s + i; int l = u8_clen(p, n - i);
        if (l == 1 && p[0] < 0x80) { out[m++] = (char)p[0]; i++; continue; }
        if (l == 1) { out[m++] = (char)p[0]; i++; continue; }                                       /* a byte that is not UTF-8: as it is */
        int r = cp_deaccent(u8_dec(p, l), out + m);
        if (r < 0) { memcpy(out + m, p, (size_t)l); m += l; } else m += r;
        i += l;
    }
    out[m] = 0; return m;
}
static int u8_reverse(const char *s, int n, char *out) {      /* the characters in reverse order (no allocation: each character goes to its place counting from the end) */
    for (int i = 0; i < n; ) { int l = u8_clen((const unsigned char *)s + i, n - i); if (l == 1) out[n - i - 1] = s[i]; else memcpy(out + (n - i - l), s + i, (size_t)l); i += l; }
    out[n] = 0; return n;
}
static void *grow0(void *p, size_t esz, int oldn, int newn) {
    p = xrealloc(p, esz * (size_t)newn);
    memset((char *)p + esz * (size_t)oldn, 0, esz * (size_t)(newn - oldn)); return p;
}
/* ---- files: the BOM and the lines ------------------------------------------------------------------------------------------------------------------------------------------- */
/* skips the UTF-8 BOM (EF BB BF) at the start of a file just opened or brought back to the start (Notepad writes it): without it, the first line of a list or of a parameters file
 * began with three invisible bytes (the first word of a wordlist became "\xEF\xBB\xBFword", silently). */
static void skip_bom(FILE *f) { unsigned char b[3]; size_t n = fread(b, 1, 3, f); if (n == 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) return; fseek(f, 0, SEEK_SET); }
/* the UTF-16 BOM (PowerShell 5 with '>', Notepad "Unicode"): read as UTF-8, such a file would give wrong elements (a NUL after every letter ends each line), so it is an error */
static int bom16(const unsigned char *b) { return (b[0] == 0xFF && b[1] == 0xFE) || (b[0] == 0xFE && b[1] == 0xFF); }
/* a DATA FILE (file(...), text(...)) opened if it is a text file: it exists, it is a file and not a folder, and it is not UTF-16 (the module reads UTF-8; a NUL byte,
 * found while it is read, makes it no text either). NULL otherwise: one message for all of them, MSG_NOTEXT */
#define MSG_NOTEXT "sets: text file not found: %s\n"
#define MSG_SELF "'%s' contains itself"                                             /* a set that uses itself, also through other sets: one message wherever it is found */
static FILE *text_fopen(const char *path) {
    FILE *f = sys_fopen(path, "rb"); unsigned char b[2]; size_t n;
    if (!f) return NULL;
    n = fread(b, 1, 2, f);
    if (ferror(f) || (n == 2 && bom16(b))) { fclose(f); return NULL; }        /* (a folder cannot be read) */
    rewind(f); return f;
}
#ifdef _WIN32
#define LC_GETC(f) getc(f)
#define LC_FWRITE(p, n, f) fwrite((p), 1, (n), (f))
#define LC_PUTC(c, f) putc((c), (f))
#else
#define LC_GETC(f) getc_unlocked(f)
#define LC_FWRITE(p, n, f) fwrite_unlocked((p), 1, (n), (f))
#define LC_PUTC(c, f) putc_unlocked((c), (f))
#endif
/* the next line of f with its \n: its length; -1 at the end; -2 when it has a NUL byte, which no element can hold (the line is kept up to it) */
static long long read_line(FILE *f, char **buf, size_t *cap) {
    size_t len = 0; int c, nul = 0;
    if (!*buf) { *cap = 1 << 12; *buf = (char *)xmalloc(*cap); }
    while ((c = LC_GETC(f)) != EOF) {
        if (len + 2 > *cap) { *cap *= 2; *buf = (char *)xrealloc(*buf, *cap); }
        if (c == '\n') { (*buf)[len++] = '\n'; break; }
        if (c == 0) nul = 1;
        if (!nul) (*buf)[len++] = (char)c;
    }
    if (c == EOF && len == 0 && !nul) return -1;
    (*buf)[len] = 0;
    return nul ? -2 : (long long)len;
}
static void exp_oom(void) { mosaic_oom_report("out of memory (too many variants)"); }
/* growing work buffer: guarantees 'need' bytes (no limit to the length of an element) */
static char *exp_buf(char **b, size_t *cap, size_t need) {
    if (need > *cap) { size_t nc = *cap ? *cap : 256; while (nc < need) nc *= 2; char *nb = (char *)realloc(*b, nc); if (!nb) exp_oom(); *b = nb; *cap = nc; }
    return *b;
}
static char *own_buf(char **b, size_t *cap, size_t need) { if (need > *cap) { size_t nc = *cap ? *cap : 256; while (nc < need) nc *= 2; *b = (char *)own_realloc(*b, nc); *cap = nc; } return *b; }   /* (own_free) */
static const char *mb_str(uint64_t b, char *buf) { snprintf(buf, 32, "%.0f MB", (double)b / 1048576.0); return buf; }
static const char *sz_str(uint64_t b, char *buf) { if (b < 1024) snprintf(buf, 32, "%llu byte", (unsigned long long)b); else if (b < 1048576) snprintf(buf, 32, "%.0f KB", (double)b / 1024.0); else snprintf(buf, 32, "%.1f MB", (double)b / 1048576.0); return buf; }
#endif
/* THE HASH OF THE FINGERPRINTS (the signatures of a configuration and of its content, mosaic_sig.h; the text of an index): the n bytes at p mixed into h, 8 at a time, with
 * their length (the steps of MurmurHash64A, of Austin Appleby, public domain: not a cryptographic hash); sg_end is the hash of all that was mixed, its last steps (every byte
 * moves all the bits of the result). The words are read as little-endian ones, as on x86 */
#define SG_M 0xC6A4A7935BD1E995ULL
static inline uint64_t sg_hash(uint64_t h, const void *p, size_t n) {
    const unsigned char *s = (const unsigned char *)p, *e = s + (n & ~(size_t)7); uint64_t k; h = (h ^ n) * SG_M;
    for (; s < e; s += 8) { memcpy(&k, s, 8); k *= SG_M; k ^= k >> 47; k *= SG_M; h ^= k; h *= SG_M; }
    if (n & 7) { k = 0; for (size_t i = n & 7; i; i--) k = k << 8 | s[i - 1]; h ^= k; h *= SG_M; }   /* (the last bytes, a word of their own) */
    return h;
}
static uint64_t sg_end(uint64_t h) { h ^= h >> 47; h *= SG_M; return h ^ (h >> 47); }
static uint64_t mix64(uint64_t h) { h += 0x9E3779B97F4A7C15ULL; h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ULL; h = (h ^ (h >> 27)) * 0x94D049BB133111EBULL; return h ^ (h >> 31); }   /* splitmix64: a well mixed 64-bit value */
