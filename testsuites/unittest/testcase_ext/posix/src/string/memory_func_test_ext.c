/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 */

#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <errno.h>
#include <stdint.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

extern void *zalloc(size_t size);
extern void set_errno(int errCode);
extern int get_errno(void);
extern const char *libc_get_version_string(void);
extern int libc_get_version(void);

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixMemFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixMemory, PosixMemFuncTestSuite);

/* *
 * @tc.number    : SUB_KERNEL_POSIX_CALLOC_OPERATION_001
 * @tc.name      : Memony operation for calloc test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemCalloc001, Function | MediumTest | Level1)
{
    const size_t n = 10;
    const size_t size = 40;
    char *mem = NULL;
    char *mem1 = NULL;
    mem = (char *)calloc(n, size);
    ICUNIT_GOTO_EQUAL((mem != NULL), 1, (UINTPTR)mem, EXIT);
    for (size_t i = 0; i < n * size; i++) {
        ICUNIT_GOTO_EQUAL(mem[i], 0, mem[i], EXIT);
    }
    free(mem);
    mem = NULL;

    mem1 = (char *)calloc(1, 100);
    ICUNIT_GOTO_EQUAL((mem1 != NULL), 1, (UINTPTR)mem1, EXIT);
    for (size_t i = 0; i < 100; i++) {
        ICUNIT_GOTO_EQUAL(mem1[i], 0, mem1[i], EXIT);
    }
    free(mem1);
    mem1 = NULL;
EXIT:
    if (mem != NULL) { free(mem); mem = NULL; }
    if (mem1 != NULL) { free(mem1); mem1 = NULL; }
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_CALLOC_OPERATION_002
 * @tc.name      : Memony operation for calloc test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemCalloc002, Function | MediumTest | Level1)
{
    const size_t len = 64;
    unsigned char *mem1 = NULL;
    unsigned char *mem2 = NULL;
    mem1 = (unsigned char *)calloc(16, 4);
    ICUNIT_GOTO_EQUAL((mem1 != NULL), 1, (UINTPTR)mem1, EXIT);
    mem2 = (unsigned char *)calloc(16, 4);
    ICUNIT_GOTO_EQUAL((mem2 != NULL), 1, (UINTPTR)mem2, EXIT);

    (void)memset(mem1, 0xAA, len);
    (void)memset(mem2, 0x55, len);
    for (size_t i = 0; i < len; i++) {
        ICUNIT_GOTO_EQUAL(mem1[i], 0xAA, mem1[i], EXIT);
        ICUNIT_GOTO_EQUAL(mem2[i], 0x55, mem2[i], EXIT);
    }

    free(mem1);
    mem1 = NULL;
    free(mem2);
    mem2 = NULL;
EXIT:
    if (mem1 != NULL) { free(mem1); mem1 = NULL; }
    if (mem2 != NULL) { free(mem2); mem2 = NULL; }
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_CALLOC_OPERATION_003
 * @tc.name      : Memony operation for calloc test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemCalloc003, Function | MediumTest | Level1)
{
    void *mem = calloc((size_t)-1, 1);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = calloc(SIZE_MAX / 2, 3);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = calloc(1, (size_t)-1);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = calloc(0, 8);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = calloc(8, 0);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_FREE_OPERATION_001
 * @tc.name      : Memony operation for free test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemFree001, Function | MediumTest | Level1)
{
    int *mem = NULL;
    unsigned char *mem1 = NULL;
    unsigned char *mem2 = NULL;

    free(NULL);

    mem = (int *)malloc(sizeof(int));
    ICUNIT_GOTO_EQUAL((mem != NULL), 1, (UINTPTR)mem, EXIT);
    *mem = 5;
    ICUNIT_GOTO_EQUAL(*mem, 5, *mem, EXIT);
    free(mem);
    mem = NULL;

    mem1 = (unsigned char *)malloc(32);
    ICUNIT_GOTO_EQUAL((mem1 != NULL), 1, (UINTPTR)mem1, EXIT);
    (void)memset(mem1, 0x5A, 32);
    ICUNIT_GOTO_EQUAL(mem1[0], 0x5A, mem1[0], EXIT);
    free(mem1);
    mem1 = NULL;

    mem2 = (unsigned char *)malloc(32);
    ICUNIT_GOTO_EQUAL((mem2 != NULL), 1, (UINTPTR)mem2, EXIT);
    (void)memset(mem2, 0xA5, 32);
    ICUNIT_GOTO_EQUAL(mem2[31], 0xA5, mem2[31], EXIT);
    free(mem2);
    mem2 = NULL;
EXIT:
    if (mem != NULL) { free(mem); mem = NULL; }
    if (mem1 != NULL) { free(mem1); mem1 = NULL; }
    if (mem2 != NULL) { free(mem2); mem2 = NULL; }
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_MEMALIGN_OPERATION_001
 * @tc.name      : Memony operation for memalign test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemMemalign001, Function | MediumTest | Level1)
{
    const size_t aligns[] = {8, 16, 32, 64, 512};
    const size_t len = 128;
    const size_t count = sizeof(aligns) / sizeof(aligns[0]);
    char *mem = NULL;
    for (size_t k = 0; k < count; k++) {
        size_t align = aligns[k];
        mem = (char *)memalign(align, len);
        ICUNIT_GOTO_EQUAL((mem != NULL), 1, (UINTPTR)mem, EXIT);
        ICUNIT_GOTO_EQUAL(((UINTPTR)mem % align), 0, (UINTPTR)mem, EXIT);

        int failure = 0;
        (void)memset(mem, 0x3C, len);
        for (size_t i = 0; i < len; i++) {
            if (mem[i] != 0x3C) {
                failure = 1;
            }
        }
        ICUNIT_GOTO_EQUAL(failure, 0, failure, EXIT);
        free(mem);
        mem = NULL;
    }
EXIT:
    if (mem != NULL) { free(mem); mem = NULL; }
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_MEMALIGN_OPERATION_002
 * @tc.name      : Memony operation for memalign test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemMemalign002, Function | MediumTest | Level1)
{
    void *mem = memalign(0, 128);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = memalign(3, 128);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = memalign(16, 0);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);

    mem = memalign(8, (size_t)-1);
    ICUNIT_ASSERT_EQUAL(mem, NULL, (UINTPTR)mem);
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_ZALLOC_OPERATION_001
 * @tc.name      : Memony operation for zalloc test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemZalloc001, Function | MediumTest | Level1)
{
    const size_t len = 64;
    char *mem = NULL;
    void *mem1 = NULL;
    mem = (char *)zalloc(len);
    ICUNIT_GOTO_EQUAL((mem != NULL), 1, (UINTPTR)mem, EXIT);
    for (size_t i = 0; i < len; i++) {
        ICUNIT_GOTO_EQUAL(mem[i], 0, mem[i], EXIT);
    }

    int failure = 0;
    (void)memset(mem, 0x77, len);
    for (size_t i = 0; i < len; i++) {
        if (mem[i] != 0x77) {
            failure = 1;
        }
    }
    ICUNIT_GOTO_EQUAL(failure, 0, failure, EXIT);
    free(mem);
    mem = NULL;

    mem1 = zalloc(0);
    ICUNIT_GOTO_EQUAL(mem1, NULL, (UINTPTR)mem1, EXIT);
EXIT:
    if (mem != NULL) { free(mem); mem = NULL; }
    return 0;
};

/* *
 * @tc.number    : SUB_KERNEL_POSIX_ERRNO_OPERATION_001
 * @tc.name      : Errno operation for set_errno and get_errno test
 * @tc.desc      : [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsSetErrno001, Function | MediumTest | Level1)
{
    int oldErrno = get_errno();
    LOG("initial errno = %d\n", oldErrno);

    set_errno(EINVAL);
    ICUNIT_ASSERT_EQUAL(get_errno(), EINVAL, get_errno());
    set_errno(ENOMEM);
    ICUNIT_ASSERT_EQUAL(get_errno(), ENOMEM, get_errno());

    set_errno(0);
    ICUNIT_ASSERT_EQUAL(get_errno(), ENOMEM, get_errno());

    errno = EINTR;
    ICUNIT_ASSERT_EQUAL(get_errno(), EINTR, get_errno());
    set_errno(ESRCH);
    ICUNIT_ASSERT_EQUAL(errno, ESRCH, errno);

    if (oldErrno != 0) {
        set_errno(oldErrno);
    }
    return 0;
};

/* @brief Tests testOsMemMemmove001. */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemMemmove001, Function | MediumTest | Level1)
{
    unsigned char buf[512];
    unsigned char backup[512];
    unsigned char *ret;
    size_t i;
    int failure;

    for (i = 0; i < sizeof(buf); i++) {
        buf[i] = (unsigned char)(i & 0xFF);
    }
    (void)memcpy_s(backup, sizeof(backup), buf, sizeof(buf));
    ret = (unsigned char *)memmove(&buf[16], &buf[16], 256);
    ICUNIT_ASSERT_EQUAL(ret, &buf[16], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < sizeof(buf); i++) {
        if (buf[i] != backup[i]) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);

    for (i = 0; i < 256; i++) {
        buf[i] = (unsigned char)(i & 0xFF);
    }
    (void)memset_s(&buf[256], 256, 0x5A, 256);
    (void)memcpy_s(backup, sizeof(backup), buf, sizeof(buf));
    ret = (unsigned char *)memmove(&buf[256], &buf[0], 256);
    ICUNIT_ASSERT_EQUAL(ret, &buf[256], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < 256; i++) {
        if ((buf[256 + i] != backup[i]) || (buf[i] != backup[i])) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);

    (void)memset_s(buf, sizeof(buf), 0xA5, sizeof(buf));
    for (i = 0; i < 256; i++) {
        buf[16 + i] = (unsigned char)(i & 0xFF);
    }
    (void)memcpy_s(backup, sizeof(backup), buf, sizeof(buf));
    ret = (unsigned char *)memmove(&buf[32], &buf[16], 256);
    ICUNIT_ASSERT_EQUAL(ret, &buf[32], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < 256; i++) {
        if (buf[32 + i] != (unsigned char)(i & 0xFF)) {
            failure = 1;
            break;
        }
    }
    for (i = 0; i < 16; i++) {
        if ((buf[i] != backup[i]) || (buf[288 + i] != backup[288 + i])) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);

    (void)memset_s(buf, sizeof(buf), 0xA5, sizeof(buf));
    for (i = 0; i < 256; i++) {
        buf[16 + i] = (unsigned char)(i & 0xFF);
    }
    (void)memcpy_s(backup, sizeof(backup), buf, sizeof(buf));
    ret = (unsigned char *)memmove(&buf[0], &buf[16], 256);
    ICUNIT_ASSERT_EQUAL(ret, &buf[0], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < 256; i++) {
        if (buf[i] != (unsigned char)(i & 0xFF)) {
            failure = 1;
            break;
        }
    }
    for (i = 272; i < sizeof(buf); i++) {
        if (buf[i] != backup[i]) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);
    return 0;
};

/* @brief Tests testOsMemMemmove002. */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsMemMemmove002, Function | MediumTest | Level1)
{
    unsigned char buf[512];
    unsigned char backup[512];
    unsigned char *ret;
    size_t i;
    int failure;

    for (i = 0; i < sizeof(buf); i++) {
        buf[i] = (unsigned char)((i * 7) & 0xFF);
    }
    (void)memcpy_s(backup, sizeof(backup), buf, sizeof(buf));

    ret = (unsigned char *)memmove(&buf[128], &buf[64], 0);
    ICUNIT_ASSERT_EQUAL(ret, &buf[128], (UINTPTR)ret);
    ret = (unsigned char *)memmove(&buf[128], &buf[128], 0);
    ICUNIT_ASSERT_EQUAL(ret, &buf[128], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < sizeof(buf); i++) {
        if (buf[i] != backup[i]) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);

    (void)memset_s(buf, sizeof(buf), 0x5A, sizeof(buf));
    for (i = 0; i < 256; i++) {
        buf[16 + i] = (unsigned char)(i & 0xFF);
    }
    ret = (unsigned char *)memmove(&buf[32], &buf[16], 256);
    ICUNIT_ASSERT_EQUAL(ret, &buf[32], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < 256; i++) {
        if (buf[32 + i] != (unsigned char)(i & 0xFF)) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);

    (void)memset_s(buf, sizeof(buf), 0x5A, sizeof(buf));
    for (i = 0; i < 256; i++) {
        buf[16 + i] = (unsigned char)(i & 0xFF);
    }
    ret = (unsigned char *)memmove(&buf[0], &buf[16], 256);
    ICUNIT_ASSERT_EQUAL(ret, &buf[0], (UINTPTR)ret);
    failure = 0;
    for (i = 0; i < 256; i++) {
        if (buf[i] != (unsigned char)(i & 0xFF)) {
            failure = 1;
            break;
        }
    }
    ICUNIT_ASSERT_EQUAL(failure, 0, failure);
    return 0;
};

/* @brief Tests testOsLibcVersion001. */
LITE_TEST_CASE(PosixMemFuncTestSuite, testOsLibcVersion001, Function | MediumTest | Level1)
{
    const char *verStr;
    const char *p;
    int num;
    unsigned int major = 0;
    unsigned int minor = 0;
    unsigned int patch = 0;

    verStr = libc_get_version_string();
    ICUNIT_ASSERT_EQUAL((verStr != NULL), 1, (UINTPTR)verStr);

    num = libc_get_version();

    p = verStr;
    while ((*p >= '0') && (*p <= '9')) {
        major = major * 10 + (unsigned int)(*p - '0');
        p++;
    }
    ICUNIT_ASSERT_EQUAL(*p, '.', (int)(unsigned char)*p);
    p++;
    while ((*p >= '0') && (*p <= '9')) {
        minor = minor * 10 + (unsigned int)(*p - '0');
        p++;
    }
    ICUNIT_ASSERT_EQUAL(*p, '.', (int)(unsigned char)*p);
    p++;
    while ((*p >= '0') && (*p <= '9')) {
        patch = patch * 10 + (unsigned int)(*p - '0');
        p++;
    }

    ICUNIT_ASSERT_EQUAL(((unsigned int)num >> 16) & 0xFF, major, num);
    ICUNIT_ASSERT_EQUAL(((unsigned int)num >> 8) & 0xFF, minor, num);
    ICUNIT_ASSERT_EQUAL((unsigned int)num & 0xFF, patch, num);
    return 0;
};

void PosixStringMemTest03Ext(void)
{
    RUN_ONE_TESTCASE_M(testOsMemCalloc001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemCalloc002, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemCalloc003, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemFree001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemMemalign001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemMemalign002, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemZalloc001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsSetErrno001, TEST_FN_COMPAT_POSIX);
    RUN_ONE_TESTCASE_M(testOsMemMemmove001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testOsMemMemmove002, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testOsLibcVersion001, TEST_FN_COMPAT_POSIX);
    return;
}
