/*
 * Copyright (c) 2022-2022 Huawei Device Co., Ltd. All rights reserved.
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

#include "posix_test.h"
extern void PosixPthreadRwlockTrySharedFuncTest(void);
#ifdef LOSCFG_POSIX_PIPE_API
extern void PosixIoPollFuncTest(void);
#endif
#if (LOSCFG_FS_YAFFS == 1)
extern VOID PosixFsYaffsTest(VOID);
#endif
extern void PosixStdlibStrtodFuncTest(void);
extern void PosixLocaleFuncTest(void);
void ItSuitePosixUnittest(void)
{
    PosixPthreadRwlockTrySharedFuncTest();
#ifdef LOSCFG_POSIX_PIPE_API
    PosixIoPollFuncTest();
#endif
    PosixCtypeFuncTest();
    PosixIsdigitFuncTest();
    PosixIslowerFuncTest();
    PosixIsxdigitFuncTest();
    PosixTolowerFuncTest();
    PosixStdlibStrtodFuncTest();
    PosixLocaleFuncTest();
    PosixToupperFuncTest();
    PosixStrerrorTest();
#if !defined(LOSCFG_ARCH_FPU_DISABLE)
    PosixMathFuncTest();
    PosixMathRoundFuncTest();
    PosixMathLogFuncTest();
    PosixMathLowBranchFuncTest();
#endif
    PosixMqueueFuncTest();
    PosixStdargFuncTest();
    PosixStdlibAtoiFuncTest();
    PosixStdlibAtolFuncTest();
    PosixStdlibAtollFuncTest();
    PosixStdlibStrtolFuncTest();
    PosixStdlibStrtoulFuncTest();
    PosixStdlibStrtoullFuncTest();
    PosixStdlibMultibyteFuncTest();
    PosixStdlibRandomStateFuncTest();
#if (LOSCFG_POSIX_FS_API == 1)
    PosixStdioFuncTest();
#endif
    PosixStreamCtrlFuncTest();
    PosixStdioErrpathFuncTest();
    PosixPthreadMgmtFuncTest();
    PosixBsearchFuncTest();
    PosixMbStateFuncTest();
    PosixLibcEdgeFuncTest();
    PosixLibcClosureFuncTest();
    PosixLibcExtendFuncTest();
    PosixStringMemTest03();
    PosixStringStrchrTest();
    PosixStringFuncTest02();
    PosixStringStrcasecmpFuncTest();
    PosixStringFuncTest03();
    PosixStringStrstrTest();
#if (LOS_KERNEL_TEST_FULL == 1)
    PosixSemaphoreFuncTest();
    PosixTimeFuncTest();
#endif
#if (LOSCFG_SUPPORT_LITTLEFS == 1 || LOSCFG_SUPPORT_FATFS == 1)
    PosixFsFuncTest();
#endif
    /* PosixFsYaffsTest 已移至 osTest.c 全套件末尾执行：其专用池自 Ensure 起
     * 常驻到复位，放在 ItSuitePosixUnittest 内会饿死其后 CMSIS/XTS 的线程栈分配。 */
}

