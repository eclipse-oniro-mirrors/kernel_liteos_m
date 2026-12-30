/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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


#include <stdlib.h>
#include <wchar.h>
#include <errno.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixStdlibMultibyteTest
 */
LITE_TEST_SUIT(Posix, PosixStdlib, PosixStdlibMultibyteTest);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdlibMultibyteTestSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdlibMultibyteTestTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testStdlibMbtowc001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibMbtowc001, Function | MediumTest | Level1)
{
    wchar_t wc = 0;
    int ret;

    ret = mbtowc(&wc, "A", 1);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 'A', (int)wc);

    ret = mbtowc(&wc, "\0", 1);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mbtowc(&wc, NULL, 4);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mbtowc(NULL, "AB", 2);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    return 0;
}

/* @brief Tests testStdlibMbtowcUtf8001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibMbtowcUtf8001, Function | MediumTest | Level1)
{
    wchar_t wc = 0;
    int ret;

    ret = mbtowc(&wc, "\xC3\xA9", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0xE9, (int)wc);

    ret = mbtowc(&wc, "\xE2\x82\xAC", 3);
    ICUNIT_ASSERT_EQUAL(ret, 3, ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0x20AC, (int)wc);

    ret = mbtowc(&wc, "\xF0\x9F\x98\x80", 4);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0x1F600, (int)wc);

    errno = 0;
    ret = mbtowc(&wc, "\xC3\xA9", 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);

    errno = 0;
    ret = mbtowc(&wc, "\x80", 1);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);

    errno = 0;
    ret = mbtowc(&wc, "\xC0\x80", 2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);

    errno = 0;
    ret = mbtowc(&wc, "\xF5\x80\x80\x80", 4);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);

    errno = 0;
    ret = mbtowc(&wc, "\xC3\x41", 2);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);
    return 0;
}

/* @brief Tests testStdlibWctomb001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibWctomb001, Function | MediumTest | Level1)
{
    char buf[8];
    int ret;

    ret = wctomb(NULL, 'A');
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = wctomb(buf, 'A');
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_EQUAL(buf[0], 'A', buf[0]);

    ret = wctomb(buf, 0xE9);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[0], 0xC3, buf[0]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[1], 0xA9, buf[1]);

    ret = wctomb(buf, 0x20AC);
    ICUNIT_ASSERT_EQUAL(ret, 3, ret);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[0], 0xE2, buf[0]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[1], 0x82, buf[1]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[2], 0xAC, buf[2]);

    ret = wctomb(buf, 0x1F600);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[0], 0xF0, buf[0]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[1], 0x9F, buf[1]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[2], 0x98, buf[2]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[3], 0x80, buf[3]);
    return 0;
}

/* @brief Tests testStdlibWcrtomb001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibWcrtomb001, Function | MediumTest | Level1)
{
    char buf[8];
    mbstate_t st;
    wchar_t wc = 0;
    size_t ret;

    (void)memset(&st, 0, sizeof(st));

    ret = wcrtomb(NULL, 'A', &st);
    ICUNIT_ASSERT_EQUAL((int)ret, 1, (int)ret);

    ret = wcrtomb(buf, 'A', NULL);
    ICUNIT_ASSERT_EQUAL((int)ret, 1, (int)ret);
    ICUNIT_ASSERT_EQUAL(buf[0], 'A', buf[0]);

    ret = wcrtomb(buf, 0xE9, &st);
    ICUNIT_ASSERT_EQUAL((int)ret, 2, (int)ret);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[0], 0xC3, buf[0]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[1], 0xA9, buf[1]);

    ret = wcrtomb(buf, 0x20AC, &st);
    ICUNIT_ASSERT_EQUAL((int)ret, 3, (int)ret);
    ICUNIT_ASSERT_EQUAL(mbtowc(&wc, buf, ret), 3, 3);
    ICUNIT_ASSERT_EQUAL((int)wc, 0x20AC, (int)wc);

    errno = 0;
    ret = wcrtomb(buf, 0xD800, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)-1, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);

    errno = 0;
    ret = wcrtomb(buf, 0x110000, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)-1, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);
    return 0;
}

/* @brief Tests testStdlibMbCurMax001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibMbCurMax001, Function | MediumTest | Level1)
{
    size_t maxCurMb;

    maxCurMb = MB_CUR_MAX;
    ICUNIT_ASSERT_EQUAL(maxCurMb, 4, (int)maxCurMb);
    return 0;
}

/* @brief Tests testStdlibMbrtowc001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibMbrtowc001, Function | MediumTest | Level1)
{
    wchar_t wc = 0;
    mbstate_t st;
    size_t ret;

    memset(&st, 0, sizeof(st));

    ret = mbrtowc(&wc, "A", 1, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)1, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 'A', (int)wc);

    ret = mbrtowc(&wc, "\0", 1, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)0, (int)ret);

    ret = mbrtowc(&wc, NULL, 4, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)0, (int)ret);

    ret = mbrtowc(NULL, "AB", 2, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)1, (int)ret);

    ret = mbrtowc(&wc, "A", 0, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)-2, (int)ret);

    ret = mbrtowc(&wc, "\xC2\xA9", 2, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)2, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0xA9, (int)wc);

    ret = mbrtowc(&wc, "\xE4\xB8\xAD", 3, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)3, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0x4E2D, (int)wc);

    ret = mbrtowc(&wc, "\xF0\x9F\x98\x80", 4, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)4, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0x1F600, (int)wc);

    errno = 0;
    ret = mbrtowc(&wc, "\xFF", 1, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)-1, (int)ret);
    ICUNIT_ASSERT_EQUAL(errno, EILSEQ, errno);

    memset(&st, 0, sizeof(st));
    ret = mbrtowc(&wc, "\xE4\xB8", 2, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)-2, (int)ret);
    ret = mbrtowc(&wc, "\xAD", 1, &st);
    ICUNIT_ASSERT_EQUAL(ret, (size_t)1, (int)ret);
    ICUNIT_ASSERT_EQUAL((int)wc, 0x4E2D, (int)wc);

    return 0;
}

/* @brief Tests testStdlibMbsinit001. */
LITE_TEST_CASE(PosixStdlibMultibyteTest, testStdlibMbsinit001, Function | MediumTest | Level1)
{
    wchar_t wc = 0;
    mbstate_t st;
    int ret;

    ret = mbsinit(NULL);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    memset(&st, 0, sizeof(st));
    ret = mbsinit(&st);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    ret = (int)mbrtowc(&wc, "\xE4\xB8", 2, &st);
    ICUNIT_ASSERT_EQUAL(ret, -2, ret);
    ret = mbsinit(&st);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = (int)mbrtowc(&wc, "\xAD", 1, &st);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ret = mbsinit(&st);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);

    return 0;
}

RUN_TEST_SUITE(PosixStdlibMultibyteTest);

void PosixStdlibMultibyteFuncTest(void)
{
    LOG("begin PosixStdlibMultibyteFuncTest....");
    RUN_ONE_TESTCASE_M(testStdlibMbtowc001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibMbtowcUtf8001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibWctomb001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibWcrtomb001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibMbCurMax001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibMbrtowc001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testStdlibMbsinit001, TEST_FN_LIB_MISC);

    return;
}
