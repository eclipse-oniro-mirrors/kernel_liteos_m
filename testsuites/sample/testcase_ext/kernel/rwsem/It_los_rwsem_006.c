/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 *    of conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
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


#include "It_los_rwsem.h"

#ifdef LOSCFG_BASE_IPC_RWSEM

/* 用例简要描述: PendRead 越界 INVALID 与写持有下 2tick 超时 TIMEOUT */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 rwsemHandle;

    ret = LOS_RwsemCreate(&rwsemHandle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* F-Inv: 越界句柄 PendRead -> INVALID */
    ret = LOS_RwsemPendRead((UINT32)LOSCFG_BASE_IPC_RWSEM_LIMIT, LOS_WAIT_FOREVER);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_RWSEM_INVALID, ret, EXIT);

    /* F-Inv: 写持有(count=-1)下读 2 tick 超时 -> RWSEM_TIMEOUT */
    ret = LOS_RwsemPendWrite(rwsemHandle, LOS_WAIT_FOREVER);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    ret = LOS_RwsemPendRead(rwsemHandle, 2); /* 2, timeout ticks */
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_RWSEM_TIMEOUT, ret, EXIT);

    ret = LOS_RwsemPostWrite(rwsemHandle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    /* 资源回收: 正常路径此前直接 return, Create 的句柄从未删除——每轮漏 1 个,
     * 池(LOSCFG_BASE_IPC_RWSEM_LIMIT=6)按轮耗尽, 轮 5 起 Rwsem001~017 全家
     * Create 得 ALL_BUSY(2026-11-24 循环实测 + [PoolJump] 探针点名)。 */
    ret = LOS_RwsemDelete(rwsemHandle);
    ICUNIT_GOTO_EQUAL(ret, LOS_OK, ret, EXIT);

    return LOS_OK;

EXIT:
    (VOID)LOS_RwsemDelete(rwsemHandle);
    return LOS_OK;
}
#endif /* LOSCFG_BASE_IPC_RWSEM */

VOID ItLosRwsem006(VOID)
{
#ifdef LOSCFG_BASE_IPC_RWSEM
    TEST_ADD_CASE("ItLosRwsem006", Testcase, TEST_LOS, TEST_FN_KERNEL_RWSEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
