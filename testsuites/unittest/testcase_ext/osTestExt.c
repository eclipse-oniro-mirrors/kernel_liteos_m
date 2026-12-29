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
/*
 * Extension-suite entry points. Each one mirrors a baseline entry function of the
 * same name and calls only the suites that are not part of the LINUX baseline.
 * osTest.c calls them under LOSCFG_TEST_SUITE_EXTENSION.
 */
#include "osTest.h"

extern VOID PosixBsearchFuncTest(VOID);
extern VOID PosixCtypeFuncTestExt(VOID);
extern VOID PosixIoPollFuncTest(VOID);
extern VOID PosixIsxdigitFuncTestExt(VOID);
extern VOID PosixLibcClosureFuncTest(VOID);
extern VOID PosixLibcEdgeFuncTest(VOID);
extern VOID PosixLibcExtendFuncTest(VOID);
extern VOID PosixLocaleFuncTest(VOID);
extern VOID PosixMathFuncTestExt(VOID);
extern VOID PosixMathLogFuncTest(VOID);
extern VOID PosixMathLowBranchFuncTest(VOID);
extern VOID PosixMathRoundFuncTest(VOID);
extern VOID PosixMbStateFuncTest(VOID);
extern VOID PosixMqueueFuncTestExt(VOID);
extern VOID PosixPthreadMgmtFuncTest(VOID);
extern VOID PosixPthreadRwlockTrySharedFuncTest(VOID);
extern VOID PosixSemaphoreFuncTestExt(VOID);
extern VOID PosixStdioErrpathFuncTest(VOID);
extern VOID PosixStdioFuncTest(VOID);
extern VOID PosixStdlibMultibyteFuncTest(VOID);
extern VOID PosixStdlibRandomStateFuncTest(VOID);
extern VOID PosixStdlibStrtodFuncTest(VOID);
extern VOID PosixStdlibStrtolFuncTestExt(VOID);
extern VOID PosixStdlibStrtoulFuncTestExt(VOID);
extern VOID PosixStdlibStrtoullFuncTestExt(VOID);
extern VOID PosixStreamCtrlFuncTest(VOID);
extern VOID PosixStringFuncTest03Ext(VOID);
extern VOID PosixStringMemTest03Ext(VOID);
extern VOID PosixTimeFuncTestExt(VOID);
extern VOID PosixTolowerFuncTestExt(VOID);
extern VOID PosixToupperFuncTestExt(VOID);
extern VOID PosixFsAccessTestExt(VOID);
extern VOID PosixFsLfsDirectTest(VOID);
extern VOID PosixFsLfsRamTest(VOID);
extern VOID PosixFsLfsTest(VOID);
extern VOID PosixFsLstatTest(VOID);
extern VOID PosixFsMountTest(VOID);
extern VOID PosixFsReadvTest(VOID);
extern VOID PosixFsVfsTest(VOID);
extern VOID PosixFsWritevTest(VOID);
extern VOID KernelVerifyFuncTest(VOID);
extern VOID MathFuncTestExt(VOID);
extern VOID PosixFsFuncTestExt(VOID);
extern int TestFsVolumeEnsure(void);
extern int TestFsVolumeRelease(void);
extern VOID MathFPUTest(VOID);

void ItSuitePosixUnittestExt(void)
{
    PosixPthreadRwlockTrySharedFuncTest();
#ifdef LOSCFG_POSIX_PIPE_API
    PosixIoPollFuncTest();
#endif
    PosixCtypeFuncTestExt();
    PosixIsxdigitFuncTestExt();
    PosixTolowerFuncTestExt();
    PosixStdlibStrtodFuncTest();
    PosixLocaleFuncTest();
    PosixToupperFuncTestExt();
#if !defined(LOSCFG_ARCH_FPU_DISABLE)
    PosixMathFuncTestExt();
    PosixMathRoundFuncTest();
    PosixMathLogFuncTest();
    PosixMathLowBranchFuncTest();
#endif
    PosixMqueueFuncTestExt();
    PosixStdlibStrtolFuncTestExt();
    PosixStdlibStrtoulFuncTestExt();
    PosixStdlibStrtoullFuncTestExt();
    PosixStdlibMultibyteFuncTest();
    PosixStdlibRandomStateFuncTest();
#ifdef LOSCFG_POSIX_FS_API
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
    PosixStringMemTest03Ext();
    PosixStringFuncTest03Ext();
#if (LOS_KERNEL_TEST_FULL == 1)
    PosixSemaphoreFuncTestExt();
    PosixTimeFuncTestExt();
#endif
#if (defined(LOSCFG_SUPPORT_LITTLEFS) || defined(LOSCFG_SUPPORT_FATFS))
    PosixFsFuncTestExt();
#endif
}


void PosixFsFuncTestExt(void)
{
    /* 自建自销 RAM 盘的套件先于 TEST_ROOT 卷挂载执行: gcov 构建下系统堆紧张
     * (hi3322 实测约 110KB), 根卷挂载占用约 50KB 后剩余最大空闲块不足 32KB,
     * 排在其后会因申请 RAM 盘失败而整族跳过; LfsRamUmountRoot 用例执行前自行
     * 回挂根卷, 不依赖本处的挂载时序 */
    PosixFsLfsDirectTest();
#if !defined(LOSCFG_PLATFORM_WS63_M)
    PosixFsLfsRamTest();
#endif
    if (TestFsVolumeEnsure() != 0) {
        dprintf("PosixFsFuncTestExt: TEST_ROOT volume unavailable, skip\n");
        return;
    }
    PosixFsAccessTestExt();
    PosixFsLstatTest();
    PosixFsReadvTest();
    PosixFsWritevTest();
    PosixFsMountTest();
    PosixFsLfsTest();
    PosixFsVfsTest();
    (void)TestFsVolumeRelease();
}


void XtsTestSuiteExt(void)
{
    KernelVerifyFuncTest();
#if !defined(LOSCFG_ARCH_FPU_DISABLE)
    MathFuncTestExt();
#endif
}


void MathFuncTestExt(void)
{
#if !defined(LOSCFG_ARCH_FPU_DISABLE)
    MathFPUTest();
#endif
}
