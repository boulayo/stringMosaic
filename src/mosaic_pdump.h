/* mosaic_pdump.h - THE TOOLS OF THE TESTS: what the readers of the sets file built, printed (mosaic_parse_dump: the hidden option --parse-dump of the tool stringmosaic), the
 * syntax trees of the parser read again (mosaic_parse_ast: --parse-ast), and the corpus of the sets texts (MosaicTestOptions.dump_corpus). They serve the tests of the readers (tests/parse_diff.py, tests/collect_corpus.py): two versions of the readers are equivalent when they print
 * the same dump for every file of the corpus. Not part of the stable interface (stringmosaic_testing.h), and compiled only with MOSAIC_TESTING: in the tool, not in the library.
 *
 * The dump is DETERMINISTIC: the same text at every run and on every machine. No pointer is printed (a pointer to another structure is printed as the name of what it points to:
 * "set 3 step 1", "class 2"), no order that depends on memory or on a hash table, no estimate that depends on the time (the picks' counts are not printed). A field at zero (or NULL)
 * is left out; a long list prints its size, its first and last entries and a hash of all of them (FNV-1a 64). The structures are printed twice: right after the file is read
 * (stage read: the elements as written, the compiled conditions, the composites, the pools and the picks) and after the build (stage built: the elements after the functions, the
 * lists that the conditions took from the sets, the bindings of the candidate to the pieces, the plan of the assembly, the signatures). What is summarized instead of printed: the
 * compiled regular expressions of matches (their pattern is printed), the tables per type of a pool (av, emul, dixT, ckey, key: size and hash), the plans of the picks (their
 * shape, not their estimates), the model table of a composite generated on the fly (size and hash). */

#define PD_H0 1469598103934665603ULL
#define PD_FEW 16                                                             /* a list up to this size is printed whole */
#define PD_ENDS 5                                                             /* otherwise its first and last entries */
static uint64_t pd_hash(uint64_t h, const void *p, size_t n) { const unsigned char *s = (const unsigned char *)p; for (size_t i = 0; i < n; i++) { h ^= s[i]; h *= 1099511628211ULL; } return h; }
static void pd_ind(FILE *o, int ind) { for (int k = 0; k < ind; k++) fputs("  ", o); }
/* a text in quotes: \\ \" \n \r \t and \xHH for the other control bytes (the bytes of UTF-8 as they are) */
static void pd_strn(FILE *o, const char *s, size_t n) {
    fputc('"', o);
    for (const unsigned char *p = (const unsigned char *)s, *e = p + n; p < e; p++) {
        if (*p == '\\' || *p == '"') { fputc('\\', o); fputc(*p, o); }
        else if (*p == '\n') fputs("\\n", o); else if (*p == '\r') fputs("\\r", o); else if (*p == '\t') fputs("\\t", o);
        else if (*p < 32 || *p == 127) fprintf(o, "\\x%02x", *p);
        else fputc(*p, o);
    }
    fputc('"', o);
}
static void pd_str(FILE *o, const char *s) { if (s) pd_strn(o, s, strlen(s)); else fputs("null", o); }
/* "label: text" on a line of its own, if the text is there */
static void pd_kv(FILE *o, int ind, const char *label, const char *s) { if (!s) return; pd_ind(o, ind); fprintf(o, "%s: ", label); pd_str(o, s); fputc('\n', o); }
/* the text of each unit u[0, n), on a line of its own */
static void pd_units(FILE *o, int ind, const char *label, const AstUnit *u, int n) { for (int k = 0; k < n; k++) { pd_ind(o, ind); fprintf(o, "%s: ", label); pd_strn(o, ut_s(&u[k]), (size_t)ut_n(&u[k])); fputc('\n', o); } }

/* a list of texts got one at a time (an array, the seeds of a source...) */
typedef const char *(*PdGet)(void *u, long long k);
static const char *pd_arr(void *u, long long k) { return ((char *const *)u)[k]; }
static void pd_list(FILE *o, int ind, const char *label, PdGet get, void *u, long long n, int hash_all) {
    if (n <= 0) return;
    pd_ind(o, ind); fprintf(o, "%s: %lld", label, n);
    if (n <= PD_FEW) { fputc('\n', o); for (long long k = 0; k < n; k++) { pd_ind(o, ind + 1); pd_str(o, get(u, k)); fputc('\n', o); } return; }
    if (hash_all) { uint64_t h = PD_H0; for (long long k = 0; k < n; k++) { const char *s = get(u, k); h = pd_hash(h, s ? s : "", s ? strlen(s) + 1 : 1); } fprintf(o, " hash=%016llx", (unsigned long long)h); }
    fputc('\n', o);
    for (long long k = 0; k < n; k++) {
        if (k == PD_ENDS) { pd_ind(o, ind + 1); fputs("...\n", o); k = n - PD_ENDS; }
        pd_ind(o, ind + 1); fprintf(o, "[%lld] ", k); pd_str(o, get(u, k)); fputc('\n', o);
    }
}
static void pd_strs(FILE *o, int ind, const char *label, char *const *v, long long n) { if (v) pd_list(o, ind, label, pd_arr, (void *)v, n, 1); }
/* a list of numbers: on one line when short, else size, hash, first and last */
static void pd_lls(FILE *o, int ind, const char *label, const long long *v, long long n) {
    if (!v || n <= 0) return;
    pd_ind(o, ind); fprintf(o, "%s: %lld [", label, n);
    if (n > 4 * PD_FEW) { uint64_t h = PD_H0; for (long long k = 0; k < n; k++) h = pd_hash(h, &v[k], sizeof v[k]); fprintf(o, "hash=%016llx ", (unsigned long long)h); }
    for (long long k = 0; k < n; k++) {
        if (n > 4 * PD_FEW && k == PD_ENDS) { fputs(" ...", o); k = n - PD_ENDS; }
        fprintf(o, "%s%lld", k ? " " : "", v[k]);
    }
    fputs("]\n", o);
}
static void pd_ints(FILE *o, int ind, const char *label, const int *v, long long n) {
    if (!v || n <= 0) return;
    long long *w = (long long *)xmalloc(sizeof(long long) * (size_t)n); for (long long k = 0; k < n; k++) w[k] = v[k];
    pd_lls(o, ind, label, w, n); free(w);
}
/* the members of a set of types (TSet: one bit per type of a pool) */
static void pd_tset(FILE *o, int ind, const char *label, const TSet *s) {
    if (!s) return;
    long long n = 0; for (int t = 0; t < PE_MAXT; t++) n += ts_has(s, t);
    long long *v = (long long *)xmalloc(sizeof(long long) * (size_t)(n ? n : 1)); long long k = 0;
    for (int t = 0; t < PE_MAXT; t++) if (ts_has(s, t)) v[k++] = t;
    if (n) pd_lls(o, ind, label, v, n); else { pd_ind(o, ind); fprintf(o, "%s: 0 []\n", label); }
    free(v);
}
/* a table with one entry per type of a pool: its size and hash */
static void pd_table(FILE *o, int ind, const char *label, const void *p, size_t esize, int nt) {
    if (!p) return;
    pd_ind(o, ind); fprintf(o, "%s: ", label);
    if (nt <= 0) { fputs("(table)\n", o); return; }
    fprintf(o, "%d hash=%016llx\n", nt, (unsigned long long)pd_hash(PD_H0, p, esize * (size_t)nt));
}
static void pd_u128(FILE *o, const char *label, unsigned __int128 m) {      /* the bits of a mask: " label=[1 3 5]" */
    if (!m) return;
    fprintf(o, " %s=[", label); int first = 1;
    for (int b = 0; b < 128; b++) if ((m >> b) & 1u) { fprintf(o, "%s%d", first ? "" : " ", b); first = 0; }
    fputc(']', o);
}

/* ---- the expressions: XN (the conditions, the numeric arguments, the rules of the picks, the conditions on the pieces of a text) ---- */
static const char *const PD_XK[] = { "NUM", "VAL", "ATTR", "CTX", "SET", "ADD", "SUB", "MUL", "DIV", "MOD", "NEG", "CMP", "INL", "AND", "OR", "NOT", "IF", "AGG", "AT", "PV", "NAME", "KEY",
                                     "SPROP", "SPRED", "STRIN", "TCOUNT", "SEQ", "POW", "ABS", "SQRT" };
_Static_assert(sizeof PD_XK / sizeof *PD_XK == X_SQRT + 1, "PD_XK follows the enum of the XN nodes");
static const char *const PD_XT[] = { "B", "N", "C", "S", "P" };
static const char *const PD_OP[] = { "GE", "GT", "LE", "LT", "EQ", "NE" };
static const char *const PD_CV[] = { "pos", "rpos", "n", "seg", "spos", "nseg", "sn", "idx" };
static const char *const PD_AG[] = { "count", "sum", "max", "min", "groups", "values", "run", "disjoint", "pair", "pattern" };
static const char *const PD_LVL[] = { "pick", "object", "pair", "gap", "piece" };
#define PD_NAME(tab, v) ((v) >= 0 && (size_t)(v) < sizeof tab / sizeof *tab ? tab[v] : "?")
#define PD_MAXDEPTH 400
/* a class of the partitions named in a condition (its condition is shared): its set, and the class in *c; -1 if n is not one */
static int pd_class(MosaicCtx *sx, const XN *n, int *c) { for (int i = 0; i < NSETS; i++) for (*c = 0; PART_DEF && PART_DEF[i] && *c < PART_DEF[i]->ncls; (*c)++) if (PART_DEF[i]->cx[*c] == n) return i; return -1; }
static void pd_xn(MosaicCtx *sx, FILE *o, const XN *n, int ind, const char *role, int nt, int depth);
static void pd_agg(MosaicCtx *sx, FILE *o, const PeAgg *a, int ind, int nt, int depth) {
    pd_ind(o, ind); fprintf(o, "agg: %s", PD_NAME(PD_AG, a->kind));
    if (a->size) fprintf(o, " size=%d", a->size);
    if (a->circ) fprintf(o, " circ=%d", a->circ);
    if (a->rel) fprintf(o, " rel=%d", a->rel);
    if (a->id) fprintf(o, " id=%d", a->id);
    if (a->nd) fprintf(o, " nd=%d", a->nd);
    if (a->chain) fprintf(o, " chain=%d strict=%d asc=%d perc=%d", a->chain, a->cstrict, a->casc, a->cperc);
    if (a->satmass) fprintf(o, " satmass=%lld", a->satmass);
    if (a->objonly) fprintf(o, " objonly=%d", a->objonly);
    if (a->anypair) fprintf(o, " anypair=%d", a->anypair);
    fputc('\n', o);
    if (a->val) pd_xn(sx, o, a->val, ind + 1, "val", nt, depth + 1);
    if (a->flt) pd_xn(sx, o, a->flt, ind + 1, "flt", nt, depth + 1);
    if (a->pp) pd_xn(sx, o, a->pp, ind + 1, "pp", nt, depth + 1);
    for (int k = 0; k < a->nreq; k++) { char r[40]; snprintf(r, sizeof r, "req %d", k); pd_xn(sx, o, a->req[k], ind + 1, r, nt, depth + 1); }
    for (int k = 0; k < a->nit && k < SC_MAXIT; k++) { char r[48]; snprintf(r, sizeof r, "item %d min=%d max=%d", k, a->slo[k], a->shi[k]); pd_xn(sx, o, a->sc[k], ind + 1, r, nt, depth + 1); }
    pd_table(o, ind + 1, "dixT", a->dixT, sizeof *a->dixT, nt);
    pd_table(o, ind + 1, "ckey", a->ckey, sizeof *a->ckey, nt);
}
/* nt: the types of the pool the expression belongs to (0: the conditions on a text) */
static void pd_xn(MosaicCtx *sx, FILE *o, const XN *n, int ind, const char *role, int nt, int depth) {
    pd_ind(o, ind); fprintf(o, "%s: ", role);
    if (!n) { fputs("null\n", o); return; }
    if (depth > PD_MAXDEPTH) { fputs("(too deep)\n", o); return; }
    int c, cs = depth ? pd_class(sx, n, &c) : -1;                                  /* a class named inside a condition (depth 0: its definition) */
    if (cs >= 0) { fprintf(o, "class ref=set %d class %d\n", cs, c); return; }
    fprintf(o, "%s %s", PD_NAME(PD_XK, n->kind), PD_NAME(PD_XT, n->type));
    if (n->kind == X_CMP) fprintf(o, " op=%s", PD_NAME(PD_OP, n->op)); else if (n->op) fprintf(o, " op=%d", n->op);
    if (n->kind == X_CTX) fprintf(o, " var=%s", PD_NAME(PD_CV, n->num)); else if (n->num) fprintf(o, " num=%lld", n->num);
    if (n->kind == X_SPROP) fprintf(o, " prop=%s", n->attr == SP_LEN ? "len" : n->attr == SP_BYTES ? "bytes" : n->attr == SP_NUMV ? "number" : "?");
    else if (n->kind == X_SPRED) fprintf(o, " pred=%s", n->attr == SQ_LIKE ? "like" : n->attr == SQ_MATCHES ? "matches" : "?");
    else if (n->attr) fprintf(o, " attr=%d", n->attr);
    if (n->who) fprintf(o, " who=%d", n->who);
    if (n->lvl) fprintf(o, " lvl=%s", PD_NAME(PD_LVL, n->lvl));
    if (n->sref) fprintf(o, " sref=set %d", n->sref - 1);
    if (n->rx) fputs(" rx", o);
    fputc('\n', o);
    if (n->str) pd_kv(o, ind + 1, "str", n->str);
    if (n->set) pd_tset(o, ind + 1, "set", n->set);
    if (n->kind == X_TCOUNT) {                                                   /* list[0, n): the truth of each piece (only when it is not dynamic: num = 0) */
        if (!n->num) pd_lls(o, ind + 1, "list", n->list, n->nslist);
        pd_table(o, ind + 1, "key", n->key, sizeof *n->key, n->key ? 128 : 0);
    }
    else { pd_lls(o, ind + 1, "list", n->list, n->nlist); pd_table(o, ind + 1, "key", n->key, sizeof *n->key, nt); }
    pd_strs(o, ind + 1, "slist", n->slist, n->nslist);
    if (n->tsx) pd_xn(sx, o, (const XN *)n->tsx, ind + 1, "pieces", 0, depth + 1);
    if (n->agg) pd_agg(sx, o, n->agg, ind + 1, nt, depth + 1);
    if (n->a) pd_xn(sx, o, n->a, ind + 1, "a", nt, depth + 1);
    if (n->b) pd_xn(sx, o, n->b, ind + 1, "b", nt, depth + 1);
    if (n->c) pd_xn(sx, o, n->c, ind + 1, "c", nt, depth + 1);
}
static void pd_numx(MosaicCtx *sx, FILE *o, const NumX *x, int ind, const char *role) {
    if (!x) return;
    pd_ind(o, ind); fprintf(o, "%s: pool=%s\n", role, x->D == FXW_D ? "text" : "?");
    if (x->n) pd_xn(sx, o, x->n, ind + 1, "n", 0, 0);
}

/* ---- the functions of the sets: the steps ---- */
static const char *const PD_LX[] = { "rotate", "repeat_min", "repeat_max", "sub_min", "sub_max", "interleave", "pad", "min", "max", "distance" };
_Static_assert(sizeof PD_LX / sizeof *PD_LX == LX_N, "PD_LX follows the enum LX_*");
/* where a StepFns is (a pointer printed as a name) */
static void pd_fns_where(MosaicCtx *sx, const StepFns *x, char *out, size_t cap) {
    snprintf(out, cap, "?");
    if (!x) { snprintf(out, cap, "null"); return; }
    for (int i = 0; i < NSETS; i++) {
        int k = 0; for (const Step *s = STEPS ? STEPS[i] : NULL; s; s = s->next, k++) if (s->fns == x) { snprintf(out, cap, "set %d step %d", i, k); return; }
        if (UNION_WHERE && UNION_WHERE[i] == x) { snprintf(out, cap, "set %d union where", i); return; }
        if (COMPOSITE && COMPOSITE[i] && COMPOSITE[i]->wstep == x) { snprintf(out, cap, "set %d composite where", i); return; }
        if (COMPOSITE && COMPOSITE[i] && COMPOSITE[i]->wcols == x) { snprintf(out, cap, "set %d composite columns", i); return; }
        if (COMPOSITE && COMPOSITE[i] && COMPOSITE[i]->wmix == x) { snprintf(out, cap, "set %d composite columns and text", i); return; }
        if (i < sx->npkw) { int q = 0; for (const StepFns *w = (const StepFns *)sx->pkw[i]; w; w = w->wnext, q++) if (w == x) { snprintf(out, cap, "set %d pick where %d", i, q); return; } }
    }
    if (sx->filt_x == (const void *)x) snprintf(out, cap, "filters");
}
static void pd_fns(MosaicCtx *sx, FILE *o, const StepFns *x, int ind, const char *role, int chain) {
    if (!x) return;
    pd_ind(o, ind); fprintf(o, "%s: mode=%d", role, x->only);
#define PDI(f) do { if (x->f) fprintf(o, " " #f "=%d", (int)x->f); } while (0)
#define PDL(f) do { if (x->f == LONG_MAX) fprintf(o, " " #f "=max"); else if (x->f) fprintf(o, " " #f "=%ld", (long)x->f); } while (0)   /* (LONG_MAX: "all"; long is 32 bits on Windows) */
    PDI(remove); PDI(swap); PDI(swapany); PDI(change); if (x->one.op) fprintf(o, " %s=%d", fn_op_word(x->one.op, x->one.a), x->one.a ? x->one.a : 1);
    PDI(casek); PDI(hassub); PDI(sany); PDL(sn0); PDL(sn1); PDI(swapd); PDI(mincnt); PDI(chK); PDI(chdone); PDI(chins); PDI(rotall); PDL(rep0); PDL(rep1); PDI(insK); PDI(hasx); PDI(lxdone); PDL(cmx); PDI(subend); PDI(widx);
#undef PDI
#undef PDL
    if (x->part_def) { int f = -1; for (int i = 0; i < NSETS && f < 0; i++) if (PART_DEF && PART_DEF[i] == x->part_def) f = i; fprintf(o, " part_def=set %d", f); }
    if (x->wnext && !chain) { char w[64]; pd_fns_where(sx, x->wnext, w, sizeof w); fprintf(o, " wnext=%s", w); }
    fputc('\n', o);
    pd_kv(o, ind + 1, "chset", x->chset); pd_kv(o, ind + 1, "xarg", x->one.text); pd_kv(o, ind + 1, "chref", x->chref); pd_kv(o, ind + 1, "insset", x->insset);
    for (int k = 0; k < LX_N; k++) { pd_units(o, ind + 1, PD_LX[k], &x->lx[k], x->lx[k].n != NULL); if (x->lxn[k]) pd_numx(sx, o, x->lxn[k], ind + 1, PD_LX[k]); }
    pd_units(o, ind + 1, "where", x->wu, x->nwu);
    if (x->wx) pd_xn(sx, o, (const XN *)x->wx, ind + 1, "wx", 0, 0);
}
static void pd_rlist(FILE *o, const ReplaceList *L, int ind) {
    pd_ind(o, ind); fprintf(o, "replace: n=%d maxk=%d mink=%d\n", L->n, L->maxk, L->mink);
    for (int r = 0; r < L->n; r++) {
        if (L->n > PD_FEW && r == PD_ENDS) {
            uint64_t h = PD_H0; for (int q = 0; q < L->n; q++) { h = pd_hash(h, L->from[q], strlen(L->from[q]) + 1); h = pd_hash(h, L->to[q], strlen(L->to[q]) + 1); h = pd_hash(h, &L->flen[q], sizeof L->flen[q]); }
            pd_ind(o, ind + 1); fprintf(o, "... hash=%016llx\n", (unsigned long long)h); r = L->n - PD_ENDS;
        }
        pd_ind(o, ind + 1); pd_str(o, L->from[r]); fputs(" => ", o); pd_str(o, L->to[r]);
        fprintf(o, " flen=%d", L->flen[r]);
        fputc('\n', o);
    }
}
static int pd_def_set(MosaicCtx *sx, const PartDef *d) { for (int i = 0; i < NSETS; i++) if (PART_DEF && PART_DEF[i] == d) return i; return -1; }
static const char *const PD_PK[] = { "?", "classes", "units", "combine", "sep", "extract", "drop" };
static void pd_partop(MosaicCtx *sx, FILE *o, const PartOp *p, int ind, int k) {
    pd_ind(o, ind); fprintf(o, "partop %d: %s def=set %d ncon=%d\n", k, PD_NAME(PD_PK, p->kind), pd_def_set(sx, p->def), p->ncon);
    for (int c = 0; c < p->ncon; c++) { pd_ind(o, ind + 1); fprintf(o, "class=%d lo=%ld hi=%ld all=%d\n", p->cls ? p->cls[c] : 0, p->lo ? p->lo[c] : 0, p->hi ? p->hi[c] : 0, p->all ? p->all[c] : 0); }
}
static void pd_steps(MosaicCtx *sx, FILE *o, const Step *s, int ind) {
    for (int k = 0; s; s = s->next, k++) {
        pd_ind(o, ind); fprintf(o, "step %d\n", k);
        if (s->fns) pd_fns(sx, o, s->fns, ind + 1, "fns", 0);
        if (s->rl) pd_rlist(o, s->rl, ind + 1);
        for (int t = 0; t < s->npops; t++) pd_partop(sx, o, s->pops[t], ind + 1, t);
    }
}
static void pd_partdef(MosaicCtx *sx, FILE *o, const PartDef *d, int ind) {
    pd_ind(o, ind); fprintf(o, "partitions: classes=%d tokens=%d\n", d->ncls, d->ntok);
    for (int c = 0; c < d->ncls; c++) { char r[32]; snprintf(r, sizeof r, "class %d", c); pd_kv(o, ind + 1, r, d->name ? d->name[c] : NULL); if (d->cx) pd_xn(sx, o, d->cx[c], ind + 2, "x", 0, 0); }
    if (d->sep) { pd_ind(o, ind + 1); fputs("sep: ", o); pd_strn(o, d->sep, (size_t)d->seplen); fputc('\n', o); }
    for (int t = 0; t < d->ntok; t++) { pd_ind(o, ind + 1); fprintf(o, "token %d: ", t); pd_strn(o, d->tok[t], strlen(d->tok[t])); fputc('\n', o); }
}
static void pd_comb(MosaicCtx *sx, FILE *o, const CombSpec *cs, int ind) {
    pd_ind(o, ind); fprintf(o, "composite: %s items=%d line=%d", cs->uni ? "union" : cs->perm ? "permute" : "cross", cs->nit, cs->lineno);
    if (cs->nodup) fprintf(o, " nodup=%d", cs->nodup);
    if (cs->sepexact) fprintf(o, " sepexact=%d", cs->sepexact);
    if (cs->colsep) fprintf(o, " colsep=%d", cs->colsep);
    if (cs->perm) fprintf(o, " perm=%d", cs->perm);
    fputc('\n', o);
    for (int k = 0; k < cs->nit; k++) {
        const CItem *it = &cs->it[k];
        pd_ind(o, ind + 1); fprintf(o, "item %d: set=%d lo=%d hi=%d", k, it->set, it->lo, it->hi);
        if (it->fl) fprintf(o, " floating=%d", it->fl);
        fputc('\n', o);
        pd_kv(o, ind + 2, "lit", it->lit); pd_kv(o, ind + 2, "tok", it->tok); pd_strs(o, ind + 2, "inline", it->inl, it->ninl);
    }
    pd_strs(o, ind + 1, "sep", cs->sep, cs->nsep);
    if (cs->nwu) { char r[32]; snprintf(r, sizeof r, "where line=%d", cs->wline); pd_units(o, ind + 1, r, cs->wu, cs->nwu); }
    if (cs->wstep) pd_fns(sx, o, cs->wstep, ind + 1, "wstep", 0);
    if (cs->wcols) pd_fns(sx, o, cs->wcols, ind + 1, "wcols", 0);
    if (cs->wmix) pd_fns(sx, o, cs->wmix, ind + 1, "wmix", 0);
    if (cs->wn) pd_xn(sx, o, (const XN *)cs->wn, ind + 1, "where on n", 0, 0);
    for (int c = 0; c < cs->ncut; c++) {
        pd_ind(o, ind + 1); fprintf(o, "sep at line=%d: ", cs->atu[c].t->line); for (int s = 0; s < cs->natsep; s++) { if (s) fputs(", ", o); pd_str(o, cs->atsep[s]); } fputs(" at ", o); pd_strn(o, ut_s(&cs->atu[c]), (size_t)ut_n(&cs->atu[c])); fputc('\n', o);
        if (cs->atx) pd_xn(sx, o, (const XN *)cs->atx[c], ind + 1, "atx", 0, 0);
    }
}

static void pd_text(FILE *o, const TxSpec *t) {
    pd_ind(o, 1); fprintf(o, "text: max=%d min=%d words=%d max_words=%d views=%u line=%d\n", t->maxc, t->minc, t->words, t->maxwords, t->views, t->lineno);
    pd_strs(o, 2, "paths", t->path, t->npath);
}

/* ---- the sets ---- */
typedef struct { MosaicCtx *sx; const StreamSrc *S; LzCtx z; } PdSeeds;
static const char *pd_seed(void *u, long long k) { PdSeeds *p = (PdSeeds *)u; return src_seed(p->sx, p->S, k, &p->z); }
static void pd_set(MosaicCtx *sx, FILE *o, int i) {
    static const char *const BD[] = { "todo", "done", "in_progress", "raw_part" };
    fprintf(o, "set %d ", i); pd_str(o, SETNAME[i]); fprintf(o, " line=%d\n", HEADER_LINE[i]);
    pd_kv(o, 1, "header", HEADER_TEXT[i]);
    pd_ind(o, 1); fprintf(o, "required=%d floating=%d off=%d user_off=%d parent=%d union_group=%d merged_into=%d built=%s\n", REQUIRED[i], ISFLOATING[i], OFF[i],
                          USER_OFF[i], PARENT_COMPOSITE[i] - 1, UNION_GROUP[i], MERGED_INTO[i], PD_NAME(BD, EXPDONE[i]));
    pd_kv(o, 1, "pick", PICK_NAME[i]);
    if (SPATH && SPATH[i]) pd_kv(o, 1, "file", SPATH[i]);
    if (TEXT_SPEC && TEXT_SPEC[i]) pd_text(o, TEXT_SPEC[i]);
    if (TEXT_INDEX && TEXT_INDEX[i]) { const TxIdx *x = TEXT_INDEX[i]; pd_ind(o, 1); fprintf(o, "text index: total=%llu bytes=%llu dedup=%d positional=%d\n", (unsigned long long)x->total, (unsigned long long)x->N, x->dedup, TEXT_POSITIONAL[i]); }
    const StreamSrc *S = NULL; for (int q = 0; q < NSRC; q++) if (SRC[q].set == i) S = &SRC[q];
    if (S && S->mem && (!S->ord || S->owned) && S->gen != SRC_PICKS) {                                          /* the elements are rebuilt from a list or an index */
        PdSeeds p; memset(&p, 0, sizeof p); p.sx = sx; p.S = S;
        pd_list(o, 1, "elements (source)", pd_seed, &p, S->nseeds, S->nseeds <= 4000000);
        lz_ctx_free(&p.z);
    } else if (SET[i] && NEL[i] > 0) pd_strs(o, 1, "elements", SET[i], NEL[i]);
    else if (NEL[i]) { pd_ind(o, 1); fprintf(o, "elements: %d (not in memory)\n", NEL[i]); }
    if (COPIES && COPIES[i] && NCOPIES) {
        int any = 0; for (int e = 0; e < NCOPIES[i]; e++) if (COPIES[i][e]) any = 1;
        if (any) { pd_ind(o, 1); fputs("copies:", o); for (int e = 0; e < NCOPIES[i]; e++) if (COPIES[i][e]) fprintf(o, " %d:%d", e, COPIES[i][e]); fputc('\n', o); }
    }
    for (int k = 0; k < NPART_LISTS[i]; k++) { char r[48]; snprintf(r, sizeof r, "part list %d %s stage=%d", k, PD_NAME(PD_PK, PART_LISTS[i][k].kind), PART_LISTS[i][k].stage); pd_units(o, 1, r, &PART_LISTS[i][k].u, 1); }
    if (PART_DEF[i]) pd_partdef(sx, o, PART_DEF[i], 1);
    if (STEPS[i]) pd_steps(sx, o, STEPS[i], 1);
    if (COMPOSITE[i]) pd_comb(sx, o, COMPOSITE[i], 1);
    if (UNION_WHERE && UNION_WHERE[i]) pd_fns(sx, o, UNION_WHERE[i], 1, "union where", 0);
    if (i < sx->npkw && sx->pkw[i]) { int q = 0; for (const StepFns *w = (const StepFns *)sx->pkw[i]; w; w = w->wnext, q++) { char r[32]; snprintf(r, sizeof r, "pick where %d", q); pd_fns(sx, o, w, 1, r, 1); } }
}

/* ---- the pools and the picks ---- */
static void pd_pool(FILE *o, const PePool *D, int d) {
    fprintf(o, "pool %d ", d); pd_str(o, D->name); fputs(" label=", o); pd_str(o, D->label);
    fprintf(o, " na=%d nt=%d pset=%d built=%d strmode=%d hasmul=%d capacity=%ld fin=%d nalive=%d\n", D->na, D->nt, D->pset, D->built, D->strmode,
            D->hasmul, D->capacity, D->fin, D->nalive);
    int na = D->na;
    for (int a = 0; a < na && a < PE_MAXA; a++) { char r[PE_NAMEMAX + 32]; snprintf(r, sizeof r, "attribute %d %s", a, D->at[a].name); pd_strs(o, 1, r, D->at[a].val, D->at[a].nv); }
    if (D->nt > 0 && na > 0) {
        uint64_t h = PD_H0; for (int t = 0; t < D->nt; t++) h = pd_hash(h, D->av[t], sizeof(int16_t) * (size_t)na);
        pd_ind(o, 1); fprintf(o, "av: %d x %d hash=%016llx\n", D->nt, na, (unsigned long long)h);
    }
    pd_kv(o, 1, "template", D->tpl);
    pd_list(o, 1, "names", pd_arr, (void *)D->name0, D->nt, 1);
    pd_strs(o, 1, "excluded", D->tog, D->ntog);
    for (int e = 0; e < D->next; e++) { pd_ind(o, 1); fprintf(o, "pending %d mul=%d: ", e, D->ext[e].mul); pd_str(o, D->ext[e].name); fputc('\n', o); }
    if (D->hasmul) pd_table(o, 1, "emul", D->emul, sizeof *D->emul, D->nt);
    pd_tset(o, 1, "alive", &D->all);
}
static void pd_pick(MosaicCtx *sx, FILE *o, const PePick *E, int e) {
    int nt = E->pool >= 0 && E->pool < PE_NPOOLS ? PE_POOLS[E->pool].nt : 0;
    fprintf(o, "pick %d ", e); pd_str(o, E->name); fprintf(o, " pool=%d repl=%d seen=%d tset=%d", E->pool, E->repl, E->seen, E->tset); pd_u128(o, "sizes", E->mmask); fputc('\n', o);
    pd_strs(o, 1, "sep", E->ssimple, E->nsimple);
    pd_strs(o, 1, "sep at", E->sat, E->nat);
    for (int k = 0; k < E->nrule && k < PE_MAXLINES; k++) { char r[32]; snprintf(r, sizeof r, "rule %d", k); pd_xn(sx, o, E->rule[k], 1, r, nt, 0); }
    for (int k = 0; k < E->ncut && k < PE_MAXLINES; k++) { char r[32]; snprintf(r, sizeof r, "cut %d", k); pd_xn(sx, o, E->cut[k], 1, r, nt, 0); }
}

/* ---- the sections and the rest of the context ---- */
static void pd_rstep(MosaicCtx *sx, FILE *o, const MosaicRenderStep *st, int ind, int k) {
    pd_ind(o, ind); fprintf(o, "step %d: op=%d a=%d", k, st->op, st->a);
    if (st->text) { fputs(" text=", o); pd_str(o, st->text); }
    if (st->expr) { fputs(" expr=", o); pd_str(o, st->expr); }
    fputc('\n', o);
    if (st->expr) pd_numx(sx, o, (const NumX *)st->code, ind + 1, "code");
}
static void pd_stage(MosaicCtx *sx, FILE *o, const char *stage) {
    fprintf(o, "stage %s\n", stage);
    fprintf(o, "sets: %d anonymous=%d\n", NSETS, sx->nanon);
    for (int i = 0; i < NSETS; i++) pd_set(sx, o, i);
    if (sx->nfu || sx->filt_x || sx->nfpc || LMIN || LMAX) {
        fprintf(o, "filters: line=%d len_min=%d len_max=%d whole=%d conditions_on_pieces=%d\n", sx->nfu ? sx->fu[0].t->line : 0, LMIN, LMAX, sx->filt_gen, sx->nfpc);
        pd_units(o, 1, "text", sx->fu, sx->nfu);
        if (sx->filt_x) pd_fns(sx, o, (const StepFns *)sx->filt_x, 1, "whole", 0);
        if (sx->filt_n) pd_xn(sx, o, (const XN *)sx->filt_n, 1, "on n", 0, 0);
        for (int c = 0; c < sx->nfpc; c++) {
            const FiltPc *f = &sx->fpc[c];
            pd_ind(o, 1); fprintf(o, "on pieces %d: late=%d stage=%d,%d floating_stage=%d\n", c, f->late, f->stage[0], f->stage[1], f->fstage);
            pd_ints(o, 2, "sets", f->sets, f->nsets);
            pd_xn(sx, o, (const XN *)f->x, 2, "x", 0, 0);
        }
    }
    if (sx->lw_cs) { fputs("candidate: ", o); pd_str(o, sx->lw_name); fprintf(o, " directions=%d line=%d\n", ASM_DIR, sx->lw_cs->dirln); pd_comb(sx, o, sx->lw_cs, 1); }   /* the cross of the candidate, as written */
    if (sx->rs_line) fprintf(o, "renders section: line=%d\n", sx->rs_line);
    for (int r = 0; r < sx->nrnd; r++) {
        const MosaicRender *R = &sx->rnd[r];
        fprintf(o, "render %d: ", r); pd_str(o, R->name); fprintf(o, " steps=%d\n", R->n);
        for (int k = 0; k < R->n; k++) pd_rstep(sx, o, &R->st[k], 1, k);
    }
    for (int d = 0; d < PE_NPOOLS; d++) pd_pool(o, &PE_POOLS[d], d);
    for (int e = 0; e < PE_NPICKS; e++) pd_pick(sx, o, &PE_PICKS[e], e);
    if (PE_NPOOLS || PE_NPICKS) fprintf(o, "picks: bridged=%d\n", PE_BRIDGED);
    pd_strs(o, 0, "labels", sx->lab, sx->nlab);
    for (int q = 0; q < sx->ngocc; q++) {
        const GOcc *g = &sx->gocc[q];
        fprintf(o, "union part %d: set=%d stages=%d", q, g->set, g->nstage);
        for (int k = 0; k < g->nstage && k < 8; k++) { char w[64]; pd_fns_where(sx, g->swhere[k], w, sizeof w); fprintf(o, " [set %d where %s]", g->sset[k], w); }
        fputc('\n', o);
    }
    fprintf(o, "backbone:"); for (int t = 0; t < MBK; t++) fprintf(o, " %d", BACKBONE[t]); fputc('\n', o);
    fprintf(o, "floating:"); for (int t = 0; t < NFLOATING; t++) fprintf(o, " %d", FLOATING[t]); fputc('\n', o);
    pd_list(o, 0, "separators", pd_arr, (void *)SEPS, NSEPS, 1);
    pd_list(o, 0, "tails", pd_arr, (void *)TAILS, NTAILS, 1);
    pd_list(o, 0, "separators of sep ... at", pd_arr, (void *)sx->aat, sx->naat, 1); for (int c = 0; c < sx->nacut; c++) pd_xn(sx, o, (const XN *)sx->acut[c], 0, "cut", 0, 0);
    fprintf(o, "stream: set=%d group=%d optional=%d sources=%d\n", STREAMSET, STREAM_GROUP, STREAM_OPT, NSRC);
    for (int q = 0; q < NSRC; q++) {
        const StreamSrc *S = &SRC[q];
        fprintf(o, "  source %d: set=%d gen=%d mem=%d ord=%d owned=%d seeds=%lld tx_dups=%d stages=%d", q, S->set, S->gen, S->mem, S->ord, S->owned, S->nseeds, S->tx_dups, S->nstage);
        for (int k = 0; k < S->nstage && k < 8; k++) { char w[64]; pd_fns_where(sx, S->swhere[k], w, sizeof w); fprintf(o, " [set %d where %s]", S->sset[k], w); }
        if (S->size || S->lines || S->chunk || S->nch || S->unit0) fprintf(o, " size=%lld lines=%lld chunk=%lld chunks=%ld unit0=%ld", S->size, S->lines, S->chunk, S->nch, S->unit0);
        if (S->varmean != 1.0L || S->vest) fprintf(o, " varmean=%.6Lg vest=%d", S->varmean, S->vest);
        if (S->nonascii) fprintf(o, " nonascii=%d", S->nonascii);
        if (S->xform) fprintf(o, " xform=%d", S->xform);
        fputc('\n', o);
        pd_kv(o, 2, "path", S->path);
    }
}
/* the stage after the build: the plan of the assembly, the composite generated on the fly, the plans of the picks, the signatures */
static void pd_built(MosaicCtx *sx, FILE *o) {
    pd_stage(sx, o, "built");
    const MosaicCompPlan *P = &sx->cplan;
    fprintf(o, "assembly plan: directions=%d separators=%d window=%d window_chars=%d nonascii=%d units=%ld prefix=%d,%d checks_on_pieces=%d\n",
            P->ndir, P->nsep, P->lfilt, P->lwin, P->nonascii, P->nunits, P->pk[0], P->pk[1], P->npc);
    if (LZ.cs) fprintf(o, "composite on the fly: shapes=%ld total=%llu\n", LZ.nsh, (unsigned long long)LZ.cum[LZ.nsh]);   /* (its templates: in the content signature) */
    for (int p = 0; p < PE_NP; p++) {
        const PePlan *Q = PE_PLANS[p]; if (!Q) continue;
        fprintf(o, "pick plan %d: m=%d nseg=%d ext=%d ecop=%d dead=%d conditions=%d functions=%d simple=%d at=%d", p, Q->m, Q->nseg, Q->ext, Q->ecop, Q->dead, Q->ncon, Q->nagg, Q->uses_simple, Q->uses_at);
        pd_u128(o, "cuts", Q->mask); fputc('\n', o);
    }
    { Sb c = { NULL, 0, 0 }; sg_canon(sx, &c); pd_kv(o, 0, "canonical form", c.s); free(c.s); }
    fprintf(o, "signature: %016llx\n", (unsigned long long)mosaic_signature(sx));
    fprintf(o, "content signature: %016llx\n", (unsigned long long)mosaic_content_signature(sx));
}
/* Reads the sets of the context (as mosaic_build does) and prints what the readers built: the stage 'read' (from build_all, right after the file is read), then, if the build
 * succeeds, the stage 'built' after the plan of the assembly (cm_prepare). The messages go where the options of the context say (the tool prints them in the dump). 0 = ok, 2 = error. */
int mosaic_parse_dump(MosaicCtx *sx, FILE *out) { MOSAIC_CUR(sx);
    fprintf(out, "stringmosaic parse dump 1\n");
    sx->pd_out = out;
    int r = mosaic_build(sx);
    sx->pd_out = NULL;
    if (r == 0) { cm_prepare(sx); pd_built(sx, out); }
    fprintf(out, "result: %s\n", r ? "error" : "ok"); fflush(out);
    return r ? 2 : 0;
}

/* ---- the corpus: with MosaicTestOptions.dump_corpus = FOLDER every sets text that a context reads is copied to FOLDER/HASH.sets (HASH: the first 24 hexadecimal digits of the SHA-256 of
 * the text, so the same text is kept once), and the files that its file(...) and text(...) name with a relative path (without '..', at most 16 MB) to FOLDER/HASH.d/PATH, so that
 * tests/parse_diff.py can read them again from that folder. A copy is written to a temporary name and then renamed: several processes can fill the same folder. Not on Windows. ---- */
#ifndef _WIN32
static int pd_copy_to(const char *dst, const char *data, size_t n) {                 /* data -> dst through a temporary name; 0 = done */
    Sb t = { NULL, 0, 0 }; sb_add(&t, "%s.tmp%ld", dst, (long)getpid());
    FILE *f = fopen(t.s, "wb"); if (!f) { free(t.s); return -1; }
    int ok = fwrite(data, 1, n, f) == n; ok &= fclose(f) == 0;
    if (!ok || rename(t.s, dst)) { remove(t.s); free(t.s); return -1; }
    free(t.s); return 0;
}
static char *pd_slurp(const char *path, size_t max, size_t *n) {                   /* the whole file (NULL: missing, or bigger than max) */
    FILE *f = sys_fopen(path, "rb"); if (!f) return NULL;
    size_t cap = 1 << 16, len = 0; char *b = (char *)xmalloc(cap);
    for (;;) {
        if (len == cap) { if (cap > max) { free(b); fclose(f); return NULL; } cap *= 2; b = (char *)xrealloc(b, cap); }
        size_t r = fread(b + len, 1, cap - len, f); len += r; if (r == 0) break;
    }
    fclose(f); if (len > max) { free(b); return NULL; }
    *n = len; return b;
}
static void pd_corpus_save(MosaicCtx *sx, const char *path) {
    const char *dir = sx->pd_dir; if (!dir || !*dir) return;
    size_t n = 0; char *own = NULL; const char *text = sx->sets_text;
    if (text) n = strlen(text); else { own = pd_slurp(path, (size_t)1 << 30, &n); text = own; }
    if (!text) return;
    char hx[160]; mosaic_hash_hex(&sx->hash, MOSAIC_HASH_SHA256, text, n, hx);
    mkdir(dir, 0777);
    Sb e = { NULL, 0, 0 }; sb_add(&e, "%s/%.24s", dir, hx);
    free(sx->pd_entry); sx->pd_entry = e.s;
    Sb d = { NULL, 0, 0 }; sb_add(&d, "%s.sets", e.s);
    struct stat st; if (stat(d.s, &st)) pd_copy_to(d.s, text, n);
    free(d.s); free(own);
}
static void pd_corpus_data(MosaicCtx *sx, const char *rel) {
    if (!sx->pd_entry || !*rel || rel[0] == '/' || strchr(rel, '\\') || !strcmp(rel, "..") || !strncmp(rel, "../", 3) || strstr(rel, "/../") || (strlen(rel) >= 3 && !strcmp(rel + strlen(rel) - 3, "/.."))) return;
    Sb d = { NULL, 0, 0 }; sb_add(&d, "%s.d/%s", sx->pd_entry, rel);
    struct stat st; if (!stat(d.s, &st)) { free(d.s); return; }
    Sb s = { NULL, 0, 0 }; if (BASE_DIR) sb_add(&s, "%s/%s", BASE_DIR, rel); else sb_add(&s, "%s", rel);
    size_t n = 0; char *data = pd_slurp(s.s, (size_t)16 << 20, &n); free(s.s);
    if (data) {
        for (char *c = d.s + strlen(sx->pd_entry) + 1; *c; c++) if (*c == '/') { *c = 0; mkdir(d.s, 0777); *c = '/'; }   /* the folders of the path */
        pd_copy_to(d.s, data, n); free(data);
    }
    free(d.s);
}
#else
static void pd_corpus_save(MosaicCtx *sx, const char *path) { (void)sx; (void)path; }
static void pd_corpus_data(MosaicCtx *sx, const char *rel) { (void)sx; (void)rel; }
#endif

/* ---- the syntax trees of the parser, read again (stringmosaic --parse-ast) ---- */
/* ---- two trees are the same: the same kinds, operators and children, the same words (the words of the language and the functions in any case), the same texts once written
 * in the canonical way; the positions and the parentheses do not count */
static int ast_eq(const AstNode *a0, const AstNode *b0) {
    for (; a0 && b0; a0 = a0->next, b0 = b0->next) {
        AstNode x0 = *a0, y0 = *b0, *a = &x0, *b = &y0;
        for (AstNode *z = a; z; z = z == a ? b : NULL) if (ast_plain(z)) { z->s++; z->n -= 2; z->kind = AK_BARE; }      /* {"a"} is written {a} */
        if (a->kind != b->kind || a->op != b->op || (a->fl & ~(AF_PAREN | AF_BAREFORM | AF_TRAIL)) != (b->fl & ~(AF_PAREN | AF_BAREFORM | AF_TRAIL))) return 0;
        switch (a->kind) {
        case AK_QNAME: { const char *x, *y; int nx = ast_qtrim(a, &x), ny = ast_qtrim(b, &y); if (nx != ny || memcmp(x, y, (size_t)nx)) return 0; break; }
        case AK_CALL: case AK_NAMED: case AK_NAME: if (a->n != b->n || name_ncmp(a->s, b->s, (size_t)a->n)) return 0; break;
        case AK_PATEL: { Sb x = { NULL, 0, 0 }, y = { NULL, 0, 0 }; for (int i = 0; i < a->n; i++) if (!lx_space(a->s[i])) sb_add(&x, "%c", a->s[i]); for (int i = 0; i < b->n; i++) if (!lx_space(b->s[i])) sb_add(&y, "%c", b->s[i]);
                         int r = !strcmp(x.s ? x.s : "", y.s ? y.s : ""); free(x.s); free(y.s); if (!r) return 0; break; }
        case AK_NUM: case AK_BARE: case AK_RAW: case AK_TEXT: if (a->n != b->n || memcmp(a->s, b->s, (size_t)a->n)) return 0; break;
        default: break;
        }
        if (!ast_eq(a->kid, b->kid)) return 0;
    }
    return !a0 && !b0;
}
/* the tree as an S-expression (the tests compare it): (KIND CHILD ...); a number #12, a name as written, [name], a text in canonical quotes, bare"...", raw"..." */
static void ast_dump_node(Sb *o, const AstNode *n) {
    const AstNode *a = n->kid;
    switch (n->kind) {
    case AK_NUM: sb_add(o, "#%.*s", n->n, n->s); return;
    case AK_NAME: sb_add(o, "%.*s", n->n, n->s); return;
    case AK_QNAME: case AK_TEXT: case AK_BOOL: case AK_ANY: case AK_UNION: ast_print_node(o, n, 1); return;
    case AK_BARE: case AK_RAW: sb_add(o, "%s\"", AK_NAMES[n->kind]); for (int i = 0; i < n->n; i++) sb_add(o, n->s[i] == '"' ? "\\\"" : "%c", n->s[i]); sb_add(o, "\""); return;
    case AK_BIN: sb_add(o, "(%s", AO_TEXT[n->op]); break;
    case AK_IN: sb_add(o, "(%s%s", (n->fl & AF_NOT) ? "notin" : "in", (n->fl & AF_IMPLIED) ? " -" : ""); break;
    case AK_LIKE: case AK_MATCHES: sb_add(o, "(%s%s%s", (n->fl & AF_NOT) ? "not" : "", AK_NAMES[n->kind], (n->fl & AF_IMPLIED) ? " -" : ""); break;
    case AK_CALL: sb_add(o, "(call "); ast_word(o, n->s, n->n); break;
    case AK_NAMED: sb_add(o, "(named %.*s", n->n, n->s); break;
    case AK_CASE: sb_add(o, "(case%s", (n->fl & AF_SUBJ) ? "" : " -"); break;
    case AK_PATEL: sb_add(o, "(pat"); break;
    default: sb_add(o, "(%s", AK_NAMES[n->kind]); break;
    }
    for (int i = 0; a; a = a->next, i++) {
        if (i == 1 && ((n->kind == AK_PICKWHERE && (n->fl & AF_PER)) || (n->kind == AK_SEP && (n->fl & AF_AT)))) sb_add(o, n->kind == AK_SEP ? " at" : " per");
        sb_add(o, " "); ast_dump_node(o, a);
    }
    switch (n->kind) {
    case AK_PATEL: if (n->n) { sb_add(o, " "); for (int i = 0; i < n->n; i++) if (!lx_space(n->s[i])) sb_add(o, "%c", n->s[i]); } break;
    case AK_PICK: if (n->fl & AF_REPL) sb_add(o, " replacement"); break;
    default: break;
    }
    sb_add(o, ")");
}
static void ast_dump(Sb *o, const AstTree *t) { if (t->root) ast_dump_node(o, t->root); }
/* the error, as the messages of the sets file are written: "PRE line L, column C: MESSAGE", the line and a '^' under the column (lx_diag) */
static int ast_diag(MosaicCtx *sx, const AstTree *t, const char *pre) { return lx_diag(sx, pre, t->line, lx_col(t->src, t->src + t->epos), t->src, LX_SYNTAX); }
/* the text and its tree read again: 1 when ast_parse(ast_print(tree)) is the same tree (*canon: the canonical text, to free) */
static int ast_roundtrip(const AstTree *t, char **canon) {
    Sb o = { NULL, 0, 0 }; ast_print(&o, t); if (!o.s) o.s = xstrdup("");
    AstTree u; ast_parse(&u, t->start, o.s, t->line);
    int same = !u.nerr && ast_eq(t->root, u.root);
    ast_free(&u); *canon = o.s; return same;
}
/* ---------------------------------------------------------------------------------------------------- the test entry (stringmosaic --parse-ast FILE) */
/* every line of in is  START TEXT  (START: expr, header, pick_where, sep, chain; an empty line or a line that starts with '#' is skipped). For each one a block on out:
 * "ok", "tree: S-EXPRESSION", "canon: TEXT", "roundtrip: ok|FAIL"; or "error" and the message of ast_diag (the line of in, the column, the text and a '^'); then an empty line.
 * 0 = every text read again as the same tree, 1 = a round trip failed. */
int mosaic_parse_ast(MosaicCtx *sx, FILE *in, FILE *out) {
    MOSAIC_CUR(sx); char *buf = NULL; size_t cap = 0; int lineno = 0, bad = 0;
    for (long long n; (n = read_line(in, &buf, &cap)) != -1; ) {
        if (n < 0) n = (long long)strlen(buf);                                        /* a NUL byte: the line up to it */
        lineno++; while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
        if (!n || buf[0] == '#') continue;
        char *sp = strchr(buf, ' '); if (sp) *sp = 0;
        int st = -1; for (int i = 0; i < AST_NSTARTS; i++) if (!strcmp(buf, AST_START_NAMES[i])) st = i;
        if (st < 0) { fprintf(out, "error\nline %d: unknown start '%s'\n\n", lineno, buf); bad = 1; continue; }
        AstTree t; ast_parse(&t, st, sp ? sp + 1 : "", lineno);
        if (t.nerr) { fprintf(out, "error\n"); fflush(out); ast_diag(sx, &t, ""); fprintf(out, "\n"); ast_free(&t); continue; }
        Sb d = { NULL, 0, 0 }; ast_dump(&d, &t); char *canon = NULL; int rt = ast_roundtrip(&t, &canon);
        if (!rt) bad = 1;
        fprintf(out, "ok\ntree: %s\ncanon: %s\nroundtrip: %s\n", d.s ? d.s : "", canon, rt ? "ok" : "FAIL");
        fprintf(out, "\n"); fflush(out);
        free(d.s); free(canon); ast_free(&t);
    }
    free(buf); return bad;
}
