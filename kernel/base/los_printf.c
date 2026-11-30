/* ----------------------------------------------------------------------------
 * Copyright (c) Huawei Device Co., Ltd. 2020-2026. All rights reserved.
 * Description: LiteOS Printf Implementation
 * Author: Huawei LiteOS Team
 * Create: 2013-01-01
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 * --------------------------------------------------------------------------- */
/* ---------------------------------------------------------------------------
 * Notice of los_printf.c Modification
 *===============================================
 * When this file is getting modified, it should consider the compatibility of SE LiteOS.
 * It should not add OS inner invocation, which is not allowed to be accessed in user space.
 * But it's allowed to invoke syscall interface.
 *---------------------------------------------------------------------------- */

#ifdef LOSCFG_LIB_LIBC
#include "unistd.h"
#endif
#include "los_debug.h"
#include "los_memory.h"
#include "los_task_pri.h"

#ifdef LOSCFG_SHELL_DMESG
#include "dmesg_pri.h"
#endif
#ifdef LOSCFG_SHELL_EXCINFO_DUMP
#include "los_exc_pri.h"
#endif
#include "los_printf_pri.h"

#include <string.h>
#include "securec.h"

/* This whole TU moves to the COMMON sections under BOX (compiled
 * in the box_usr_mem module, kernel/base drops it): box user code calls
 * PRINTK -> LOS_Printf through the same code the kernel uses - the
 * "full PRINTK" for box code. The move required two structural changes:
 *  1. OsLogLevelCheck (+ its STATIC g_logString) moved here from
 *     los_debug.c - it sits on the LOS_Printf call path and would be a
 *     kernel-segment landing point otherwise. Every UND symbol of a
 *     COMMON-segment TU has to be audited this way. The non-COMMON level
 *     prefix still touches g_logString/LOS_CurTaskNameGet, which user
 *     callers never reach (PRINTK is always LOG_COMMON_LEVEL).
 *  2. the formatting engine: under LOS_PRINTF_COMMON_ENGINE (defined by
 *     the box_usr_mem build) OsVprintf formats with OsVsnprintfCommon
 *     instead of vsnprintf_s. The libsec/musl printf closure (FILE
 *     streams, pthread locks, TLS errno, soft-double conversion) cannot
 *     be routed to the COMMON sections: a COMMON member must not drag in
 *     anything that lives outside COMMON, and at printf scale it drags in
 *     a great deal. The KERNEL build (BOX=off) keeps the
 *     full vsnprintf_s engine, bit-for-bit. */
#if (LOSCFG_KERNEL_PRINTF == 1) || (LOSCFG_KERNEL_PRINTF == 2)
STATIC const CHAR *g_logString[] = {
    "EMG",
    "COMMON",
    "ERR",
    "WARN",
    "INFO",
    "DEBUG",
};

INT32 OsLogLevelCheck(INT32 level)
{
    if (level > PRINT_LEVEL) {
        return (INT32)LOS_NOK;
    }

    if ((level != LOG_COMMON_LEVEL) && ((level > LOG_EMG_LEVEL) && (level <= LOG_DEBUG_LEVEL))) {
        /* No current task during boot (kernel init runs before the scheduler
         * dispatches anything): LOS_CurTaskNameGet() is NULL there, so tag the
         * prefix "init" instead of printing "(null)". */
        const CHAR *taskName = LOS_CurTaskNameGet();
        PRINTK("[%s][%s]", g_logString[level], (taskName != NULL) ? taskName : "init");
    }

    return LOS_OK;
}
#endif

#define SIZEBUF  256

typedef enum {
    NO_OUTPUT = 0,
    UART_OUTPUT = 1,
    CONSOLE_OUTPUT = 2,
    EXC_OUTPUT = 3
} OutputType;

/* Weak default UartPuts: no-op. Boards provide a strong UartPuts for actual output. */
WEAK VOID UartPuts(const CHAR *s, UINT32 len, BOOL isLock)
{
    (VOID)s;
    (VOID)len;
    (VOID)isLock;
}

#ifdef LOS_PRINTF_COMMON_ENGINE
/* COMMON build: reach the kernel-segment uart driver through the
 * UartPuts syscall (it runs privileged, so the driver's LOS_IntLock
 * and register writes are legal there). Kernel build keeps the plain
 * UartPuts call below. The extern restates the COMMON_TEXT veneer
 * prototype (same shape the usr/syscalls.h def expansion declares). */
extern VOID UartPuts(const CHAR *s, UINT32 len, BOOL isLock);
#define OS_UART_PUTS(s, len, lock)   UartPuts((s), (len), (lock))
#else
#define OS_UART_PUTS(s, len, lock)   UartPuts((s), (len), (lock))
#endif

STATIC VOID ErrorMsg(VOID)
{
    const CHAR *p = "Output illegal string! vsnprintf_s failed!\n";
    OS_UART_PUTS(p, (UINT32)strlen(p), UART_WITH_LOCK);
}

STATIC VOID UartOutput(const CHAR *str, UINT32 len, BOOL isLock)
{
#ifdef LOSCFG_SHELL_DMESG
    if (!OsCheckUartLock()) {
        OS_UART_PUTS(str, len, isLock);
    }
    if (isLock != UART_WITHOUT_LOCK) {
        (VOID)OsLogMemcpyRecord(str, len);
    }
#else
    OS_UART_PUTS(str, len, isLock);
#endif
}

STATIC VOID OutputControl(const CHAR *str, UINT32 len, OutputType type)
{
    switch (type) {
        case CONSOLE_OUTPUT:
#ifdef LOSCFG_KERNEL_CONSOLE
            if (OsConsoleIsEnabled() == TRUE) {
                (VOID)write(STDOUT_FILENO, str, (size_t)len);
                break;
            }
#endif
            /* fall-through */
        case UART_OUTPUT:
            UartOutput(str, len, UART_WITH_LOCK);
            break;
        case EXC_OUTPUT:
            UartOutput(str, len, UART_WITHOUT_LOCK);
            break;
        default:
            break;
    }
    return;
}

#ifdef LOS_PRINTF_COMMON_ENGINE
STATIC INT32 OsVsnprintfCommonImpl(CHAR *dst, UINT32 dstMax, const CHAR *fmt, va_list ap);
#endif

STATIC VOID OsVprintf(const CHAR *fmt, va_list ap, OutputType type)
{
    INT32 len = 0;
    CHAR aBuf[SIZEBUF] = {0};
    CHAR *bBuf = NULL;
    UINT32 bufLen = SIZEBUF;

    bBuf = aBuf;
#ifdef LOS_PRINTF_COMMON_ENGINE
    len = OsVsnprintfCommonImpl(bBuf, bufLen, fmt, ap);
#else
    len = vsnprintf_s(bBuf, bufLen, bufLen - 1, fmt, ap);
#endif
#ifdef LOSCFG_KERNEL_PRINTF_SIZE_EXTEND
    if ((len == -1) && (*bBuf == '\0')) {
        /* parameter is illegal or some features in fmt dont support */
        ErrorMsg();
        return;
    }

    const CHAR *errMsgMalloc = "OsVprintf, malloc failed!\n";
    while (len == -1) {
        /* bBuf is not enough */
        if (bufLen != SIZEBUF) {
            (VOID)LOS_MemFree(m_aucSysMem0, bBuf);
        }

        bufLen = bufLen << 1;
        bBuf = (CHAR *)LOS_MemAlloc(m_aucSysMem0, bufLen);
        if (bBuf == NULL) {
            UartPuts(errMsgMalloc, (UINT32)strlen(errMsgMalloc), UART_WITH_LOCK);
            return;  /* must return here, otherwise NULL dereference below */
        }

        len = vsnprintf_s(bBuf, bufLen, bufLen - 1, fmt, ap);

        if (*bBuf == '\0') {
            /* parameter is illegal or some features in fmt dont support */
            (VOID)LOS_MemFree(m_aucSysMem0, bBuf);
            ErrorMsg();
            return;
        }
    }
#else
    if (len == -1) {
        /* parameter is illegal or some features in fmt dont support */
        ErrorMsg();
        return;
    }
#endif

    *(bBuf + len) = '\0';
    OutputControl(bBuf, len, type);
#ifdef LOSCFG_KERNEL_PRINTF_SIZE_EXTEND
    if (bufLen != SIZEBUF) {
        (VOID)LOS_MemFree(m_aucSysMem0, bBuf);
    }
#endif
}

VOID UartVprintf(const CHAR *fmt, va_list ap)
{
    OsVprintf(fmt, ap, UART_OUTPUT);
}

VOID ConsoleVprintf(const CHAR *fmt, va_list ap)
{
    OsVprintf(fmt, ap, CONSOLE_OUTPUT);
}

#if (LOSCFG_KERNEL_PRINTF == 1)
VOID LOS_Printf(LogModuleType type, INT32 level, const CHAR *fmt, ...)
{
    (VOID)type;
    if (OsLogLevelCheck(level) != LOS_OK) {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    OsVprintf(fmt, ap, CONSOLE_OUTPUT);
    va_end(ap);
}
#endif

#ifdef LOSCFG_LIB_LIBC
#if !defined(LOSCFG_LIBC_NEWLIB)
__attribute__((noinline)) VOID dprintf(const CHAR *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    OsVprintf(fmt, ap, CONSOLE_OUTPUT);
    va_end(ap);
}
#endif /* !LOSCFG_LIBC_NEWLIB */
#endif /* LOSCFG_LIB_LIBC */

VOID LkDprintf(const CHAR *fmt, va_list ap)
{
    OsVprintf(fmt, ap, CONSOLE_OUTPUT);
}

#ifdef LOSCFG_SHELL_DMESG
VOID DmesgPrintf(const CHAR *fmt, va_list ap)
{
    OsVprintf(fmt, ap, CONSOLE_OUTPUT);
}
#endif

VOID PrintExcInfo(const CHAR *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    /* uart output without print-spinlock */
    OsVprintf(fmt, ap, EXC_OUTPUT);
#ifdef LOSCFG_SHELL_EXCINFO_DUMP
    WriteExcBufVa(fmt, ap);
#endif
    va_end(ap);
}

#ifdef LOS_PRINTF_COMMON_ENGINE
/*
 * Lightweight formatting engine for the COMMON build of this TU (see the
 * header comment). The libc formatter cannot be routed into COMMON (its
 * FILE/lock/TLS/locale closure lives outside), so this copy implements the
 * subset the tree actually uses:
 *   specs   : %s %c %d %i %u %x %X %o %p %%
 *   flags   : '-' left align, '0' zero pad, '+' force sign, ' ' space,
 *             '#' alternate form (0x / 0X / 0)
 *   width   : decimal digits; precision: "." decimal digits (string
 *             truncation, minimum digit count)
 *   length  : hh h l ll z (l is 32-bit on this target, ll is 64-bit)
 * Unknown specs are emitted verbatim. Returns the stored length (excluding
 * the terminator) or -1 when the buffer is too small - the vsnprintf_s
 * contract OsVprintf checks.
 */
#define OS_FMT_PREC_UNSET   0xFFFFFFFFU
#define OS_FMT_LEN_NONE     0U
#define OS_FMT_LEN_HH       1U
#define OS_FMT_LEN_H        2U
#define OS_FMT_LEN_L        3U
#define OS_FMT_LEN_LL       4U
#define OS_FMT_LEN_Z        5U

typedef struct {
    BOOL   left;
    BOOL   zero;
    BOOL   plus;
    BOOL   space;
    BOOL   alt;
    UINT32 width;
    UINT32 prec;      /* OS_FMT_PREC_UNSET when absent */
    UINT32 length;
} OsFmtSpec;

STATIC INT32 OsFmtChar(CHAR *dst, UINT32 dstMax, UINT32 *pos, CHAR c)
{
    if (*pos >= (dstMax - 1U)) {
        dst[*pos] = '\0';
        return -1;
    }
    dst[(*pos)++] = c;
    return 0;
}

/* %s / %c: precision truncates, width pads (left flag 's' side). */
STATIC INT32 OsFmtStr(CHAR *dst, UINT32 dstMax, UINT32 *pos, const CHAR *s, const OsFmtSpec *sp)
{
    UINT32 len = 0;
    UINT32 pad;
    UINT32 i;

    while ((s[len] != '\0') && ((sp->prec == OS_FMT_PREC_UNSET) || (len < sp->prec))) {
        len++;
    }
    pad = (sp->width > len) ? (sp->width - len) : 0U;
    if (!sp->left) {
        for (i = 0; i < pad; i++) {
            if (OsFmtChar(dst, dstMax, pos, ' ') != 0) {
                return -1;
            }
        }
    }
    for (i = 0; i < len; i++) {
        if (OsFmtChar(dst, dstMax, pos, s[i]) != 0) {
            return -1;
        }
    }
    if (sp->left) {
        for (i = 0; i < pad; i++) {
            if (OsFmtChar(dst, dstMax, pos, ' ') != 0) {
                return -1;
            }
        }
    }
    return 0;
}

/* Integer field: sign goes before the zero padding (%-08d -> "-0000042"),
 * '-' overrides '0', an explicit precision disables '0'. */
STATIC INT32 OsFmtNum(CHAR *dst, UINT32 dstMax, UINT32 *pos, UINT64 value, BOOL neg,
                      const OsFmtSpec *sp, UINT32 base, BOOL upper, const CHAR *prefix)
{
    CHAR digits[24];
    UINT32 ndig = 0;
    UINT32 precZero = 0;
    UINT32 signLen;
    UINT32 prefLen = 0;
    UINT32 total;
    UINT32 pad;
    UINT32 i;
    BOOL zeroPad;

    if ((value == 0U) && (sp->prec == 0U)) {
        ndig = 0;                                  /* "%.0d" prints no digit */
    } else {
        do {
            UINT32 d = (UINT32)(value % (UINT64)base);
            digits[ndig++] = (CHAR)((d < 10U) ? ('0' + d) :
                                    (upper ? ('A' + d - 10U) : ('a' + d - 10U)));
            value /= (UINT64)base;
        } while (value != 0U);
        if ((sp->prec != OS_FMT_PREC_UNSET) && (sp->prec > ndig)) {
            precZero = sp->prec - ndig;
        }
    }
    while (prefix[prefLen] != '\0') {
        prefLen++;
    }
    signLen = neg ? 1U : (sp->plus ? 1U : (sp->space ? 1U : 0U));
    total = signLen + prefLen + precZero + ndig;
    pad = (sp->width > total) ? (sp->width - total) : 0U;
    zeroPad = (sp->zero && !sp->left && (sp->prec == OS_FMT_PREC_UNSET)) ? TRUE : FALSE;

    if (!sp->left && !zeroPad) {
        for (i = 0; i < pad; i++) {
            if (OsFmtChar(dst, dstMax, pos, ' ') != 0) {
                return -1;
            }
        }
    }
    if (neg) {
        if (OsFmtChar(dst, dstMax, pos, '-') != 0) {
            return -1;
        }
    } else if (sp->plus) {
        if (OsFmtChar(dst, dstMax, pos, '+') != 0) {
            return -1;
        }
    } else if (sp->space) {
        if (OsFmtChar(dst, dstMax, pos, ' ') != 0) {
            return -1;
        }
    }
    for (i = 0; i < prefLen; i++) {
        if (OsFmtChar(dst, dstMax, pos, prefix[i]) != 0) {
            return -1;
        }
    }
    if (!sp->left && zeroPad) {
        for (i = 0; i < pad; i++) {
            if (OsFmtChar(dst, dstMax, pos, '0') != 0) {
                return -1;
            }
        }
    }
    for (i = 0; i < precZero; i++) {
        if (OsFmtChar(dst, dstMax, pos, '0') != 0) {
            return -1;
        }
    }
    while (ndig > 0) {
        ndig--;
        if (OsFmtChar(dst, dstMax, pos, digits[ndig]) != 0) {
            return -1;
        }
    }
    if (sp->left) {
        for (i = 0; i < pad; i++) {
            if (OsFmtChar(dst, dstMax, pos, ' ') != 0) {
                return -1;
            }
        }
    }
    return 0;
}

/* va_list is a by-value object on this ABI: pass its address so the advance
 * is visible to the next conversion. */
STATIC INT64 OsFmtGetSigned(va_list *ap, UINT32 lenMod)
{
    switch (lenMod) {
        case OS_FMT_LEN_HH: return (INT64)(INT8)va_arg(*ap, INT32);
        case OS_FMT_LEN_H:  return (INT64)(INT16)va_arg(*ap, INT32);
        case OS_FMT_LEN_LL: return va_arg(*ap, INT64);
        default:            return (INT64)va_arg(*ap, INT32);
    }
}

STATIC UINT64 OsFmtGetUnsigned(va_list *ap, UINT32 lenMod)
{
    switch (lenMod) {
        case OS_FMT_LEN_HH: return (UINT64)(UINT8)va_arg(*ap, UINT32);
        case OS_FMT_LEN_H:  return (UINT64)(UINT16)va_arg(*ap, UINT32);
        case OS_FMT_LEN_LL: return va_arg(*ap, UINT64);
        default:            return (UINT64)va_arg(*ap, UINT32);
    }
}

STATIC INT32 OsVsnprintfCommonImpl(CHAR *dst, UINT32 dstMax, const CHAR *fmt, va_list ap)
{
    UINT32 pos = 0;
    const CHAR *p = fmt;

    if ((dst == NULL) || (dstMax == 0)) {
        return -1;
    }
    while (*p != '\0') {
        OsFmtSpec sp;

        if (pos >= (dstMax - 1U)) {
            dst[pos] = '\0';
            return -1;
        }
        if (*p != '%') {
            dst[pos++] = *p++;
            continue;
        }
        p++;
        if (*p == '%') {
            dst[pos++] = *p++;
            continue;
        }

        sp.left = FALSE;
        sp.zero = FALSE;
        sp.plus = FALSE;
        sp.space = FALSE;
        sp.alt = FALSE;
        sp.width = 0U;
        sp.prec = OS_FMT_PREC_UNSET;
        sp.length = OS_FMT_LEN_NONE;

        for (;;) {
            if (*p == '-') {
                sp.left = TRUE;
            } else if (*p == '0') {
                sp.zero = TRUE;
            } else if (*p == '+') {
                sp.plus = TRUE;
            } else if (*p == ' ') {
                sp.space = TRUE;
            } else if (*p == '#') {
                sp.alt = TRUE;
            } else {
                break;
            }
            p++;
        }
        while ((*p >= '0') && (*p <= '9')) {
            sp.width = (sp.width * 10U) + (UINT32)(*p - '0');
            p++;
        }
        if (*p == '.') {
            sp.prec = 0U;
            p++;
            while ((*p >= '0') && (*p <= '9')) {
                sp.prec = (sp.prec * 10U) + (UINT32)(*p - '0');
                p++;
            }
        }
        while ((*p == 'h') || (*p == 'l') || (*p == 'z')) {
            if (*p == 'h') {
                p++;
                if (*p == 'h') {
                    sp.length = OS_FMT_LEN_HH;
                    p++;
                } else {
                    sp.length = OS_FMT_LEN_H;
                }
            } else if (*p == 'l') {
                p++;
                if (*p == 'l') {
                    sp.length = OS_FMT_LEN_LL;
                    p++;
                } else {
                    sp.length = OS_FMT_LEN_L;
                }
            } else {
                sp.length = OS_FMT_LEN_Z;
                p++;
            }
        }

        switch (*p) {
            case 'c': {
                CHAR tmp[2];
                tmp[0] = (CHAR)va_arg(ap, INT32);
                tmp[1] = '\0';
                p++;
                if (OsFmtStr(dst, dstMax, &pos, tmp, &sp) != 0) {
                    return -1;
                }
                continue;
            }
            case 's': {
                const CHAR *s = va_arg(ap, const CHAR *);
                if (s == NULL) {
                    s = "(null)";
                }
                p++;
                if (OsFmtStr(dst, dstMax, &pos, s, &sp) != 0) {
                    return -1;
                }
                continue;
            }
            case 'd':
            case 'i': {
                INT64 v = OsFmtGetSigned(&ap, sp.length);
                BOOL neg = (v < 0) ? TRUE : FALSE;
                UINT64 mag = neg ? ((UINT64)0U - (UINT64)v) : (UINT64)v;
                p++;
                if (OsFmtNum(dst, dstMax, &pos, mag, neg, &sp, 10U, FALSE, "") != 0) {
                    return -1;
                }
                continue;
            }
            case 'u': {
                UINT64 v = OsFmtGetUnsigned(&ap, sp.length);
                p++;
                sp.plus = FALSE;
                sp.space = FALSE;
                if (OsFmtNum(dst, dstMax, &pos, v, FALSE, &sp, 10U, FALSE, "") != 0) {
                    return -1;
                }
                continue;
            }
            case 'x':
            case 'X': {
                UINT64 v = OsFmtGetUnsigned(&ap, sp.length);
                BOOL upper = (*p == 'X') ? TRUE : FALSE;
                const CHAR *prefix = sp.alt ? (upper ? "0X" : "0x") : "";
                p++;
                sp.plus = FALSE;
                sp.space = FALSE;
                if (OsFmtNum(dst, dstMax, &pos, v, FALSE, &sp, 16U, upper, prefix) != 0) {
                    return -1;
                }
                continue;
            }
            case 'o': {
                UINT64 v = OsFmtGetUnsigned(&ap, sp.length);
                const CHAR *prefix = sp.alt ? "0" : "";
                p++;
                sp.plus = FALSE;
                sp.space = FALSE;
                if (OsFmtNum(dst, dstMax, &pos, v, FALSE, &sp, 8U, FALSE, prefix) != 0) {
                    return -1;
                }
                continue;
            }
            case 'p': {
                UINTPTR v = (UINTPTR)va_arg(ap, VOID *);
                p++;
                sp.plus = FALSE;
                sp.space = FALSE;
                if (OsFmtNum(dst, dstMax, &pos, (UINT64)v, FALSE, &sp, 16U, FALSE, "0x") != 0) {
                    return -1;
                }
                continue;
            }
            default: {
                /* unknown spec: emit it verbatim, consume no argument */
                if ((pos + 2U) >= dstMax) {
                    dst[pos] = '\0';
                    return -1;
                }
                dst[pos++] = '%';
                if (*p != '\0') {
                    dst[pos++] = *p++;
                }
                continue;
            }
        }
    }
    dst[pos] = '\0';
    return (INT32)pos;
}
#endif /* LOS_PRINTF_COMMON_ENGINE */
