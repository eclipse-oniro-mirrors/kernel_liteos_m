/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
 * SPDX-License-Identifier: BSD-3-Clause
 * (full license text: see it_dtfuzz.c in this directory)
 */

/* posix/attr_dtfuzz.c -- POSIX 线程属性 1 目标（移植 pthread_attr_family）。
 * detachstate/prio/policy/stacksize 字节驱动；setter/getter 全族覆盖。 */

/* _GNU_SOURCE 须先于一切系统头（CPU_* 宏/pthread_np 族门控，同旧套件惯例） */
/* POSIX 目标依赖 musl+POSIX 适配面（LOSCFG_POSIX_API，WS63/hi3322=y）；
 * newlib kernel-only 板（qemu：libc.a 无 pthread 符号）不编译本组目标，
 * 同标准套件 TEST_ICUNIT_POSIX 的排除口径（见 testsuites/BUILD.gn 注释）。 */
#ifdef LOSCFG_POSIX_API
#define _GNU_SOURCE 1
#include "dtfuzz.h"
#include "osTest.h"
#include <pthread.h>
#include <sched.h>
#include <string.h>

static UINT8 g_attrStack[2048]; /* setstack 用静态缓冲（attr 每 exec 销毁） */

static int PosixAttrOneInput(const uint8_t *data, size_t size)
{
    if (size < 16) { return 0; }
    pthread_attr_t attr;
    if (pthread_attr_init(&attr) != 0) { return 0; }
    struct sched_param sp = {0};
    struct sched_param sp2 = {0};
    int v = 0;
    (VOID)pthread_attr_setdetachstate(&attr, (INT32)(DtfuzzRdU32(data, size, 0) % 3));
    sp.sched_priority = (INT32)(DtfuzzRdU32(data, size, 4) % 40);
    (VOID)pthread_attr_setschedparam(&attr, &sp);
    (VOID)pthread_attr_setschedpolicy(&attr, (INT32)(DtfuzzRdU32(data, size, 8) % 3));
    (VOID)pthread_attr_getschedparam(&attr, &sp2);
    (VOID)pthread_attr_getdetachstate(&attr, &v);
    (VOID)pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
    (VOID)pthread_attr_getinheritsched(&attr, &v);
    (VOID)pthread_attr_setscope(&attr, PTHREAD_SCOPE_SYSTEM);
    (VOID)pthread_attr_getscope(&attr, &v);
    size_t ss = 1024 + (size_t)(DtfuzzRdU32(data, size, 12) % 8192);
    (VOID)pthread_attr_setstacksize(&attr, ss);
    (VOID)pthread_attr_getstacksize(&attr, &ss);
    (VOID)pthread_attr_setstack(&attr, g_attrStack, sizeof(g_attrStack));
    VOID *addr = NULL;
    size_t stsz = 0;
    (VOID)pthread_attr_getstack(&attr, &addr, &stsz);
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(0, &set);
    (VOID)pthread_attr_setaffinity_np(&attr, sizeof(set), &set);
    (VOID)pthread_attr_getaffinity_np(&attr, sizeof(set), &set);
    (VOID)pthread_attr_destroy(&attr);
    return 0;
}
static const UINT8 kPosixAttrSeed[] = { 0x00, 0, 0, 0, 0x18, 0, 0, 0, 0x00, 0, 0, 0, 0x00, 0x04, 0, 0 };
static const DtfuzzTarget kPosixAttr = {
    "posix_attr", PosixAttrOneInput, kPosixAttrSeed, sizeof(kPosixAttrSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzPosixAttr, "ItDtfuzzPosixAttr", kPosixAttr, TEST_LIB, TEST_FN_COMPAT_POSIX)

VOID ItSuiteDtfuzzPosixAttr(VOID)
{
    ItDtfuzzPosixAttr();
}
#endif /* LOSCFG_POSIX_API */
