/*
 *
 * The archive references libc entry points the liteos_m kernel musl port
 * does not compile in (printf.c / dprintf.c are absent from MUSL_LIBC_SRC).
 * malloc/free come from the kernel posix library
 * (lib/posix/src/malloc.c) and are NOT shimmed here. qsort is NOT shimmed
 * either: musl's qsort.c / qsort_nr.c are compiled into libmusl-c.a, and
 * yaffs2 reaches them through the
 *   #define sort(base, n, sz, cmp_fn, swp) qsort(base, n, sz, cmp_fn)
 * mapping in include/yaffs2/direct/ydirectenv.h.
 *
 * Placement note: this file MUST NOT be compiled with the fmc/compat_fix.h
 * force-include (it #defines dprintf to a shim macro, which would rename
 * the definition below); it lives in this kernel module instead.
 *
 * Signature note: this TU deliberately avoids <stdio.h>/<stdlib.h>.
 * Only the symbol name
 * exists at link time, and no other TU in the image defines printf/dprintf
 * (the musl porting compiles neither).
 */
#include <stdarg.h>
#include <stddef.h>

#include "los_typedef.h"

/* kernel/base/los_printf.c (no public header; same extern as the mmc shim) */
extern VOID LkDprintf(const CHAR *fmt, va_list ap);
#ifndef LOSCFG_LIB_LIBC
int dprintf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    LkDprintf(fmt, ap);
    va_end(ap);
    return 0;
}
#endif

int printf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    LkDprintf(fmt, ap);
    va_end(ap);
    return 0;
}

/*
 * malloc/free are NOT shimmed here: the kernel posix library already
 * provides them (kernel/liteos_m/lib/posix/src/malloc.c — plain
 * LOS_MemAlloc/LOS_MemFree on OS_SYS_MEM_ADDR, i.e. the kernel heap).
 * The per-page 2112-byte buffer allocations (mtd_nandcfg
 * nf_read_page/nf_write_page) therefore land on the kernel heap; watch it
 * for [OsMemAlloc] spam during long scans (board bring-up item).
 */
