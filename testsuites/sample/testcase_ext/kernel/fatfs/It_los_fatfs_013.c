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

/* Summary: PartitionFormat(FAT_TEST_MOUNT_POI); expects -1, errno=EBUSY. */
static UINT32 Testcase(VOID)
{
    INT32 ret;
    INT32 option = FM_ANY;

    ret = umount(FAT_TEST_MOUNT_POINT "/no_such_mountpoint");
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    ret = mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "no_such_fstype", 0, NULL);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

    errno = 0;
    ret = LOS_PartitionFormat(FAT_TEST_MOUNT_POINT, "vfat", (void *)&option);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);
    ICUNIT_GOTO_EQUAL(errno, EBUSY, errno, EXIT);

    ret = statfs(FAT_TEST_MOUNT_POINT, NULL);
    ICUNIT_GOTO_EQUAL(ret, -1, ret, EXIT);

EXIT:
    return LOS_OK;
}

VOID ItLosFatfs013(VOID)
{
    TEST_ADD_CASE("ItLosFatfs013", Testcase, TEST_LOS, TEST_FN_FS_FATFS, TEST_LEVEL0, TEST_FUNCTION);
}

#endif
