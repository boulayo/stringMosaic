/* mosaic_mem.h - the memory of a context: every block is in the list of the context in use (MOSAIC_CUR), so that mosaic_free gives back all of them, whoever holds them */
typedef struct MemBlk { struct MemBlk *prev, *next; } MemBlk;
typedef struct { MemBlk all; atomic_flag busy; } MemList;                                            /* the blocks, in a ring; the threads of a context take turns */
static MemList *mem_list(void);                                                                      /* the list of the context in use (mosaic_internal.h) */
static void mem_lock(MemList *l) { while (atomic_flag_test_and_set_explicit(&l->busy, memory_order_acquire)); }
static void mem_unlock(MemList *l) { atomic_flag_clear_explicit(&l->busy, memory_order_release); }
static void mem_init(MemList *l) { l->all.prev = l->all.next = &l->all; mem_unlock(l); }
static void *mem_in(MemBlk *b) { if (!b) return NULL; MemList *l = mem_list(); mem_lock(l); b->prev = &l->all; b->next = l->all.next; b->next->prev = l->all.next = b; mem_unlock(l); return b + 1; }
static MemBlk *mem_out(void *p) { MemBlk *b = (MemBlk *)p - 1; MemList *l = mem_list(); mem_lock(l); b->prev->next = b->next; b->next->prev = b->prev; mem_unlock(l); return b; }
static void *mem_alloc(size_t n) { return mem_in((MemBlk *)malloc(sizeof(MemBlk) + n)); }
static void *mem_zero(size_t n, size_t z) { return mem_in((MemBlk *)calloc(1, sizeof(MemBlk) + n * z)); }
static void mem_free(void *p) { if (p) free(mem_out(p)); }
static void *mem_grow(void *p, size_t n) { return p ? mem_in((MemBlk *)realloc(mem_out(p), sizeof(MemBlk) + n)) : mem_alloc(n); }
static void *mem_host(size_t n) { return malloc(n); }                                                /* a block for the host, which frees it */
static char *mem_hostdup(const char *s) { size_t n = strlen(s) + 1; return (char *)memcpy(malloc(n), s, n); }
static void mem_unhost(void *p) { free(p); }
static void mem_free_all(MemList *l) { for (MemBlk *b = l->all.next, *nx; b != &l->all; b = nx) { nx = b->next; free(b); } }
#define malloc mem_alloc
#define calloc mem_zero
#define realloc mem_grow
#define free mem_free
