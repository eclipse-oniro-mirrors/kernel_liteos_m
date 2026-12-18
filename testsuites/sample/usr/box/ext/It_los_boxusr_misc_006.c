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

#include "It_los_boxA_usr_ext_util.h"
#include "boxes_conf.h"
#if (LOSCFG_TEST_BOX_USR_EXT == 1)

static const CHAR g_extMisc006RoText[] = "ext misc006: rodata uart puts\n";

#define EXT_MISC006_KERNEL_FLASH  0x08000000U

/* 用例简要描述: UartPuts outputs a readable string and silently drops unreadable buffers */

static UINT32 Misc006Case(VOID)
{
    CHAR text[] = "ext misc006: data uart puts\n";

    UartPuts(text, (UINT32)(sizeof(text) - 1U), TRUE);
    UartPuts(g_extMisc006RoText, (UINT32)(sizeof(g_extMisc006RoText) - 1U), FALSE);

    UartPuts(NULL, 4U, TRUE);
    UartPuts((const CHAR *)(UINTPTR)EXT_MISC006_KERNEL_FLASH, 4U, TRUE);
    UartPuts((const CHAR *)(UINTPTR)(BOXA_DATA_END + 64U), 4U, TRUE);
    UartPuts(text, 0U, TRUE);
    return LOS_OK;
}

VOID ItLosBoxUsrMisc006(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrMisc006", Misc006Case, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
#endif
