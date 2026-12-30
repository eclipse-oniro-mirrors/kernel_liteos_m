/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2022 Huawei Device Co., Ltd. All rights reserved.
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
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"
#include <time.h>

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixStringFuncTestSuite
 */
LITE_TEST_SUIT(Posix, Posixstring, PosixStringFuncTestSuite);

/* @brief Tests testOsStrncpy001. */
LITE_TEST_CASE(PosixStringFuncTestSuite, testOsStrncpy001, Function | MediumTest | Level1)
{
    unsigned char dst[32];
    unsigned char *ret;
    size_t i;

    (void)memset_s(dst, sizeof(dst), 0x7A, sizeof(dst));
    ret = (unsigned char *)strncpy((char *)dst, "abcdef", 3);
    ICUNIT_ASSERT_EQUAL(ret, dst, (UINTPTR)ret);
    ICUNIT_ASSERT_EQUAL(dst[0], 'a', dst[0]);
    ICUNIT_ASSERT_EQUAL(dst[1], 'b', dst[1]);
    ICUNIT_ASSERT_EQUAL(dst[2], 'c', dst[2]);
    ICUNIT_ASSERT_EQUAL(dst[3], 0x7A, dst[3]);

    (void)memset_s(dst, sizeof(dst), 0x7A, sizeof(dst));
    ret = (unsigned char *)strncpy((char *)dst, "abc", 8);
    ICUNIT_ASSERT_EQUAL(ret, dst, (UINTPTR)ret);
    ICUNIT_ASSERT_EQUAL(dst[0], 'a', dst[0]);
    ICUNIT_ASSERT_EQUAL(dst[2], 'c', dst[2]);
    for (i = 3; i < 8; i++) {
        ICUNIT_ASSERT_EQUAL(dst[i], 0, dst[i]);
    }
    ICUNIT_ASSERT_EQUAL(dst[8], 0x7A, dst[8]);
    return 0;
}

/* @brief Tests testOsStrncat001. */
LITE_TEST_CASE(PosixStringFuncTestSuite, testOsStrncat001, Function | MediumTest | Level1)
{
    unsigned char b[32];
    unsigned char *ret;

    (void)memset_s(b, sizeof(b), 0x7A, sizeof(b));
    (void)strcpy((char *)b, "abc");
    ret = (unsigned char *)strncat((char *)b, "123456", 3);
    ICUNIT_ASSERT_EQUAL(ret, b, (UINTPTR)ret);
    ICUNIT_ASSERT_EQUAL(b[3], '1', b[3]);
    ICUNIT_ASSERT_EQUAL(b[4], '2', b[4]);
    ICUNIT_ASSERT_EQUAL(b[5], '3', b[5]);
    ICUNIT_ASSERT_EQUAL(b[6], 0, b[6]);
    ICUNIT_ASSERT_EQUAL(b[7], 0x7A, b[7]);
    ICUNIT_ASSERT_STRING_EQUAL((char *)b, "abc123", 0);

    (void)memset_s(b, sizeof(b), 0x7A, sizeof(b));
    (void)strcpy((char *)b, "abc");
    ret = (unsigned char *)strncat((char *)b, "12", 8);
    ICUNIT_ASSERT_EQUAL(ret, b, (UINTPTR)ret);
    ICUNIT_ASSERT_EQUAL(b[3], '1', b[3]);
    ICUNIT_ASSERT_EQUAL(b[4], '2', b[4]);
    ICUNIT_ASSERT_EQUAL(b[5], 0, b[5]);
    ICUNIT_ASSERT_EQUAL(b[6], 0x7A, b[6]);
    ICUNIT_ASSERT_STRING_EQUAL((char *)b, "abc12", 0);
    return 0;
}

/* @brief Tests testOsStrcpyOverlap001. */
LITE_TEST_CASE(PosixStringFuncTestSuite, testOsStrcpyOverlap001, Function | MediumTest | Level1)
{
    unsigned char b[32];
    unsigned char *ret;
    size_t k;

    for (k = 0; k < 4; k++) {
        (void)memset_s(b, sizeof(b), 0x7A, sizeof(b));
        b[16] = 'a';
        b[17] = 'b';
        b[18] = 'c';
        b[19] = 0;

        ret = (unsigned char *)strcpy((char *)&b[k], (const char *)&b[16]);
        ICUNIT_ASSERT_EQUAL(ret, &b[k], (UINTPTR)ret);
        ICUNIT_ASSERT_EQUAL(b[k], 'a', b[k]);
        ICUNIT_ASSERT_EQUAL(b[k + 1], 'b', b[k + 1]);
        ICUNIT_ASSERT_EQUAL(b[k + 2], 'c', b[k + 2]);
        ICUNIT_ASSERT_EQUAL(b[k + 3], 0, b[k + 3]);
        ICUNIT_ASSERT_EQUAL(b[k + 4], 0x7A, b[k + 4]);
    }

    for (k = 1; k <= 3; k++) {
        size_t len = 3 - k;
        size_t j;
        (void)memset_s(b, sizeof(b), 0x7A, sizeof(b));
        b[16] = 'a';
        b[17] = 'b';
        b[18] = 'c';
        b[19] = 0;

        ret = (unsigned char *)strcpy((char *)&b[k], (const char *)&b[16 + k]);
        ICUNIT_ASSERT_EQUAL(ret, &b[k], (UINTPTR)ret);
        for (j = 0; j < len; j++) {
            ICUNIT_ASSERT_EQUAL(b[k + j], (unsigned char)('a' + k + j), b[k + j]);
        }
        ICUNIT_ASSERT_EQUAL(b[k + len], 0, b[k + len]);
        ICUNIT_ASSERT_EQUAL(b[k + len + 1], 0x7A, b[k + len + 1]);
    }
    return 0;
}

/* @brief Tests testOsStrchrTable001. */
LITE_TEST_CASE(PosixStringFuncTestSuite, testOsStrchrTable001, Function | MediumTest | Level1)
{
    unsigned char s[256];
    unsigned char *p;
    int c;
    size_t i;

    for (i = 0; i < 255; i++) {
        s[i] = (unsigned char)(i + 1);
    }
    s[255] = 0;

    for (c = 1; c <= 255; c++) {
        p = (unsigned char *)strchr((const char *)s, c);
        ICUNIT_ASSERT_EQUAL((p != NULL), 1, (UINTPTR)p);
        ICUNIT_ASSERT_EQUAL((int)(p - s), c - 1, (int)(p - s));
    }

    p = (unsigned char *)strchr((const char *)s, 0);
    ICUNIT_ASSERT_EQUAL((p != NULL), 1, (UINTPTR)p);
    ICUNIT_ASSERT_EQUAL((int)(p - s), 255, (int)(p - s));

    p = (unsigned char *)strchr("a", 'a' + 256);
    ICUNIT_ASSERT_EQUAL((p != NULL), 1, (UINTPTR)p);
    ICUNIT_ASSERT_EQUAL((int)(p - (unsigned char *)"a"), 0, (int)(p - (unsigned char *)"a"));

    p = (unsigned char *)strchr("abb", 'b');
    ICUNIT_ASSERT_EQUAL((int)(p - (unsigned char *)"abb"), 1, (int)(p - (unsigned char *)"abb"));
    p = (unsigned char *)strchr("aabb", 'b');
    ICUNIT_ASSERT_EQUAL((int)(p - (unsigned char *)"aabb"), 2, (int)(p - (unsigned char *)"aabb"));
    p = (unsigned char *)strchr("abc abc", 'c');
    ICUNIT_ASSERT_EQUAL((int)(p - (unsigned char *)"abc abc"), 2, (int)(p - (unsigned char *)"abc abc"));
    return 0;
}

/* @brief Tests testOsStrcspnEdge001. */
LITE_TEST_CASE(PosixStringFuncTestSuite, testOsStrcspnEdge001, Function | MediumTest | Level1)
{
    unsigned char s[256];
    size_t ret;
    size_t i;

    ret = strcspn("", "");
    ICUNIT_ASSERT_EQUAL(ret, 0U, ret);
    ret = strcspn("a", "");
    ICUNIT_ASSERT_EQUAL(ret, 1U, ret);
    ret = strcspn("", "a");
    ICUNIT_ASSERT_EQUAL(ret, 0U, ret);

    ret = strcspn("abc", "cab");
    ICUNIT_ASSERT_EQUAL(ret, 0U, ret);

    ret = strcspn("\xff\x80 abc", " ");
    ICUNIT_ASSERT_EQUAL(ret, 2U, ret);

    for (i = 0; i < 255; i++) {
        s[i] = (unsigned char)(i + 1);
    }
    s[255] = 0;
    ret = strcspn((const char *)s, "\xff");
    ICUNIT_ASSERT_EQUAL(ret, 254U, ret);
    return 0;
}

/* @brief Tests testOsStrstrOffset001. */
LITE_TEST_CASE(PosixStringFuncTestSuite, testOsStrstrOffset001, Function | MediumTest | Level1)
{
    static const char *hayTab[] = {"ababa", "ababab", "abababa", "abababab", "ababababa"};
    static const char *neeTab[] = {"baba", "babab", "bababa", "bababab", "babababa"};
    static const int offTab[] = {1, 1, 1, 1, 1};
    const char *hay;
    char *ret;
    size_t i;

    for (i = 0; i < 5; i++) {
        hay = hayTab[i];
        ret = strstr(hay, neeTab[i]);
        ICUNIT_ASSERT_EQUAL((ret != NULL), 1, (UINTPTR)ret);
        ICUNIT_ASSERT_EQUAL((int)(ret - hay), offTab[i], (int)(ret - hay));
    }

    hay = "_ _\xff_ _";
    ret = strstr(hay, "_\xff_");
    ICUNIT_ASSERT_EQUAL((ret != NULL), 1, (UINTPTR)ret);
    ICUNIT_ASSERT_EQUAL((int)(ret - hay), 2, (int)(ret - hay));

    hay = "_ _ _\x7f_ _ _";
    ret = strstr(hay, "_\xff_");
    ICUNIT_ASSERT_EQUAL((ret == NULL), 1, (UINTPTR)ret);
    return 0;
}

void PosixStringFuncTest03Ext(void)
{
    RUN_ONE_TESTCASE_M(testOsStrncpy001, TEST_FN_LIB_STRING);
    //RUN_ONE_TESTCASE_M(testOsStrncat001, TEST_FN_LIB_STRING);
    //RUN_ONE_TESTCASE_M(testOsStrcpyOverlap001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testOsStrchrTable001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testOsStrcspnEdge001, TEST_FN_LIB_STRING);
    RUN_ONE_TESTCASE_M(testOsStrstrOffset001, TEST_FN_LIB_STRING);
    return;
}
