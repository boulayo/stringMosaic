/* mosaic_device.h - the candidates assembled by a DEVICE (a GPU kernel): the module prepares the flat tables the kernel reads and hands out the tasks.
 *
 * A device composes the candidates by itself, from a task = (the pieces of the backbone already chosen, the separator, a flag): it decodes an index into "which floating set is
 * skipped / which element at which position / which tail" and builds the string. This is the same assembly that mosaic_compose_* does on the CPU, so what the device needs
 * to know about the sets stays here: the host copies the tables to the card and launches the kernel, and never looks at a set.
 *
 *   mosaic_device_prepare   the strings (the elements of the sets, the separators and the tails) in one blob, the constants of the assembly in the words the kernel reads
 *                           (meta, cnt, completions), the reason why the assembly cannot go to a device (why) and the sizes the host needs;
 *   mosaic_device_unit      the tasks of a unit of work (the units of mosaic_compose_unit), one call of fn per leaf of the walk over the backbone;
 *   mosaic_device_stream    the tasks of the pieces of a streamed set: the host loads a batch of n pieces onto the card with ids base .. base + n - 1.
 * The assembly is packed for the module's decoder (meta, cnt, mosaic_device.cl), whose layout is the module's. */

struct MosaicDevicePriv { MosaicCtx *sx; int *setbase; uint32_t *sepid; int max_pieces; };
const char *mosaic_device_source(void) { return MOSAIC_DEVICE_CL_SRC; }
void mosaic_device_task(uint32_t *t, uint32_t base, const uint32_t *ids, int np, uint32_t sep_id, int first, int run, uint32_t m, uint32_t r0, uint32_t n) {
    memset(t, 0, MOSAIC_DEVICE_TASK_WORDS * sizeof *t);
    t[MOSAIC_DT_BASE] = base; t[MOSAIC_DT_NP] = (uint32_t)np; t[MOSAIC_DT_SEP] = sep_id; t[MOSAIC_DT_FIRST] = (uint32_t)(first != 0); t[MOSAIC_DT_R0] = r0; t[MOSAIC_DT_N] = n;
    t[MOSAIC_DT_RUN] = (uint32_t)run; t[MOSAIC_DT_M] = m;
    for (int i = 0; i < np && i < MOSAIC_DEVICE_MAX_TASK_IDS; i++) t[MOSAIC_DT_IDS + i] = ids[i];
}

void mosaic_device_free(MosaicDevicePlan *p) {
    if (!p) return;
    MOSAIC_CUR(p->priv->sx); free(p->priv->setbase); free(p->priv->sepid); free(p->priv);
    free((void *)p->blob); free((void *)p->eoff); free((void *)p->idstr); free((void *)p->meta); free((void *)p->cnt); free((void *)p->completions); free(p);
}
#define DV_NO(...) do { snprintf(p->why, sizeof p->why, __VA_ARGS__); return p; } while (0)
MosaicDevicePlan *mosaic_device_prepare(MosaicCtx *sx, const MosaicDeviceLimits *lim) { MOSAIC_CUR(sx);
    MosaicDevicePlan *p = (MosaicDevicePlan *)xcalloc(1, sizeof *p); p->priv = (struct MosaicDevicePriv *)xcalloc(1, sizeof *p->priv); p->priv->sx = sx;
    const MosaicCompPlan *P = &sx->cplan;
    p->priv->max_pieces = lim->max_pieces;
    if (lim->max_pieces > MOSAIC_DEVICE_MAX_PIECES || lim->max_backbone > MOSAIC_DEVICE_MAX_TASK_IDS) DV_NO("the device limits (%d pieces, %d in a task) are beyond the decoder's (%d, %d)", lim->max_pieces, lim->max_backbone, MOSAIC_DEVICE_MAX_PIECES, MOSAIC_DEVICE_MAX_TASK_IDS);
    if (STREAMSET >= 0 && STREAM_NCH < 1) DV_NO("empty stream");
    if (sx->cfn) DV_NO("the candidate has functions (they are applied on the CPU)");
    if (P->cat) DV_NO("the candidate has 'sep ... at' lines (the separator of each joint is chosen on the CPU)");
    if (sx->nfpc) DV_NO("the candidate has conditions on the pieces (the sets that make a candidate): they are checked on the CPU while it is composed");
    if (sx->filt_gen || P->nok) DV_NO("the candidate has conditions other than the length (they are checked on the CPU)");
    if (MBK > lim->max_backbone || MBK + NFLOATING > lim->max_pieces) DV_NO("too many sets (%d in the backbone + %d floating)", MBK, NFLOATING);
    if (MBK < 1) DV_NO("no backbone set");
    /* the length limit: the sum of the longest elements + the separators + the longest tail */
    int maxsep = 0, maxtail = 0;
    for (int s = 0; s < P->nsep; s++) { int l = (int)strlen(P->seps[s]); if (l > maxsep) maxsep = l; }
    for (int c = 0; c < NTAILS; c++) { int l = (int)strlen(TAILS[c]); if (l > maxtail) maxtail = l; }
    int sumlen = 0, nids = 0;
    for (int pass = 0; pass < 2; pass++) for (int t = 0; t < (pass ? NFLOATING : MBK); t++) {
        int si = pass ? FLOATING[t] : BACKBONE[t], ml = 0; if (si == STREAMSET) continue;
        for (int e = 0; e < NEL[si]; e++) { int l = (int)strlen(SET[si][e]); if (l > ml) ml = l; }
        sumlen += ml; nids += NEL[si];
    }
    p->maxlen = sumlen + (MBK + NFLOATING - 1) * maxsep + maxtail;
    if (p->maxlen > lim->max_len) DV_NO("candidates up to %d bytes (the kernel supports %d)", p->maxlen, lim->max_len);
    if (P->lwin) DV_NO("the length window of the candidate counts characters and the text is not ASCII (the kernel counts bytes)");
    if (STREAMSET >= 0) {                                                         /* the space that remains is for the streamed element; the longer ones are tried on the CPU */
        p->stream_cap = lim->max_len - p->maxlen; if (p->stream_cap < 1) DV_NO("the other sets already reach %d bytes: no room left for the streamed element", p->maxlen);
        p->maxlen = lim->max_len;
    }
    nids += P->nsep + NTAILS;
    /* the strings: the elements (backbone, then floating), the separators, the tails */
    p->nstrings = (uint32_t)nids; size_t blobcap = 1;
    for (int pass = 0; pass < 2; pass++) for (int t = 0; t < (pass ? NFLOATING : MBK); t++) { int si = pass ? FLOATING[t] : BACKBONE[t]; if (si == STREAMSET) continue; for (int e = 0; e < NEL[si]; e++) blobcap += strlen(SET[si][e]); }
    for (int s = 0; s < P->nsep; s++) blobcap += strlen(P->seps[s]);
    for (int c = 0; c < NTAILS; c++) blobcap += strlen(TAILS[c]);
    uint8_t *blob = (uint8_t *)xmalloc(blobcap); uint32_t *eoff = (uint32_t *)xcalloc((size_t)nids * 2, 4); const char **idstr = (const char **)xcalloc((size_t)nids + 1, sizeof(char *));
    int *setbase = (int *)xmalloc(sizeof(int) * (size_t)(NSETS > 0 ? NSETS : 1)); uint32_t *sepid = (uint32_t *)xcalloc((size_t)P->nsep + 1, 4), *tailid = (uint32_t *)xcalloc((size_t)NTAILS + 1, 4);
    for (int i = 0; i < NSETS; i++) setbase[i] = -1;
    uint32_t id = 0; size_t off = 0;
    for (int pass = 0; pass < 2; pass++) for (int t = 0; t < (pass ? NFLOATING : MBK); t++) {
        int si = pass ? FLOATING[t] : BACKBONE[t]; if (si == STREAMSET) continue; setbase[si] = (int)id;
        for (int e = 0; e < NEL[si]; e++) { size_t l = strlen(SET[si][e]); memcpy(blob + off, SET[si][e], l); eoff[2 * id] = (uint32_t)off; eoff[2 * id + 1] = (uint32_t)l; idstr[id] = SET[si][e]; off += l; id++; }
    }
    for (int s = 0; s < P->nsep; s++) { size_t l = strlen(P->seps[s]); memcpy(blob + off, P->seps[s], l); eoff[2 * id] = (uint32_t)off; eoff[2 * id + 1] = (uint32_t)l; idstr[id] = P->seps[s]; sepid[s] = id; off += l; id++; }
    for (int c = 0; c < NTAILS; c++) { size_t l = strlen(TAILS[c]); memcpy(blob + off, TAILS[c], l); eoff[2 * id] = (uint32_t)off; eoff[2 * id + 1] = (uint32_t)l; idstr[id] = TAILS[c]; tailid[c] = id; off += l; id++; }
    p->blob = blob; p->blobn = off ? off : 1; p->eoff = eoff; p->idstr = idstr; p->priv->setbase = setbase; p->priv->sepid = sepid;
    /* the constants of the assembly for the decoder (mosaic_device.cl): nfloating ntail (host) (host) lmin lmax stride, then (first id, n, required) per floating set, then the ids of the tails */
    uint32_t nfl = (uint32_t)NFLOATING, ntail = (uint32_t)NTAILS, stride = (uint32_t)(MBK + NFLOATING + 2);
    p->nmeta = 7 + 3 * nfl + ntail; uint32_t *meta = (uint32_t *)xcalloc(p->nmeta, 4); p->meta = meta;
    meta[0] = nfl; meta[1] = ntail; meta[4] = (uint32_t)(P->lfilt ? LMIN : 0); meta[5] = (uint32_t)(P->lfilt ? LMAX : 0); meta[6] = stride;
    for (int j = 0; j < NFLOATING; j++) { int si = FLOATING[j]; meta[7 + 3 * j] = (uint32_t)setbase[si]; meta[8 + 3 * j] = (uint32_t)NEL[si]; meta[9 + 3 * j] = REQUIRED[si] ? 1u : 0u; }
    for (int c = 0; c < NTAILS; c++) meta[7 + 3 * nfl + c] = tailid[c];
    free(tailid);
    /* cnt[j][n] = the completions of the floating sets j .. nfloating - 1 starting from n pieces: the composer's table (cn_floating_table, rows stride wide), in 32 bits */
    p->ncnt = (uint32_t)((size_t)(nfl + 1) * stride); int w; long double *W = cn_floating_table(sx, 0, MBK, &w);
    uint32_t *cnt = (uint32_t *)xcalloc(p->ncnt, 4); p->cnt = cnt;
    uint64_t *comp = (uint64_t *)xcalloc((size_t)lim->max_pieces + 1, 8); p->completions = comp;
    for (size_t k = 0; k < p->ncnt; k++) { if (W[k] > 0xFFFFFFFFu / (ntail ? ntail : 1)) { free(W); DV_NO("too many completions for one task (very large floating sets)"); } cnt[k] = (uint32_t)W[k]; }
    for (uint32_t n = 0; n <= (uint32_t)lim->max_pieces && n + 1 < stride; n++) comp[n] = (uint64_t)W[n] * ntail;      /* the candidates a task of n pieces expands to (the tails included) */
    free(W);
    return p;
}
#undef DV_NO

/* ---- the tasks ---- */
/* the walk of the rest of the backbone B: ids[0 .. np - 1] the pieces chosen, base and n the pieces of the streamed set loaded on the device, r the slot of a unit cut into pieces and
 * its elements r[1] .. r[2] - 1. big: the slot with the most pieces, which is not walked here: one task has all of them (m, from ids[run]) and the device goes over them */
typedef struct { MosaicCtx *sx; const MosaicDevicePlan *p; const int *B, *r; uint32_t *ids, sepid, base, n, m; int first, big, run; MosaicTaskFn fn; void *user; } DvWalk;
static void dv_slot(const DvWalk *w, int t, int *e0, int *e1) {                      /* the elements of the slot t */
    int cut = t == w->r[0]; MosaicCtx *sx = w->sx; *e0 = cut ? w->r[1] : 0; *e1 = cut ? w->r[2] : w->B[t] == STREAMSET ? (int)w->n : NEL[w->B[t]];
}
static int dv_task(DvWalk *w, int np) {                                              /* a task, in more parts where its candidates are more than an index of 32 bits can count */
    uint64_t c = w->p->completions[np]; uint32_t top = c ? (uint32_t)(0xFFFFFFFFu / c) : w->m, *id = &w->ids[w->run], id0 = *id; int stop = 0;
    for (uint32_t a = 0; a < w->m && !stop; a += top) { *id = id0 + a; stop = w->fn(w->user, w->ids, np, w->sepid, w->first, w->run, w->m - a < top ? w->m - a : top); }
    *id = id0; return stop;
}
/* each slot empty (if it may be) or one of its elements; at the end of the backbone the task goes to fn (1 = stop). The host's stop flag stops it too */
static int dv_walk(DvWalk *w, int t, int np) {
    MosaicCtx *sx = w->sx; if (STOP) return 1;
    if (t == MBK) return dv_task(w, np);
    int si = w->B[t], st = si == STREAMSET, e0, e1; dv_slot(w, t, &e0, &e1);
    uint32_t id = st ? w->base : (uint32_t)w->p->priv->setbase[si];
    if (t == w->big) { w->run = 0; w->m = 1; }
    if (!st && !REQUIRED[si] && !e0 && dv_walk(w, t + 1, np)) return 1;
    if (t == w->big) { w->ids[np] = id + (uint32_t)e0; w->run = np; w->m = (uint32_t)(e1 - e0); return dv_walk(w, t + 1, np + 1); }
    for (int e = e0; e < e1; e++) { w->ids[np] = id + (uint32_t)e; if (dv_walk(w, t + 1, np + 1)) return 1; }
    return 0;
}
static int dv_start(DvWalk *w, int t0, int np) {                                     /* from the slot t0, with np pieces already chosen */
    MosaicCtx *sx = w->sx; int most = 0, e0, e1; w->big = -1; w->run = 0; w->m = 1; if (!np) w->ids[0] = 0;
    for (int t = t0; t < MBK; t++) { dv_slot(w, t, &e0, &e1); if (e1 - e0 > most) { most = e1 - e0; w->big = t; } }
    return dv_walk(w, t0, np);
}
int mosaic_device_unit(MosaicCtx *sx, const MosaicDevicePlan *p, long u, MosaicTaskFn fn, void *user) { MOSAIC_CUR(sx);
    const MosaicCompPlan *P = &sx->cplan; int d, sep, el[MBK + 1], r[3]; cm_unit(sx, u, &d, &sep, el, &r[1], &r[2]); const int *B = P->dir[d]; r[0] = P->ch[d] ? P->pk[d] : -1;
    uint32_t ids[p->priv->max_pieces + 1]; int np = 0, first = (d == 0 && sep == 0);
    for (int t = 0; t < P->pk[d]; t++) if (el[t] >= 0) ids[np++] = (uint32_t)(p->priv->setbase[B[t]] + el[t]);   /* the prefix of the unit: the first slots of the direction, already chosen */
    return dv_start(&(DvWalk){ .sx = sx, .p = p, .B = B, .ids = ids, .sepid = p->priv->sepid[sep], .first = first, .fn = fn, .user = user, .r = r }, P->pk[d], np);         /* (the units: no streamed set) */
}
int mosaic_device_stream(MosaicCtx *sx, const MosaicDevicePlan *p, uint32_t base, uint32_t n, MosaicTaskFn fn, void *user) { MOSAIC_CUR(sx);
    const MosaicCompPlan *P = &sx->cplan;
    uint32_t ids[p->priv->max_pieces + 1];
    for (int d = 0; d < P->ndir; d++)
        for (int s = 0; s < P->nsep; s++)
            if (dv_start(&(DvWalk){ .sx = sx, .p = p, .B = P->dir[d], .ids = ids, .sepid = p->priv->sepid[s], .base = base, .n = n, .first = d == 0 && s == 0, .fn = fn, .user = user, .r = (const int[3]){ -1, 0, 0 } }, 0, 0)) return 1;
    return 0;
}
