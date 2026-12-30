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
#include "los_ld_elflib.h"
#include "It_los_dynload.h"


extern const UINT8 _binary_reloc_o_start[];
extern const UINT8 _binary_reloc_o_end[];

/* Summary: ModuleUnload(sameHandle); expects OK, handle!=NULL. */
STATIC UINT32 TestCase(VOID)
{
    VOID *handle = NULL;
    VOID *sameHandle = NULL;
    INT32 *(*fnTargetAddr)(VOID) = NULL;
    INT32 ret;

    handle = LOS_MemLoad("refcnt_mem", strlen("refcnt_mem"), (const CHAR *)_binary_reloc_o_start,
                         (UINT32)(_binary_reloc_o_end - _binary_reloc_o_start));
    ICUNIT_GOTO_NOT_EQUAL(handle, NULL, handle, EXIT);

    sameHandle = LOS_MemLoad("refcnt_mem", strlen("refcnt_mem"), (const CHAR *)_binary_reloc_o_start,
                             (UINT32)(_binary_reloc_o_end - _binary_reloc_o_start));
    ICUNIT_GOTO_EQUAL(sameHandle, handle, sameHandle, EXIT);

    ret = LOS_ModuleUnload(sameHandle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    sameHandle = NULL;
    fnTargetAddr = (INT32 *(*)(VOID))LOS_FindSymByName(handle, "reloc_target_addr");
    ICUNIT_GOTO_NOT_EQUAL(fnTargetAddr, NULL, fnTargetAddr, EXIT);

    ret = LOS_ModuleUnload(handle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);
    handle = NULL;

    return LOS_OK;

EXIT:
    if (sameHandle != NULL) {
        (VOID)LOS_ModuleUnload(sameHandle);
    }
    if (handle != NULL) {
        (VOID)LOS_ModuleUnload(handle);
    }
    return LOS_OK;
}

VOID ItLosDynload018(VOID)
{
    TEST_ADD_CASE("ItLosDynload018", TestCase, TEST_LOS, TEST_FN_KERNELEXT_DYNLINK, TEST_LEVEL1, TEST_FUNCTION);
}
