/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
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

#include "It_los_shell.h"
#include "shcmd.h"
#include <time.h>
#include <sys/time.h>

#ifdef LOSCFG_SHELL

#define SHELL039_DATE_ERR (-1)
#define SHELL039_FMT_BUF_LEN 320 /* 320: 超过 SHOW_MAX_LEN 的格式串缓冲 */
#define SHELL039_FMT_PAD_LEN 300 /* 300: 填充字符数, 使格式化结果超过 SHOW_MAX_LEN */
#define SHELL039_VALID_CNT 4     /* 4: 合法的时间设置格式数 */
#define SHELL039_TIME_BUF_LEN 16

/* 先执行全部输入并记录结果, 恢复系统时间后再统一断言: 断言失败会提前返回, 不能让恢复动作留在断言之后 */
static INT32 g_date039ValidRet[SHELL039_VALID_CNT];
static INT32 g_date039YearRet;
static INT32 g_date039OverflowRet;
static INT32 g_date039DayRet;
static INT32 g_date039FmtShortRet;
static INT32 g_date039FmtLongRet;
static INT32 g_date039BadArgRet;
static INT32 g_date039RestoreDateRet;
static INT32 g_date039RestoreTimeRet;

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 loop;
    struct timeval tvSave;
    time_t timeSave;
    struct tm *tmSave = NULL;
    CHAR dateStr[SHELL039_TIME_BUF_LEN] = {0};
    CHAR timeStr[SHELL039_TIME_BUF_LEN] = {0};
    CHAR fmtBuf[SHELL039_FMT_BUF_LEN] = {0};
    const CHAR *argvSet[3] = {"date", "-s", NULL};
    const CHAR *validTime[SHELL039_VALID_CNT] = {"12:30:45", "12:30", "06/15", "2026/06"};
    const CHAR *argvFmtShort[2] = {"date", "+"};
    const CHAR *argvFmtLong[2] = {"date", fmtBuf};
    const CHAR *argvBadArg[2] = {"date", "foo"};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    ret = (UINT32)gettimeofday(&tvSave, NULL);
    ICUNIT_ASSERT_EQUAL(ret, 0, ret);
    timeSave = (time_t)tvSave.tv_sec;
    tmSave = localtime(&timeSave);
    ICUNIT_ASSERT_EQUAL(tmSave != NULL, 1, 0);
    (VOID)strftime(dateStr, sizeof(dateStr), "%Y%m%d", tmSave);
    (VOID)strftime(timeStr, sizeof(timeStr), "%H:%M:%S", tmSave);

    /* F-Pos: 四种合法的 -s 格式均设置成功; 先设月日再设年月, 保证 6 月的日不越界 */
    for (loop = 0; loop < SHELL039_VALID_CNT; loop++) {
        argvSet[2] = validTime[loop];
        g_date039ValidRet[loop] = OsShellCmdDate(3, argvSet); /* 3:count of parameters */
    }

    /* F-Neg: 年份早于 1970 */
    argvSet[2] = "1969/01/01";
    g_date039YearRet = OsShellCmdDate(3, argvSet); /* 3:count of parameters */

    /* F-Neg: 年份超出 time_t 的表示范围(2038 年之后), mktime 失败 */
    argvSet[2] = "2099/01/01";
    g_date039OverflowRet = OsShellCmdDate(3, argvSet); /* 3:count of parameters */

    /* F-Neg: 月中日期非法(2 月 30 日) */
    argvSet[2] = "2026/02/30";
    g_date039DayRet = OsShellCmdDate(3, argvSet); /* 3:count of parameters */

    /* F-Neg: 格式串过短 */
    g_date039FmtShortRet = OsShellCmdDate(2, argvFmtShort); /* 2:count of parameters */

    /* F-Neg: 格式化结果超过缓冲长度, strftime 失败 */
    fmtBuf[0] = '+';
    (VOID)memset_s(fmtBuf + 1, SHELL039_FMT_BUF_LEN - 1, 'A', SHELL039_FMT_PAD_LEN);
    g_date039FmtLongRet = OsShellCmdDate(2, argvFmtLong); /* 2:count of parameters */

    /* F-Neg: 无法识别的参数, 打印用法并返回 DATE_OK */
    g_date039BadArgRet = OsShellCmdDate(2, argvBadArg); /* 2:count of parameters */

    /* 恢复系统时间到用例开始时的时刻 */
    argvSet[2] = dateStr;
    g_date039RestoreDateRet = OsShellCmdDate(3, argvSet); /* 3:count of parameters */
    argvSet[2] = timeStr;
    g_date039RestoreTimeRet = OsShellCmdDate(3, argvSet); /* 3:count of parameters */

    for (loop = 0; loop < SHELL039_VALID_CNT; loop++) {
        ICUNIT_ASSERT_EQUAL(g_date039ValidRet[loop], 0, g_date039ValidRet[loop]);
    }
    ICUNIT_ASSERT_EQUAL(g_date039YearRet, SHELL039_DATE_ERR, g_date039YearRet);
    ICUNIT_ASSERT_EQUAL(g_date039OverflowRet, SHELL039_DATE_ERR, g_date039OverflowRet);
    ICUNIT_ASSERT_EQUAL(g_date039DayRet, SHELL039_DATE_ERR, g_date039DayRet);
    ICUNIT_ASSERT_EQUAL(g_date039FmtShortRet, SHELL039_DATE_ERR, g_date039FmtShortRet);
    ICUNIT_ASSERT_EQUAL(g_date039FmtLongRet, SHELL039_DATE_ERR, g_date039FmtLongRet);
    ICUNIT_ASSERT_EQUAL(g_date039BadArgRet, 0, g_date039BadArgRet);
    ICUNIT_ASSERT_EQUAL(g_date039RestoreDateRet, 0, g_date039RestoreDateRet);
    ICUNIT_ASSERT_EQUAL(g_date039RestoreTimeRet, 0, g_date039RestoreTimeRet);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell039
 * @tc.desc     验证 date 命令的 -s 时间格式与参数边界: hh:mm:ss / hh:mm / mm/dd / yyyy/mm
 *              四种格式设置成功; 年份早于 1970、年份超出 time_t 范围与月中日期非法返回 DATE_ERR;
 *              格式串过短、格式化结果超长返回 DATE_ERR; 无法识别的参数打印用法并返回 0;
 *              用例结束前系统时间恢复为开始时刻
 */
VOID ItLosShell039(VOID)
{
    TEST_ADD_CASE("ItLosShell039", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL */
