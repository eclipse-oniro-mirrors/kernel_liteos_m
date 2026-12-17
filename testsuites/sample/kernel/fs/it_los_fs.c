/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted under the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 * conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO
 * EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/* Suite collector: FsStart brings the storage up (spi NOR init + littlefs
 * mount, formatting a blank chip once), the case bodies live in
 * It_los_fs_00x.c. With VFS/littlefs off the suite is an empty shell -
 * plain test builds (QEMU, no flash device) keep the registration call
 * but register nothing. */

#include "It_los_fs.h"

#if defined(LOSCFG_FS_VFS) && defined(LOSCFG_FS_LITTLEFS)

static VOID FsStart(VOID)
{
#if IT_FS_BOARD_STORAGE
    if (spi_flash_init() != 0) {
        PRINT_ERR("fs suite: spi flash init FAILED\n");
        return;
    }
    if (SpiFlashLittlefsMount() != 0) {
        PRINT_ERR("fs suite: no valid littlefs volume, formatting (first run)\n");
        if ((SpiFlashLittlefsFormat() != 0) || (SpiFlashLittlefsMount() != 0)) {
            PRINT_ERR("fs suite: mount FAILED\n");
            return;
        }
    }
#endif
    (VOID)mkdir(IT_FS_DIR, 0777);
}

VOID ItSuiteLosFs(VOID)
{
    FsStart();
    ItLosFs001();
    ItLosFs002();
    ItLosFs003();
    ItLosFs004();
#if IT_FS_BOARD_STORAGE
    ItLosFs005();
#endif
}

#else

/* fs off: empty shell, matches the per-case guards. */
VOID ItSuiteLosFs(VOID)
{
}

#endif /* LOSCFG_FS_VFS && LOSCFG_FS_LITTLEFS */
