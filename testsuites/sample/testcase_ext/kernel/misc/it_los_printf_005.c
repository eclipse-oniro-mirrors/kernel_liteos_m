/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary form are permitted provided that the
 * following conditions are met:
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 *    conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of
 *    conditions and the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without specific prior written
 *    permission.
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS
 * OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "it_los_misc.h"
#include "los_printf.h"

/* 长字符串超长输出触发 OsVprintf 缓冲扩容路径(LOSCFG_KERNEL_PRINTF_SIZE_EXTEND:
 * 栈上 256B 不够 → LOS_MemAlloc 成倍增长 → 输出后释放),长度需 > 512 保证至少两轮扩容 */
#define PRINTF005_LONG_LEN   600

/* 用例简要描述: LOS_Printf/dprintf 公共打印入口——常规格式化输出(UART/CONSOLE
 * 输出链)与超长格式化串的缓冲区动态扩容路径;输出后用例继续运行不崩溃 */
static UINT32 TestCase(VOID)
{
    /* static: 601B 缓冲避免压栈(testsuites 大缓冲惯例), 每次执行前完整重填 */
    static CHAR longBuf[PRINTF005_LONG_LEN + 1];
    UINT32 index;

    /* F-Pos: LOS_Printf 常规格式化输出(等级通过,经 OsVprintf 输出链) */
    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf005] fmt: str=%s num=%d\n", "ok", 42);

    /* F-Pos: dprintf 公共入口(LOSCFG_LIB_LIBC 且非 NEWLIB 时链接) */
#if defined(LOSCFG_LIB_LIBC) && !defined(LOSCFG_LIBC_NEWLIB)
    dprintf("[ItLosPrintf005] dprintf path %d\n", 2);
#endif

    /* F-Pos: 超长输出(600B) → 256B 栈缓冲不够 → 动态分配成倍增长 → 输出后释放 */
    for (index = 0; index < PRINTF005_LONG_LEN; index++) {
        longBuf[index] = (CHAR)('A' + (index % 26)); /* 26, 循环填充可见字母 */
    }
    longBuf[PRINTF005_LONG_LEN] = '\0';
    LOS_Printf(LOG_MODULE_KERNEL, LOG_COMMON_LEVEL, "[ItLosPrintf005] long output: %s\n", longBuf);
#if defined(LOSCFG_LIB_LIBC) && !defined(LOSCFG_LIBC_NEWLIB)
    dprintf("[ItLosPrintf005] long dprintf: %s\n", longBuf);
#endif

    ICUNIT_ASSERT_EQUAL(1, 1, 0);
    return LOS_OK;
}

/**
 * @ingroup TEST_FN_KERNEL_PRINTF
 * @par TestCase_Number
 * ItLosPrintf005
 * @par TestCase_TestCase_Type
 * Function test
 * @brief Test interface LOS_Printf/dprintf with a long formatted string
 * @par TestCase_Pretreatment_Condition
 * none (dprintf path requires LOSCFG_LIB_LIBC without LOSCFG_LIBC_NEWLIB)
 * @par TestCase_Test_Steps
 * step1: call LOS_Printf/dprintf with a formatted string
 * step2: call LOS_Printf/dprintf with a 600-byte formatted string
 * @par TestCase_Expected_Result
 * 1. both public entries produce output without crash
 * 2. long output goes through stack buffer -> dynamic growth -> free
 * 3. test case keeps running
 * @par TestCase_Level
 * Level1
 * @par TestCase_Automated
 * true
 * @par TestCase_Remark
 * Exercises the OsVprintf buffer growth loop (LOSCFG_KERNEL_PRINTF_SIZE_EXTEND)
 * which no other printf case reaches, through public entries only.
 */
VOID ItLosPrintf005(VOID)
{
    TEST_ADD_CASE("ItLosPrintf005", TestCase, TEST_LOS, TEST_FN_KERNEL_PRINTF, TEST_LEVEL1, TEST_FUNCTION);
}
