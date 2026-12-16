/* mosaic_sys.h - what the module asks the operating system: threads, the number of CPUs, the free RAM, a readahead hint on a file, the 64-bit offsets of a file, a short sleep, a clock.
 * The same on Windows (no DLL) and on POSIX; the module calls nothing else of the system (plus the C library). */
#ifndef MOSAIC_SYS_H
#define MOSAIC_SYS_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
/* the paths of the module are UTF-8; msvcrt reads them in the ANSI code page, so on Windows they go to _wfopen as UTF-16 (a path that is not valid UTF-8, or too long for the buffer,
 * goes to fopen as it is) */
static FILE *sys_fopen(const char *path, const char *mode) {
    wchar_t wp[4096], wm[16];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wp, 4096) > 0 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, mode, -1, wm, 16) > 0) return _wfopen(wp, wm);
    return fopen(path, mode);
}
#define MOSAIC_FSEEK _fseeki64
#define MOSAIC_FTELL _ftelli64
#define SYS_SEP '\\'                    /* the separator of the folders in a path, as the system writes it */
typedef struct { HANDLE h; void *(*fn)(void *); void *arg; } SysThread;
static DWORD WINAPI sys_thread_tramp(LPVOID p) { SysThread *t = (SysThread *)p; t->fn(t->arg); return 0; }
static int sys_thread_create_stack(SysThread *t, void *(*fn)(void *), void *arg, size_t stack) {      /* a thread with a stack of 'stack' bytes (reserved, not touched until needed) */
    t->fn = fn; t->arg = arg;
    t->h = CreateThread(NULL, stack, sys_thread_tramp, t, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    return t->h ? 0 : -1;
}
static int sys_thread_create(SysThread *t, void *(*fn)(void *), void *arg) { return sys_thread_create_stack(t, fn, arg, 8u << 20); }
static void sys_thread_join(SysThread *t) { WaitForSingleObject(t->h, INFINITE); CloseHandle(t->h); }
static int sys_ncpu(void) { SYSTEM_INFO si; GetSystemInfo(&si); return (int)si.dwNumberOfProcessors; }
static uint64_t sys_free_ram(void) { MEMORYSTATUSEX m; m.dwLength = sizeof m; return GlobalMemoryStatusEx(&m) ? (uint64_t)m.ullAvailPhys : 0; }   /* free physical RAM (0 = unknown) */
static void sys_advise_sequential(int fd) { (void)fd; }                                   /* no readahead hint on Windows */
static inline void sys_sleep_ms(int ms) { Sleep((DWORD)ms); }
static double sys_now(void) { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / (double)f.QuadPart; }   /* seconds, monotonic */
typedef CRITICAL_SECTION SysMutex;                                                        /* a lock a thread may take again while it holds it */
static void sys_mutex_init(SysMutex *m) { InitializeCriticalSection(m); }
static void sys_mutex_destroy(SysMutex *m) { DeleteCriticalSection(m); }
static void sys_mutex_lock(SysMutex *m) { EnterCriticalSection(m); }
static void sys_mutex_unlock(SysMutex *m) { LeaveCriticalSection(m); }
#else
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#ifdef __APPLE__
#include <mach/mach.h>
#endif
static FILE *sys_fopen(const char *path, const char *mode) { return fopen(path, mode); }
#define MOSAIC_FSEEK fseeko
#define MOSAIC_FTELL ftello
#define SYS_SEP '/'
typedef struct { pthread_t t; } SysThread;
static int sys_thread_create_stack(SysThread *t, void *(*fn)(void *), void *arg, size_t stack) {      /* a thread with a stack of 'stack' bytes (reserved, not touched until needed) */
    pthread_attr_t a; int r; pthread_attr_init(&a); pthread_attr_setstacksize(&a, stack);
    r = pthread_create(&t->t, &a, fn, arg); pthread_attr_destroy(&a); return r;
}
static int sys_thread_create(SysThread *t, void *(*fn)(void *), void *arg) { return sys_thread_create_stack(t, fn, arg, 8u << 20); }
static void sys_thread_join(SysThread *t) { pthread_join(t->t, NULL); }
static int sys_ncpu(void) { long n = sysconf(_SC_NPROCESSORS_ONLN); return n > 0 ? (int)n : 1; }
static uint64_t sys_free_ram(void) {   /* free physical RAM (0 = unknown) */
#if defined(__APPLE__)                  /* macOS has no _SC_AVPHYS_PAGES: free + inactive pages (not tried: written without a Mac) */
    vm_statistics64_data_t vs; mach_msg_type_number_t cnt = HOST_VM_INFO64_COUNT; vm_size_t ps = 0;
    if (host_statistics64(mach_host_self(), HOST_VM_INFO64, (host_info64_t)&vs, &cnt) != KERN_SUCCESS || host_page_size(mach_host_self(), &ps) != KERN_SUCCESS) return 0;
    return ((uint64_t)vs.free_count + (uint64_t)vs.inactive_count) * (uint64_t)ps;
#elif defined(_SC_AVPHYS_PAGES) && defined(_SC_PAGESIZE)
    long p = sysconf(_SC_AVPHYS_PAGES), s = sysconf(_SC_PAGESIZE);
    return (p > 0 && s > 0) ? (uint64_t)p * (uint64_t)s : 0;
#else
    return 0;
#endif
}
/* a hint to the kernel: the file is read in sequence (aggressive readahead). Only a hint: if the kernel does not honour it, nothing changes. */
static void sys_advise_sequential(int fd) {
#if defined(POSIX_FADV_SEQUENTIAL)
    if (fd >= 0) { posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL); posix_fadvise(fd, 0, 0, POSIX_FADV_WILLNEED); }
#else
    (void)fd;
#endif
}
static inline void sys_sleep_ms(int ms) { struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L }; nanosleep(&ts, NULL); }
static double sys_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec; }   /* seconds, monotonic */
typedef pthread_mutex_t SysMutex;                                                         /* a lock a thread may take again while it holds it */
static void sys_mutex_init(SysMutex *m) { pthread_mutexattr_t a; pthread_mutexattr_init(&a); pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE); pthread_mutex_init(m, &a); pthread_mutexattr_destroy(&a); }
static void sys_mutex_destroy(SysMutex *m) { pthread_mutex_destroy(m); }
static void sys_mutex_lock(SysMutex *m) { pthread_mutex_lock(m); }
static void sys_mutex_unlock(SysMutex *m) { pthread_mutex_unlock(m); }
#endif
#endif
