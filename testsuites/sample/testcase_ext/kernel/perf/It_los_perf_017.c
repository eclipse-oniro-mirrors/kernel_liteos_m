/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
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
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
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
#include "It_los_perf.h"

#if defined(LOSCFG_PERF_HW_PMU) && defined(LOSCFG_SHELL_LK)
#include "shcmd.h"

/* Dispatch a registered CMD_TYPE_EX command without arguments, the way the shell does. */
static UINT32 PerfTestShellExec(const CHAR *cmdKey)
{
    CmdParsed cmdParsed;
    UINT32 i;

    (VOID)memset(&cmdParsed, 0, sizeof(cmdParsed));
    cmdParsed.cmdType = CMD_TYPE_EX;
    for (i = 0; (i + 1 < sizeof(cmdParsed.cmdKeyword)) && (cmdKey[i] != '\0'); i++) {
        cmdParsed.cmdKeyword[i] = cmdKey[i];
    }
    return OsCmdExec(&cmdParsed, NULL);
}

/*
 * @tc.name      ItLosPerf017
 * @tc.desc      verify the perfstart / perfstop / perfdump shell commands of the hardware
 *               PMU on the wearable board: perfstart runs a started hardware sampling session, perfstop
 *               stops it and leaves a hardware section header, perfdump dumps the data and
 *               deinitialises the module, perfdump without a session is harmless
 * @tc.coverage interface: perf_hw_shellcmd.c OsPerfHwPmuStart / OsPerfDataDump
 */
static UINT32 Testcase(VOID)
{
    const UINT32 sampleType = PERF_RECORD_IP | PERF_RECORD_CALLCHAIN | PERF_RECORD_CPU;
    UINT32 len;
    UINT32 ret;
    PerfConfigAttr attr = PerfTestSwAttr(PERF_COUNT_SW_TASK_SWITCH, 1, TRUE, PERF_RECORD_TID);

    /* the commands own their LOS_PerfInit session: start from PERF_UNINIT */
    PerfTestReset();

    /* F-Pos: perfstart inits, configures the hardware events and starts sampling */
    (VOID)PerfTestShellExec("perfstart");
    ret = LOS_PerfConfig(&attr);
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_STATUS_INVALID, ret, EXIT); /* refused while STARTED */

    /* F-Pos: perfstop ends the session, the hardware section header is buffered */
    (VOID)PerfTestShellExec("perfstop");
    len = LOS_PerfDataRead(g_perfTestRead, sizeof(g_perfTestRead));
    ICUNIT_GOTO_WITHIN_EQUAL(len, PERF_TEST_HDR_SIZE, PERF_TEST_BUF_SIZE, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead), PERF_DATA_MAGIC_WORD, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + sizeof(UINT32)), PERF_EVENT_TYPE_HW, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + 3 * sizeof(UINT32)), sampleType, len, EXIT);
    ICUNIT_GOTO_EQUAL(PerfTestGet32(g_perfTestRead + 4 * sizeof(UINT32)), 0, len, EXIT); /* section 0 */

    /* F-Pos: perfdump releases the session, a deinit afterwards is refused */
    (VOID)PerfTestShellExec("perfdump");
    ret = LOS_PerfDeinit();
    ICUNIT_GOTO_EQUAL(ret, LOS_ERRNO_PERF_STATUS_INVALID, ret, EXIT);

    /* F-Inv: perfdump without a session is harmless */
    (VOID)PerfTestShellExec("perfdump");
    len = PerfTestRead();
    ICUNIT_GOTO_EQUAL(len, 0, len, EXIT);

    /* F-Inv: an unknown command is reported, nothing is dispatched */
    ret = PerfTestShellExec("perfnosuchcmd");
    ICUNIT_GOTO_EQUAL(ret, (UINT32)OS_ERROR, ret, EXIT);

EXIT:
    PerfTestReset();
    return LOS_OK;
}

VOID ItLosPerf017(VOID)
{
    TEST_ADD_CASE("ItLosPerf017", Testcase, TEST_LOS, TEST_FN_KERNELEXT_PERF, TEST_LEVEL1, TEST_FUNCTION);
}

#else

VOID ItLosPerf017(VOID)
{
}

#endif /* LOSCFG_PERF_HW_PMU && LOSCFG_SHELL_LK */
