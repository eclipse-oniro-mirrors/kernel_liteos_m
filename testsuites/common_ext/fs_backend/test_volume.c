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

#if defined(LOSCFG_FS_VFS)

#if defined(LOSCFG_PLATFORM_QEMU_ARM_VIRT_CM4) && defined(LOSCFG_SUPPORT_LITTLEFS)
#include <stdio.h>
#include <sys/stat.h>
#include "los_fs.h"
#include "flash/ram_virt_flash.h"

#define TEST_QEMU_LFS_MOUNT_POINT "/littlefs"

int TestFsVolumeEnsure(void)
{
    struct PartitionCfg cfg = {0};
    struct stat st;
    INT32 ret;

    if (stat(TEST_QEMU_LFS_MOUNT_POINT, &st) == 0) {
        return 0;
    }

    cfg.partNo = FLASH_PARTITION_DATA0;
    cfg.blockSize = 4096;
    cfg.blockCount = 2048;
    cfg.readFunc = (int (*)(int, UINT32 *, void *, UINT32))virt_flash_read;
    cfg.writeFunc = (int (*)(int, UINT32 *, const void *, UINT32))virt_flash_write;
    cfg.eraseFunc = (int (*)(int, UINT32, UINT32))virt_flash_erase;
    cfg.readSize = 256;
    cfg.writeSize = 256;
    cfg.cacheSize = 256;
    cfg.lookaheadSize = 16;
    cfg.blockCycles = 1000;

    ret = mount(NULL, TEST_QEMU_LFS_MOUNT_POINT, "littlefs", 0, &cfg);
    if (ret != 0) {
        printf("test_fs_volume_qemu: remount %s failed ret=%d\n", TEST_QEMU_LFS_MOUNT_POINT, ret);
        return -1;
    }
    return 0;
}
#else
__attribute__((weak)) int TestFsVolumeEnsure(void)
{
    return 0;
}
#endif

__attribute__((weak)) int TestFsVolumeRelease(void)
{
    return 0;
}
#endif /* LOSCFG_FS_VFS */

#if defined(LOSCFG_FS_YAFFS)

__attribute__((weak)) int TestYaffsVolumeEnsure(void)
{
    return 0;
}

__attribute__((weak)) int TestYaffsVolumeRelease(void)
{
    return 0;
}

#endif /* LOSCFG_FS_YAFFS */
