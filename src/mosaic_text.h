/* mosaic_text.h - the set source  text("book.txt", max = 30, ...): the substrings of one or more big texts, in different renditions.
 *
 * The text is read once and turned into one or more RENDITIONS (flow, flow_accents, exact), written one after the other in a single buffer, each closed by a '\0' (no substring
 * crosses a '\0'). In the exact rendition consecutive spaces, tabs and newlines become ONE space and no substring starts with a space. The elements of the set are the DISTINCT substrings of that buffer from min to max characters long (code points), and possibly only those that start
 * at the start of a word and end at the end of a word (boundaries = words, max_words = K).
 *
 * SORTED MODE (enough RAM). The starting positions are sorted as suffixes (comparison limited to 4*max bytes, ties broken by position: the order does not depend on the sorter).
 * After sorting, the distinct substrings come out suffix by suffix: suffix r carries the lengths l = min..max (only the valid ones) that have NOT already come out from the previous
 * suffixes with the same prefix. The state E (one bit per length: "the prefix of this length has already come out") is updated with the prefix, in characters, common with the previous
 * suffix: the bits beyond the common prefix are cleared. Every TX_B suffixes a snapshot of E and the cumulative count are saved: the k-th element is found again with a binary
 * search among the blocks and at most TX_B suffixes to re-evaluate; a cursor (one per thread, in LzCtx) makes the next element O(1).
 * POSITIONAL MODE (RAM is not enough for the suffix array). The elements come out in the order of the text, without removing the duplicates (the count is a maximum): no array, no E.
 * Everything the module reads after construction is read-only: the threads share the index. */
#define TX_B 64                          /* suffixes per block (snapshot of E and cumulative count) */
#define TX_NONE ((uint64_t)-1)
#define TX_MAXC 1000                     /* cap on 'max' (characters) */
#define TX_V_FLOW 1u
#define TX_V_FLOWA 2u
#define TX_V_EXACT 4u

struct TxIdx {
    unsigned char *T; uint64_t N;        /* the renditions concatenated, each terminated by '\0'; after N there are guard zeros */
    uint8_t *ws, *we;                    /* only with boundaries = words: one bit per byte: "a word starts here" / "a word ends here (boundary before this byte)" */
    uint32_t *sa; uint64_t nsa;          /* sorted mode: the starting positions in suffix order; nsa = how many (also in positional mode) */
    int dedup, maxc, minc, words, maxwords, EW;
    uint64_t total;                      /* the elements (in positional mode, a maximum: with the duplicates) */
    uint64_t nblk, *cum, *snap, *bpos;   /* cum[b] = elements before block b (nblk + 1 entries); snap[b * EW ..] = E at the start of the block; bpos[b] = position of the first suffix (positional mode) */
    uint64_t sig, bytes, nraw; int nviews; uint64_t badbytes;
};

typedef struct { unsigned char *p; uint64_t n, cap; uint8_t *ws, *we; int words; } TxBuf;
typedef struct { const TxIdx *ix; uint64_t r, pos, k0; int cnt, loaded; uint64_t *E, *M; uint32_t *bl; } TxCur;   /* ix: the index the cursor was made for (its buffers are sized on it) */

static inline int tx_iscont(unsigned c) { return (c & 0xC0) == 0x80; }
static inline int tx_clen(unsigned c) { return c < 0xC0 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : c < 0xF8 ? 4 : 1; }
static inline int tx_pop(uint64_t x) { return __builtin_popcountll(x); }
static inline int tx_isspace(uint32_t c) { return (uni_class(c) & UC_SPACE) != 0 || c == '\t'; }
static inline int tx_isdash(uint32_t c) { return c >= 0x2012 && c <= 0x2015; }          /* long dash, medium dash...: they separate words, like the space */
static inline int tx_bit(const uint8_t *b, uint64_t i) { return (b[i >> 3] >> (i & 7)) & 1; }
static inline void tx_setbit(uint8_t *b, uint64_t i) { b[i >> 3] |= (uint8_t)(1u << (i & 7)); }

static int tx_need(TxBuf *b, uint64_t extra) {
    if (b->n + extra + 2 <= b->cap) return 0;
    uint64_t nc = b->cap * 2 > b->n + extra + 4096 ? b->cap * 2 : b->n + extra + 4096;
    if (nc > 0xFFFFF000ULL) return -1;
    unsigned char *p = (unsigned char *)realloc(b->p, nc); if (!p) return -1; b->p = p;
    if (b->words) {
        uint64_t ob = b->ws ? b->cap / 8 + 1 : 0, nb = nc / 8 + 1;
        uint8_t *w = (uint8_t *)realloc(b->ws, nb), *e = (uint8_t *)realloc(b->we, nb); if (w) b->ws = w; if (e) b->we = e; if (!w || !e) return -1;
        memset(b->ws + ob, 0, nb - ob); memset(b->we + ob, 0, nb - ob);
    }
    b->cap = nc; return 0;
}
static void tx_emit_cp(TxBuf *b, uint32_t c) { char t[8]; int l = u8_enc(c, t); memcpy(b->p + b->n, t, (size_t)l); b->n += (uint64_t)l; }

/* a rendition of the text raw[0..n): kind = TX_V_*. Returns 0 or -1 (memory). Bytes that are not valid UTF-8 are ignored (they are counted).
 * A WORD is a sequence of characters without spaces (neither long dashes nor a double '-'), as it is written in the original text: "said," is a word, and in flow it becomes "said".
 * In the exact rendition every sequence of spaces, tabs and newlines becomes ONE space. */
static int tx_add_view(TxBuf *b, const unsigned char *raw, size_t n, unsigned kind, uint64_t *bad) {
    size_t i = 0; int inw = 0, lastsp = 0; uint32_t prevc = 0;
    if (n >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF) i = 3;
    while (i < n) {
        const unsigned char *p = raw + i; int l = u8_clen(p, (int)(n - i));
        if (l == 1 && p[0] >= 0x80) { (*bad)++; i++; continue; }
        uint32_t c = l == 1 ? p[0] : u8_dec(p, l); size_t i0 = i; i += (size_t)l;
        if (c == 0 || c == 0xFEFF || c == 0x7F) continue;
        if (c < 0x20 && c != '\t' && c != '\r' && c != '\n') continue;
        int sp = tx_isspace(c) || c == '\r' || c == '\n';
        int sep = sp || tx_isdash(c) || (c == '-' && ((i < n && raw[i] == '-') || prevc == '-'));
        prevc = c;
        if (tx_need(b, 16)) return -1;
        if (b->words) { if (!sep && !inw) tx_setbit(b->ws, b->n); else if (sep && inw) tx_setbit(b->we, b->n); }
        inw = !sep;
        if (kind == TX_V_EXACT) {
            if (sp) { if (!lastsp) b->p[b->n++] = ' '; lastsp = 1; }
            else { memcpy(b->p + b->n, raw + i0, (size_t)l); b->n += (uint64_t)l; lastsp = 0; }
        } else {
            unsigned cl = uni_class(c);
            if (cl & (UC_LETTER | UC_DIGIT)) {
                uint32_t lo = cp_lower(c);
                if (kind == TX_V_FLOW) { char t[8]; int r = cp_deaccent(lo, t); if (r < 0) tx_emit_cp(b, lo); else { memcpy(b->p + b->n, t, (size_t)r); b->n += (uint64_t)r; } }
                else tx_emit_cp(b, lo);
            } else if ((cl & UC_MARK) && kind == TX_V_FLOWA) tx_emit_cp(b, c);
        }
    }
    if (tx_need(b, 16)) return -1;
    if (b->words && inw) tx_setbit(b->we, b->n);
    b->p[b->n++] = 0; return 0;
}
static int tx_read_file(const char *path, unsigned char **out, size_t *n) {       /* 0, -1: no text file (text_fopen, a NUL byte), -2: out of memory */
    FILE *f = text_fopen(path); if (!f) return -1;
    size_t cap = 1 << 20, len = 0; unsigned char *p = (unsigned char *)malloc(cap); if (!p) { fclose(f); return -2; }
    for (;;) {
        if (len == cap) { cap *= 2; unsigned char *q = (unsigned char *)realloc(p, cap); if (!q) { free(p); fclose(f); return -2; } p = q; }
        size_t r = fread(p + len, 1, cap - len, f); if (r == 0) break; len += r;
    }
    fclose(f); if (memchr(p, 0, len)) { free(p); return -1; }
    *out = p; *n = len; return 0;
}

/* ---- comparison and sorting of the suffixes: multikey quicksort limited to K bytes; equal strings (or equal up to a '\0') are ordered by position ---- */
typedef struct { const unsigned char *T; int K; } TxSort;
static int tx_scmp(const TxSort *S, uint32_t a, uint32_t b, int d) {
    const unsigned char *x = S->T + a, *y = S->T + b;
    for (int j = d; j < S->K; j++) { if (x[j] != y[j]) return x[j] < y[j] ? -1 : 1; if (!x[j]) break; }
    return a < b ? -1 : a > b;
}
static int tx_u32cmp(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return x < y ? -1 : x > y; }
static void tx_mkqs(const TxSort *S, uint32_t *a, int64_t n, int d) {
    for (;;) {
        if (n < 2) return;
        if (n < 20) { for (int64_t i = 1; i < n; i++) { uint32_t v = a[i]; int64_t j = i - 1; while (j >= 0 && tx_scmp(S, a[j], v, d) > 0) { a[j + 1] = a[j]; j--; } a[j + 1] = v; } return; }
        if (d >= S->K) { qsort(a, (size_t)n, sizeof *a, tx_u32cmp); return; }
        const unsigned char *T = S->T;
        int x = T[a[0] + d], y = T[a[n / 2] + d], z = T[a[n - 1] + d];
        int v = x < y ? (y < z ? y : (x < z ? z : x)) : (x < z ? x : (y < z ? z : y));
        int64_t lt = 0, i = 0, gt = n;
        while (i < gt) { int c = T[a[i] + d]; if (c < v) { uint32_t t = a[lt]; a[lt++] = a[i]; a[i++] = t; } else if (c > v) { uint32_t t = a[--gt]; a[gt] = a[i]; a[i] = t; } else i++; }
        tx_mkqs(S, a, lt, d); tx_mkqs(S, a + gt, n - gt, d);
        if (v == 0) { qsort(a + lt, (size_t)(gt - lt), sizeof *a, tx_u32cmp); return; }          /* equal up to the '\0' */
        a += lt; n = gt - lt; d++;
    }
}

/* the same order on all the cores: the suffixes are split by their first byte (stable, so each bucket keeps the increasing positions) and the buckets are sorted
 * in parallel from the second byte on. The comparison is a total order (equal texts: by position), so the result is identical to one tx_mkqs. */
typedef struct { const TxSort *S; uint32_t *sa; const int64_t *off, *cnt; const int *ord; volatile int next; } TxPar;
static void *tx_par_worker(void *v) {
    TxPar *X = (TxPar *)v;
    for (;;) { int k = __atomic_fetch_add(&X->next, 1, __ATOMIC_RELAXED); if (k >= 255) return NULL; int b = X->ord[k]; tx_mkqs(X->S, X->sa + X->off[b], X->cnt[b], 1); }
}
static void tx_sort(MosaicCtx *sx, const TxSort *S, uint32_t *sa, int64_t n) {
    int nth = THREADS > 0 ? THREADS : sys_ncpu(); if (nth > 64) nth = 64;
    uint32_t *tmp = (n >= (1 << 20) && S->K >= 1 && nth >= 2) ? (uint32_t *)malloc((size_t)n * 4) : NULL;
    if (!tmp) { tx_mkqs(S, sa, n, 0); return; }
    int64_t cnt[256] = { 0 }, off[256], o = 0;
    for (int64_t i = 0; i < n; i++) cnt[S->T[sa[i]]]++;
    for (int b = 0; b < 256; b++) { off[b] = o; o += cnt[b]; }
    { int64_t at[256]; memcpy(at, off, sizeof at); for (int64_t i = 0; i < n; i++) tmp[at[S->T[sa[i]]]++] = sa[i]; }
    memcpy(sa, tmp, (size_t)n * 4); free(tmp);                       /* bucket 0 (empty suffixes) is already in position order, as tx_mkqs leaves it */
    int ord[255]; for (int b = 1; b < 256; b++) ord[b - 1] = b;
    for (int i = 1; i < 255; i++) { int v = ord[i], j = i - 1; while (j >= 0 && cnt[ord[j]] < cnt[v]) { ord[j + 1] = ord[j]; j--; } ord[j + 1] = v; }   /* biggest buckets first */
    TxPar X = { S, sa, off, cnt, ord, 0 }; SysThread th[64]; int nt = 0;
    for (int t = 0; t < nth - 1; t++) if (!sys_thread_create(&th[nt], tx_par_worker, &X)) nt++;
    tx_par_worker(&X);
    for (int t = 0; t < nt; t++) sys_thread_join(&th[t]);
}
/* the characters equal at the start of two suffixes (at most maxc), without crossing a '\0' */
static int tx_lcp(const unsigned char *a, const unsigned char *b, int maxc) {
    int L = 0; size_t d = 0;
    for (;;) {
        unsigned char x = a[d], y = b[d]; if (x != y || x == 0) return L;
        d++; if (!tx_iscont(a[d])) { if (++L >= maxc) return maxc; }
    }
}
/* the suffix at pos: clears in E the bits beyond the prefix common with 'prev' (sorted mode), writes in M the NEW lengths (bit l-1) and in bl[l] the bytes of the first l characters. Returns how many. */
static int tx_eval(const TxIdx *ix, uint64_t pos, uint64_t prev, uint64_t *E, uint64_t *M, uint32_t *bl) {
    const int EW = ix->EW, maxc = ix->maxc; const unsigned char *T = ix->T;
    if (ix->dedup) {
        int L = prev == TX_NONE ? 0 : tx_lcp(T + pos, T + prev, maxc);
        for (int w = 0; w < EW; w++) { int lo = w * 64; if (L <= lo) E[w] = 0; else if (L < lo + 64) E[w] &= (((uint64_t)1 << (L - lo)) - 1); }
    }
    memset(M, 0, (size_t)EW * 8);
    uint64_t q = pos; int l = 0, wc = 0, cnt = 0;
    while (l < maxc && T[q]) {
        if (ix->words && tx_bit(ix->ws, q)) wc++;
        q += (uint64_t)tx_clen(T[q]); l++; bl[l] = (uint32_t)(q - pos);
        if (ix->words && ix->maxwords && wc > ix->maxwords) break;
        if (l >= ix->minc && (!ix->words || tx_bit(ix->we, q))) M[(l - 1) >> 6] |= (uint64_t)1 << ((l - 1) & 63);
    }
    for (int w = 0; w < EW; w++) { if (ix->dedup) { M[w] &= ~E[w]; E[w] |= M[w]; } cnt += tx_pop(M[w]); }
    return cnt;
}
static int tx_ok_start(const TxIdx *ix, uint64_t p) { return p < ix->N && ix->T[p] && ix->T[p] != ' ' && !tx_iscont(ix->T[p]) && (!ix->words || tx_bit(ix->ws, p)); }
static uint64_t tx_next_start(const TxIdx *ix, uint64_t p) {                              /* the first valid start after p (TX_NONE = from the beginning); ix->N = finished */
    uint64_t q = p == TX_NONE ? 0 : p + (uint64_t)tx_clen(ix->T[p]);
    while (q < ix->N && !tx_ok_start(ix, q)) q++;
    return q;
}
static uint64_t tx_suffix_pos(const TxIdx *ix, uint64_t r, uint64_t prevpos) { return ix->dedup ? ix->sa[r] : tx_next_start(ix, prevpos); }

static const char *tx_sz(uint64_t n, char *buf) {                                                          /* "812 bytes" / "3.2 MB" */
    if (n < 1024) sprintf(buf, "%llu bytes", (unsigned long long)n); else if (n < ((uint64_t)1 << 20)) sprintf(buf, "%.1f KB", (double)n / 1024.0);
    else if (n < ((uint64_t)1 << 30)) sprintf(buf, "%.1f MB", (double)n / 1048576.0); else sprintf(buf, "%.2f GB", (double)n / 1073741824.0);
    return buf;
}
static void tx_spec_free(TxSpec *t) { if (!t) return; for (int i = 0; i < t->npath; i++) free(t->path[i]); free(t->path); free(t); }
static void tx_free(TxIdx *ix) {
    if (!ix) return;
    free(ix->T); free(ix->ws); free(ix->we); free(ix->sa); free(ix->cum); free(ix->snap); free(ix->bpos); free(ix);
}
/* builds the index. force: 0 = choose according to the RAM (room = bytes available, 0 = unknown), 1 = sorted, 2 = positional. Returns NULL and a message in err on failure. */
static TxIdx *tx_build(MosaicCtx *sx, const TxSpec *sp, int force, uint64_t room, char *err, size_t errn) {
    TxIdx *ix = (TxIdx *)calloc(1, sizeof *ix); if (!ix) { snprintf(err, errn, "out of memory"); return NULL; }
    ix->maxc = sp->maxc; ix->minc = sp->minc < 1 ? 1 : sp->minc; ix->words = sp->words; ix->maxwords = sp->maxwords; ix->EW = (sp->maxc + 63) / 64;
    TxBuf b; memset(&b, 0, sizeof b); b.words = sp->words;
    for (int f = 0; f < sp->npath; f++) {
        unsigned char *raw = NULL; size_t n = 0; int rc = tx_read_file(sp->path[f], &raw, &n);
        if (rc) { snprintf(err, errn, rc == -1 ? "text file not found: %s" : "out of memory reading '%s'", path_shown(sx, sp->path[f])); free(b.p); free(b.ws); free(b.we); free(ix); return NULL; }
        ix->nraw += n; uint64_t badf = 0, dummy = 0; int first = 1;                                              /* the invalid bytes are counted on one rendition only per file */
        for (unsigned v = 1; v <= 4; v <<= 1) if (sp->views & v) {
            if (tx_add_view(&b, raw, n, v, first ? &badf : &dummy)) { snprintf(err, errn, "the text is too large (over 4 GB of views) or memory is exhausted"); free(raw); free(b.p); free(b.ws); free(b.we); free(ix); return NULL; }
            ix->nviews++; first = 0;
        }
        if (badf) mosaic_msg(sx, "WARNING: text '%s': %llu bytes are not valid UTF-8 and were ignored\n", path_shown(sx, sp->path[f]), (unsigned long long)badf);
        ix->badbytes += badf; free(raw);
    }
    if (tx_need(&b, 8)) { snprintf(err, errn, "out of memory"); free(b.p); free(b.ws); free(b.we); free(ix); return NULL; }
    ix->T = b.p; ix->N = b.n; ix->ws = b.ws; ix->we = b.we;
    int K = 4 * ix->maxc + 4;
    { unsigned char *q = (unsigned char *)realloc(ix->T, ix->N + (uint64_t)K + 16); if (!q) { snprintf(err, errn, "out of memory"); tx_free(ix); return NULL; } ix->T = q; memset(ix->T + ix->N, 0, (size_t)K + 16); }
    if (ix->words) {                                                                                              /* the bits beyond N are zero; the bit at N is needed too (end-of-rendition boundary) */
        uint64_t nb = (ix->N + 16) / 8 + 8; uint8_t *w = (uint8_t *)realloc(ix->ws, nb), *e = (uint8_t *)realloc(ix->we, nb);
        if (!w || !e) { snprintf(err, errn, "out of memory"); if (w) ix->ws = w; if (e) ix->we = e; tx_free(ix); return NULL; }
        ix->ws = w; ix->we = e; uint64_t ob = b.cap / 8 + 1; if (nb > ob) { memset(ix->ws + ob, 0, nb - ob); memset(ix->we + ob, 0, nb - ob); }
    }
    uint64_t nsa = 0, p = TX_NONE;
    for (p = tx_next_start(ix, TX_NONE); p < ix->N; p = tx_next_start(ix, p)) nsa++;
    ix->nsa = nsa;
    uint64_t base = ix->N + (ix->words ? ix->N / 4 : 0), nblk = (nsa + TX_B - 1) / TX_B;
    uint64_t need_sorted = nsa * 4 + nblk * (16 + 8 * (uint64_t)ix->EW), need_pos = nblk * 24;
    ix->dedup = force == 1 ? 1 : force == 2 ? 0 : (room == 0 || base + need_sorted <= room);
    ix->nblk = nblk;
    ix->cum = (uint64_t *)calloc((size_t)nblk + 1, 8);
    if (ix->dedup) { ix->sa = (uint32_t *)malloc((size_t)(nsa ? nsa : 1) * 4); ix->snap = (uint64_t *)calloc((size_t)(nblk ? nblk : 1) * (size_t)ix->EW, 8); }
    else ix->bpos = (uint64_t *)calloc((size_t)(nblk ? nblk : 1), 8);
    if (!ix->cum || (ix->dedup ? (!ix->sa || !ix->snap) : !ix->bpos)) { snprintf(err, errn, "out of memory (the substring index needs about %llu MB)", (unsigned long long)((base + need_sorted) >> 20)); tx_free(ix); return NULL; }
    ix->bytes = base + (ix->dedup ? need_sorted : need_pos);
    if (ix->dedup) {
        uint64_t i = 0; for (p = tx_next_start(ix, TX_NONE); p < ix->N; p = tx_next_start(ix, p)) ix->sa[i++] = (uint32_t)p;
        TxSort S = { ix->T, K }; tx_sort(sx, &S, ix->sa, (int64_t)nsa);
    }
    /* the cumulative counts and the snapshots of E */
    uint64_t *E = (uint64_t *)calloc((size_t)ix->EW, 8), *M = (uint64_t *)calloc((size_t)ix->EW, 8); uint32_t *bl = (uint32_t *)calloc((size_t)ix->maxc + 2, 4);
    if (!E || !M || !bl) { free(E); free(M); free(bl); snprintf(err, errn, "out of memory"); tx_free(ix); return NULL; }
    uint64_t total = 0, prev = TX_NONE, pos = TX_NONE;
    for (uint64_t r = 0; r < nsa; r++) {
        pos = tx_suffix_pos(ix, r, pos);
        if (r % TX_B == 0) { uint64_t bb = r / TX_B; ix->cum[bb] = total; if (ix->dedup) memcpy(ix->snap + bb * (uint64_t)ix->EW, E, (size_t)ix->EW * 8); else ix->bpos[bb] = pos; }
        total += (uint64_t)tx_eval(ix, pos, prev, E, M, bl); prev = pos;
    }
    ix->cum[nblk] = total; ix->total = total;
    free(E); free(M); free(bl);
    uint64_t h = sg_end(sg_hash(1469598103934665603ULL, ix->T, (size_t)ix->N));
    h ^= (uint64_t)ix->maxc * 0x9E3779B97F4A7C15ULL; h *= 1099511628211ULL; h ^= (uint64_t)ix->minc * 0xC2B2AE3D27D4EB4FULL; h *= 1099511628211ULL;
    h ^= (uint64_t)(ix->words * 2 + ix->dedup) + ((uint64_t)ix->maxwords << 8); h *= 1099511628211ULL; h ^= total; h *= 1099511628211ULL;
    ix->sig = h ? h : 1;
    return ix;
}

/* ---- the k-th element ---- */
static TxCur *tx_cur_new(const TxIdx *ix) {
    size_t ew = (size_t)ix->EW; TxCur *c = (TxCur *)xcalloc(1, sizeof *c + (2 * ew) * 8 + ((size_t)ix->maxc + 2) * 4);
    c->ix = ix; c->E = (uint64_t *)(c + 1); c->M = c->E + ew; c->bl = (uint32_t *)(c->M + ew); return c;
}
static void tx_load(const TxIdx *ix, TxCur *c) {                                                                 /* evaluates the suffix c->r at c->pos (with E already updated up to the previous one) */
    uint64_t prev = (ix->dedup && c->r > 0) ? ix->sa[c->r - 1] : TX_NONE;
    c->cnt = tx_eval(ix, c->pos, prev, c->E, c->M, c->bl); c->loaded = 1;
}
static void tx_step(const TxIdx *ix, TxCur *c) {                                                                 /* the next suffix that carries at least one element */
    do {
        uint64_t k0 = c->k0 + (uint64_t)c->cnt, oldpos = c->pos; c->k0 = k0; c->r++;
        if (c->r >= ix->nsa) { c->cnt = 0; return; }
        c->pos = ix->dedup ? ix->sa[c->r] : tx_next_start(ix, oldpos);
        uint64_t prev = ix->dedup ? ix->sa[c->r - 1] : TX_NONE;
        c->cnt = tx_eval(ix, c->pos, prev, c->E, c->M, c->bl);
    } while (c->cnt == 0);
}
static void tx_seek(const TxIdx *ix, TxCur *c, uint64_t k) {
    uint64_t lo = 0, hi = ix->nblk - 1;                                                                           /* the last block with cum[b] <= k */
    while (lo < hi) { uint64_t mid = lo + (hi - lo + 1) / 2; if (ix->cum[mid] <= k) lo = mid; else hi = mid - 1; }
    c->r = lo * TX_B; c->k0 = ix->cum[lo];
    if (ix->dedup) { memcpy(c->E, ix->snap + lo * (uint64_t)ix->EW, (size_t)ix->EW * 8); c->pos = ix->sa[c->r]; } else c->pos = ix->bpos[lo];
    tx_load(ix, c);
    while (c->k0 + (uint64_t)c->cnt <= k) { if (c->r + 1 >= ix->nsa) break; tx_step(ix, c); if (c->r >= ix->nsa) break; }
}
static const char *tx_elem(const TxIdx *ix, uint64_t k, LzCtx *z) {
    TxCur *c = (TxCur *)z->tc;
    if (c && c->ix != ix) { free(c); c = NULL; }                                                                 /* one LzCtx serves every source in turn (a union of texts): a cursor belongs to one index */
    if (!c) z->tc = c = tx_cur_new(ix);
    if (!(c->loaded && k >= c->k0 && k < c->k0 + (uint64_t)c->cnt)) {
        if (c->loaded && k == c->k0 + (uint64_t)c->cnt) tx_step(ix, c); else tx_seek(ix, c, k);
    }
    if (!(k >= c->k0 && k < c->k0 + (uint64_t)c->cnt)) { if (z->cap < 1) { z->cap = 64; z->buf = (char *)realloc(z->buf, z->cap); } z->buf[0] = 0; return z->buf; }
    uint64_t j = k - c->k0; int l = 0;
    for (int w = 0; w < ix->EW; w++) {
        int pc = tx_pop(c->M[w]);
        if (j < (uint64_t)pc) { uint64_t x = c->M[w]; while (j--) x &= x - 1; l = w * 64 + __builtin_ctzll(x) + 1; break; }
        j -= (uint64_t)pc;
    }
    size_t n = c->bl[l]; if (n + 1 > z->cap) { z->cap = n + 64; z->buf = (char *)xrealloc(z->buf, z->cap); }
    memcpy(z->buf, ix->T + c->pos, n); z->buf[n] = 0; return z->buf;
}
