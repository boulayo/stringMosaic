/* mosaic_ctx.h - the CONTEXT of the sets module: all the state that used to be in global variables. One MosaicCtx = one loaded sets file.
 *   It is zeroed and prepared with mosaic_init(), freed with mosaic_release(). Several contexts in the same process are independent (also in different threads).
 *   Inside the module one writes  SET[i]  (macro of mosaic_state.h = sx->set[i]); the host sees only the public interface (stringmosaic.h) and the view. */
#ifndef MOSAIC_CTX_H
#define MOSAIC_CTX_H

struct MosaicCtx;
typedef void (*PeListFn)(struct MosaicCtx *sx, const char *s, int len);   /* callback: receives each bare candidate of a pick */
typedef void (*PeFn)(void *u, const char *s, int len);                     /* a sink of bare candidates: the picks are handed to it one by one */

/* THE PLAN OF THE ASSEMBLY (mosaic_compose_prepare) */
typedef struct {
    int ndir; int *dir[2];                                   /* the directions and the order of the backbone in each one */
    int nsep; const char *const *seps; int *seplen;          /* the separators of the cells (with 'sep ... at': one cell per layout, separator and separator of 'at') */
    const char **cseps, **cat; uint64_t *cmask; int np;      /* the cells of the 'sep ... at' lines of the candidate: the separator, that of 'at', the joints that take it (np: the most pieces of a candidate) */
    int *taillen, maxtaillen;                                /* the tails: their lengths, the longest */
    int lfilt, nonascii, lwin, nelen; int **elen;            /* the length window; the elements and their lengths */
    int npc, fww; long double *fw; unsigned char *nok;       /* npc: the conditions of the candidate on the pieces; fw: the placements of the floating sets (fww wide), to count what an early check leaves out; nok[k]: its conditions on n hold with k pieces (L38; NULL: none) */
    struct CombPrune *pr;                                    /* the bounds of the candidate that a prefix of the candidate can already break (mosaic_pushdown.h; NULL: none) */
    int pk[2], nch[2], ch[2]; long ubase[2], nunits;         /* the units of work: the prefix of the backbone of each direction, the pieces of the next slot each unit of the prefix is cut into (VP1: nch of ch elements; 1: none), where its units begin, how many */
} MosaicCompPlan;
#define CM_SKIP UINT64_MAX                                                  /* a cell of the 'sep ... at' lines of the candidate that gives no candidate of that many pieces */
typedef struct MosaicCtx {
    /* ---- the host: the options of mosaic_new, the view, the messages, the stop ---- */
    MosaicView view;                                         /* what the host reads (mosaic_view_fill) */
    MosaicMessageFn msg_fn; void *msg_user; Sb msgbuf; int msg_plevel, msg_pcode, msg_level, msg_code, msg_line;   /* the messages: the host's callback (or stderr) and the line being built by partial prints */
    SysMutex msg_lock;                                       /* one message at a time: the threads of a stream share the context (and so the line being built) */
    int err;                                                 /* 1 = an error was reported (message already given): mosaic_build / mosaic_stream_prepare return -2, a run stops */
    volatile int stop_int;                                   /* the module's own stop of a walk (the picks collected in memory overflow the budget): never the host's flag */
    const volatile int *stop_host;                           /* MosaicOptions.stop: the host's flag, only read (a flag that stays 0 when the host gives none) */
    void (*on_oom)(void *user); void *on_oom_user;           /* MosaicOptions.on_oom */
    const char *sets_path;                                   /* MosaicOptions.sets_path (not copied: the host keeps it) */
    char *sets_text;                                         /* MosaicOptions.sets_text (a copy): the sets as a text instead of a file */
    int *lw_ord, nlw, cfn; char *lw_name; CombSpec *lw_cs;          /* the pieces of the candidate in its order (lw_lower); written as a cross: its name, the cross itself (never built) */
    char *only_set; int only1;                               /* MosaicOptions.only_set (a copy): one set alone; only1: that set + 1 (0: none) */
    char *saved_plan;                                        /* MosaicOptions.saved_plan (a copy): the memory plan of an earlier run */
    char *base_dir;                                          /* MosaicOptions.base_dir (a copy): where the relative paths of file(...) and text(...) start */
    char *opt_renders, *opt_default_renders;                 /* MosaicOptions.renders / default_renders (copies) */
    uint64_t ram_opt;                                        /* MosaicOptions.ram_budget: bytes; 0 = automatic */
    int threads; long long pe_budget_opt; long double pe_unitsize_opt; int pe_stats;   /* MosaicOptions.threads and the test knobs of the picks */
    int trace;                                               /* MosaicOptions.trace: the hash functions keep the string they were computed from (mosaic_explain) */
    MhCpu hash;                                              /* the compressions of the hash functions, chosen once by mosaic_new (MosaicOptions.cpu_portable) */
    char used_sets_file[4096];                               /* the sets file that was read (the view shows it) */
    /* ---- the sets in memory (mosaic_sets.h) ---- */
    int nsets, nsetcap;                                      /* how many sets read; the capacity of the arrays per set */
    char **setname, **header_text; int *header_line;         /* the name of each set (from the file), its header as written (for 'as NAME', which makes a copy of it), the line of the header */
    char ***set; int *nel, *set_cap;                         /* SET[i] = the elements of set i (an array that grows: set_reserve / set_push), how many, the room */
    char ***arenas; int *narenas;                            /* ARENAS[i]: the arena blocks that hold ALL the elements of set i (a composite built in one piece; NARENAS = 0: every element is its own malloc) */
    char ***trace_in; unsigned char **trace_k;               /* TRACE_IN[i][e] / TRACE_K[i][e]: the string and the hash the element e of set i was computed from (NULL: no trace) */
    int **copies; int *ncopies; int si_dup;                  /* per set: how many MORE times each element was written (a repeated element of a pool is a copy); si_dup: the element si_add found again (index + 1) */
    int *required, *off; unsigned char *user_off;            /* 1 = the set is in every candidate (the default), 0 = written with '?': the piece can be missing; 'off': the set stays in the file but is NOT used; USER_OFF: 'off' written by the user (PARENT_COMPOSITE switches the ingredients off by itself) */
    unsigned char *expdone, *cbstate, *ready;                /* BUILD_TODO / BUILD_DONE / BUILD_IN_PROGRESS / BUILD_RAW_PART: how far the elements of the set have been built; cbstate: the same for the concatenations of a composite (comb_finish); ready: set_ready done */
    int nanon;                                               /* the sets written in parentheses so far: the next one is <nanon + 1> */
    PkHash nmix;                                             /* the index of the names of the sets (nm_find) */
    int *cite, ncite;                                        /* B4e-4: the citations, in pairs: a set named in a condition or used as a list of values, and the set that names it (-1: the candidate or a chain) */
    char lbl_buf[4][80]; int lbl_k; char *shown;             /* the names of the sets for the messages (set_lbl): four at a time; a path in a message (path_shown) */
    /* ---- the functions of a set and its source (mosaic_steps.h, mosaic_text.h) ---- */
    Step **stg;                                              /* STEPS[i] = the steps of the functions of set i, in the written order (NULL = none) */
    PBr **part_lists; int *npart_lists; PartDef **part_def;  /* per set: the raw lists of the partitions (classes, units, extract, drop) and the definition of the classes */
    char **set_path; TxSpec **text_spec; TxIdx **text_index; int *text_positional;   /* per set: the file or the text it reads (NULL = none), the index of the text and whether it is in positional mode */
    unsigned char *txf; int ntxf;                            /* from the saved state: the mode of the index of each text source (by order of the texts), 0 = by memory */
    int tx_force;                                            /* from the saved state: 1 = ordered index, 2 = positional (0 = according to the RAM) */
    /* ---- the expansion and the memory plan (mosaic_plan.h, mosaic_build.h) ---- */
    ExpCtx gexp;                                             /* allocates itself at the first exp_reset (small tables that grow) */
    uint64_t ram_budget, ram_used;                           /* cap (0 = none: free RAM unknown) and memory already used by the variants of the expanded sets */
    int plan_force, plan_force_set;                          /* from the saved state: PLAN_FREE, PLAN_ALL_RAM, or PLAN_LAZY_SET (the set PLAN_FORCE_SET on the fly) */
    int lazy_try, lazy_over;                                 /* lazy_try: expand_one reports an overflow (lazy_over) instead of failing */
    /* ---- the composites and the unions (mosaic_composite.h, mosaic_combread.h) ---- */
    CombSpec **composite; int *parent_composite;             /* per set: the composite (cross, permute, union) or NULL; the set that uses it as an ingredient, + 1 */
    int *union_group, *merged_into; struct StepFns **union_where;   /* the union read part after part that a part belongs to (its leading union; the union itself too), -1 = no group; >= 0 (index of the set that absorbed it) if it was absorbed in such a union: no longer enumerated; the 'where' of each union (its functions apply to every piece) */
    struct GOcc *gocc; int ngocc;                            /* the parts of the union read part after part, each with the unions above it */
    CombIx lz;                                               /* the composite generated on the fly (mosaic_composite.h: lz_seed) */
    /* ---- the picks (mosaic_pickset.h and the engine) ---- */
    PkSet *pks; int npks, pkcap;                             /* the pick-sets of the file (mosaic_pickset.h) */
    void **pkw; int npkw;                                    /* pkw[set]: the conditions of a pick-set on the whole string it produces (StepFns) */
    char **lab; int nlab;                                    /* the labels of case (bd_label) */
    char **pick_name;                                        /* per set: the elements of the set are produced by a pick ('pick N from POOL') (see pe_fill_sets in mosaic_pickengine.h) */
    PePool *pe_pools; int pe_npools;                         /* the pools (PE_MAXPOOLS): allocated at the first pool read (each one is big) */
    PePick pe_picks[PE_MAXPICKS]; int pe_npicks;
    PePlan **pe_plans, **pe_dropped; int pe_np, pe_ndropped; /* pe_dropped: the plans proved impossible (kept to be released with the others) */
    PeUnit *pe_units; long pe_nu;
    int pe_ncand_est; double pe_ncand_relerr;                /* relative standard error of the estimate of the candidates (0 when it is exact) */
    int pe_bridged, pe_made;
    int pe_strict, pe_noprune, pe_noabsorb;                  /* tests: an 'uncertain' result at a leaf is an error; (MosaicTestOptions.pick_no_prune / pick_no_absorb) no pruning in the inner nodes / no absorption in the admitted types: the result must stay identical */
    int pe_tpl_trunc; long pe_spec_nodes; volatile int pe_warn_steps;   /* the last pe_expand_tpl had to cut; the nodes of the expressions specialised for a plan; the warning of a long walk is given */
    unsigned char pe_want[PE_MAXPICKS]; int pe_want_all;     /* in the bridge with the sets only the plans of the used picks are built */
    ExpCtx pe_coll; int pe_coll_ovf;
    PeListFn pe_listfn;
    int pe_notext, pe_where_est; long double pe_stream_est;  /* pe_notext: the walk skips the where lines on the whole string (to measure how many strings pass them); pe_where_est: the estimate of the streamed picks was scaled by that measure; pe_stream_est (stream_gen = SRC_PICKS): the estimated (or exact) candidates */
    void **xn_all; size_t xn_n, xn_cap; void **ag_all; size_t ag_n, ag_cap;   /* every expression node and aggregate ever made (mosaic_pickengine.h): freed all together by mosaic_release */
    PePool *fxw_d;                                           /* the pool of the conditions on the text (mosaic_pickcond.h) */
    /* ---- the candidate: its lines, [@renders] ---- */
    int *backbone; int mbk;                                  /* the sets of the backbone, in file order */
    int *floating; int nfloating; int *isfloating;           /* the floating sets, in file order; per set: 1 = it has the flag 'floating' (needed to rebuild backbone/floating after the merging of the groups) */
    const char **seps; int nseps, sepcap;                    /* the separators of the candidate (its sep lines; without them only "", no separator) */
    const char **tails; int ntails, tailcap;                 /* the tails of the candidate (its tail lines; without them only "", no tail) */
    char **aat; int naat; void **acut; int nacut;            /* the candidate: the separators of its 'sep ... at' lines and their conditions (S15: alternative layouts) */
    int nosep;                                               /* the candidate: its sep lines give no separator (sep {}): no joint without 'at' can be made */
    int lmin, lmax;                                          /* the lines where len >= MIN and len <= MAX of the candidate: allowed length of the candidate tried (cplan.lfilt = 1 if active) */
    AstUnit *fu; int nfu; void *filt_x, *filt_n; int filt_gen; FiltPc *fpc; int nfpc;   /* the candidate: the where lines, the compiled step (the conjuncts that name no set), those on n (L38), 1 = more than the length; fpc: the conjuncts that name sets (conditions on pieces) */
    RdLine *lines; int nlines;                               /* G8: the lines of the file (headers, the lines under them, sections), read once and kept until the context is freed; the chains are read at the end of the file (A6) */
    int rs_line; struct MosaicRender *rnd; int nrnd;         /* the line of the file where the first [@renders] begins (0 = absent); the renders (mosaic_render.h) */
    /* ---- the streamed set (mosaic_stream.h) ---- */
    int streamset;                                           /* the slot of the streamed set in the backbone, -1 = none (for a union read part after part: the union) (its first live member) */
    int stream_group;                                        /* the union read part after part (-1 = none): the group is the streamed set; set by check_sets, becomes streamset in merge_groups */
    StreamSrc *src; int nsrc;                                /* the sources of the streamed set (one, or one per member of the group); unit numbers run through them in order */
    long long stream_lines; long stream_nch;                 /* candidate lines (not empty, not '#'), pre-counted for the total/ETA; the number of chunks = work units (per thread and for resuming) */
    int stream_opt;                                          /* 1 = the 'file' set is optional (default, like every set): one more unit (the last) tries the candidates WITHOUT the line of the file */
    long double stream_varmean; int stream_varest; double stream_relerr;   /* the mean variants per line (1 if the 'file' set has no transformations; estimated from a sample: stream_varest, with this relative error) */
    int stream_nonascii;                                     /* the streamed file has bytes >= 0x80 (the host needs it for the length window in characters) */
    /* ---- the composition (mosaic_compose.h) ---- */
    MosaicCompPlan cplan;                                    /* the assembly of the candidates (mosaic_compose_prepare) */
    /* ---- the tests of the readers (mosaic_pdump.h) ---- */
    FILE *pd_out;                                            /* mosaic_parse_dump: where build_all prints the stage 'read' (NULL: no dump) */
    char *pd_dir, *pd_entry;                                 /* MosaicTestOptions.dump_corpus (FOLDER); FOLDER/HASH of the copy of the sets text being read (its data files go to FOLDER/HASH.d) */
    const char *rd_full; int rd_off;                         /* the line of the file that the next tree is a part of, and where its text starts in it (rd_tree takes them) */
    char *hc_cap;                                            /* while a header is built: the first message of its builder goes here (hc_err), the reader of the header writes it with the place */
} MosaicCtx;

#endif
