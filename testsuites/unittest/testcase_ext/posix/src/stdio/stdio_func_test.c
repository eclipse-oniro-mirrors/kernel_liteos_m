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


#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdarg.h>
#include <wchar.h>
#include "ohos_types.h"
#include "posix_test.h"
#include "los_config.h"
#include "kernel_test.h"
#include "log.h"

#ifdef LOSCFG_SUPPORT_FATFS
#define STDIO_TEST_ROOT "system"
#endif

#ifdef LOSCFG_SUPPORT_LITTLEFS
#define STDIO_TEST_ROOT "/littlefs"
#endif

#define STDIO_TEST_FILE STDIO_TEST_ROOT"/STDIO_F0"

#define STDIO_PRINTF_BUF_SIZE 320

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixStdioFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixStdio, PosixStdioFuncTestSuite);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdioFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixStdioFuncTestSuiteTearDown(void)
{
    LOG("+-------------------------------------------+\n");
    return TRUE;
}

/* @brief Tests testStdioPerror001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPerror001, Function | MediumTest | Level1)
{
    errno = ENOENT;
    perror("PosixStdio perror smoke prefix");
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    errno = EINVAL;
    perror(NULL);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    perror("");
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    return 0;
}

/* @brief Tests testStdioFopenParam001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFopenParam001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;

    errno = 0;
    fp = fopen("/no_such_path/stdio_fopen", NULL);
    ICUNIT_ASSERT_EQUAL(fp, NULL, 0);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);

    errno = 0;
    fp = fopen("/no_such_path/stdio_fopen", "z");
    ICUNIT_ASSERT_EQUAL(fp, NULL, 0);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    return 0;
}

/* @brief Tests testStdioPrintfInt001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPrintfInt001, Function | MediumTest | Level1)
{
    char buf[STDIO_PRINTF_BUF_SIZE];
    char expect[STDIO_PRINTF_BUF_SIZE];
    int ret;
    int cnt = 0;

    ret = snprintf(buf, sizeof(buf), "%x", 255);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "ff", 0);

    ret = snprintf(buf, sizeof(buf), "%X", 255);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "FF", 0);

    ret = snprintf(buf, sizeof(buf), "%o", 8);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "10", 0);

    ret = snprintf(buf, sizeof(buf), "%#x", 255);
    ICUNIT_ASSERT_EQUAL(ret, 4, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "0xff", 0);

    ret = snprintf(buf, sizeof(buf), "%#o", 8);
    ICUNIT_ASSERT_EQUAL(ret, 3, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "010", 0);

    ret = snprintf(buf, sizeof(buf), "%p", (void *)0xdeadbeef);
    ICUNIT_ASSERT_EQUAL(ret, 2 + 2 * (int)sizeof(void *), ret);
    ICUNIT_ASSERT_EQUAL(buf[0], '0', buf[0]);
    ICUNIT_ASSERT_EQUAL(buf[1], 'x', buf[1]);

    /* %c */
    ret = snprintf(buf, sizeof(buf), "%c", 'A');
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "A", 0);

    ret = snprintf(buf, sizeof(buf), "%ld", -1234567890L);
    ICUNIT_ASSERT_EQUAL(ret, 11, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "-1234567890", 0);

    ret = snprintf(buf, sizeof(buf), "%lu", 3000000000UL);
    ICUNIT_ASSERT_EQUAL(ret, 10, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "3000000000", 0);

    ret = snprintf(buf, sizeof(buf), "%lld", -8589934592LL);
    ICUNIT_ASSERT_EQUAL(ret, 11, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "-8589934592", 0);

    ret = snprintf(buf, sizeof(buf), "%hd", 65537);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "1", 0);

    ret = snprintf(buf, sizeof(buf), "%hu", 65535);
    ICUNIT_ASSERT_EQUAL(ret, 5, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "65535", 0);

    ret = snprintf(buf, sizeof(buf), "%hhd", 257);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "1", 0);

    ret = snprintf(buf, sizeof(buf), "%zu", (size_t)7);
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "7", 0);

    ret = snprintf(buf, sizeof(buf), "%jd", (intmax_t)-1);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "-1", 0);

    ret = snprintf(buf, sizeof(buf), "%td", (ptrdiff_t)-2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "-2", 0);

    ret = snprintf(buf, sizeof(buf), "abc%n", &cnt);
    ICUNIT_ASSERT_EQUAL(ret, 3, ret);
    ICUNIT_ASSERT_EQUAL(cnt, 3, cnt);

    errno = 0;
    ret = snprintf(buf, sizeof(buf), "%m");
    (void)snprintf(expect, sizeof(expect), "%s", strerror(0));
    ICUNIT_ASSERT_EQUAL(ret, (int)strlen(expect), ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, expect, 0);
    return 0;
}

/* @brief Tests testStdioPrintfPosixArg001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPrintfPosixArg001, Function | MediumTest | Level1)
{
    char buf[STDIO_PRINTF_BUF_SIZE];
    int ret;

    ret = snprintf(buf, sizeof(buf), "%1$d %1$d", 42);
    ICUNIT_ASSERT_EQUAL(ret, 5, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "42 42", 0);

    ret = snprintf(buf, sizeof(buf), "%1$*2$d", 42, 6);
    ICUNIT_ASSERT_EQUAL(ret, 6, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "    42", 0);

    ret = snprintf(buf, sizeof(buf), "%.*d", 3, 7);
    ICUNIT_ASSERT_EQUAL(ret, 3, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "007", 0);

    errno = 0;
    ret = snprintf(buf, sizeof(buf), "%q", 42);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
    return 0;
}

/* @brief Tests testStdioPrintfFloat001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPrintfFloat001, Function | MediumTest | Level1)
{
    char buf[STDIO_PRINTF_BUF_SIZE];
    int ret;

    ret = snprintf(buf, sizeof(buf), "%.2e", 1024.0);
    ICUNIT_ASSERT_EQUAL(ret, 8, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "1.02e+03", 0);
    ret = snprintf(buf, sizeof(buf), "%.2e", 1234.5678);
    ICUNIT_ASSERT_EQUAL(ret, 8, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "1.23e+03", 0);

    ret = snprintf(buf, sizeof(buf), "%E", 0.00025);
    ICUNIT_ASSERT_EQUAL(ret, 12, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "2.500000E-04", 0);

    ret = snprintf(buf, sizeof(buf), "%g", 0.0001);
    ICUNIT_ASSERT_EQUAL(ret, 6, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "0.0001", 0);

    ret = snprintf(buf, sizeof(buf), "%G", 123456789.0);
    ICUNIT_ASSERT_EQUAL(ret, 11, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "1.23457E+08", 0);

    ret = snprintf(buf, sizeof(buf), "%f", 2.5);
    ICUNIT_ASSERT_EQUAL(ret, 8, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "2.500000", 0);

    ret = snprintf(buf, sizeof(buf), "%.3f", 2.5);
    ICUNIT_ASSERT_EQUAL(ret, 5, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "2.500", 0);

    ret = snprintf(buf, sizeof(buf), "%a", 8.0);
    ICUNIT_ASSERT_EQUAL(ret, 6, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "0x1p+3", 0);

    ret = snprintf(buf, sizeof(buf), "%.1a", 3.0);
    ICUNIT_ASSERT_EQUAL(ret, 8, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "0x1.8p+1", 0);

    ret = snprintf(buf, sizeof(buf), "%300d", 42);
    ICUNIT_ASSERT_EQUAL(ret, 300, ret);
    ICUNIT_ASSERT_EQUAL(buf[0], ' ', buf[0]);
    ICUNIT_ASSERT_EQUAL(buf[297], ' ', buf[297]);
    ICUNIT_ASSERT_EQUAL(buf[298], '4', buf[298]);
    ICUNIT_ASSERT_EQUAL(buf[299], '2', buf[299]);
    return 0;
}

/* @brief Tests testStdioPrintfWide001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPrintfWide001, Function | MediumTest | Level1)
{
    wchar_t wideStr[3];
    char buf[STDIO_PRINTF_BUF_SIZE];
    int ret;

    ret = snprintf(buf, sizeof(buf), "%C", (wchar_t)0xE9);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[0], 0xC3, buf[0]);
    ICUNIT_ASSERT_EQUAL((unsigned char)buf[1], 0xA9, buf[1]);
    ICUNIT_ASSERT_EQUAL(buf[2], '\0', buf[2]);

    wideStr[0] = L'A';
    wideStr[1] = L'B';
    wideStr[2] = L'\0';
    ret = snprintf(buf, sizeof(buf), "%S", wideStr);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "AB", 0);

    ret = snprintf(buf, sizeof(buf), "%lc", (wchar_t)'Z');
    ICUNIT_ASSERT_EQUAL(ret, 1, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "Z", 0);

    ret = snprintf(buf, sizeof(buf), "%ls", wideStr);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_STRING_EQUAL(buf, "AB", 0);
    return 0;
}

/* @brief Tests testStdioPrintfTrimmedFmt001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPrintfTrimmedFmt001, Function | MediumTest | Level1)
{
    char buf[STDIO_PRINTF_BUF_SIZE];
    int ret;

    errno = 0;
    ret = snprintf(buf, sizeof(buf), "count=%d temp=%f", 3, 1.0);
    if (ret < 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
        ICUNIT_ASSERT_STRING_EQUAL(buf, "count=3 temp=", 0);
    } else {
        ICUNIT_ASSERT_EQUAL(ret, 21, ret);
        ICUNIT_ASSERT_STRING_EQUAL(buf, "count=3 temp=1.000000", 0);
    }

    errno = 0;
    ret = snprintf(buf, sizeof(buf), "%f", 1.0);
    if (ret < 0) {
        ICUNIT_ASSERT_EQUAL(errno, EINVAL, errno);
        ICUNIT_ASSERT_STRING_EQUAL(buf, "", 0);
    } else {
        ICUNIT_ASSERT_EQUAL(ret, 8, ret);
        ICUNIT_ASSERT_STRING_EQUAL(buf, "1.000000", 0);
    }
    return 0;
}

/* @brief Tests testStdioSnprintfEdge001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioSnprintfEdge001, Function | MediumTest | Level1)
{
    static char longStr[400];
    char buf[128];
    int ret;
    int i;

    errno = 0;
    ret = snprintf(buf, (size_t)INT_MAX + 1, "hello");
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(errno, EOVERFLOW, errno);

    for (i = 0; i < (int)sizeof(longStr) - 1; i++) {
        longStr[i] = 'x';
    }
    longStr[sizeof(longStr) - 1] = '\0';
    ret = snprintf(buf, sizeof(buf), "%s", longStr);
    ICUNIT_ASSERT_EQUAL(ret, (int)sizeof(longStr) - 1, ret);
    ICUNIT_ASSERT_EQUAL(buf[0], 'x', buf[0]);
    ICUNIT_ASSERT_EQUAL(buf[sizeof(buf) - 2], 'x', buf[sizeof(buf) - 2]);
    ICUNIT_ASSERT_EQUAL(buf[sizeof(buf) - 1], '\0', buf[sizeof(buf) - 1]);
    return 0;
}

static int TestStdioVfprintfStdoutSub(const char *fmt, ...)
{
    int ret;
    va_list ap;
    va_start(ap, fmt);
    ret = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return ret;
}

/* @brief Tests testStdioPrintfStdout001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioPrintfStdout001, Function | MediumTest | Level1)
{
    int ret;

    ret = TestStdioVfprintfStdoutSub("PosixStdioPrintfStdout001\n");
    ICUNIT_ASSERT_EQUAL((ret == (int)(sizeof("PosixStdioPrintfStdout001\n") - 1)) || (ret == -1), 1, ret);

    ret = fflush(stdout);
    ICUNIT_ASSERT_EQUAL((ret == 0) || (ret == -1), 1, ret);
    return 0;
}

#ifdef STDIO_TEST_ROOT

/* @brief Tests testStdioFputcFgetc001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFputcFgetc001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int ret;
    int c;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);

    ret = fputc('H', fp);
    ICUNIT_GOTO_EQUAL(ret, 'H', ret, EXIT);
    ret = fputc('i', fp);
    ICUNIT_GOTO_EQUAL(ret, 'i', ret, EXIT);

    ret = fflush(fp);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    rewind(fp);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'H', c, EXIT);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'i', c, EXIT);

    ret = fclose(fp);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = remove(STDIO_TEST_FILE);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFgetcEof001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFgetcEof001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int c;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fputc('A', fp), 'A', 'A', EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    ICUNIT_GOTO_EQUAL(feof(fp), 0, 0, EXIT);

    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'A', c, EXIT);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, EOF, c, EXIT);
    ICUNIT_GOTO_EQUAL(feof(fp), 1, 1, EXIT);

    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, EOF, c, EXIT);
    ICUNIT_GOTO_EQUAL(feof(fp), 1, 1, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFgets001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFgets001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    char buf[64];
    const char *text = "hello\nworld";
    char *ret;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    for (const char *p = text; *p != '\0'; p++) {
        ICUNIT_GOTO_EQUAL(fputc(*p, fp), (int)(unsigned char)*p, *p, EXIT);
    }
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    ret = fgets(buf, sizeof(buf), fp);
    ICUNIT_GOTO_NOT_EQUAL(ret, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(strcmp(buf, "hello\n"), 0, 0, EXIT);

    ret = fgets(buf, sizeof(buf), fp);
    ICUNIT_GOTO_NOT_EQUAL(ret, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(strcmp(buf, "world"), 0, 0, EXIT);

    ret = fgets(buf, sizeof(buf), fp);
    ICUNIT_GOTO_EQUAL(ret, NULL, 0, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFgetsParam001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFgetsParam001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    char buf[8];
    char *ret;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fputc('A', fp), 'A', 'A', EXIT);
    ICUNIT_GOTO_EQUAL(fputc('B', fp), 'B', 'B', EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);
    rewind(fp);

    ret = fgets(buf, 0, fp);
    ICUNIT_GOTO_EQUAL(ret, NULL, 0, EXIT);

    ret = fgets(buf, 1, fp);
    ICUNIT_GOTO_NOT_EQUAL(ret, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(buf[0], '\0', buf[0], EXIT);

    ICUNIT_GOTO_EQUAL(fgetc(fp), 'A', 'A', EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioUngetc001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioUngetc001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int c;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fputc('A', fp), 'A', 'A', EXIT);
    ICUNIT_GOTO_EQUAL(fputc('B', fp), 'B', 'B', EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'A', c, EXIT);

    c = ungetc('A', fp);
    ICUNIT_GOTO_EQUAL(c, 'A', c, EXIT);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'A', c, EXIT);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'B', c, EXIT);

    rewind(fp);
    ICUNIT_GOTO_EQUAL(fgetc(fp), 'A', 'A', EXIT);
    c = ungetc('Z', fp);
    ICUNIT_GOTO_EQUAL(c, 'Z', c, EXIT);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'Z', c, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioUngetcEof001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioUngetcEof001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int c;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fputc('A', fp), 'A', 'A', EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    ICUNIT_GOTO_EQUAL(fgetc(fp), 'A', 'A', EXIT);
    ICUNIT_GOTO_EQUAL(fgetc(fp), EOF, EOF, EXIT);
    ICUNIT_GOTO_EQUAL(feof(fp), 1, 1, EXIT);

    c = ungetc(EOF, fp);
    ICUNIT_GOTO_EQUAL(c, EOF, c, EXIT);
    ICUNIT_GOTO_EQUAL(fgetc(fp), EOF, EOF, EXIT);
    ICUNIT_GOTO_EQUAL(feof(fp), 1, 1, EXIT);

    c = ungetc('z', fp);
    ICUNIT_GOTO_EQUAL(c, 'z', c, EXIT);
    ICUNIT_GOTO_EQUAL(feof(fp), 0, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fgetc(fp), 'z', 'z', EXIT);
    ICUNIT_GOTO_EQUAL(fgetc(fp), EOF, EOF, EXIT);
    ICUNIT_GOTO_EQUAL(feof(fp), 1, 1, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFdopenParam001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFdopenParam001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int fd;
    int ret;

    (void)remove(STDIO_TEST_FILE);
    fd = open(STDIO_TEST_FILE, O_CREAT | O_RDWR, 0666);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, -1, EXIT);

    errno = 0;
    fp = fdopen(fd, "x");
    ICUNIT_GOTO_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EINVAL, errno, EXIT);

    ret = close(fd);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    } else if (fd >= 0) {
        (void)close(fd);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFwriteRdonly001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFwriteRdonly001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int ret;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fputc('A', fp), 'A', 'A', EXIT);
    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;

    fp = fopen(STDIO_TEST_FILE, "r");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ret = fputc('B', fp);
    ICUNIT_GOTO_EQUAL(ret, EOF, ret, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFreadNoFlush001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFreadNoFlush001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int c;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fputc('X', fp), 'X', 'X', EXIT);
    ICUNIT_GOTO_EQUAL(fputc('Z', fp), 'Z', 'Z', EXIT);

    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, EOF, c, EXIT);

    rewind(fp);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'X', c, EXIT);
    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'Z', c, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFreadBuffered001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFreadBuffered001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    char buf[32];
    char rdBuf[32];
    size_t ret;
    char *line;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fwrite("helloworld", 1, 10, fp), 10, 10, EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    line = fgets(buf, 6, fp);
    ICUNIT_GOTO_NOT_EQUAL(line, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(strcmp(buf, "hello"), 0, 0, EXIT);

    (void)memset(rdBuf, 0, sizeof(rdBuf));
    ret = fread(rdBuf, 1, sizeof(rdBuf), fp);
    ICUNIT_GOTO_EQUAL(ret, 5, (int)ret, EXIT);
    ICUNIT_GOTO_EQUAL(strncmp(rdBuf, "world", 5), 0, 0, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFtellBuffered001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFtellBuffered001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    long pos;
    int c;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fwrite("ABCDE", 1, 5, fp), 5, 5, EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    pos = ftell(fp);
    ICUNIT_GOTO_EQUAL(pos, 0, pos, EXIT);

    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'A', c, EXIT);
    pos = ftell(fp);
    ICUNIT_GOTO_EQUAL(pos, 1, pos, EXIT);

    c = fgetc(fp);
    ICUNIT_GOTO_EQUAL(c, 'B', c, EXIT);
    pos = ftell(fp);
    ICUNIT_GOTO_EQUAL(pos, 2, pos, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioFwriteLinebuf001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFwriteLinebuf001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    char rdBuf[16];
    size_t ret;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fwrite("abcde", 1, 5, fp), 5, 5, EXIT);
    ICUNIT_GOTO_EQUAL(fflush(fp), 0, 0, EXIT);

    rewind(fp);
    (void)memset(rdBuf, 0, sizeof(rdBuf));
    ret = fread(rdBuf, 1, sizeof(rdBuf), fp);
    ICUNIT_GOTO_EQUAL(ret, 5, (int)ret, EXIT);
    ICUNIT_GOTO_EQUAL(strncmp(rdBuf, "abcde", 5), 0, 0, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

/* @brief Tests testStdioUngetcGuard001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioUngetcGuard001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int c;
    int pushCount = 0;
    int i;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fwrite("AB", 1, 2, fp), 2, 2, EXIT);
    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;

    fp = fopen(STDIO_TEST_FILE, "r");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ICUNIT_GOTO_EQUAL(fgetc(fp), 'A', 'A', EXIT);
    for (i = 0; i < 16; i++) {
        c = ungetc('x', fp);
        if (c == EOF) {
            break;
        }
        pushCount++;
    }
    ICUNIT_GOTO_EQUAL(pushCount, 9, pushCount, EXIT);
    ICUNIT_GOTO_EQUAL(fgetc(fp), 'x', 'x', EXIT);
    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;

    fp = fopen(STDIO_TEST_FILE, "w");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    c = ungetc('x', fp);
    ICUNIT_GOTO_EQUAL(c, EOF, c, EXIT);
    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

static int TestStdioVfscanfSub(FILE *fp, const char *fmt, ...)
{
    int ret;
    va_list ap;
    va_start(ap, fmt);
    ret = vfscanf(fp, fmt, ap);
    va_end(ap);
    return ret;
}

/* @brief Tests testStdioFscanfFile001. */
LITE_TEST_CASE(PosixStdioFuncTestSuite, testStdioFscanfFile001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    int valueA = 0;
    int valueB = 0;
    int ret;
    int i;

    (void)remove(STDIO_TEST_FILE);
    fp = fopen(STDIO_TEST_FILE, "w+");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    for (i = 0; i < 1100; i++) {
        ICUNIT_GOTO_EQUAL(fputc(' ', fp), ' ', ' ', EXIT);
    }
    ICUNIT_GOTO_EQUAL(fwrite("12345 678", 1, 9, fp), 9, 9, EXIT);
    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;

    fp = fopen(STDIO_TEST_FILE, "r");
    ICUNIT_GOTO_NOT_EQUAL(fp, NULL, 0, EXIT);
    ret = TestStdioVfscanfSub(fp, "%d %3d", &valueA, &valueB);
    ICUNIT_GOTO_EQUAL(ret, 2, ret, EXIT);
    ICUNIT_GOTO_EQUAL(valueA, 12345, valueA, EXIT);
    ICUNIT_GOTO_EQUAL(valueB, 678, valueB, EXIT);

    ICUNIT_GOTO_EQUAL(fclose(fp), 0, 0, EXIT);
    fp = NULL;
    ICUNIT_GOTO_EQUAL(remove(STDIO_TEST_FILE), 0, 0, EXIT);
    return 0;
EXIT:
    if (fp != NULL) {
        (void)fclose(fp);
    }
    (void)remove(STDIO_TEST_FILE);
    return 0;
}

#endif /* STDIO_TEST_ROOT */

RUN_TEST_SUITE(PosixStdioFuncTestSuite);

void PosixStdioFuncTest(void)
{
    LOG("begin PosixStdioFuncTest....");
    if (TestFsVolumeEnsure() != 0) {
        LOG("PosixStdioFuncTest: TEST_ROOT volume unavailable, skip\n");
        return;
    }
    RUN_ONE_TESTCASE_M(testStdioPerror001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFopenParam001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioPrintfInt001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioPrintfPosixArg001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioPrintfFloat001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioPrintfWide001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioPrintfTrimmedFmt001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioSnprintfEdge001, TEST_FN_LIB_STDIO);
#if defined(LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4)
    RUN_ONE_TESTCASE_M(testStdioPrintfStdout001, TEST_FN_LIB_STDIO);
#endif
#ifdef STDIO_TEST_ROOT
    RUN_ONE_TESTCASE_M(testStdioFputcFgetc001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFgetcEof001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFgets001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFgetsParam001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioUngetc001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioUngetcEof001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFdopenParam001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFwriteRdonly001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFreadNoFlush001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFreadBuffered001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFtellBuffered001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFwriteLinebuf001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioUngetcGuard001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testStdioFscanfFile001, TEST_FN_LIB_STDIO);
#endif
    (void)TestFsVolumeRelease();

    return;
}
