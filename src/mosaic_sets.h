/* mosaic_sets.h - THE SETS IN MEMORY. The state of the sets is a family of parallel arrays on the context (SET, NEL, SETNAME, STEPS, OFF, ... through the macros of
 * mosaic_state.h); mosaic_reserve_slots lengthens them, so the number of sets and of elements has no cap but the memory. Here: the room, the elements of a set and the index
 * that keeps each of them once, a new slot, the set a name is (also a predefined one) and the name of a set in the messages. */

/* --- STREAMING (huge files) --- a set with 'text', or the piece that reads the most bytes from 'file' sets (a set or one union of them: check_sets), is NOT loaded into
 *     RAM: it is read "as a stream" from the disk, one line = one seed, its functions applied line by line (mosaic_stream.h). ONE such set, in the backbone, without elements
 *     listed under it (the other 'file' sets are read into memory). It is the outer loop: for each line the other sets (in RAM) are enumerated around it. Constant memory. */

/* --- ORDER --- backbone = non-floating sets in file order; floating = those with the flag 'floating' (they slide) --- */

/* --- separators and tails: the sep and tail lines of the candidate, exactly those ("" is no separator, no tail); without such lines, none (SEPS[0] = "", TAILS[0] = "") --- */

static void mosaic_reserve_slots(MosaicCtx *sx, int need) {         /* guarantees room for 'need' sets (no cap on their number) */
    if (need <= NSETCAP) return;
    int nc = NSETCAP ? NSETCAP : 64; while (nc < need) nc *= 2;
#define GROW(a) a = (__typeof__(a))grow0((void *)a, sizeof *a, NSETCAP, nc)
    GROW(SET); GROW(TRACE_IN); GROW(TRACE_K); GROW(NEL); GROW(SET_CAP); GROW(ARENAS); GROW(NARENAS); GROW(COPIES); GROW(NCOPIES); GROW(SETNAME); GROW(HEADER_TEXT); GROW(PICK_NAME); GROW(SPATH); GROW(TEXT_SPEC); GROW(TEXT_INDEX); GROW(TEXT_POSITIONAL); GROW(REQUIRED);
    GROW(STEPS); GROW(PART_LISTS); GROW(NPART_LISTS); GROW(PART_DEF); GROW(COMPOSITE); GROW(PARENT_COMPOSITE); GROW(EXPDONE); GROW(CBSTATE); GROW(READY); GROW(USER_OFF); GROW(HEADER_LINE); GROW(OFF); GROW(UNION_GROUP); GROW(UNION_WHERE); GROW(ISFLOATING); GROW(MERGED_INTO);
    GROW(BACKBONE); GROW(FLOATING);
#undef GROW
    NSETCAP = nc;
}
static void set_reserve(MosaicCtx *sx, int i, int need) {        /* room for 'need' elements in SET[i] */
    if (SET_CAP[i] >= need) return;
    int nc = SET_CAP[i] ? SET_CAP[i] : 16; while (nc < need) nc *= 2;
    SET[i] = (char **)xrealloc(SET[i], sizeof(char *) * (size_t)nc);
    SET_CAP[i] = nc;
}
static void set_push(MosaicCtx *sx, int i, char *s) { if (NEL[i] >= SET_CAP[i]) set_reserve(sx, i, NEL[i] + 1); SET[i][NEL[i]++] = s; }
/* the elements of set i are either one malloc each, or all inside the arena blocks ARENAS[i] (a composite built in one piece): set_clear frees them either way */
static void set_trace_free(MosaicCtx *sx, int i) { if (TRACE_IN[i]) { for (int k = 0; k < NEL[i]; k++) free(TRACE_IN[i][k]); free(TRACE_IN[i]); free(TRACE_K[i]); TRACE_IN[i] = NULL; TRACE_K[i] = NULL; } }
/* the variants of a context whose trace follows them into set i (c->tr_in indexed like c->v; the context forgets it) */
static void set_take_trace(MosaicCtx *sx, int i, ExpCtx *c, int n) {
    if (!c->tr_in) return;
    if (c->tr_cap < n) { c->tr_in = (char **)xrealloc(c->tr_in, sizeof(char *) * (size_t)n); c->tr_k = (unsigned char *)xrealloc(c->tr_k, (size_t)n); memset(c->tr_in + c->tr_cap, 0, sizeof(char *) * (size_t)(n - c->tr_cap)); memset(c->tr_k + c->tr_cap, 0, (size_t)(n - c->tr_cap)); c->tr_cap = n; }
    for (int k = n; k < c->tr_cap; k++) free(c->tr_in[k]);
    TRACE_IN[i] = c->tr_in; TRACE_K[i] = c->tr_k; c->tr_in = NULL; c->tr_k = NULL; c->tr_cap = 0;
}
static void set_clear(MosaicCtx *sx, int i) {
    set_trace_free(sx, i);
    if (NARENAS[i]) { for (int b = 0; b < NARENAS[i]; b++) free(ARENAS[i][b]); free(ARENAS[i]); ARENAS[i] = NULL; NARENAS[i] = 0; }
    else if (SET[i]) for (int k = 0; k < NEL[i]; k++) free(SET[i][k]);
    NEL[i] = 0;
}
/* the variants of an arena context become the elements of set i WITHOUT a copy: the set takes the array and the arena blocks (the context is left empty) */
static void set_take_arena(MosaicCtx *sx, int i, ExpCtx *c) {
    set_clear(sx, i); free(SET[i]);
    set_take_trace(sx, i, c, c->n);
    SET[i] = c->v; NEL[i] = c->n; SET_CAP[i] = c->cap; c->v = NULL; c->cap = 0; c->n = 0;
    NARENAS[i] = 1 + c->nxa; ARENAS[i] = (char **)xmalloc(sizeof(char *) * (size_t)NARENAS[i]);
    ARENAS[i][0] = c->arena0; for (int b = 0; b < c->nxa; b++) ARENAS[i][b + 1] = c->xa[b];
    c->arena0 = c->arena = NULL; c->acap0 = c->acap = c->alen = 0; c->nxa = 0;
}
/* index to eliminate duplicates while elements are added to a set (hash table, doubles by itself): the insertion of N elements costs O(N), not O(N^2) */
static void si_insert(SetIdx *x, const char *const *v, int idx) { unsigned m = (unsigned)x->cap - 1, h = exp_hash(v[idx]) & m; while (x->t[h]) h = (h + 1) & m; x->t[h] = idx + 1; }
static void si_init(MosaicCtx *sx, SetIdx *x, int i) {
    int cap = 64; while (cap < 4 * (NEL[i] + 16)) cap *= 2;
    x->cap = cap; x->t = (int *)xcalloc((size_t)cap, sizeof(int));
    for (int k = 0; k < NEL[i]; k++) si_insert(x, (const char *const *)SET[i], k);
}
static void si_free(SetIdx *x) { free(x->t); x->t = NULL; x->cap = 0; }
static int si_add(MosaicCtx *sx, SetIdx *x, int i, const char *s, int own) {   /* 1 = added, 0 = was already there (the empty text written is an element too); own: s is the set's now (freed if it was there) */
    sx->si_dup = 0;
    unsigned m = (unsigned)x->cap - 1, h = exp_hash(s) & m;
    while (x->t[h]) { if (!strcmp(SET[i][x->t[h] - 1], s)) { sx->si_dup = x->t[h]; if (own) free((char *)s); return 0; } h = (h + 1) & m; }
    sx->si_dup = 0;
    set_push(sx, i, own ? (char *)s : xstrdup(s));
    if ((size_t)NEL[i] * 2 > (size_t)x->cap) { SetIdx n2; n2.cap = x->cap * 2; n2.t = (int *)xcalloc((size_t)n2.cap, sizeof(int)); for (int k = 0; k < NEL[i]; k++) si_insert(&n2, (const char *const *)SET[i], k); free(x->t); *x = n2; }
    else x->t[h] = NEL[i];
    return 1;
}
/* an element written again in a set (the line, or the list of the header): it stays one element, and the set remembers that it was written once more (the copies of a pool: [urn] {B, B, R}) */
static void set_dup(MosaicCtx *sx, int i) {
    int k = sx->si_dup - 1; if (k < 0) return;
    if (NCOPIES[i] <= k) { int nn = NEL[i] > k + 1 ? NEL[i] : k + 1; COPIES[i] = (int *)xrealloc(COPIES[i], sizeof(int) * (size_t)nn); memset(COPIES[i] + NCOPIES[i], 0, sizeof(int) * (size_t)(nn - NCOPIES[i])); NCOPIES[i] = nn; }
    if (COPIES[i][k] < 1000000) COPIES[i][k]++;
}
/* new set slot with all the options zeroed (also used by the pools, which are expanded with the same pipeline as the sets); no cap on the number of sets */
static void slot_init(MosaicCtx *sx, int cur) {
    REQUIRED[cur] = 1; free(SPATH[cur]); SPATH[cur] = NULL; TEXT_SPEC[cur] = NULL; TEXT_INDEX[cur] = NULL; TEXT_POSITIONAL[cur] = 0;
    OFF[cur] = 0; steps_free(STEPS[cur]); STEPS[cur] = NULL; free(PART_LISTS[cur]); PART_LISTS[cur] = NULL; NPART_LISTS[cur] = 0; PART_DEF[cur] = NULL; COMPOSITE[cur] = NULL; PARENT_COMPOSITE[cur] = 0; EXPDONE[cur] = BUILD_TODO; USER_OFF[cur] = 0; HEADER_LINE[cur] = 0; UNION_GROUP[cur] = -1; UNION_WHERE[cur] = NULL; ISFLOATING[cur] = 0; MERGED_INTO[cur] = -1; PICK_NAME[cur] = NULL;
}
/* THE INDEX OF THE NAMES OF THE SETS: a name folded as the names compare (ast_fold) -> the last slot that got it, so that a name is found in one step however many sets
 * there are (RD); an entry whose slot has another name now (the candidate written as a cross, a slot given back) is not taken. The keys are owned by the index */
static char *nm_fold(const char *s, size_t n) { Sb f = { NULL, 0, 0 }; ast_fold(&f, s, (int)n); return f.s ? f.s : xstrdup(""); }
static int nm_find(MosaicCtx *sx, const char *name) { char *f = nm_fold(name, strlen(name)); int k = pkh_get(&sx->nmix, f); free(f); return k >= 0 && k < NSETS && name_eq(SETNAME[k], name) ? k : -1; }
static int new_set_slot(MosaicCtx *sx, const char *name) {
    mosaic_reserve_slots(sx, NSETS + 1);
    int cur = NSETS++;
    SETNAME[cur] = xstrdup(name); slot_init(sx, cur);
    char *f = nm_fold(name, strlen(name)); int had = pkh_get(&sx->nmix, f) >= 0; pkh_put(&sx->nmix, f, cur); if (had) free(f);
    return cur;
}
/* THE PREDEFINED SETS, sets like the others that the file does not declare: the characters from lo to hi whose classes (mosaic_unicode.h) have all of want and none of no.
 * The simple ones are ASCII, the extended ones (...Ext) take every script; vowels, consonants and letters are lower case (the capitals: letters uppercase), and lettersExt has
 * also the letters of the scripts without case (日本, the Arabic and the Hebrew letters), which are not capitals either */
static const struct { const char *name; uint32_t lo, hi; unsigned want, no; } SET_PREDEF[] = {
    { "vowels", 'a', 'z', UC_LOWER | UC_VOWEL, 0 }, { "consonants", 'a', 'z', UC_LOWER, UC_VOWEL }, { "letters", 'a', 'z', UC_LOWER, 0 }, { "digits", '0', '9', UC_DIGIT, 0 },
    { "symbols", '!', '~', UC_SYMBOL, 0 }, { "spaces", '\t', ' ', UC_SPACE, 0 }, { "vowelsExt", 1, 0x10FFFF, UC_LOWER | UC_VOWEL, 0 }, { "consonantsExt", 1, 0x10FFFF, UC_LOWER, UC_VOWEL },
    { "lettersExt", 1, 0x10FFFF, UC_LETTER, UC_UPPER }, { "digitsExt", 1, 0x10FFFF, UC_DIGIT, 0 }, { "symbolsExt", 1, 0x10FFFF, UC_SYMBOL, 0 }, { "spacesExt", 1, 0x10FFFF, UC_SPACE, 0 } };
/* the citations: set j named in a condition or used as a list of values by the set by (-1: the candidate or a chain); j cited by a set outside in[0, nin) that is not
 * switched off (a set switched off is never built: what it cites is not used) */
static int int_in(const int *v, int n, int x) { for (int q = 0; q < n; q++) if (v[q] == x) return 1; return 0; }
static void cite_add(MosaicCtx *sx, int j, int by) { sx->cite = (int *)xrealloc(sx->cite, sizeof(int) * (size_t)(2 * sx->ncite + 2)); sx->cite[2 * sx->ncite] = j; sx->cite[2 * sx->ncite++ + 1] = by; }
static int cite_by(const MosaicCtx *sx, int j, const int *in, int nin) { for (int c = 0; c < sx->ncite; c++) { int by = sx->cite[2 * c + 1]; if (sx->cite[2 * c] == j && !int_in(in, nin, by) && (by < 0 || !USER_OFF[by])) return 1; } return 0; }
/* THE SET A NAME IS (in any case): one of the file (read with its header), otherwise a predefined set, made now; -1 none. The names are looked up when the whole file is read,
 * so a set of the file with the same name replaces a predefined one, and a predefined set that no name cites does nothing */
static int hc_find_set(MosaicCtx *sx, const char *name) {
    int k = nm_find(sx, name); if (k >= 0 && HEADER_TEXT[k] && SETNAME[k][0] != '<') return k;
    for (size_t p = 0; p < sizeof SET_PREDEF / sizeof SET_PREDEF[0]; p++) {
        if (!name_eq(SET_PREDEF[p].name, name)) continue;
        int j = new_set_slot(sx, SET_PREDEF[p].name); HEADER_TEXT[j] = xstrdup(""); OFF[j] = 1;       /* (it never enters the candidates on its own) */
        for (uint32_t c = SET_PREDEF[p].lo; c <= SET_PREDEF[p].hi; c++) {
            unsigned k = uni_class(c); char b[5];
            if ((k & SET_PREDEF[p].want) == SET_PREDEF[p].want && !(k & SET_PREDEF[p].no)) { b[u8_enc(c, b)] = 0; set_push(sx, j, xstrdup(b)); }
        }
        return j;
    }
    return -1;
}
/* the name of a set for the messages: a set written in parentheses (internal name <N>) is shown with its text, a list in braces as it is written */
static void set_label_in(MosaicCtx *sx, int i, Sb *o, int depth) {           /* the text of a set in parentheses, with the sets in parentheses inside it written out too */
    if (SETNAME[i][0] != '<' || !HEADER_TEXT[i] || depth > 4) { sb_add(o, "%s", SETNAME[i]); return; }
    const char *t = HEADER_TEXT[i], *e = *t == '{' ? lx_close(t, t) : NULL; int par = !e || e[1];       /* (one list in braces: no parentheses around it) */
    if (par) sb_add(o, "(");
    for (const char *p = HEADER_TEXT[i]; *p; ) {
        if (*p == '<' && isdigit((unsigned char)p[1])) {
            const char *e = p + 1; while (isdigit((unsigned char)*e)) e++;
            if (*e == '>') { int j = -1; for (int q = 0; q < NSETS && j < 0; q++) if (!strncmp(SETNAME[q], p, (size_t)(e + 1 - p)) && !SETNAME[q][e + 1 - p]) j = q;
                             if (j >= 0) { set_label_in(sx, j, o, depth + 1); p = e + 1; continue; } }
        }
        sb_add(o, "%c", *p++);
    }
    if (par) sb_add(o, ")");
}
static const char *set_lbl(MosaicCtx *sx, int i) {                                 /* (in one of the four buffers of the context: up to four names in a message; -1: the candidate) */
    if (i < 0 || i == sx->cfn - 1) return sx->lw_name ? sx->lw_name : "the candidate";   /* (the candidate written as a cross, and the hidden set of its functions: its name) */
    if (SETNAME[i][0] != '<' || !HEADER_TEXT[i]) return SETNAME[i];
    char *buf = sx->lbl_buf[sx->lbl_k = (sx->lbl_k + 1) & 3]; size_t n = sizeof sx->lbl_buf[0];
    Sb o = { NULL, 0, 0 }; set_label_in(sx, i, &o, 0);
    size_t l = o.s ? strlen(o.s) : 0; snprintf(buf, n, "%.*s%s", (int)(l > n - 4 ? n - 4 : l), o.s ? o.s : "", l > n - 4 ? "..." : ""); free(o.s); return buf;
}
/* a path in the messages as the system writes it: on Windows with \ only (the folder of the sets file has \, the file may write sub/x.txt). Only what is printed: the
 * path itself stays as written, and so does the signature of the file */
static const char *path_shown(MosaicCtx *sx, const char *p) {
    free(sx->shown); sx->shown = xstrdup(p); for (char *c = sx->shown; *c; c++) if (*c == '/') *c = SYS_SEP;
    return sx->shown;
}
/* the set that uses i as an ingredient, skipping the sets written in parentheses (they have no name of their own; one that nobody uses yet shows its text) */
static const char *owner_name(MosaicCtx *sx, int i) { int o = PARENT_COMPOSITE[i] - 1, g = 0; while (o >= 0 && SETNAME[o][0] == '<' && PARENT_COMPOSITE[o] && g++ < 1000) o = PARENT_COMPOSITE[o] - 1; return o >= 0 ? set_lbl(sx, o) : "?"; }
/* THE SET A NAME WRITTEN WHERE A SET GOES IS (a component, a part, the pool, sep NAME, change(K, NAME), 'pieces' on): a declared set, or the internal name <N> of a set written in
 * parentheses, exactly (a declared name begins with a letter). -1 none */
static int set_find(MosaicCtx *sx, const char *name) {
    int j = name ? hc_find_set(sx, name) : -1;
    return j < 0 && name && name[0] == '<' ? nm_find(sx, name) : j;
}
