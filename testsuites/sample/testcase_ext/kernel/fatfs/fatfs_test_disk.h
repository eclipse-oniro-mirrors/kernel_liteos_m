/*
 * Copyright (c) 2023-2023 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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

#ifndef __FATFS_TEST_DISK_H
#define __FATFS_TEST_DISK_H

#include "ff.h"
#include "diskio.h"
#include <stdint.h>
#include "los_fs.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#ifdef LOSCFG_SUPPORT_FATFS
/*
 * g_diskDrv 由各板级 ff_gen_drv.c 定义(third_party diskio.c 经该表分发磁盘请求),
 * 各板结构定义一致; 此处内联最小声明, 使套件不依赖具体板级目录的 include 路径。
 */
typedef struct {
    DSTATUS (*disk_initialize)(BYTE);
    DSTATUS (*disk_status)(BYTE);
    DSTATUS (*disk_read)(BYTE, BYTE *, DWORD, UINT);
    DSTATUS (*disk_write)(BYTE, const BYTE *, DWORD, UINT);
    DSTATUS (*disk_ioctl)(BYTE, BYTE, void *);
} DiskioDrvTypeDef;

typedef struct {
    uint8_t initialized[FF_VOLUMES];
    const DiskioDrvTypeDef *drv[FF_VOLUMES];
    uint8_t lun[FF_VOLUMES];
    volatile uint8_t nbr;
} DiskDrvTypeDef;

extern DiskDrvTypeDef g_diskDrv;
#endif

/*
 * FAT 挂载点首段必须等于 ffconf/板级 fs_config 的 FatFs 卷字符串
 * (FF_VOLUME_STRS: "system","inner","update","user"), FatfsStatfs 等
 * 经 FsChangeDrive("//<卷名>")->f_chdrive 定位逻辑卷, 与 g_volPath 对齐
 */
#define FAT_TEST_MOUNT_POINT    "/system"
#define FAT_TEST_PART_NAME      "flashp0"
#define FAT_TEST_DISK_SIZE      (256 * 1024)
#define FAT_TEST_SECTOR_SIZE    512

int FatTestDiskSetup(void);
int FatTestDiskTeardown(void);
void FatTestDiskSetFailAt(int nth);
void FatTestDiskClearFail(void);

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */

#endif /* __FATFS_TEST_DISK_H */
