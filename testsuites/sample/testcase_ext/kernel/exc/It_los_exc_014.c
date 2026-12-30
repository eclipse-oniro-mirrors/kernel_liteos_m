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

#include "it_los_exc.h"
#include "los_debug.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif /* __cplusplus */
#endif /* __cplusplus */

#ifdef LOSCFG_PLATFORM_EXC
/* OsExcRegister prototype lives only in los_exc_info.c (no header decl) */
extern VOID OsExcRegister(ExcInfoType type, EXC_INFO_SAVE_CALLBACK func, VOID *arg);

extern VOID *g_excContent;
extern UINT8 g_excMsgArray[];

static EXC_CONTEXT_TYPE g_exc014Ctx;

static UINT32 Exc014SaveCb(UINT32 type, VOID *arg)
{
    (VOID)type;
    (VOID)arg;
    return LOS_OK;
}

/* Summary: OsDoExcHook/OsExcRegister(EXC_INTERRUPT); expects totalLen=MAX_EXC_MEM_SIZE. */
static UINT32 Testcase(VOID)
{
    EXC_CONTEXT_TYPE *origCtx = g_excInfo.context;
    UINT32 totalLen;

    g_excInfo.context = &g_exc014Ctx;

    OsDoExcHook(EXC_INTERRUPT);

    totalLen = *(volatile UINT32 *)g_excMsgArray;
    ICUNIT_GOTO_EQUAL(totalLen, MAX_EXC_MEM_SIZE, totalLen, EXIT);

    OsExcRegister(OS_EXC_TYPE_MAX, Exc014SaveCb, NULL);
    OsExcRegister(OS_EXC_TYPE_TSK, NULL, NULL);

    OsDoExcHook(EXC_INTERRUPT);
    totalLen = *(volatile UINT32 *)g_excMsgArray;
    ICUNIT_GOTO_EQUAL(totalLen, MAX_EXC_MEM_SIZE, totalLen, EXIT);

EXIT:
    g_excInfo.context = origCtx;
    return LOS_OK;
}
#endif /* LOSCFG_PLATFORM_EXC */

/**
 * @ingroup TEST_FN_KERNELEXT_EXCHOOK
 * @par TestCase_Number
 * ItLosExc014
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Non-destructive interrupt-exc dump chain via OsDoExcHook + OsExcRegister rejects
 * @par TestCase_Pretreatment_Condition
 * LOSCFG_PLATFORM_EXC enabled (the board); It_los_exc_011 direct-call precedent.
 * @par TestCase_Test_Steps
 * step1: save g_excInfo.context, point context to a static buffer so that
 *        OsExcContentGet's two memcpy_s both reach their targets.
 * step2: OsDoExcHook(EXC_INTERRUPT) triggers the startup-registered OsExcMsgDump:
 *        the 6-function dump chain writes g_excMsgArray only, no real fault.
 * step3: assert first-field totalLen == MAX_EXC_MEM_SIZE (los_exc_info.c:287).
 * step4: OsExcRegister with out-of-range type / NULL func -> PRINT_ERR reject
 *        (los_exc_info.c:266-267).
 * step5: trigger dump again WITHOUT manually resetting g_excContent: verifies the
 *        OsExcMsgDump entry-point cursor reset fix - second dump must not overflow
 *        g_excMsgArray and totalLen must stay correct -> g_excArray unpolluted.
 * step6: restore g_excInfo.context only (cursor now reset by the kernel).
 * @par TestCase_Expected_Result
 * 1.no crash, dump chain completes in-task.
 * 2.totalLen field correct after each dump, including the second dump that
 *   relies on the kernel-side cursor reset (no manual reset in the case).
 * 3.rejected registrations do not alter the dump output.
 * @par TestCase_Level
 * Level 1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * Verifies the fix for OsExcMsgDump not resetting g_excContent: the dump entry
 * now resets the cursor to g_excMsgArray, so a second dump no longer writes past
 * g_excMsgArray + MAX_EXC_MEM_SIZE. The case no longer saves/restores the cursor.
 */
VOID ItLosExc014(VOID)
{
#ifdef LOSCFG_PLATFORM_EXC
    TEST_ADD_CASE("ItLosExc014", Testcase, TEST_LOS, TEST_FN_KERNELEXT_EXCHOOK, TEST_LEVEL1, TEST_FUNCTION);
#endif
}

#ifdef __cplusplus
#if __cplusplus
}
#endif /* __cplusplus */
#endif /* __cplusplus */
