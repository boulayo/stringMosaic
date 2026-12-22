/* mosaic_lex.h - THE LEXICON of the sets language: the characters of a name, the words of the language (one table), the texts in quotes and the escapes (one rule), the comments
 * (one rule), the brackets, the tokens with their position, the lines of the sets file (logical lines, data lines and clause lines) and the messages with the line, the column and
 * a mark under the place. Every reader of the sets file takes these rules from here instead of writing them again.
 *
 *   characters    a NAME is written with letters, digits, '_' and the bytes >= 0x80 (name_ch); any other name goes in brackets ([bad-words])
 *   words         LX_WORDS below: every word of the language once, with its category (reserved: never a name in a condition; the others can be a name too, as in
 *                 PostgreSQL's kwlist.h) and the readers that know it; lx_kw finds a word in any case (CASE = case, UNION = union)
 *   texts         "..." is a text; the apostrophe is always a character (don't, 'tis); a '"' always opens a text (5\" is written with a backslash), which takes
 *                 the character that follows it, so \" never ends a text (lx_qend); an element (of a list, a text argument) is read by one rule (lx_item)
 *                 and its escapes \\ \n \r \t \uXXXX \u{X...} and '\' + a sign (lx_esc) decoded by one function (lx_decode); matches and the paths take the span as written
 *   comments      '#' starts a comment at the start of a line or after a space or a tab, outside quotes, everywhere (lx_comment); '#' attached to a word is part of the word
 *   brackets      ( [ { open and ) ] } close outside quotes; a backslash makes the bracket that follows it a character (lx_unclosed, lx_scan)
 *   tokens        lx_tok: a word, a number, a text in quotes, a [name] (only when the reader asks for it), a symbol (!= <= >= => or one character; == too, which no
 *                 rule takes: a syntax error, never two =), an escape \x;
 *                 each with its span in the line (no copy: no length limit) and whether a space comes before it
 *   text          lx_open reads the file (or takes MosaicOptions.sets_text); lx_lines makes ONE TEXT of its lines: each without its comment and the spaces at its ends, joined
 *                 by one space (the end of a line is a space like the others), with the map of the places (LxSeg) that the messages need
 *   messages      lx_diag: "sets: line L, column C: MESSAGE", then the line and a '^' under the column (lx_mark: a long line is shown around the place). A text that does
 *                 not follow the grammar has ONE message, LX_SYNTAX, at the place where the reading stops (a bracket or a quote never closed: where it opens); the other
 *                 errors (the text follows the grammar and asks for what cannot be done) say what is wrong in a short sentence, and never how to write it */
#define LX_SYNTAX "syntax error"

/* ---------------------------------------------------------------------------------------------------- characters */
/* THE character of a name written bare, everywhere: an ASCII letter, a digit, '_', or a byte >= 0x80 (a letter of another script: Città, Σ). A name with anything else (a space, a
 * hyphen, a symbol) is written in brackets: [bad-words], in [bad-words] */
static inline int name_ch(int c) { unsigned char u = (unsigned char)c; return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_' || u >= 0x80; }
static inline int lx_space(int c) { return c == ' ' || c == '\t'; }
static const char *hc_ws(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
/* comparison of a text with a word ignoring case (ASCII only: accented letters are compared as they are; the words of the language are found with lx_kw). User names are compared
 * with name_eq (mosaic_util.h). */

/* ---------------------------------------------------------------------------------------------------- the words of the language
 * One entry per word, X(ID, "word", flags), in ALPHABETICAL ORDER (lx_kw searches the table by halves, as PostgreSQL does with its kwlist.h; tests/t_readers.py checks the
 * order). The flags say the category and which readers know the word (a word without flags is a word of the header, of the sections or of the lines of a pick):
 *   LW_RES   reserved in the conditions (the words of their structure): never a name there, [like] is the name (the others can be a name too: a function is the
 *            function only when a '(' follows it, count == 1 is the column count; and a name written like a word wins)
 *   LW_COND  a word of the conditions: written in capitals it is still the word (CASE = case), unless a name of the user is written so
 *   LW_AGG   a function of the whole pick (count(...), sum(...), ...)      LW_SPROP a number of the text of an object (len, bytes)
 *   LW_SQ    a predicate on the text (like, matches)                     (the positions of an object: PE_CTXKW)
 */
#define LW_RES 0x1u
#define LW_COND 0x2u
#define LW_AGG 0x4u
#define LW_SPROP 0x10u
#define LW_SQ 0x40u
#define LW_C (LW_COND)
#define LW_R (LW_COND | LW_RES)
#define LX_WORDS(X) \
    X(ABS, "abs", LW_C) X(ADJACENT, "adjacent", LW_C | LW_AGG) X(ALL, "all", LW_C) X(AND, "and", LW_R) \
    X(ASCENDING, "ascending", LW_C | LW_AGG) X(AT, "at", 0) X(BOTH, "both", 0) \
    X(BYTES, "bytes", LW_C | LW_SPROP) X(CAPITALIZE, "capitalize", 0) X(CASE, "case", LW_R) X(CHANGE, "change", 0) X(CIRCULAR, "circular", LW_C) X(CLASSES, "classes", 0) \
    X(COUNT, "count", LW_C | LW_AGG) X(CROSS, "cross", 0) \
    X(DATES, "dates", 0) X(DEACCENT, "deaccent", 0) X(DESCENDING, "descending", LW_C | LW_AGG) \
    X(DIRECTIONS, "directions", 0) X(DISJOINT, "disjoint", LW_C | LW_AGG) X(DISTINCT, "distinct", LW_R) X(DOUBLE, "double", 0) X(DROP, "drop", 0) \
    X(ELSE, "else", LW_R) X(END, "end", LW_R) X(EXACT, "exact", 0) X(EXTRACT, "extract", 0) X(FALSE, "false", LW_R) X(FILE, "file", 0) \
    X(FIRST, "first", LW_C | LW_AGG) X(FLOATING, "floating", 0) X(FLOW, "flow", 0) X(FLOW_ACCENTS, "flow_accents", 0) \
    X(FROM, "from", 0) X(GROUPS, "groups", LW_C | LW_AGG) X(IDX, "idx", LW_C) X(IN, "in", LW_R) \
    X(INSERT, "insert", 0) X(INTERLEAVE, "interleave", 0) X(LAST, "last", LW_C | LW_AGG) X(LEET, "leet", 0) X(LEFT, "left", 0) X(LEN, "len", LW_C | LW_SPROP) \
    X(LIKE, "like", LW_R | LW_SQ) X(LOWERCASE, "lowercase", 0) X(MATCHES, "matches", LW_R | LW_SQ) \
    X(MAX, "max", LW_C | LW_AGG) X(MAX_WORDS, "max_words", 0) X(MD5, "md5", 0) X(MIN, "min", LW_C | LW_AGG) X(MIRROR, "mirror", 0) X(N, "n", LW_C) \
    X(NOT, "not", LW_R) X(NSEG, "nseg", LW_C) X(ONLY, "only", 0) \
    X(OR, "or", LW_R) X(PAD, "pad", 0) X(PATTERN, "pattern", LW_C | LW_AGG) X(PER, "per", 0) \
    X(PERMUTE, "permute", 0) X(PICK, "pick", 0) X(POS, "pos", LW_C) X(RANGE, "range", LW_C) \
    X(RAW, "raw", 0) X(REMOVE, "remove", 0) X(RENDERS, "renders", 0) X(REPEAT, "repeat", 0) X(REPLACE, "replace", 0) X(REPLACEMENT, "replacement", 0) X(REVERSE, "reverse", 0) \
    X(RIGHT, "right", 0) X(ROTATE, "rotate", 0) X(RUN, "run", LW_C | LW_AGG) X(SEG, "seg", LW_C) X(SEGMENT, "segment", LW_C) \
    X(SEP, "sep", 0) X(SHA1, "sha1", 0) X(SHA256, "sha256", 0) X(SHA512, "sha512", 0) \
    X(SN, "sn", LW_C) X(SPOS, "spos", LW_C) X(SQRT, "sqrt", LW_C) X(STRICT, "strict", LW_C) X(SUBSTRING, "substring", 0) \
    X(SUM, "sum", LW_C | LW_AGG) X(SWAP, "swap", 0) X(SWAPCASE, "swapcase", 0) X(TAIL, "tail", 0) X(TEXT, "text", 0) \
    X(THEN, "then", LW_R) X(TRIM, "trim", 0) X(TRUE, "true", LW_R) X(UNION, "union", LW_R) X(UNITS, "units", 0) X(UPPERCASE, "uppercase", 0) \
    X(VALUES, "values", LW_C | LW_AGG) X(VIEWS, "views", 0) X(WHEN, "when", LW_R) X(WHERE, "where", LW_R) \
    X(WITH, "with", 0)
#define LX_WORD_ID(id, w, f) LXK_##id,
enum { LXK_NONE, LX_WORDS(LX_WORD_ID) LXK_NWORDS };
#undef LX_WORD_ID
typedef struct { const char *w; unsigned char len; unsigned flags; } LxWord;
#define LX_WORD_ROW(id, w, f) { w, (unsigned char)(sizeof w - 1), f },
static const LxWord LX_WORDTAB[] = { { "", 0, 0 }, LX_WORDS(LX_WORD_ROW) };
#undef LX_WORD_ROW
#define LX_KWMAX 16                                                                   /* no word of the language is longer */
/* the word of the language written s[0..n), in any case: its LXK_ number, 0 if it is not one */
static int lx_kw(const char *s, size_t n) {
    if (n == 0 || n > LX_KWMAX) return 0;
    char lw[LX_KWMAX + 1]; for (size_t i = 0; i < n; i++) lw[i] = (char)((s[i] >= 'A' && s[i] <= 'Z') ? s[i] + 32 : s[i]);
    lw[n] = 0;
    for (int lo = 1, hi = LXK_NWORDS - 1; lo <= hi; ) {
        int m = (lo + hi) / 2, c = (unsigned char)lw[0] - (unsigned char)LX_WORDTAB[m].w[0]; if (!c) c = strcmp(lw + 1, LX_WORDTAB[m].w + 1);
        if (!c) return m;
        if (c < 0) hi = m - 1; else lo = m + 1;
    }
    return 0;
}
static int lx_kw_exact(const char *w) { int k = lx_kw(w, strlen(w)); return k && !strcmp(w, LX_WORDTAB[k].w) ? k : 0; }     /* the word of the language w is, written in lower case; 0 otherwise */
/* s[0..n) is the word kw, in any case */
static int lx_is(const char *s, size_t n, int kw) { return lx_kw(s, n) == kw; }

/* ---------------------------------------------------------------------------------------------------- texts and escapes */
/* THE DELIMITER OF A TEXT is the double quote; the apostrophe is always a character (don't, 'tis, rock'n'roll). A '"' opens a text, \" is the character */
/* THE END OF A TEXT. p on the opening '"': the closing one, NULL if missing. A backslash takes the character that follows it. */
static const char *lx_qend(const char *p) {
    char q = *p;
    for (p++; *p; p++) { if (*p == '\\' && p[1]) p++; else if (*p == q) return p; }
    return NULL;
}
/* the escape that starts at s[i] == '\\' (n = end of the text): returns the bytes of s consumed (>= 2) and writes in out (4 bytes) the UTF-8 bytes it produces (*ol).
 * The escapes are: \\ \n \r \t \uXXXX \u{X...} (1 to 6 hexadecimal digits) and '\' + any sign (neither letter nor digit) = that sign (\" \' \# \, \} ...).
 * Error: returns 0 and *bad = the character (letter or digit) that follows the backslash, -1 if the backslash is at the end of the text, -2 for a badly written \u. */
static int lx_esc(const char *s, size_t i, size_t n, char *out, int *ol, int *bad) {
    if (i + 1 >= n) { *bad = -1; return 0; }
    unsigned char c = (unsigned char)s[i + 1];
    if (c == 'n') { out[0] = '\n'; *ol = 1; return 2; }
    if (c == 'r') { out[0] = '\r'; *ol = 1; return 2; }
    if (c == 't') { out[0] = '\t'; *ol = 1; return 2; }
    if (c == 'u') {
        size_t j = i + 2; int brace = j < n && s[j] == '{'; if (brace) j++;
        uint32_t v = 0; int nd = 0;
        while (j < n) { int d = s[j] >= '0' && s[j] <= '9' ? s[j] - '0' : (s[j] >= 'a' && s[j] <= 'f' ? s[j] - 'a' + 10 : (s[j] >= 'A' && s[j] <= 'F' ? s[j] - 'A' + 10 : -1)); if (d < 0) break; if (nd >= 6) break; v = v * 16 + (uint32_t)d; nd++; j++; if (!brace && nd == 4) break; }
        if (brace) { if (j >= n || s[j] != '}' || nd == 0) { *bad = -2; return 0; } j++; } else if (nd != 4) { *bad = -2; return 0; }
        if (v == 0 || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) { *bad = -2; return 0; }
        *ol = u8_enc(v, out); return (int)(j - i);
    }
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) { *bad = c; return 0; }
    out[0] = (char)c; *ol = 1; return 2;
}
/* THE DECODED TEXT of the element a..e as it is written (in quotes: without them), with the escapes of lx_esc, into out (room for e - a + 1 bytes: a text is never longer once
 * decoded). 0, or 1 + the place in a of the backslash of a bad escape (*bad as lx_esc says; a '\' at the end of the element is one too: -1) */
static int lx_decode(const char *a, const char *e, char *out, int *bad) {
    const char *a0 = a; size_t m = 0; if (e - a > 1 && *a == '"') { a++; e--; }
    for (const char *s = a; s < e; ) {
        if (*s != '\\') { out[m++] = *s++; continue; }
        int bl, k = lx_esc(s, 0, (size_t)(e - s), out + m, &bl, bad);
        if (!k) { out[m] = 0; return (int)(s - a0) + 1; }
        m += (size_t)bl; s += k;
    }
    out[m] = 0; return 0;
}
/* THE ELEMENT of one line of a data file (file(...), the stream and 'in NAME' alike): the line as it is written, without its end of line (the BOM is skipped when the file is
 * opened); NULL for an empty line. A data file is data: no escapes, no comments, no quotes */
static const char *file_line_elem(char *line) {
    size_t n = strlen(line); while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
    return n ? line : NULL;
}

/* ---------------------------------------------------------------------------------------------------- comments and brackets */
/* THE COMMENT of a line s: where it starts (the '#' at the start of s or after a space or a tab, outside quotes; a backslash takes the character that follows it, so \\# is
 * a '#'), or the end of s. *open = 1 when a quote is not closed */
static const char *lx_comment(const char *s, int *open) {
    const char *p = s;
    for (; *p; p++) {
        if (*p == '\\') { if (p[1]) p++; continue; }
        if (*p == '"') { const char *e = lx_qend(p); if (!e) { *open = 1; return p + strlen(p); } p = e; continue; }
        if (*p == '#' && (p == s || lx_space(p[-1]))) return p;
    }
    return p;
}
/* the bracket of s that is still open at its end (the innermost one; the three kinds count together; a backslash makes the bracket that follows it a character), or the quote that
 * is not closed; NULL when everything is closed */
static const char *lx_unclosed(const char *s) {
    const char *o = NULL; int d = 0, D = 0;
    for (int pass = 0; pass < 2; pass++, D = d, d = 0) for (const char *p = s; *p; p++) {
        if (*p == '\\') { if (p[1]) p++; continue; }
        if (*p == '"') { const char *e = lx_qend(p); if (!e) return p; p = e; continue; }
        if (*p == '(' || *p == '[' || *p == '{') { if (++d == D && pass) o = p; } else if (*p == ')' || *p == ']' || *p == '}') d--;
    }
    return o;
}
/* p inside an expression: advances to the first character of 'stops' outside quotes, braces and parentheses (a backslash skips the character that follows). NULL = not found / open quotes */
static const char *lx_scan(const char *p, const char *stops) {
    int depth = 0;
    for (; *p; p++) {
        if (*p == '"') { const char *e = lx_qend(p); if (!e) return NULL; p = e; continue; }
        if (*p == '\\' && p[1]) { p++; continue; }
        if (*p == '{' || *p == '(') { depth++; continue; }
        if (*p == '}' || *p == ')') { if (depth == 0 && strchr(stops, *p)) return p; if (depth) depth--; continue; }
        if (*p == ',' && depth == 0 && strchr(stops, ',')) return p;
    }
    return NULL;
}
/* p on a bracket ( [ {: the bracket that closes it (the kinds count together), NULL if it is not closed or a quote is not closed */
static const char *lx_close(const char *p) {
    int d = 0;
    for (; *p; p++) {
        if (*p == '\\') { if (p[1]) p++; continue; }
        if (*p == '"') { const char *e = lx_qend(p); if (!e) return NULL; p = e; continue; }
        if (*p == '(' || *p == '[' || *p == '{') d++; else if ((*p == ')' || *p == ']' || *p == '}') && --d == 0) return p;
    }
    return NULL;
}

/* ---------------------------------------------------------------------------------------------------- tokens */
enum { LX_END, LX_WORD, LX_NUM, LX_TEXT, LX_NAME, LX_SYM, LX_ESC, LX_BAD };
/* a token: its kind, the word of the language it is (LXK_, words only), its span s[0..n) in the text (a text with its quotes, a [name] with its brackets, an escape with its
 * backslash), sp = a space or a tab comes right before it. A text whose closing quote is missing is LX_BAD (the span goes to the end). */
typedef struct { int kind, kw, sp; const char *s; size_t n; } LxTok;
#define LX_NAMES 2                    /* [name] is a token (otherwise '[' and ']' are symbols) */
#define LX_DATA 4                     /* a word is not looked up among the words of the language (kw 0): an element of a list */
/* the token at p in the text that starts at s0 (fl: LX_NAMES, LX_DATA): fills *t and returns where it ends */
static const char *lx_tok(const char *s0, const char *p, int fl, LxTok *t) {
    const char *b = p; while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    memset(t, 0, sizeof *t); t->s = p; t->sp = p > b || (p > s0 && lx_space(p[-1]));
    if (!*p) { t->kind = LX_END; return p; }
    if (name_ch(*p)) {
        const char *e = p; int digits = 1;
        while (name_ch(*e) || (*e == '#' && e > p)) { if (*e < '0' || *e > '9') digits = 0; e++; }
        t->kind = digits ? LX_NUM : LX_WORD; t->n = (size_t)(e - p); if (!digits && !(fl & LX_DATA)) t->kw = lx_kw(p, t->n); return e;
    }
    if (*p == '"') { const char *e = lx_qend(p); if (!e) { t->kind = LX_BAD; t->n = strlen(p); return p + t->n; } t->kind = LX_TEXT; t->n = (size_t)(e + 1 - p); return e + 1; }
    if (*p == '[' && (fl & LX_NAMES)) { const char *e = strchr(p, ']'); if (e) { t->kind = LX_NAME; t->n = (size_t)(e + 1 - p); return e + 1; } }
    if (*p == '\\' && p[1]) { t->kind = LX_ESC; t->n = 2; return p + 2; }
    static const char two[][3] = { "==", "!=", "<=", ">=", "=>" };
    t->kind = LX_SYM; t->n = 1;
    for (size_t k = 0; k < sizeof two / sizeof two[0]; k++) if (p[0] == two[k][0] && p[1] == two[k][1]) { t->n = 2; break; }
    return p + t->n;
}
static int lx_sym(const LxTok *t, char c) { return t->kind == LX_SYM && t->n == 1 && t->s[0] == c; }      /* the token is the one-character symbol c */
/* A NAME IN BRACKETS, where a set is declared and wherever a name is cited: s[0..n) (without its brackets and the spaces at its edges) has no text in quotes ([bad words], never
 * ["bad words"]) nor another bracket (a '[' never closed), and begins with a letter, of any script (so no name cites a set written in parentheses, <N>, and an object such as 2c is
 * written in a list, {2c}). 0, or 1 and *at the place of the error */
static int lx_qname_bad(const char *s, size_t n, const char **at) {
    *at = s;
    for (size_t i = 0; i < n; i++) if (s[i] == '"' || s[i] == '[') { if (s[i] == '"') *at = s + i; return 1; }
    return !(n && (uni_class(u8_dec((const unsigned char *)s, u8_clen((const unsigned char *)s, (int)n))) & UC_LETTER));
}

/* ---------------------------------------------------------------------------------------------------- the text of the sets file */
/* the sets file (read into memory: it is small; to free), or the text given in MosaicOptions.sets_text (*own NULL). *nul: the line of a NUL byte, which no text can hold (0: none).
 * NULL: the file cannot be read */
static const char *lx_open(MosaicCtx *sx, const char *path, char **own, int *nul) {
    *own = NULL; *nul = 0; if (sx->sets_text) return sx->sets_text;
    FILE *f = sys_fopen(path, "rb"); if (!f) return NULL;
    size_t cap = 1 << 16, n = 0; char *s = (char *)xmalloc(cap + 1);
    for (size_t k; (k = fread(s + n, 1, cap - n, f)) > 0; ) if ((n += k) == cap) s = (char *)xrealloc(s, (cap *= 2) + 1);
    fclose(f); s[n] = 0; *own = s;
    const char *z = (const char *)memchr(s, 0, n);
    if (z) { *nul = 1; for (const char *q = s; (q = (const char *)memchr(q, '\n', (size_t)(z - q))); q++) ++*nul; }
    return s;
}
/* a line of the file in the text that is parsed: where its part starts there (at), its number, the line as it is written (s) and where its part starts in it (in) */
typedef struct { int at, line, in; const char *s; } LxSeg;
/* THE TEXT OF THE FILE f (changed: its lines are ended in place; without the BOM of Notepad) into w (room for its length + 1): its lines, each without its comment and the spaces at
 * its ends, joined by one space, and their places in seg (room for all the lines); returns how many. A quote never closed on its line (*open) ends the text: it is an error there */
static int lx_lines(char *f, char *w, LxSeg *seg, int *open) {
    int ns = 0, n = 0, line = 0; *open = 0;
    if (!strncmp(f, "\xEF\xBB\xBF", 3)) f += 3;
    for (char *l = f, *nx; l && !*open; l = nx) {
        if ((nx = strchr(l, '\n'))) *nx++ = 0;
        size_t k = strlen(l); while (k && l[k - 1] == '\r') l[--k] = 0;
        const char *a = hc_ws(l), *e = lx_comment(l, open); while (e > a && lx_space(e[-1])) e--;
        line++; if (e <= a) continue;
        if (n) w[n++] = ' ';
        seg[ns++] = (LxSeg){ n, line, (int)(a - l), l }; memcpy(w + n, a, (size_t)(e - a)); n += (int)(e - a);
    }
    w[n] = 0; return ns;
}

/* THE ELEMENT written in [a, e) (an element of a list, an argument that is a text: one rule): without the spaces and tabs at its two
 * ends (a space after an odd number of backslashes is escaped and stays), the whole element in quotes or a bare text, *a and *e its ends. 0, or 1 with *a on the place
 * of the error (the quote that is not closed, the text after the closing one). (The elements read with file() and text() are data of another kind: file_line_elem.) */
static int lx_item(const char **a, const char **e) {
    const char *p = hc_ws(*a), *z = *e, *q;
    while (z > p && lx_space(z[-1])) { const char *b = z - 1; while (b > p && b[-1] == '\\') b--; if ((z - 1 - b) & 1) break; z--; }
    *a = p; *e = z;
    if (z == p || *p != '"') return 0;
    if (!(q = lx_qend(p))) return 1;
    if (q + 1 != z) { *a = q + 1; return 1; }
    return 0;
}

/* ---------------------------------------------------------------------------------------------------- messages */
/* the column of the byte at p in the line src (1 = the first character; a UTF-8 character counts once) */
static int lx_col(const char *src, const char *p) { int c = 1; for (const char *q = src; q < p && *q; q += u8_clen((const unsigned char *)q, (int)(p - q))) c++; return c; }
/* THE MESSAGE OF AN ERROR of the sets file: "PRE" "line L, column C: MESSAGE" (pre is the beginning: "sets: ", "renders: [@renders], ") and, under it, the line src and a '^' under
 * the column (a tab of src is shown as a space, so the mark is under the right character). col <= 0 or src NULL: no column and no mark; line <= 0 (a text that is not a file): no
 * line either. Returns -2 (the code of an error already reported). */
static void lx_mark(MosaicCtx *sx, const char *src, int col) {                                      /* the text src and a '^' under the column col (the end of a message) */
    Sb l = { NULL, 0, 0 }; int c = 1, a = col > 90 ? col - 60 : 1, n = (int)strlen(src); const char *q = src;   /* a long text: 100 characters from 60 before the place */
    for (; *q && c < a + 100; c++) { int k = u8_clen((const unsigned char *)q, n - (int)(q - src)); if (c >= a) sb_add(&l, "%.*s", *q == '\t' ? 1 : k, *q == '\t' ? " " : q); q += k; }
    mosaic_msg(sx, "  %s%s%s\n  %*s^\n", a > 1 ? "..." : "", l.s ? l.s : "", *q ? "..." : "", col - a + (a > 1 ? 3 : 0), ""); free(l.s);
}
static int lx_vdiag(MosaicCtx *sx, const char *pre, int line, int col, const char *src, const char *fmt, va_list ap) {
    sys_mutex_lock(&sx->msg_lock);
    if (line <= 0) mosaic_msg(sx, "%s", pre);
    else if (col > 0 && src) mosaic_msg(sx, "%sline %d, column %d: ", pre, line, col); else mosaic_msg(sx, "%sline %d: ", pre, line);
    va_list a2; va_copy(a2, ap); mosaic_vmsg(sx, fmt, a2); va_end(a2); mosaic_msg(sx, "\n");
    if (col > 0 && src) lx_mark(sx, src, col);
    sys_mutex_unlock(&sx->msg_lock); return -2;
}
static int lx_diag(MosaicCtx *sx, const char *pre, int line, int col, const char *src, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = lx_vdiag(sx, pre, line, col, src, fmt, ap); va_end(ap); return r; }
