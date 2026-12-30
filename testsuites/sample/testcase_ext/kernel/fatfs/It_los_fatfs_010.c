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

#include "osTest.h"
#include "It_los_fatfs.h"

#if defined(LOSCFG_SUPPORT_FATFS) && defined(LOSCFG_FS_VFS)

#define TC010_COUNT 20

static CHAR g_tc010Path[64];

/* Summary: close/closedir(fd); expects OK/3, ret > 0=1. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 fd = -1;
    INT32 i;
    CHAR buf[8];
    struct dirent *entry = NULL;
    DIR *dir = NULL;
    INT32 cnt = 0;

    for (i = 0; i < TC010_COUNT; i++) {
        ret = snprintf(g_tc010Path, sizeof(g_tc010Path), "%s/tc010_f%02d", FAT_TEST_MOUNT_POINT, i);
        ICUNIT_GOTO_EQUAL(ret > 0, 1, ret, EXIT_CLEAN);
        fd = open(g_tc010Path, O_CREAT | O_RDWR, 0666);
        ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT_CLEAN);
        ret = snprintf(buf, sizeof(buf), "B%02d", i);
        ICUNIT_GOTO_EQUAL(ret, 3, ret, EXIT_CLEAN);
        ret = write(fd, buf, 3);
        ICUNIT_GOTO_EQUAL(ret, 3, ret, EXIT_CLEAN);
        ret = close(fd);
        fd = -1;
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);
    }

    dir = opendir(FAT_TEST_MOUNT_POINT);
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, 0, EXIT_CLEAN);
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, "tc010_f", strlen("tc010_f")) == 0) {
            cnt++;
        }
    }
    (VOID)closedir(dir);
    dir = NULL;
    ICUNIT_GOTO_EQUAL(cnt, TC010_COUNT, cnt, EXIT_CLEAN);

    ret = snprintf(g_tc010Path, sizeof(g_tc010Path), "%s/tc010_f%02d", FAT_TEST_MOUNT_POINT, 0);
    fd = open(g_tc010Path, O_RDONLY);
    ICUNIT_GOTO_NOT_EQUAL(fd, -1, fd, EXIT_CLEAN);
    (VOID)memset_s(buf, sizeof(buf), 0, sizeof(buf));
    ret = read(fd, buf, 3);
    ICUNIT_GOTO_EQUAL(ret, 3, ret, EXIT_CLEAN);
    ret = strncmp(buf, "B00", 3);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);
    ret = close(fd);
    fd = -1;
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);

    for (i = 0; i < TC010_COUNT; i++) {
        ret = snprintf(g_tc010Path, sizeof(g_tc010Path), "%s/tc010_f%02d", FAT_TEST_MOUNT_POINT, i);
        ret = unlink(g_tc010Path);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT_CLEAN);
    }

    dir = opendir(FAT_TEST_MOUNT_POINT);
    ICUNIT_GOTO_NOT_EQUAL(dir, NULL, 0, EXIT_CLEAN);
    cnt = 0;
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, "tc010_f", strlen("tc010_f")) == 0) {
            cnt++;
        }
    }
    (VOID)closedir(dir);
    dir = NULL;
    ICUNIT_GOTO_EQUAL(cnt, 0, cnt, EXIT_CLEAN);

EXIT_CLEAN:
    if (fd >= 0) {
        (VOID)close(fd);
    }
    if (dir != NULL) {
        (VOID)closedir(dir);
    }
    for (i = 0; i < TC010_COUNT; i++) {
        ret = snprintf(g_tc010Path, sizeof(g_tc010Path), "%s/tc010_f%02d", FAT_TEST_MOUNT_POINT, i);
        (VOID)unlink(g_tc010Path);
    }
    return LOS_OK;
}

VOID ItLosFatfs010(VOID)
{
    TEST_ADD_CASE("ItLosFatfs010", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
