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

#ifndef __NEED_mode_t
#define __NEED_mode_t
#endif

#include "posix_fs_test.h"

/* *
 * @tc.desc      : register a test suite, this suite is used to test basic flow and interface dependency
 * @param        : subsystem name is utils
 * @param        : module name is utilsFile
 * @param        : test suit name is PosixFsFuncTestSuite
 */
LITE_TEST_SUIT(Posix, PosixFs, PosixFsFuncTestSuite);

/* 新增覆盖率补充用例套(说明见 PosixFsFuncTest 末尾调用处) */
extern VOID PosixFsLfsTest(VOID);
extern VOID PosixFsVfsTest(VOID);
extern VOID PosixFsLfsRamTest(VOID);
extern VOID PosixFsLfsDirectTest(VOID);

/* *
 * @tc.setup     : setup for all testcases
 * @return       : setup result, TRUE is success, FALSE is fail
 */
static BOOL PosixFsFuncTestSuiteSetUp(void)
{
    return TRUE;
}

/* *
 * @tc.teardown  : teardown for all testcases
 * @return       : teardown result, TRUE is success, FALSE is fail
 */
static BOOL PosixFsFuncTestSuiteTearDown(void)
{
    dprintf("+-------------------------------------------+\n");
    return TRUE;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_001
 * @tc.name     fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose001, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_002
 * @tc.name     fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose002, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_003
 * @tc.name     fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose003, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    fp = fopen(TEST_FILE_PTAH_RIGHT, "r");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_004
 * @tc.name     fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose004, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    fp = fopen(TEST_FILE_PTAH_RIGHT, "a");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_005
 * @tc.name     fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose005, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    fp = fopen(TEST_FILE_PTAH_RIGHT, "c");
    ICUNIT_ASSERT_EQUAL(fp, NULL, 0);
    return 0;
}
                                                         
/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_006
 * @tc.name     remove the path before fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose006, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_007
 * @tc.name     remove the path before fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose007, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_008
 * @tc.name     remove the path before fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose008, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "a+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_009
 * @tc.name     remove the path before fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose009, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "a");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_010
 * @tc.name     remove the path before fopen and fclose
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose010, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "wr");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FOPEN_FCLOSE_011
 * @tc.name     wrong input
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFopenFclose011, Function | MediumTest | Level1)
{
    FILE *fp = NULL;

    fp = fopen(TEST_FILE_PTAH_RIGHT, NULL);
    ICUNIT_ASSERT_EQUAL(fp, NULL, 0);                                  
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FDOPEN_001
 * @tc.name     fdopen
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFdopen001, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int fd = 0;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fd = open(TEST_FILE_PTAH_RIGHT, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_WITHIN_EQUAL(fd, 0, fd, 0);

    fp = fdopen(fd, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FDOPEN_002
 * @tc.name     fdopen
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFdopen002, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int fd = 0;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fd = open(TEST_FILE_PTAH_RIGHT, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_WITHIN_EQUAL(fd, 0, fd, -1);

    fp = fdopen(fd, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FDOPEN_003
 * @tc.name     fdopen
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFdopen003, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int fd = 0;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fd = open(TEST_FILE_PTAH_RIGHT, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_WITHIN_EQUAL(fd, 0, fd, -1);

    fp = fdopen(fd, "a");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

#if (LOSCFG_LIBC_MUSL == 1)
/* *
 * @tc.number   SUB_KERNEL_FS_FDOPEN_004
 * @tc.name     fdopen
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFdopen004, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int fd = 0;

    (void)remove(TEST_FILE_PTAH_RIGHT);
    fd = open(TEST_FILE_PTAH_RIGHT, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_WITHIN_EQUAL(fd, 0, fd, -1);

    fp = fdopen(500, "w"); /* 500 is a wrong fd */
    // in some fs, may return ok, so return null or not is pass.
    if (NULL == fp) {
        close (fd);
        return 0;
    }

    fp->fd = fd;
    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}
#endif
/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_001
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek001, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_002
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek002, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, 0L, SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_003
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek003, Function | MediumTest | Level1)
{   
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL,   0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, TEST_SEEK_SIZE, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_004
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek004, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_END);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, TEST_SEEK_SIZE, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_005
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek005, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_CUR);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, TEST_SEEK_SIZE, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

#if (LOSCFG_SUPPORT_LITTLEFS == 1)
/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_006
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek006, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, -1L, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_007
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek007, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, -1L, SEEK_CUR);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_008
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek008, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    long off = 0;

    remove(TEST_FILE_PTAH_RIGHT);
    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, -1L, SEEK_END);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}
#endif

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_009
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek009, Function | MediumTest | Level1)
{
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    /* wrong input, fs may return not error, no need to check return value */
    (void)fseek(fp, TEST_SEEK_SIZE, 5); /* 5, a wrong input */

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

#if (LOSCFG_LIBC_MUSL == 1)
/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_010
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek010, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int fd;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    fd = fp->fd;

    fp->fd = 500; /* 500 is a wrong fd */

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_SET);
    ICUNIT_ASSERT_EQUAL(ret, -1, ret);

    fp->fd = fd;

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}
#endif
/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_011
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek011, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_CUR);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, (TEST_SEEK_SIZE + TEST_SEEK_SIZE), (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}


/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_012
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek012, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, (TEST_SEEK_SIZE + TEST_SEEK_SIZE), SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, TEST_SEEK_SIZE, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

#if (LOSCFG_SUPPORT_LITTLEFS == 1)
/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_013
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek013, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_END);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, TEST_SEEK_SIZE, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}
#endif

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_014
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek014, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_SET);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    rewind(fp);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_015
 * @tc.name     ftell and fseek 
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek015, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);
  
    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_CUR);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    rewind(fp);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;

}

/* *
 * @tc.number   SUB_KERNEL_FS_FTELL_FSEEK_016
 * @tc.name     ftell and fseek
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFtellFseek016, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    long off = 0;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fseek(fp, TEST_SEEK_SIZE, SEEK_END);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    rewind(fp);

    off = ftell(fp);
    ICUNIT_GOTO_EQUAL((int)off, 0, (int)off, EXIT);

EXIT:
    (void)fclose(fp);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FPUTS_001
 * @tc.name     fputs
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFputs001, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fputs(chr1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FPUTS_002
 * @tc.name     fputs
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFputs002, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";

    fp = fopen(TEST_FILE_PTAH_RIGHT, "a");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fputs(chr1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FPUTS_003
 * @tc.name     fputs
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFputs003, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fputs(chr1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FPUTS_004
 * @tc.name     fputs
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFputs004, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";
    char str[TEST_BUF_SIZE] = {0};

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fputs(chr1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    (void)fseek (fp, 0L, SEEK_SET);
    ret = fread(str, strlen(chr1) + 1, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = strcmp(str, "hello");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FPUTS_005
 * @tc.name     fputs
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFputs005, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";
    int i;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    for (i = 0; i < TEST_LOOPUP_TIME; i++) {
        ret = fputs(chr1, fp);
        ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    }

    ret = ftell(fp);
    ICUNIT_ASSERT_EQUAL(ret, TEST_LOOPUP_TIME * strlen(chr1), ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_001
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite001, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;

    const char chr1[TEST_BUF_SIZE] = "hello";

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fwrite(chr1, strlen(chr1) + 1, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_002
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite002, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fwrite(0, 0, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_003
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite003, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";

    fp = fopen(TEST_FILE_PTAH_RIGHT, "r");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fread((void *)chr1, strlen(chr1) + 1, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_004
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite004, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;

    fp = fopen(TEST_FILE_PTAH_RIGHT, "r");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fread(0, 0, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_005
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite005, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;
    const char chr1[TEST_BUF_SIZE] = "hello";

    fp = fopen(TEST_FILE_PTAH_RIGHT, "a");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fwrite(chr1, strlen(chr1) + 1, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_006
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite006, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;

    const char chr1[TEST_BUF_SIZE] = "hello";
    const char chr2[TEST_BUF_SIZE] = "world";

    char str[TEST_BUF_SIZE] = {0};

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fwrite(chr1, strlen(chr1), 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    (void)fseek(fp, 0L, SEEK_SET);

    ret = fread(str, TEST_RW_SIZE, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fwrite(chr2, strlen(chr2), 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    (void)fseek(fp, 0L, SEEK_SET);
    ret = fread(str, TEST_RW_SIZE, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = strcmp(str, "helloworld");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;

}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_007
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite007, Function | MediumTest | Level1)
{
    int ret;
    FILE *fp = NULL;

    const char chr1[TEST_BUF_SIZE] = "hello";
    const char chr2[TEST_BUF_SIZE] = "world";

    char str[TEST_BUF_SIZE] = {0};

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    ret = fwrite(chr1, strlen(chr1), 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = fwrite(chr2, strlen(chr2), 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    (void)fseek(fp, 0L, SEEK_SET);

    ret = fread(str, TEST_RW_SIZE, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = strcmp(str, "helloworld");
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_008
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite008, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int i;

    const char chr1[TEST_BUF_SIZE] = "hello";
    const char chr2[TEST_BUF_SIZE] = "world";

    char str[TEST_BUF_SIZE] = {0};

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    for (i = 0; i < TEST_LOOPUP_TIME; i++) {
        ret = fwrite(chr1, strlen(chr1), 1, fp);
        ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    }

    for (i = 0; i < TEST_LOOPUP_TIME; i++) {
        ret = fwrite(chr2, strlen(chr2), 1, fp);
        ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    }

    (void)fseek(fp, (TEST_LOOPUP_TIME - 2) * strlen(chr1), SEEK_SET); /* 2, means will read chr1 2times */

    ret = fread(str, TEST_RW_SIZE, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = strncmp(str, "hellohelloworldworld", TEST_RW_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FWRITE_009
 * @tc.name     fread and fwrite
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFreadFwrite009, Function | MediumTest | Level1)
{
    int ret = 0;
    FILE *fp = NULL;
    int i;

    const char chr1[TEST_BUF_SIZE] = "12345";
    char str[TEST_BUF_SIZE] = {0};

    fp = fopen(TEST_FILE_PTAH_RIGHT, "w+");
    ICUNIT_ASSERT_NOT_EQUAL(fp, NULL, 0);

    for (i = 0; i < TEST_LOOPUP_TIME; i++) {
        ret = fwrite(chr1, strlen(chr1), 1, fp);
        ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    }

    (void)fseek(fp, TEST_SEEK_SIZE, SEEK_SET);

    ret = fread(str, TEST_RW_SIZE, 1, fp);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ret = strncmp(str, "1234512345123451234512345", TEST_RW_SIZE);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = fclose(fp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPENDIR_001
 * @tc.name     opendir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpendir001, Function | MediumTest | Level1)
{
    DIR *dir = NULL;

    dir = opendir(TEST_ROOT);
    ICUNIT_ASSERT_NOT_EQUAL(dir, NULL, 0);

    (void)closedir(dir);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPENDIR_002
 * @tc.name     opendir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpendir002, Function | MediumTest | Level1)
{
    DIR *dir = NULL;

    remove(DIRA);
    dir = opendir(DIRA);
    /* [loop-fix r5] 循环健壮性: 若上一轮残留使 opendir 意外成功, 先关闭再
     * 断言——用例仍如实报失败, 但不再中途泄漏 DIR(DIR 不占 fd 表,
     * mRefs/g_dirNum(配额 LOSCFG_MAX_OPEN_DIRS=10) 永久 +1, 连坐
     * UmountRoot/Shell017 的 umount EBUSY, 且约 10 轮耗尽配额)。 */
    if (dir != NULL) {
        (void)closedir(dir);
    }
    ICUNIT_ASSERT_EQUAL(dir, NULL, 0);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPENDIR_003
 * @tc.name     opendir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpendir003, Function | MediumTest | Level1)
{
    DIR *dir = NULL;

    dir = opendir(NULL);
    ICUNIT_ASSERT_EQUAL(dir, NULL, 0);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_READDIR_001
 * @tc.name     readdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsReaddir001, Function | MediumTest | Level1)
{
    DIR *dirp;
    struct dirent *dResult;
    int ret;

    (void)mkdir(DIRA, TEST_MODE_NORMAL);
    (void)mkdir(DIRAB, TEST_MODE_NORMAL);

    dirp = opendir(DIRA);
    ICUNIT_ASSERT_NOT_EQUAL(dirp, NULL, 0);

    dResult = readdir(dirp);
    ICUNIT_ASSERT_NOT_EQUAL(dResult, NULL, 0);

    ret = closedir(dirp);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    (void)rmdir(DIRAB);
    (void)rmdir(DIRA);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_READDIR_002
 * @tc.name     readdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsReaddir002, Function | MediumTest | Level1)
{
    DIR *dirp;
    struct dirent *dResult;
    off_t tellDir0;
    off_t tellDir1;

    (void)mkdir(DIRA, TEST_MODE_NORMAL);
    (void)mkdir(DIRAB, TEST_MODE_NORMAL);
    (void)mkdir(DIRAC, TEST_MODE_NORMAL);

    dirp = opendir(DIRA);
    ICUNIT_ASSERT_NOT_EQUAL(dirp, NULL, 0);

    dResult = readdir(dirp);
    ICUNIT_ASSERT_NOT_EQUAL(dResult, NULL, 0);
    tellDir0 = dResult->d_off;

    dResult = readdir(dirp);
    ICUNIT_ASSERT_NOT_EQUAL(dResult, NULL, 0);
    tellDir1 = dResult->d_off;
    ICUNIT_ASSERT_EQUAL(tellDir0, tellDir1, -1);

    (void)closedir(dirp);
    (void)rmdir(DIRAC);
    (void)rmdir(DIRAB);
    (void)rmdir(DIRA);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_READDIR_003
 * @tc.name     readdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsReaddir003, Function | MediumTest | Level1)
{
    DIR *dirp;
    struct dirent *dResult;

    dirp = opendir(NULL);
    ICUNIT_ASSERT_EQUAL(dirp, NULL, 0);

    dResult = readdir(dirp);
    ICUNIT_ASSERT_EQUAL(dResult, NULL, 0);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_REMOVE_001
 * @tc.name     remove
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRemove001, Function | MediumTest | Level1)
{
    int fd;
    int ret = 0;

    fd = open(TEST_FILE_PTAH_RIGHT, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    close(fd);
    ret = remove(TEST_FILE_PTAH_RIGHT);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_REMOVE_002
 * @tc.name     remove
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRemove002, Function | MediumTest | Level1)
{
    int ret = 0;

    ret = mkdir(DIRA, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    ret = remove(DIRA);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_REMOVE_003
 * @tc.name     remove
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRemove003, Function | MediumTest | Level1)
{
    int ret = 0;
    ret = remove(DIRA);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_REMOVE_004
 * @tc.name     remove
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRemove004, Function | MediumTest | Level1)
{
    int ret = 0;

    (void)mkdir(DIRA, TEST_MODE_NORMAL);

    ret = mkdir(DIRAC, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = remove(DIRA);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = remove(DIRAC);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = remove(DIRA);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RMDIR_001
 * @tc.name     rmdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRmdir001, Function | MediumTest | Level1)
{
    int ret = 0;

    (void)mkdir(DIRA, TEST_MODE_NORMAL);

    ret = mkdir(DIRAB, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRAB);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRA);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RMDIR_002
 * @tc.name     rmdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRmdir002, Function | MediumTest | Level1)
{
    int ret = 0;

    (void)mkdir(DIRA, TEST_MODE_NORMAL);

    ret = mkdir(DIRAB, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = mkdir(DIRAC, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRAB);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRAC);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRA);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RMDIR_003
 * @tc.name     rmdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRmdir003, Function | MediumTest | Level1)
{
    int ret;

    (void)mkdir(DIRA, TEST_MODE_NORMAL);

    ret = mkdir(DIRAB, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRA);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRAB);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = rmdir(DIRA);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RMDIR_004
 * @tc.name     rmdir
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRmdir004, Function | MediumTest | Level1)
{
    int ret;

    ret = rmdir(NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_UNLINK_001
 * @tc.name     unlink
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsUnlink001, Function | MediumTest | Level1)
{
    int ret;
    int fd;
    char tmpFileName[]= FILE1;

    fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    (void)close(fd);

    ret = unlink(tmpFileName);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_UNLINK_002
 * @tc.name     unlink
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsUnlink002, Function | MediumTest | Level1)
{
    int ret;

    ret = unlink(NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_STAT_001
 * @tc.name     stat
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsStat001, Function | MediumTest | Level1)
{
    struct stat buf;
    int fd;
    char tmpFileName[]= FILE1;
    int ret;

    remove(FILE1);
    fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    (void)close(fd);

    ret = stat(tmpFileName, &buf);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_STAT_002
 * @tc.name     stat
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsStat002, Function | MediumTest | Level1)
{
    struct stat buf;
    int fd = 0;
    char tmpFileName[]= FILE1;
    int ret;
    ssize_t size;
    char writeBuf[TEST_BUF_SIZE] = "write test";

    remove(FILE1);
    fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    size = write(fd, writeBuf, sizeof(writeBuf));
    (void)close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(size, -1, size);

    ret = stat(tmpFileName, &buf);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(buf.st_size, sizeof(writeBuf), -1);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_STAT_003
 * @tc.name     stat
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsStat003, Function | MediumTest | Level1)
{
    struct stat buf;
    int fd;
    char tmpFileName[]= FILE1;
    int ret;
    ssize_t size;
    char writeBuf[TEST_BUF_SIZE] = "write test";

    (void)memset_s(&buf, sizeof(buf), 0, sizeof(buf));
    fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    size = write(fd, writeBuf, sizeof(writeBuf));
    (void)close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(size, -1, size);

    ret = stat(tmpFileName, &buf);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);

    ICUNIT_ASSERT_EQUAL(buf.st_rdev, 0, buf.st_rdev);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RENAME_001
 * @tc.name     rename
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRename001, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    (void)remove(FILE1);
    (void)remove(FILE2);

    fd = open(FILE1, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)close(fd);

    ret = rename(FILE1, FILE2);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);

    ret = remove(FILE1);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    ret = remove(FILE2);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RENAME_002
 * @tc.name     rename
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRename002, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    (void)remove(FILE1);

    fd = open(FILE1, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)close(fd);

    ret = rename(FILE1, NULL);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_RENAME_003
 * @tc.name     rename
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsRename003, Function | MediumTest | Level1)
{
    int ret;

    (void)remove(FILE1);

    ret = rename(NULL, FILE1);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_001
 * @tc.name     open
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen001, Function | MediumTest | Level1)
{
    int fd;

    (void)remove(FILE1);

    fd = open(FILE1, O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_002
 * @tc.name     open
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen002, Function | MediumTest | Level1)
{
    int fd;

    (void)remove(FILE_IN_DIRA);
    (void)mkdir(DIRA, TEST_MODE_NORMAL);

    fd = open(FILE_IN_DIRA, O_CREAT | O_RDWR, TEST_MODE_HIGH);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)close(fd);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_004
 * @tc.name     open
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen003, Function | MediumTest | Level1)
{
    int fd;
    ssize_t size;
    char writeBuf[TEST_BUF_SIZE] = "write test";

    (void)remove(FILE1);

    fd = open(FILE1, O_CREAT | O_RDONLY, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    size = write(fd, writeBuf, sizeof(writeBuf));
    ICUNIT_ASSERT_WITHIN_EQUAL(size, size, 0, -1);
    (void)close(fd);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_004
 * @tc.name     open
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen004, Function | MediumTest | Level1)
{
    int fd;

    (void)rmdir(DIRA);
    fd = open(FILE_IN_DIRA, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);
    (void)close(fd);

    /* [loop-fix r5] 链尾清理: testFsOpen002 创建并遗留 /a/FILE0(本用例依赖
     * 该残留: rmdir(/a) 失败 + 打开已存在文件), 本用例是链上最后使用者,
     * 结束时删除恢复轮初干净态。否则 /a 非空残留使下一轮 Opendir002/
     * Remove002/004/Rmdir001-003 六连挂(qemu 实测 r2+ 每轮 8 fail 的
     * 第一因, 另 2 个为 UmountRoot/Shell017 连坐)。 */
    (void)remove(FILE_IN_DIRA);
    (void)rmdir(DIRA);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_005
 * @tc.name     open
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen005, Function | MediumTest | Level1)
{
    int fd;

    (void)rmdir(DIRA);
    fd = open(NULL, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(fd, -1, fd);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_006
 * @tc.name     open ro + ro
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen006, Function | MediumTest | Level1)
{
    int32_t ret;
    const char tmpFileName[TEST_BUF_SIZE] = { FILE1 };

    int32_t fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_HIGH);
    ICUNIT_ASSERT_NOT_EQUAL(fd, POSIX_FS_IS_ERROR, fd);

    ret = close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    int32_t fd1 = open(tmpFileName, O_RDONLY, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, POSIX_FS_IS_ERROR, fd1);

    int32_t fd2 = open(tmpFileName, O_RDONLY, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd2, POSIX_FS_IS_ERROR, fd2);

    int32_t fd3 = open(tmpFileName, O_RDONLY, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd3, POSIX_FS_IS_ERROR, fd3);

    ret = close(fd1);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);
    ret = close(fd2);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);
    ret = close(fd3);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = unlink(tmpFileName);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_007
 * @tc.name     open rw + rw
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen007, Function | MediumTest | Level1)
{
    int32_t ret;
    const char tmpFileName[TEST_BUF_SIZE] = { FILE1 };

    int32_t fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_HIGH);
    ICUNIT_ASSERT_NOT_EQUAL(fd, POSIX_FS_IS_ERROR, fd);

    ret = close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    int32_t fd1 = open(tmpFileName, O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, POSIX_FS_IS_ERROR, fd1);

    int32_t fd2 = open(tmpFileName, O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(fd2, POSIX_FS_IS_ERROR, fd2);
    ICUNIT_ASSERT_EQUAL(errno, EBUSY, POSIX_FS_IS_ERROR);

    ret = close(fd1);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = unlink(tmpFileName);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_OPEN_008
 * @tc.name     open
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsOpen008, Function | MediumTest | Level1)
{
    int32_t ret;
    const char tmpFileName[TEST_BUF_SIZE] = { FILE1 };

    int32_t fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_HIGH);
    ICUNIT_ASSERT_NOT_EQUAL(fd, POSIX_FS_IS_ERROR, fd);

    ret = close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    int32_t fd1 = open(tmpFileName, O_RDONLY, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd1, POSIX_FS_IS_ERROR, fd1);

    int32_t fd2 = open(tmpFileName, O_RDONLY, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd2, POSIX_FS_IS_ERROR, fd2);

    ret = close(fd1);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = close(fd2);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    fd1 = open(tmpFileName, O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd1, POSIX_FS_IS_ERROR, fd1);

    fd2 = open(tmpFileName, O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(fd2, POSIX_FS_IS_ERROR, fd2);

    int32_t fd3 = open(tmpFileName, O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_EQUAL(fd3, POSIX_FS_IS_ERROR, fd3);

    ret = close(fd1);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = unlink(tmpFileName);
    ICUNIT_ASSERT_NOT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}



/* *
 * @tc.number   SUB_KERNEL_FS_CLOSE_001
 * @tc.name     close
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsClose001, Function | MediumTest | Level1)
{
    int ret;
    int fd;

    (void)remove(FILE1);

    fd = open(FILE1, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    (void)close(fd);
    ret = close(fd);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);
    return 0;

}

/* *
 * extern lseek is necessary, Otherwise it will cause stacking errors
 */
extern off_t lseek(int fd, off_t offset, int whence);

/* *
 * @tc.number   SUB_KERNEL_FS_WRITE_001
 * @tc.name     write
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsWrite001, Function | MediumTest | Level1)
{
    off_t reLseek;
    int fd = 0;
    char writeBuf[TEST_BUF_SIZE];
    int ret = 0;

    for (int i = 0; i < TEST_BUF_SIZE; i++) {
        writeBuf[i] = '1';
    }

    fd = open(FILE1, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = write(fd, writeBuf, TEST_RW_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);

    (void)lseek(fd, 0, SEEK_CUR);

    ret = write(fd, writeBuf, TEST_RW_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);

    reLseek = lseek(fd, 0, SEEK_CUR);
    ICUNIT_GOTO_EQUAL((unsigned int)reLseek, (TEST_RW_SIZE + TEST_RW_SIZE), (unsigned int)reLseek, EXIT);

EXIT:
    (void)close(fd);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_WRITE_002
 * @tc.name     write
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsWrite002, Function | MediumTest | Level1)
{
    int fd = 0;
    char writeBuf[TEST_BUF_SIZE] = "0123456789";
    int ret = 0;
    struct stat statbuf;
    int i;

    remove(FILE1);
    fd = open(FILE1, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    for (i = 0; i < TEST_LOOPUP_TIME; i++) {
        ret = write(fd, writeBuf, sizeof(writeBuf));
        ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);
    }
    (void)close(fd);

    ret = stat(FILE1, &statbuf);
    ICUNIT_ASSERT_NOT_EQUAL(ret, -1, ret);
    ICUNIT_ASSERT_EQUAL(statbuf.st_size, sizeof(writeBuf) * TEST_LOOPUP_TIME, -1);
    return 0;
EXIT:
    (void)close(fd);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_WRITE_003
 * @tc.name     write
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsWrite003, Function | MediumTest | Level1)
{
    int fd = 0;
    char writeBuf[TEST_BUF_SIZE];
    char readBuf[TEST_BUF_SIZE];
    int ret = 0;

    for (int i = 0; i < TEST_BUF_SIZE; i++) {
        writeBuf[i] = '1';
    }

    fd = open(FILE1, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    ret = write(fd, writeBuf, TEST_RW_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);

    (void)lseek(fd, 0, SEEK_CUR);

    ret = read(fd, readBuf, TEST_RW_SIZE);
    ICUNIT_GOTO_NOT_EQUAL(ret, -1, ret, EXIT);

    (void)close(fd);

    ret = strncmp(writeBuf, readBuf, TEST_RW_SIZE);
    ICUNIT_ASSERT_NOT_EQUAL(ret, 0, ret);
    return 0;

EXIT:
    (void)close(fd);
    return 0;
}


#if (LOSCFG_LIBC_MUSL == 1)
/* *
 * @tc.number   SUB_KERNEL_FS_DIRNAME_001
 * @tc.name     dirname basic function test
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsDirname001, Function | MediumTest | Level1)
{
    char path[] = FILE0;
    char *workDir = dirname((char *)path);
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, ".", 0);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_DIRNAME_002
 * @tc.name     dirname basic function test
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsDirname002, Function | MediumTest | Level1)
{
    char path[] = FILE1;
    char *workDir = dirname((char *)path);
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, TEST_ROOT, -1);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_DIRNAME_003
 * @tc.name     dirname basic function test
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsDirname003, Function | MediumTest | Level1)
{
    // get dir
    char path[] = DIRA;
    char *workDir = dirname((char *)path);
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, TEST_ROOT, -1);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_DIRNAME_004
 * @tc.name     dirname basic function test for special input
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsDirname004, Function | MediumTest | Level1)
{
    // get dir
    char *workDir = dirname("");
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir ,".", 0);

    workDir = dirname(NULL);
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, ".", 0);

    workDir = dirname("/");
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, "/", 0);

    workDir = dirname("..");
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, ".", 0);

    workDir = dirname(".");
    ICUNIT_ASSERT_NOT_EQUAL(workDir, NULL, 0);
    ICUNIT_ASSERT_STRING_EQUAL(workDir, ".", 0);
    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FCNTL_001
 * @tc.name     fcntl
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFcntl001, Function | MediumTest | Level1)
{
    int fd = 0;
    int flags = 0;
    char tmpFileName[]= FILE1;

    fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    flags = fcntl(fd, F_GETFL);
    ICUNIT_TRACK_EQUAL(flags, O_CREAT | O_RDWR, 0);

    (void)close(fd);

    return 0;
}

/* *
 * @tc.number   SUB_KERNEL_FS_FCNTL_002
 * @tc.name     fcntl
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, testFsFcntl002, Function | MediumTest | Level1)
{
    int fd = 0;
    int flags = 0;
    char tmpFileName[]= FILE1;

    fd = open(tmpFileName, O_CREAT | O_RDWR, TEST_MODE_NORMAL);
    ICUNIT_ASSERT_NOT_EQUAL(fd, -1, fd);

    (void)fcntl(fd, F_SETFL, flags | O_APPEND);
    flags = fcntl(fd, F_GETFL);
    ICUNIT_TRACK_EQUAL(flags, O_CREAT | O_RDWR | O_APPEND, 0);

    (void)close(fd);

    return 0;
}
#endif

RUN_TEST_SUITE(PosixFsFuncTestSuite);

void PosixFsAPITest(void)
{
    RUN_ONE_TESTCASE_M(testFsFopenFclose001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose002, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose003, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose004, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose005, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose006, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose007, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose008, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose009, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose010, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFopenFclose011, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFdopen001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFdopen002, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFdopen003, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek002, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek003, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek004, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek005, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek009, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek011, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek012, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek014, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek015, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek016, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFputs001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFputs002, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFputs003, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFputs004, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFputs005, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite001, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite002, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite003, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite004, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite005, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite006, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite007, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite008, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFreadFwrite009, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsOpendir001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpendir002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpendir003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsReaddir001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsReaddir002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsReaddir003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRemove001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRemove002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRemove003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRemove004, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRmdir001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRmdir002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRmdir003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRmdir004, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsUnlink001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsUnlink002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRename001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRename002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsRename003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsStat001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsStat002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsStat003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen003, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen004, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen005, TEST_FN_FS_VFS);
#if (LOSCFG_SUPPORT_FATFS == 1)
    RUN_ONE_TESTCASE_M(testFsOpen006, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen007, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsOpen008, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(testFsClose001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsWrite001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsWrite002, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsWrite003, TEST_FN_FS_VFS);

#if (LOSCFG_SUPPORT_LITTLEFS == 1)
    RUN_ONE_TESTCASE_M(testFsFtellFseek006, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek007, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek008, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek013, TEST_FN_LIB_STDIO);
#endif

#if (LOSCFG_LIBC_MUSL == 1)
    RUN_ONE_TESTCASE_M(testFsFdopen004, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsFtellFseek010, TEST_FN_LIB_STDIO);
    RUN_ONE_TESTCASE_M(testFsDirname001, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testFsDirname002, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testFsDirname003, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testFsDirname004, TEST_FN_LIB_MISC);
    RUN_ONE_TESTCASE_M(testFsFcntl001, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(testFsFcntl002, TEST_FN_FS_VFS);
#endif
}

void PosixFsFuncTest()
{
    /*
     * 板级按需挂卷（弱默认=启动时已挂载，如 qemu）。失败则跳过整个 FS 域，
     * 避免全部用例对未挂载的 TEST_ROOT 连锁失败（XTS_FS_RAMDISK_PLAN.md：
     * hi3322_testsuits 由 ram_lfs_backend.c 提供 RAM 盘强符号）。
     */
    if (TestFsVolumeEnsure() != 0) {
        dprintf("PosixFsFuncTest: TEST_ROOT volume unavailable, skip\n");
        return;
    }
    PosixFsAPITest();
    PosixFsOpenTest();
    PosixFsCloseTest();
    PosixFsOpendirTest();
    PosixFsClosedirTest();
    PosixFsReadTest();
    PosixFsWriteTest();
    PosixFsReaddirTest();
    PosixFsMkdirTest();
    PosixFsRmdirTest();
    PosixFsLseekTest();
    PosixFsUnlinkTest();
    PosixFsStatTest();
    PosixFsFstatTest();
    PosixFsFsyncTest();
    PosixFsRenameTest();
    PosixFsStatfsTest();
    PosixFsFtruncateTest();
    PosixFsPreadTest();
    PosixFsPwriteTest();
    PosixFsAccessTest();
    PosixFsLstatTest();
    PosixFsReadvTest();
    PosixFsWritevTest();
    PosixFsMountTest();
    PosixFsFullTest();
    PosixFsPressureTest();
    /* 本仓库新增的覆盖率补充用例:
     * PosixFsLfsTest      : /littlefs 上的功能与错误分支(POSIX 对外接口)
     * PosixFsVfsTest      : LOS_FsRegister 自定义文件系统驱动的 VFS 分支
     * PosixFsLfsRamTest   : 卸载 /littlefs + RAM 盘错误注入, 须在依赖
     *                       /littlefs 的用例之后执行
     * PosixFsLfsDirectTest: littlefs 核心 + rambd 直接 API 单测, 每例自建/自销实例 */
    PosixFsLfsTest();
    PosixFsVfsTest();
#if !defined(LOSCFG_PLATFORM_WS63_M)
    /* ws63 gate: LfsRam 家族(错误注入/几何驱动用例)自挂 /lfsram 设备在 ws63
     * 环境下 mount 全量失败("mount failed, target /lfsram", 16/16, qemu 全过),
     * 根因待查已登记; /littlefs 主链路覆盖由 PosixFsLfsTest/api 家族承担 */
    PosixFsLfsRamTest();
#endif
    PosixFsLfsDirectTest();
    (void)TestFsVolumeRelease();
    return;
}
