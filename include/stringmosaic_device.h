/* stringmosaic_device.h - the candidates composed by a DEVICE (a GPU kernel): optional part of the interface.
 *
 * On a device the candidates are not sent one by one: the device composes them itself from flat tables, so that only the tables and the tasks cross the bus.
 * The module gives its own DECODER (mosaic_device_source(): OpenCL C, also usable from CUDA through a header that maps the OpenCL words) with its packed tables (meta, cnt)
 * and its tasks (mosaic_device_task): the host pastes the decoder before its kernel, copies the tables as they are and calls mosaic_dev_build(); the layout of meta and of
 * the tasks stays inside the module. How the sets are put together (floating sets, separators, tails, the length window) is decided here, not in the host. */
#ifndef STRINGMOSAIC_DEVICE_H
#define STRINGMOSAIC_DEVICE_H
#include "stringmosaic.h"
#ifdef __cplusplus
extern "C" {
#endif

/* the tasks of the decoder: MOSAIC_DEVICE_TASK_WORDS words each, written by mosaic_device_task (the same layout as MOSAIC_DEV_TASK_WORDS in mosaic_device.cl) */
#define MOSAIC_DEVICE_TASK_WORDS     22
#define MOSAIC_DEVICE_MAX_PIECES     16      /* pieces of a candidate the decoder handles (backbone + floating) */
#define MOSAIC_DEVICE_MAX_TASK_IDS   14      /* backbone pieces in one task */
enum { MOSAIC_DT_BASE = 0, MOSAIC_DT_NP = 1, MOSAIC_DT_SEP = 2, MOSAIC_DT_FIRST = 3, MOSAIC_DT_R0 = 4, MOSAIC_DT_N = 5, MOSAIC_DT_RUN = 6, MOSAIC_DT_M = 7, MOSAIC_DT_IDS = 8 };   /* the words of a task */
enum { MOSAIC_DEVICE_META_HOST0 = 2, MOSAIC_DEVICE_META_HOST1 = 3 };   /* two words of meta left to the host (the decoder never reads them) */

typedef struct MosaicDeviceLimits { int max_backbone, max_pieces, max_len; } MosaicDeviceLimits;   /* what the kernel supports: pieces from the backbone in a task, pieces in a candidate, bytes of a candidate (at most the 64 of the decoder's buffer, MOSAIC_DEV_BUF) */

typedef struct MosaicDevicePlan {
    char     why[240];                                   /* empty: the assembly can go to a device; otherwise the reason it cannot (the other fields are then not to be used) */
    uint32_t nstrings; const uint8_t *blob; size_t blobn;   /* the strings (elements of the sets, separators, tails) in one blob; string id -> (offset, length) in eoff[2 * id], eoff[2 * id + 1] */
    const uint32_t *eoff; const char *const *idstr;      /* idstr[id]: the string itself (the same pointers as the composer's prefixes) */
    int      maxlen;                                     /* the longest candidate in bytes (limits.max_len with a streamed set) */
    int      stream_cap;                                 /* streamed set: the longest piece that fits on the device (0 = no streamed set) */
    uint32_t nmeta; const uint32_t *meta;                /* the constants of the assembly for the decoder, in the module's layout: copy them; the host may use meta[MOSAIC_DEVICE_META_HOST0/1] and words after meta[nmeta - 1] */
    uint32_t ncnt; const uint32_t *cnt;                  /* the table of completions for the decoder */
    const uint64_t *completions;                         /* completions[np], np <= limits.max_pieces: the candidates that np pieces expand to (the tails included): a task has m * completions[np] of them */
    struct MosaicDevicePriv *priv;
} MosaicDevicePlan;
/* a task: np piece ids, the separator id, first = the first cell of the walk. The piece ids[run] is the first of m with consecutive ids, and the task has the candidates of all of them
 * (m is 1 where no set is left to go over): the device goes over the largest of the sets that the unit leaves free by itself. Returns 1 to stop the walk */
typedef int (*MosaicTaskFn)(void *user, const uint32_t *ids, int np, uint32_t sep_id, int first, int run, uint32_t m);
MosaicDevicePlan *mosaic_device_prepare(MosaicCtx *c, const MosaicDeviceLimits *lim);   /* after mosaic_prepare; always returns a plan (free it with mosaic_device_free) */
void mosaic_device_free(MosaicDevicePlan *p);
int  mosaic_device_unit(MosaicCtx *c, const MosaicDevicePlan *p, long unit, MosaicTaskFn fn, void *user);   /* the tasks of a unit of work (0 <= unit < view.nunits), one call of fn per leaf; 1 = stopped by fn or by a stop request */
int  mosaic_device_stream(MosaicCtx *c, const MosaicDevicePlan *p, uint32_t base, uint32_t n, MosaicTaskFn fn, void *user);   /* the tasks of the pieces of a streamed set loaded on the device with the ids base .. base + n - 1, in every direction and separator */
/* one task for the decoder: the global indexes base .. base + n - 1 are the local indexes r0 .. r0 + n - 1 of the candidates of (ids, np, sep_id, first, run, m)
 * (there are m * completions[np] of them: the host may cut them into several tasks). t has MOSAIC_DEVICE_TASK_WORDS words; np <= MOSAIC_DEVICE_MAX_TASK_IDS. */
void mosaic_device_task(uint32_t *t, uint32_t base, const uint32_t *ids, int np, uint32_t sep_id, int first, int run, uint32_t m, uint32_t r0, uint32_t n);
const char *mosaic_device_source(void);                   /* the decoder, OpenCL C (mosaic_device.cl): mosaic_dev_build(), mosaic_dev_meta_words(), MOSAIC_DEV_TASK_WORDS */
/* the host's side of a device: what the composer would give it, to check the tasks of a unit against it, and the candidates around the pieces of a task (a candidate that
 * the device found is composed again on the CPU, for mosaic_explain) */
typedef void (*MosaicPrefixFn)(void *user, const char *const *p, const int *l, int n, const char *sep, int seplen, int first_cell);   /* a prefix of the backbone: n pieces, the separator, the first cell */
void mosaic_composer_hook(MosaicComposer *k, MosaicPrefixFn hook);    /* the prefixes of the backbone instead of the candidates (NULL: back to the candidates); without a backbone, one empty prefix for each separator */
void mosaic_compose_prefix(MosaicComposer *k, const char *const *p, const int *l, int n, const char *sep, int seplen, int first_cell);   /* the floating sets around given pieces of the backbone (l may be NULL) */

#ifdef __cplusplus
}
#endif
#endif
