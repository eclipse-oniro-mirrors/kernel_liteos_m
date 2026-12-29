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
#include "fatfs_test_disk.h"
#include <errno.h>
#include <securec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>

#define FAT_TEST_VOL_START_SEC  63
#define FAT_TEST_VOL_SECS       (FAT_TEST_DISK_SIZE / FAT_TEST_SECTOR_SIZE - FAT_TEST_VOL_START_SEC)
#define FAT_TEST_FAT_SECS       2
#define FAT_TEST_ROOT_SECS      32

/* FAT12/16 BPB 标准偏移 */
#define VBR_OEM_NAME        3
#define VBR_BYTS_PER_SEC    11
#define VBR_SEC_PER_CLUS    13
#define VBR_RSVD_SEC_CNT    14
#define VBR_NUM_FATS        16
#define VBR_ROOT_ENT_CNT    17
#define VBR_TOT_SEC16       19
#define VBR_MEDIA           21
#define VBR_FAT_SZ16        22
#define VBR_SEC_PER_TRK     24
#define VBR_NUM_HEADS       26
#define VBR_HIDD_SEC        28
#define VBR_TOT_SEC32       32
#define VBR_DRV_NUM         36
#define VBR_BOOT_SIG        38
#define VBR_VOL_ID          39
#define VBR_VOL_LAB         43
#define VBR_FIL_SYS_TYPE    54
#define VBR_55AA            510

static BYTE *g_fatDiskMem = NULL;
static volatile int g_fatDiskWriteCount = 0;
static volatile int g_fatDiskFailAt = -1;
static const DiskioDrvTypeDef *g_fatDiskBakDrv = NULL;
static uint8_t g_fatDiskBakLun = 0;
static uint8_t g_fatDiskBakInit = 0;
static uint8_t g_fatDiskBakNbr = 0;

static DSTATUS FatDiskInitialize(BYTE pdrv)
{
    (void)pdrv;
    if (g_fatDiskMem == NULL) {
        g_fatDiskMem = (BYTE *)malloc(FAT_TEST_DISK_SIZE);
        if (g_fatDiskMem == NULL) {
            return RES_ERROR;
        }
    }
    return RES_OK;
}

static DSTATUS FatDiskStatus(BYTE pdrv)
{
    (void)pdrv;
    return RES_OK;
}

static DSTATUS FatDiskRead(BYTE pdrv, BYTE *buf, DWORD sec, UINT cnt)
{
    (void)pdrv;
    if ((buf == NULL) || (g_fatDiskMem == NULL) ||
        ((sec + cnt) > (FAT_TEST_DISK_SIZE / FAT_TEST_SECTOR_SIZE))) {
        return RES_PARERR;
    }
    (void)memcpy_s(buf, cnt * FAT_TEST_SECTOR_SIZE,
                   g_fatDiskMem + (UINT)sec * FAT_TEST_SECTOR_SIZE, cnt * FAT_TEST_SECTOR_SIZE);
    return RES_OK;
}

static DSTATUS FatDiskWrite(BYTE pdrv, const BYTE *buf, DWORD sec, UINT cnt)
{
    (void)pdrv;
    if ((buf == NULL) || (g_fatDiskMem == NULL) ||
        ((sec + cnt) > (FAT_TEST_DISK_SIZE / FAT_TEST_SECTOR_SIZE))) {
        return RES_PARERR;
    }
    if ((g_fatDiskFailAt >= 0) && (g_fatDiskWriteCount++ == g_fatDiskFailAt)) {
        return RES_ERROR;
    }
    (void)memcpy_s(g_fatDiskMem + (UINT)sec * FAT_TEST_SECTOR_SIZE, cnt * FAT_TEST_SECTOR_SIZE,
                   buf, cnt * FAT_TEST_SECTOR_SIZE);
    return RES_OK;
}

static DSTATUS FatDiskIoctl(BYTE pdrv, BYTE cmd, void *buf)
{
    (void)pdrv;
    switch (cmd) {
        case CTRL_SYNC:
            break;
        case GET_SECTOR_COUNT:
            (*(DWORD *)buf) = FAT_TEST_DISK_SIZE / FAT_TEST_SECTOR_SIZE;
            break;
        case GET_SECTOR_SIZE:
            (*(WORD *)buf) = FAT_TEST_SECTOR_SIZE;
            break;
        case GET_BLOCK_SIZE:
            (*(DWORD *)buf) = 1;
            break;
        default:
            break;
    }
    return RES_OK;
}

static DiskioDrvTypeDef g_fatTestDrv = {
    FatDiskInitialize,
    FatDiskStatus,
    FatDiskRead,
    FatDiskWrite,
    FatDiskIoctl,
};

void FatTestDiskSetFailAt(int nth)
{
    g_fatDiskWriteCount = 0;
    g_fatDiskFailAt = nth;
}

void FatTestDiskClearFail(void)
{
    g_fatDiskFailAt = -1;
}

/* 直接按 FAT12 布局合成最小卷, fixture 不依赖 f_mkfs 路径; fdisk 走真实调用 */
static void FatTestDiskMakeVolume(void)
{
    BYTE *vbr = g_fatDiskMem + FAT_TEST_VOL_START_SEC * FAT_TEST_SECTOR_SIZE;
    BYTE *fat = g_fatDiskMem + (FAT_TEST_VOL_START_SEC + 1) * FAT_TEST_SECTOR_SIZE;

    vbr[0] = 0xEB;
    vbr[1] = 0xFE;
    vbr[2] = 0x90;
    (void)memcpy_s(vbr + VBR_OEM_NAME, 8, "MSDOS5.0", 8);
    st_word(vbr + VBR_BYTS_PER_SEC, FAT_TEST_SECTOR_SIZE);
    vbr[VBR_SEC_PER_CLUS] = 1;
    st_word(vbr + VBR_RSVD_SEC_CNT, 1);
    vbr[VBR_NUM_FATS] = 1;
    st_word(vbr + VBR_ROOT_ENT_CNT, 512);
    st_word(vbr + VBR_TOT_SEC16, (WORD)FAT_TEST_VOL_SECS);
    vbr[VBR_MEDIA] = 0xF8;
    st_word(vbr + VBR_FAT_SZ16, FAT_TEST_FAT_SECS);
    st_word(vbr + VBR_SEC_PER_TRK, 63);
    st_word(vbr + VBR_NUM_HEADS, 255);
    st_dword(vbr + VBR_HIDD_SEC, FAT_TEST_VOL_START_SEC);
    st_dword(vbr + VBR_TOT_SEC32, 0);
    vbr[VBR_DRV_NUM] = 0x80;
    vbr[VBR_BOOT_SIG] = 0x29;
    st_dword(vbr + VBR_VOL_ID, 0x20261126);
    (void)memcpy_s(vbr + VBR_VOL_LAB, 11, "NO NAME    ", 11);
    (void)memcpy_s(vbr + VBR_FIL_SYS_TYPE, 8, "FAT12   ", 8);
    st_word(vbr + VBR_55AA, 0xAA55);

    fat[0] = 0xF8;
    fat[1] = 0xFF;
    fat[2] = 0xFF;
}

/* 恢复被套件接管的 g_diskDrv[0] 槽位与盘计数, 建立失败/拆除路径统一调用 */
static void FatTestDiskRestoreDrv(void)
{
    g_diskDrv.drv[0] = g_fatDiskBakDrv;
    g_diskDrv.lun[0] = g_fatDiskBakLun;
    g_diskDrv.initialized[0] = g_fatDiskBakInit;
    g_diskDrv.nbr = g_fatDiskBakNbr;
}

int FatTestDiskSetup(void)
{
    int ret;
    int szTbl[1] = {100};

    if (g_fatDiskMem == NULL) {
        g_fatDiskMem = (BYTE *)malloc(FAT_TEST_DISK_SIZE);
        if (g_fatDiskMem == NULL) {
            return -1;
        }
    }
    (void)memset_s(g_fatDiskMem, FAT_TEST_DISK_SIZE, 0, FAT_TEST_DISK_SIZE);

    g_fatDiskBakDrv = g_diskDrv.drv[0];
    g_fatDiskBakLun = g_diskDrv.lun[0];
    g_fatDiskBakInit = g_diskDrv.initialized[0];
    g_fatDiskBakNbr = g_diskDrv.nbr;

    g_diskDrv.drv[0] = &g_fatTestDrv;
    g_diskDrv.lun[0] = 0;
    g_diskDrv.initialized[0] = 0;
    g_diskDrv.nbr = 1;

    ret = LOS_DiskPartition(FAT_TEST_PART_NAME, "vfat", szTbl, NULL, 1);
    if (ret != 0) {
        dprintf("FatTestDiskSetup: DiskPartition failed %d\n", ret);
        goto FAIL;
    }

    FatTestDiskMakeVolume();

    ret = mount(FAT_TEST_PART_NAME, FAT_TEST_MOUNT_POINT, "vfat", 0, NULL);
    if (ret != 0) {
        dprintf("FatTestDiskSetup: mount failed %d errno %d\n", ret, errno);
        goto FAIL;
    }
    return 0;

FAIL:
    FatTestDiskRestoreDrv();
    free(g_fatDiskMem);
    g_fatDiskMem = NULL;
    return -1;
}

int FatTestDiskTeardown(void)
{
    int ret;

    g_fatDiskFailAt = -1;

    ret = umount(FAT_TEST_MOUNT_POINT);
    if (ret != 0) {
        dprintf("FatTestDiskTeardown: umount failed %d errno %d\n", ret, errno);
    }

    /* 无论卸载结果如何, 都恢复驱动槽位并释放 RAM 盘内存 */
    FatTestDiskRestoreDrv();
    if (g_fatDiskMem != NULL) {
        free(g_fatDiskMem);
        g_fatDiskMem = NULL;
    }
    return ret;
}
