/* mosaic_lex.h - THE LEXICON of the sets language: the characters of a name, the words of the language (one table), the texts in quotes and the escapes (one rule), the comments
 * (one rule), the brackets, the tokens with their position, the lines of the sets file (logical lines, data lines and clause lines) and the messages with the line, the column and
 * a mark under the place. Every reader of the sets file takes these rules from here instead of writing them again.
 *
 *   characters    a NAME is written with letters, digits, '_' and the bytes >= 0x80 (name_ch); where a set goes a hyphen joins two words (the parser)
 *   words         LX_WORDS below: every word of the language once, with its category (reserved: never a name in a condition; the others can be a name too, as in
 *                 PostgreSQL's kwlist.h) and the readers that know it; lx_kw finds a word in any case (CASE = case, UNION = union)
 *   texts         "..." is a text; the apostrophe is always a character (don't, 'tis); a '"' opens a text unless it follows a name character (5"); a backslash takes
 *                 the character that follows it, so \" never ends a text (lx_qend); an element (of a list, a text argument) is read by one rule (lx_item)
 *                 and its escapes \\ \n \r \t \uXXXX \u{X...} and '\' + a sign (lx_esc) decoded by one function (lx_decode); matches and the paths take the span as written
 *   comments      '#' starts a comment at the start of a line or after a space or a tab, outside quotes, everywhere (lx_comment); '#' attached to a word is part of the word
 *   brackets      ( [ { open and ) ] } close outside quotes; a backslash makes the bracket that follows it a character (lx_depth, lx_scan)
 *   tokens        lx_tok: a word, a number, a text in quotes, a [name] (only when the reader asks for it), a symbol (!= <= >= => or one character; == too, which no
 *                 rule takes: a syntax error, never two =), an escape \x;
 *                 each with its span in the line (no copy: no length limit) and whether a space comes before it
 *   lines         lx_src_*: the lines of the file or of MosaicOptions.sets_text (the BOM of the first line and the line ends removed); lx_line_kind says what a line is;
 *                 lx_join makes a logical line: without its comment, continued on the next lines while a bracket is open (as Python does); lx_clause says whether a line
 *                 is a clause (where, sep, tail, directions: what a block allows is the table BLK of mosaic_reader.h); lx_more reads the rest of a header (up to
 *                 the next declaration or the first clause)
 *   messages      lx_diag: "sets: line L, column C: MESSAGE", then the line and a '^' under the column (lx_mark: a long line is shown around the place). A text that does
 *                 not follow the grammar has ONE message, LX_SYNTAX, at the place where the reading stops (a bracket or a quote never closed: where it opens); the other
 *                 errors (the text follows the grammar and asks for what cannot be done) say what is wrong in a short sentence, and never how to write it */
#define LX_SYNTAX "syntax error"

/* ---------------------------------------------------------------------------------------------------- characters */
/* THE character of a name written bare, everywhere (the header, the conditions, the pick lines): an ASCII letter, a digit, '_', or a byte >= 0x80 (a letter of another script: Città, Σ).
 * Anything else in a name (a space, a symbol) needs brackets: [bad words], in [bad words]. The hyphen is not a name character in a condition, where it is also the minus: there a name
 * with a hyphen is one where a set or a name goes (in bad-words, pick 2 from bad-words: the parser joins the words); the lines that are not read by the parser yet take it as a
 * part of the word (hc_isid). */
static inline int name_ch(int c) { unsigned char u = (unsigned char)c; return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_' || u >= 0x80; }
static int hc_isid(int c) { return name_ch(c) || c == '-'; }
static inline int lx_space(int c) { return c == ' ' || c == '\t'; }
static const char *hc_ws(const char *p) { while (*p == ' ' || *p == '\t') p++; return p; }
/* comparison of a text with a word ignoring case (ASCII only: accented letters are compared as they are; the words of the language are found with lx_kw). User names are compared
 * with name_eq (mosaic_util.h). */
static int name_ncmp(const char *a, const char *b, size_t n) { for (; n; a++, b++, n--) { int x = (unsigned char)*a, y = (unsigned char)*b; if (x >= 'A' && x <= 'Z') x += 32; if (y >= 'A' && y <= 'Z') y += 32; if (x != y) return x < y ? -1 : 1; if (!x) return 0; } return 0; }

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
    X(ABS, "abs", LW_C) X(ADJACENT, "adjacent", LW_C | LW_AGG) X(ALL, "all", LW_C) X(AND, "and", LW_R) X(ANY, "any", 0) \
    X(ASCENDING, "ascending", LW_C | LW_AGG) X(AT, "at", 0) X(BOTH, "both", 0) X(BOUNDARIES, "boundaries", 0) \
    X(BYTES, "bytes", LW_C | LW_SPROP) X(CAPITALIZE, "capitalize", 0) X(CASE, "case", LW_R) X(CHANGE, "change", 0) X(CIRCULAR, "circular", LW_C) X(CLASSES, "classes", 0) \
    X(COUNT, "count", LW_C | LW_AGG) X(CROSS, "cross", 0) \
    X(DATES, "dates", 0) X(DEACCENT, "deaccent", 0) X(DESCENDING, "descending", LW_C | LW_AGG) \
    X(DIRECTIONS, "directions", 0) X(DISJOINT, "disjoint", LW_C | LW_AGG) X(DISTINCT, "distinct", LW_R) X(DOUBLE, "double", 0) X(DROP, "drop", 0) \
    X(ELSE, "else", LW_R) X(END, "end", LW_R) X(EXACT, "exact", 0) X(EXTRACT, "extract", 0) X(FALSE, "false", LW_R) X(FILE, "file", 0) \
    X(FIRST, "first", LW_C | LW_AGG) X(FLOATING, "floating", 0) X(FLOW, "flow", 0) X(FLOW_ACCENTS, "flow_accents", 0) \
    X(FROM, "from", 0) X(GREATEST, "greatest", LW_C) X(GROUPS, "groups", LW_C | LW_AGG) X(IDX, "idx", LW_C) X(IN, "in", LW_R) \
    X(INSERT, "insert", 0) X(INTERLEAVE, "interleave", 0) X(LAST, "last", LW_C | LW_AGG) X(LEAST, "least", LW_C) X(LEET, "leet", 0) X(LEFT, "left", 0) X(LEN, "len", LW_C | LW_SPROP) \
    X(LIKE, "like", LW_R | LW_SQ) X(LOWERCASE, "lowercase", 0) X(MATCHES, "matches", LW_R | LW_SQ) \
    X(MAX, "max", LW_C | LW_AGG) X(MAX_WORDS, "max_words", 0) X(MD5, "md5", 0) X(MIN, "min", LW_C | LW_AGG) X(MIRROR, "mirror", 0) X(MOD, "mod", LW_C) X(N, "n", LW_C) \
    X(NOT, "not", LW_R) X(NSEG, "nseg", LW_C) X(ONLY, "only", 0) \
    X(OR, "or", LW_R) X(PAD, "pad", 0) X(PATTERN, "pattern", LW_C | LW_AGG) X(PER, "per", 0) \
    X(PERMUTE, "permute", 0) X(PICK, "pick", 0) X(POS, "pos", LW_C) X(POWER, "power", LW_C) X(RANGE, "range", LW_C) \
    X(RAW, "raw", 0) X(REMOVE, "remove", 0) X(RENDERS, "renders", 0) X(REPEAT, "repeat", 0) X(REPLACE, "replace", 0) X(REPLACEMENT, "replacement", 0) X(REVERSE, "reverse", 0) \
    X(RIGHT, "right", 0) X(ROTATE, "rotate", 0) X(RUN, "run", LW_C | LW_AGG) X(SEG, "seg", LW_C) X(SEGMENT, "segment", LW_C) \
    X(SEP, "sep", 0) X(SHA1, "sha1", 0) X(SHA256, "sha256", 0) X(SHA512, "sha512", 0) X(SIGN, "sign", LW_C) \
    X(SN, "sn", LW_C) X(SPOS, "spos", LW_C) X(SQRT, "sqrt", LW_C) X(STRICT, "strict", LW_C) X(SUBSTRING, "substring", 0) \
    X(SUM, "sum", LW_C | LW_AGG) X(SWAP, "swap", 0) X(SWAPCASE, "swapcase", 0) X(TAIL, "tail", 0) X(TEXT, "text", 0) \
    X(THEN, "then", LW_R) X(TRIM, "trim", 0) X(TRUE, "true", LW_R) X(UNION, "union", LW_R) X(UNITS, "units", 0) X(UPPERCASE, "uppercase", 0) \
    X(VALUES, "values", LW_C | LW_AGG) X(VIEWS, "views", 0) X(WHEN, "when", LW_R) X(WHERE, "where", LW_R) \
    X(WITH, "with", 0) X(WORDS, "words", 0)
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
/* THE DELIMITER OF A TEXT is the double quote; the apostrophe is always a character (don't, 'tis, rock'n'roll). A '"' at p (in the line that starts at s0) opens a text,
 * unless it follows a letter, a digit or a non-ASCII character (5" is a character) */
static inline int lx_qopen(const char *s0, const char *p) { return *p == '"' && (p == s0 || !name_ch((unsigned char)p[-1])); }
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
/* THE COMMENT of a line s: where it starts (the '#' at the start of s or after a space or a tab, outside quotes; a backslash takes the character that follows it, so \# is
 * a '#'), or the end of s */
static const char *lx_comment(const char *s) {
    const char *p = s;
    for (; *p; p++) {
        if (*p == '\\') { if (p[1]) p++; continue; }
        if (lx_qopen(s, p)) { const char *e = lx_qend(p); if (!e) return p + strlen(p); p = e; continue; }
        if (*p == '#' && (p == s || lx_space(p[-1]))) return p;
    }
    return p;
}
static void lx_strip_comment(char *s) { *(char *)lx_comment(s) = 0; }
/* the depth of the open brackets ( [ { of s (outside quotes; a backslash makes the bracket that follows it a character): a line with open brackets goes on in the next line.
 * *q = 1 when a quote is not closed: the depth counts no further */
static int lx_depth_q(const char *s, int *q) {
    int d = 0; const char *s0 = s;
    for (; *s; s++) {
        if (*s == '\\') { if (s[1]) s++; continue; }
        if (lx_qopen(s0, s)) { const char *e = lx_qend(s); if (!e) { *q = 1; break; } s = e; continue; }
        if (*s == '(' || *s == '[' || *s == '{') d++; else if (*s == ')' || *s == ']' || *s == '}') d--;
    }
    return d;
}
static int lx_depth(const char *s) { int q = 0; return lx_depth_q(s, &q); }
/* the bracket of s that is still open at its end (the innermost one, counted as lx_depth counts), or the quote that is not closed; NULL when everything is closed */
static const char *lx_unclosed(const char *s) {
    int D = lx_depth(s), d = 0; const char *o = NULL, *s0 = s;
    for (; *s; s++) {
        if (*s == '\\') { if (s[1]) s++; continue; }
        if (lx_qopen(s0, s)) { const char *e = lx_qend(s); if (!e) return s; s = e; continue; }
        if (*s == '(' || *s == '[' || *s == '{') { if (++d == D) o = s; } else if (*s == ')' || *s == ']' || *s == '}') d--;
    }
    return D > 0 ? o : NULL;
}
/* p inside an expression: advances to the first character of 'stops' outside quotes, braces and parentheses (a backslash skips the character that follows). NULL = not found / open quotes */
static const char *lx_scan(const char *p, const char *stops) {
    int depth = 0; const char *p0 = p;
    for (; *p; p++) {
        if (lx_qopen(p0, p)) { const char *e = lx_qend(p); if (!e) return NULL; p = e; continue; }
        if (*p == '\\' && p[1]) { p++; continue; }
        if (*p == '{' || *p == '(') { depth++; continue; }
        if (*p == '}' || *p == ')') { if (depth == 0 && strchr(stops, *p)) return p; if (depth) depth--; continue; }
        if (*p == ',' && depth == 0 && strchr(stops, ',')) return p;
    }
    return NULL;
}
/* p on a bracket ( [ { of the text that starts at s0: the bracket that closes it (the kinds count together, as in lx_depth), NULL if it is not closed or a quote is not closed */
static const char *lx_close(const char *s0, const char *p) {
    int d = 0;
    for (; *p; p++) {
        if (*p == '\\') { if (p[1]) p++; continue; }
        if (lx_qopen(s0, p)) { const char *e = lx_qend(p); if (!e) return NULL; p = e; continue; }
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
/* the token at p in the text that starts at s0 (fl: LX_NAMES, LX_DATA): fills *t and returns where it ends. A comment ('#' at the start or after a space) is the end. */
static const char *lx_tok(const char *s0, const char *p, int fl, LxTok *t) {
    const char *b = p; while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    memset(t, 0, sizeof *t); t->s = p; t->sp = p > b || (p > s0 && lx_space(p[-1]));
    if (!*p || (*p == '#' && (p == s0 || lx_space(p[-1])))) { t->kind = LX_END; return p; }
    if (name_ch(*p)) {
        const char *e = p; int digits = 1;
        while (name_ch(*e) || (*e == '#' && e > p)) { if (*e < '0' || *e > '9') digits = 0; e++; }
        t->kind = digits ? LX_NUM : LX_WORD; t->n = (size_t)(e - p); if (!digits && !(fl & LX_DATA)) t->kw = lx_kw(p, t->n); return e;
    }
    if (lx_qopen(s0, p)) { const char *e = lx_qend(p); if (!e) { t->kind = LX_BAD; t->n = strlen(p); return p + t->n; } t->kind = LX_TEXT; t->n = (size_t)(e + 1 - p); return e + 1; }
    if (*p == '[' && (fl & LX_NAMES)) { const char *e = strchr(p, ']'); if (e) { t->kind = LX_NAME; t->n = (size_t)(e + 1 - p); return e + 1; } }
    if (*p == '\\' && p[1]) { t->kind = LX_ESC; t->n = 2; return p + 2; }
    static const char two[][3] = { "==", "!=", "<=", ">=", "=>" };
    t->kind = LX_SYM; t->n = 1;
    for (size_t k = 0; k < sizeof two / sizeof two[0]; k++) if (p[0] == two[k][0] && p[1] == two[k][1]) { t->n = 2; break; }
    return p + t->n;
}
static int lx_sym(const LxTok *t, char c) { return t->kind == LX_SYM && t->n == 1 && t->s[0] == c; }      /* the token is the one-character symbol c */
/* A NAME IN BRACKETS, where a set is declared and wherever a name is cited: s[0..n) (without its brackets and the spaces at its edges) has no text in
 * quotes ([bad words], never ["bad words"]) and begins with a letter, of any script (so no name cites a set written in parentheses, <N>, and an object such as 2c is written
 * in a list, {2c}). 0, or 1 and *at the place of the error */
static int lx_qname_bad(const char *s, size_t n, const char **at) {
    *at = s;
    for (size_t i = 0; i < n; i++) if (lx_qopen(s, s + i)) { *at = s + i; return 1; }
    return !(n && (uni_class(u8_dec((const unsigned char *)s, u8_clen((const unsigned char *)s, (int)n))) & UC_LETTER));
}

/* ---------------------------------------------------------------------------------------------------- the lines of the sets file */
/* the sets file, or the text given in MosaicOptions.sets_text: the readers take their lines from here */
typedef struct { const char *mem; char *own; size_t len, pos; char *buf; size_t cap, n; int lineno, back, nul; } LxSrc;   /* mem: the text (own: read from the file); n: the length of the current line; back: it is read again; nul: the line of a NUL byte */
/* the whole text: a file is read into memory (a sets file is small), and a NUL byte in it, which no text can hold, is noted in s->nul (the reader refuses the file). -1: the
 * file cannot be read */
static int lx_src_open(MosaicCtx *sx, LxSrc *s, const char *path) {
    memset(s, 0, sizeof *s);
    if (sx->sets_text) { s->mem = sx->sets_text; s->len = strlen(sx->sets_text); return 0; }
    FILE *f = sys_fopen(path, "rb"); if (!f) return -1;
    size_t cap = 1 << 16; s->own = (char *)xmalloc(cap + 1);
    for (size_t k; (k = fread(s->own + s->len, 1, cap - s->len, f)) > 0; ) if ((s->len += k) == cap) s->own = (char *)xrealloc(s->own, (cap *= 2) + 1);
    fclose(f); s->own[s->len] = 0; s->mem = s->own;
    const char *z = (const char *)memchr(s->own, 0, s->len);
    if (z) { s->nul = 1; for (const char *q = s->own; (q = (const char *)memchr(q, '\n', (size_t)(z - q))); q++) s->nul++; }
    return 0;
}
/* the next line of the source, without its end (\n, \r) and, on the first line, without the UTF-8 BOM. NULL at the end. s->lineno is its number. */
static char *lx_src_line(LxSrc *s) {
    if (s->back) { s->back = 0; return s->buf; }
    long long n;
    if (s->pos >= s->len) n = -1;
    else {
        const char *p = s->mem + s->pos, *e = memchr(p, '\n', s->len - s->pos); size_t k = e ? (size_t)(e - p) + 1 : s->len - s->pos;
        if (!s->buf || s->cap < k + 1) { s->cap = k + 1 > (1u << 12) ? k + 1 : (1u << 12); s->buf = (char *)xrealloc(s->buf, s->cap); }
        memcpy(s->buf, p, k); s->buf[k] = 0; s->pos += k; n = (long long)strlen(s->buf);
    }
    if (n < 0) return NULL;
    char *l = s->buf; size_t r = (size_t)n; s->lineno++;
    if (s->lineno == 1 && r >= 3 && (unsigned char)l[0] == 0xEF && (unsigned char)l[1] == 0xBB && (unsigned char)l[2] == 0xBF) { memmove(l, l + 3, r - 2); r -= 3; }   /* UTF-8 BOM (Notepad) */
    while (r && (l[r - 1] == '\n' || l[r - 1] == '\r')) l[--r] = 0;
    s->n = r; return l;
}
static void lx_src_close(LxSrc *s) { free(s->own); s->own = NULL; free(s->buf); s->buf = NULL; s->cap = 0; }
/* what a line of the sets file is: empty or a comment (also after spaces), a [header] or a [@section] (the '[' in the first column), or something else: an element, a clause or a
 * line of a section, as the header above it decides */
enum { LL_BLANK, LL_HEADER, LL_SECTION, LL_TEXT };
static int lx_line_kind(const char *l) {
    const char *f = hc_ws(l);
    if (!*f || *f == '#') return LL_BLANK;
    if (l[0] == '[') return l[1] == '@' ? LL_SECTION : LL_HEADER;
    return LL_TEXT;
}
/* THE LOGICAL LINE that starts with the text t (the rest of the current line of s): t without its comment and, while a bracket is open in what has been read, the next lines of s,
 * each without its comment and the spaces at its edges, joined by one space (an empty line is skipped). The text goes to *j (reset first; clause = 2: after what *j has, t
 * being a next line). A header keeps the first part as it is written (clause = 0); a clause (clause = 1) keeps the spaces before it (the messages show the line as it is written)
 * and loses those at its end. The depth is counted on each line once: a long list over many lines is read in linear time */
static void lx_join(LxSrc *s, const char *t, int clause, Sb *j) {
    if (clause < 2) { j->n = 0; if (j->s) j->s[0] = 0; }
    for (int first = clause < 2, d = 0, q = 0;; first = 0) {
        const char *a = t, *c = lx_comment(t); size_t n0 = j->n;
        if (clause || !first) { if (!first) a = hc_ws(t); while (c > a && lx_space(c[-1])) c--; }
        if (first && !clause) sb_add(j, "%.*s", (int)(c - a), a);
        else if (c > a) sb_add(j, "%s%.*s", j->n || clause == 2 ? " " : "", (int)(c - a), a);
        if (!q) d += lx_depth_q(j->s ? j->s + n0 : "", &q);
        if (d <= 0 || !(t = lx_src_line(s))) return;
    }
}

/* THE ELEMENT written in s0[a..e) (an element of a list, an argument that is a text: one rule): without the spaces and tabs at its two
 * ends (a space after an odd number of backslashes is escaped and stays), the whole element in quotes or a bare text, *a and *e its ends. 0, or 1 with *a on the place
 * of the error (the quote that is not closed, the text after the closing one). (The elements read with file() and text() are data of another kind: file_line_elem.) */
static int lx_item(const char *s0, const char **a, const char **e) {
    const char *p = hc_ws(*a), *z = *e, *q;
    while (z > p && lx_space(z[-1])) { const char *b = z - 1; while (b > p && b[-1] == '\\') b--; if ((z - 1 - b) & 1) break; z--; }
    *a = p; *e = z;
    if (z == p || !lx_qopen(s0, p)) return 0;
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
static int lx_syntax(MosaicCtx *sx, int line, int col, const char *src) { return lx_diag(sx, "sets: ", line, col, src, LX_SYNTAX); }      /* the one message of a text that does not follow the grammar */

/* ---------------------------------------------------------------------------------------------------- the clauses */
/* THE CLAUSES: the words that start a clause line (a block allows some of them: a bit for each) */
enum { CL_WHERE = 1, CL_SEP = 2, CL_TAIL = 4, CL_DIR = 8, CL_N = 4 };
static const int CL_KW[] = { LXK_WHERE, LXK_SEP, LXK_TAIL, LXK_DIRECTIONS };
/* THE FIRST WORD OF A LINE: the clause among ok (CL_*) that the text starts with, in any case, followed by what it takes after a space or attached (where(len > 3),
 * sep{"-"}; where-x and where#x are words of their own, as for lx_tok): its index k (CL_KW[k]), -1 otherwise. It runs on every data line: the word is not read as a token */
static int lx_clause(const char *text, int ok) {
    const char *p = text; while (lx_space(*p) || *p == '\r') p++;
    for (int k = 0; ok >> k; k++) { const LxWord *w = &LX_WORDTAB[CL_KW[k]]; if ((ok >> k & 1) && !name_ncmp(p, w->w, w->len) && !hc_isid(p[w->len]) && p[w->len] != '#') return k; }
    return -1;
}
/* A HEADER GOES ON TO THE NEXT DECLARATION. The lines after it (in *j, read by lx_join) are a part of it, an end of line being a space, up to a [header], a [@section] or a
 * line that starts with a clause word (put back for the reader of the lines); the empty lines and the comments are skipped */
static void lx_more(LxSrc *s, Sb *j) {
    for (char *t; (t = lx_src_line(s)); ) {
        int k = lx_line_kind(t);
        if (k == LL_BLANK) continue;
        if (k != LL_TEXT || lx_clause(t, (1 << CL_N) - 1) >= 0) { s->back = 1; return; }
        lx_join(s, t, 2, j);
    }
}
