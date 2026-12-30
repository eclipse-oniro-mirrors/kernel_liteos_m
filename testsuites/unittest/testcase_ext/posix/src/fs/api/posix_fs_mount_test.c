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

#include "posix_fs_test.h"
#include "los_fs.h"

#define FS_MOUNT_OUT_MP        "/fs_mount_out_mp"

/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_EINVAL
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountEINVAL, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = mount(NULL, NULL, "littlefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = mount(NULL, "fs_mount_no_slash", "littlefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_ALREADY_MOUNTED
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountAlreadyMounted, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = mount(NULL, TEST_ROOT, "littlefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EBUSY, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    /* Target inside an existing mount point is not stackable: EINVAL */
    ret = mount(NULL, TEST_ROOT "/sub", "littlefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_ENODEV
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountENODEV, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = mount(NULL, FS_MOUNT_OUT_MP, "no_such_fs_type", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, ENODEV, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_ENAMETOOLONG
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountENAMETOOLONG, Function | MediumTest | Level1)
{
    int32_t ret;
    static char longPath[PATH_MAX + 2] = { 0 };

    (void)memset_s(longPath, sizeof(longPath), 'a', sizeof(longPath) - 1);
    longPath[0] = '/';
    longPath[PATH_MAX + 1] = '\0';

    ret = mount(NULL, longPath, "littlefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, ENAMETOOLONG, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_REMOUNT_EINVAL
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountRemountEINVAL, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = mount(NULL, FS_MOUNT_OUT_MP, "littlefs", MS_REMOUNT, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

#ifdef LOSCFG_SUPPORT_LITTLEFS
/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_EFAULT
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountEFAULT, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = mount(NULL, FS_MOUNT_OUT_MP, "littlefs", 0, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EFAULT, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_MOUNT_REMOUNT_EFAULT
 * @tc.name     mount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsMountRemountEFAULT, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = mount(NULL, TEST_ROOT, "littlefs", MS_REMOUNT, NULL);
    ICUNIT_ASSERT_EQUAL(errno, EFAULT, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}
#endif

/* *
 * @tc.number   SUB_KERNEL_FS_UMOUNT_EINVAL
 * @tc.name     umount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsUmountEINVAL, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = umount(NULL);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = umount("fs_mount_no_slash");
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_UMOUNT_ENOENT
 * @tc.name     umount
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsUmountENOENT, Function | MediumTest | Level1)
{
    int32_t ret;

    errno = 0;
    ret = umount(FS_MOUNT_OUT_MP);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_UMOUNT2_EINVAL
 * @tc.name     umount2
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsUmount2EINVAL, Function | MediumTest | Level1)
{
    int32_t ret;

    ret = umount2(NULL, 0);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = umount2("fs_mount_no_slash", 0);
    ICUNIT_ASSERT_EQUAL(errno, EINVAL, POSIX_FS_IS_ERROR);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}

/* *
 * @tc.number   SUB_KERNEL_FS_UMOUNT2_ENOENT
 * @tc.name     umount2
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsUmount2ENOENT, Function | MediumTest | Level1)
{
    int32_t ret;

    errno = 0;
    ret = umount2(FS_MOUNT_OUT_MP, 0);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);
    ICUNIT_ASSERT_EQUAL(errno, ENOENT, errno);

    return POSIX_FS_NO_ERROR;
}

#ifdef LOSCFG_SUPPORT_LITTLEFS
/* *
 * @tc.number   SUB_KERNEL_FS_UMOUNT2_NOT_SUPPORT
 * @tc.name     umount2
 * @tc.desc     [C- SOFTWARE -0200]
 */
LITE_TEST_CASE(PosixFsFuncTestSuite, TestFsUmount2NotSupport, Function | MediumTest | Level1)
{
    int32_t ret;
    struct stat buf = { 0 };

    ret = umount2(TEST_ROOT, 0);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = umount2(TEST_ROOT, MNT_FORCE);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_IS_ERROR, ret);

    ret = stat(TEST_ROOT, &buf);
    ICUNIT_ASSERT_EQUAL(ret, POSIX_FS_NO_ERROR, ret);

    return POSIX_FS_NO_ERROR;
}
#endif

void PosixFsMountTest(void)
{
    RUN_ONE_TESTCASE_M(TestFsMountEINVAL, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsMountAlreadyMounted, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsMountENODEV, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsMountENAMETOOLONG, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsMountRemountEINVAL, TEST_FN_FS_VFS);
#ifdef LOSCFG_SUPPORT_LITTLEFS
    RUN_ONE_TESTCASE_M(TestFsMountEFAULT, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsMountRemountEFAULT, TEST_FN_FS_VFS);
#endif
    RUN_ONE_TESTCASE_M(TestFsUmountEINVAL, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsUmountENOENT, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsUmount2EINVAL, TEST_FN_FS_VFS);
    RUN_ONE_TESTCASE_M(TestFsUmount2ENOENT, TEST_FN_FS_VFS);
#ifdef LOSCFG_SUPPORT_LITTLEFS
    RUN_ONE_TESTCASE_M(TestFsUmount2NotSupport, TEST_FN_FS_VFS);
#endif
}
