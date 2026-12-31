/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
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

#include "osTest.h"
#include "It_los_mem.h"

#if (LOS_KERNEL_TEST_MANUAL == 1) && defined(LOSCFG_KERNEL_MEM_BESTFIT)
/* Summary: MemAlloc/MemIntegrityCheck(g_memPool); expects LOS_NOK, mem!=NULL. */
static UINT32 Testcase(VOID)
{
    UINT32 ret;
    VOID *mem = NULL;

    MemStart();
    MemInit();

    mem = LOS_MemAlloc(g_memPool, 0x100);
    ICUNIT_GOTO_NOT_EQUAL(mem, NULL, mem, EXIT);

    *((volatile UINT32 *)((UINTPTR)mem - sizeof(UINT32))) &= ~0x80000000U;

    ret = LOS_MemIntegrityCheck(g_memPool);
    ICUNIT_GOTO_EQUAL(ret, LOS_NOK, ret, EXIT);

EXIT:
    MemFree();
    MemEnd();
    return LOS_OK;
}
#endif /* (LOS_KERNEL_TEST_MANUAL == 1) && defined(LOSCFG_KERNEL_MEM_BESTFIT) */

/**
 * @ingroup TEST_FN_KERNEL_DYNMEM
 * @par TestCase_Number
 * ItLosMem315
 * @par TestCase_TestCase_Type
 * Destructive function test (MANUAL only)
 * @brief Test interface LOS_MemIntegrityCheck heap-corruption dump chain
 * @par TestCase_Pretreatment_Condition
 * LOS_KERNEL_TEST_MANUAL=1 + bestfit memory (the board).
 * @par TestCase_Test_Steps
 * step1: MemInit a dedicated pool, LOS_MemAlloc one block
 * step2: clear the USED flag in the node sizeAndFlag word (ptr - 4)
 * step3: call LOS_MemIntegrityCheck(pool)
 * @par TestCase_Expected_Result
 * 1. EXCINFO_PRINT_ERR banner "memory check error" printed
 * 2. broken-node hex dump via OsDumpMemByte (los_misc.c) printed
 * 3. task info + backtrace printed, then LOS_Panic -> ArchTaskExit,
 *    board resets by watchdog (~10s) - suite does NOT continue
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * false
 * @par TestCase_Remark
 * DESTRUCTIVE/NON-RETURNING: covers los_misc.c DumpByte/OsDumpMemByte and
 * los_exc.c WriteExcInfoToBuf/WriteExcBufVa guard + los_printf.c UartVprintf
 * (via EXCINFO_PANIC -> LOS_Panic). Only for manual runs (watchdog reboot).
 */
VOID ItLosMem315(void)
{
#if (LOS_KERNEL_TEST_MANUAL == 1) && defined(LOSCFG_KERNEL_MEM_BESTFIT)
    TEST_ADD_CASE("ItLosMem315", Testcase, TEST_LOS, TEST_FN_KERNEL_DYNMEM, TEST_LEVEL1, TEST_FUNCTION);
#endif
}
