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

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#if defined(LOSCFG_SUPPORT_FATFS) && defined(LOSCFG_FS_VFS)

/* FATFS 适配套件: RAM 盘自持接线(注册 g_diskDrv/fdisk/格式化/挂载 /fat),
 * 套件级一次挂载, 用例内 GOTO 清理自身文件; 012/014 自带恢复 */
VOID ItSuiteFatfs(VOID)
{
    if (FatTestDiskSetup() == 0) {
        ItLosFatfs001();
        ItLosFatfs002();
        ItLosFatfs003();
        ItLosFatfs004();
        ItLosFatfs005();
        ItLosFatfs006();
        ItLosFatfs007();
        ItLosFatfs008();
        ItLosFatfs009();
        ItLosFatfs010();
        ItLosFatfs011();
        ItLosFatfs012();
        ItLosFatfs013();
        ItLosFatfs014();
        ItLosFatfs015();
        ItLosFatfs016();
        ItLosFatfs017();
        ItLosFatfs018();
        ItLosFatfs019();
        ItLosFatfs020();
        ItLosFatfs021();
        ItLosFatfs022();
        ItLosFatfs023();
        if (FatTestDiskTeardown() != 0) {
            dprintf("ItSuiteFatfs: FatTestDiskTeardown failed\n");
            ICunitSaveErr(__LINE__, (iiUINT32)LOS_NOK);
        }
    } else {
        dprintf("ItSuiteFatfs: FatTestDiskSetup failed, skip all\n");
        ICunitSaveErr(__LINE__, (iiUINT32)LOS_NOK);
    }
}

#endif

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
