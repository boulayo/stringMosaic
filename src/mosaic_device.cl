/* mosaic_device.cl - StringMosaic on a device: the decoder of the candidates, in OpenCL C (it also compiles as CUDA C++ with a header that maps the OpenCL words).
 * It is the same assembly as the composer of the module (mosaic_compose.h), on the flat tables of mosaic_device_prepare (stringmosaic_device.h):
 * a work-item takes a global index, finds its task and builds its candidate. The host pastes this text before its own kernel (mosaic_device_source()), copies the
 * tables to the device as they are and calls mosaic_dev_build(); the layout of meta and of the tasks belongs to the module and may change between versions.
 *
 *   meta   [0] nfloating  [1] ntail  [2] [3] two words left to the host (the decoder never reads them)  [4] lmin  [5] lmax (0 = no bound; bytes)
 *          [6] stride (columns of cnt), then (first id, number of elements, required) for every floating set, then the ids of the ntail tails (the first is the empty tail). The host may append more words: in the kernel they start at meta + mosaic_dev_meta_words(meta).
 *   eoff   (offset, length) in blob of every string id.
 *   cnt    cnt[j * stride + n] = how many ways the floating sets j .. nfloating - 1 complete a candidate that has n pieces (without the tails).
 *   task   MOSAIC_DEV_TASK_WORDS words: [0] first global index of the task  [1] np  [2] separator id  [3] 1 = the first cell of the run  [4] r0 (first local
 *          index)  [5] n (indexes of the task)  [6] run  [7] m  [8 ..] the ids of the np pieces of the backbone; the piece number run goes over m consecutive ids. */
#define MOSAIC_DEV_TASK_WORDS 22u
#define MOSAIC_DEV_MAX_PIECES 16u      /* pieces of a candidate (backbone + floating) */
#define MOSAIC_DEV_BUF        64u      /* bytes of the buffer of a candidate */
#define MOSAIC_DEV_META_HOST0 2u       /* the two words of meta left to the host */
#define MOSAIC_DEV_META_HOST1 3u

static inline uint mosaic_dev_meta_words(__global const uint *meta) { return 7u + 3u * meta[0] + meta[1]; }

/* binary search of the task that contains gid (the first indexes are increasing) */
static inline uint mosaic_dev_find(__global const uint *tasks, uint ntasks, uint gid) {
    uint lo = 0u, hi = ntasks - 1u;
    while (lo < hi) { uint mid = (lo + hi + 1u) >> 1; if (tasks[mid * MOSAIC_DEV_TASK_WORDS] <= gid) lo = mid; else hi = mid - 1u; }
    return lo;
}

/* builds the candidate of the global index gid in s[0 .. MOSAIC_DEV_BUF - 1] (zeros after it). Returns its length; *counted = 0: no candidate, 1: a candidate that the
 * length window leaves out, 2: a candidate to try (the empty text too). */
static inline uint mosaic_dev_build(uint gid, __global const uint *tasks, uint ntasks, __global const uchar *blob, __global const uint *eoff,
                                    __global const uint *meta, __global const uint *cnt, uchar *s, uint *counted) {
    uint t = mosaic_dev_find(tasks, ntasks, gid);
    __global const uint *tk = tasks + t * MOSAIC_DEV_TASK_WORDS;
    uint r = (gid - tk[0]) + tk[4];                                   /* local index in the task (r0 = where the task starts) */
    uint np = tk[1], sepid = tk[2], first = tk[3];
    uint ids[MOSAIC_DEV_MAX_PIECES];
    for (uint i = 0; i < np; i++) ids[i] = tk[8u + i];
    ids[tk[6]] += r % tk[7]; r /= tk[7];                              /* the piece that goes over m ids */
    uint nfloating = meta[0], ntail = meta[1], stride = meta[6];
    uint ci = 0u;
    if (ntail > 1u) { ci = r % ntail; r /= ntail; }
    for (uint j = 0; j < nfloating; j++) {
        uint jf = meta[7u + 3u * j], jrequired = meta[9u + 3u * j];    /* meta[8 + 3j] = number of elements: only the host needs it (table cnt) */
        if (!jrequired) {                                             /* the set may be empty: first the completions with the floating set SKIPPED */
            uint cs = cnt[(j + 1u) * stride + np];
            if (r < cs) continue;
            r -= cs;
        }
        uint sub = cnt[(j + 1u) * stride + np + 1u];
        uint ep = r / sub; r -= ep * sub;
        uint e = ep / (np + 1u), pos = ep - e * (np + 1u);
        for (uint k = np; k > pos; k--) ids[k] = ids[k - 1u];
        ids[pos] = jf + e; np++;
    }
    *counted = 0u;
    if (np < 2u && !first) return 0u;                                 /* 0 or 1 piece: only in the first cell (the same string for every separator and direction) */
    uint len = 0u;
    for (uint i = 0; i < MOSAIC_DEV_BUF; i++) s[i] = 0;
    for (uint i = 0; i < np; i++) {
        if (i > 0u) { uint so = eoff[2u * sepid], sl = eoff[2u * sepid + 1u]; for (uint k = 0; k < sl && len < MOSAIC_DEV_BUF; k++) s[len++] = blob[so + k]; }
        uint po = eoff[2u * ids[i]], pl = eoff[2u * ids[i] + 1u];
        for (uint k = 0; k < pl && len < MOSAIC_DEV_BUF; k++) s[len++] = blob[po + k];
    }
    { uint cid = meta[7u + 3u * nfloating + ci], co = eoff[2u * cid], cl = eoff[2u * cid + 1u]; for (uint k = 0; k < cl && len < MOSAIC_DEV_BUF; k++) s[len++] = blob[co + k]; }
    uint lmin = meta[4], lmax = meta[5];
    *counted = (lmin > 0u && len < lmin) || (lmax > 0u && len > lmax) ? 1u : 2u;   /* length window: it counts but is not tried */
    return len;
}
