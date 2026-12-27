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

#ifdef LOSCFG_SHELL_DMESG

/* 缓冲区取 2KB, 使回绕后的写入位置远离缓冲区末尾, 后续写入不会被末尾空间不足拦截 */
#define SHELL041_BUF_SIZE 2048
#define SHELL041_LOG_SIZE (SHELL041_BUF_SIZE - sizeof(DmesgInfo)) /* 实际日志缓冲区大小, 控制结构体占用了开头的空间 */
#define SHELL041_DATA_LEN 8192 /* 记录数据上限, 需大于缓冲区的两倍 */
#define SHELL041_READ_LEN 100
#define SHELL041_READ_SMALL 50 /* 先读出一小段, 使读指针不在缓冲区开头 */
#define SHELL041_CROSS_LEN 2040 /* 超过缓冲区剩余空间, 使写入位置回绕到开头 */
#define SHELL041_TINY_SIZE 4 /* 小于 DmesgInfo 结构体大小的尺寸 */
#define SHELL041_HUGE_SIZE "100000000" /* 超出堆容量的缓冲区尺寸 */
#define SHELL041_EDGE_LEN (SHELL041_LOG_SIZE - SHELL041_READ_SMALL) /* 恰好把缓冲区从当前写入位置写到末尾 */

static CHAR g_dmesg041Buf[SHELL041_BUF_SIZE];
static CHAR g_dmesg041Data[SHELL041_DATA_LEN];
static CHAR g_dmesg041Read[SHELL041_READ_LEN];
static CHAR g_dmesg041ReadAll[SHELL041_LOG_SIZE];

static INT32 TestShell041Record(UINT32 len)
{
    return OsLogMemcpyRecord(g_dmesg041Data, len);
}

/* 用指定字符填充记录内容后写入 dmesg, 不同字符用于区分各条记录在缓冲区中的位置 */
static INT32 TestShell041RecordWith(CHAR mark, UINT32 len)
{
    (VOID)memset_s(g_dmesg041Data, sizeof(g_dmesg041Data), mark, len);
    return OsLogMemcpyRecord(g_dmesg041Data, len);
}

static BOOL TestShell041AllIs(const CHAR *buf, UINT32 len, CHAR mark)
{
    UINT32 loop;

    for (loop = 0; loop < len; loop++) {
        if (buf[loop] != mark) {
            return FALSE;
        }
    }
    return TRUE;
}

/* 缓冲区已满时新记录恰好写到末尾; 返回 LOS_OK, 否则返回第一个不符合预期的步骤序号 */
static UINT32 TestShell041WriteUpToEnd(VOID)
{
    INT32 recRet;
    INT32 readRet;
    INT32 readAllRet;

    (VOID)LOS_DmesgClear();
    recRet = TestShell041RecordWith('A', SHELL041_READ_SMALL);
    readRet = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_SMALL);
    if ((recRet != LOS_OK) || (readRet != SHELL041_READ_SMALL)) {
        return 1; /* 1: 写入并读出一条短记录 */
    }
    if (TestShell041RecordWith('B', SHELL041_LOG_SIZE) != LOS_OK) {
        return 2; /* 2: 写满缓冲区, 读写指针停在第 50 字节 */
    }
    if (TestShell041RecordWith('C', SHELL041_EDGE_LEN) != LOS_OK) {
        return 3; /* 3: 恰好写到末尾 */
    }
    if (TestShell041RecordWith('D', SHELL041_READ_SMALL) != LOS_OK) {
        return 4; /* 4: 从缓冲区开头继续写 */
    }
    readAllRet = LOS_DmesgRead(g_dmesg041ReadAll, sizeof(g_dmesg041ReadAll));
    if (readAllRet != (INT32)SHELL041_LOG_SIZE) {
        return 5; /* 5: 一次读出整个缓冲区 */
    }
    if (!TestShell041AllIs(g_dmesg041ReadAll, SHELL041_EDGE_LEN, 'C') ||
        !TestShell041AllIs(g_dmesg041ReadAll + SHELL041_EDGE_LEN, SHELL041_READ_SMALL, 'D')) {
        return 6; /* 6: 读出内容为先 C 后 D */
    }
    return LOS_OK;
}

static UINT32 Testcase(VOID)
{
    UINT32 ret;
    UINT32 setRet;
    UINT32 edgeRet;
    UINT32 restoreRet;
    INT32 crossRecRet;
    INT32 crossReadRet;
    INT32 crossOverRet;
    INT32 longRet1;
    INT32 longRet2;
    INT32 fullRet;
    INT32 readRet1;
    INT32 readRecRet;
    INT32 readRet2;
    INT32 overRecRet;
    INT32 memRet;
    INT32 sizeRet;
    const CHAR *argvSize[3] = {"dmesg", "-s", SHELL041_HUGE_SIZE};

    ret = OsShellInit();
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    (VOID)memset_s(g_dmesg041Data, sizeof(g_dmesg041Data), 'A', sizeof(g_dmesg041Data));

    /* 前置: 切换到 2KB 的小缓冲区并清空 */
    setRet = LOS_DmesgMemSet(g_dmesg041Buf, sizeof(g_dmesg041Buf));
    (VOID)LOS_DmesgClear();

    /* F-Pos: 已读出部分日志且写入位置未回绕时, 新记录越过缓冲区末尾, 剩余部分接到缓冲区开头 */
    crossRecRet = TestShell041Record(100); /* 100: 小于缓冲区长度的记录 */
    crossReadRet = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_SMALL);
    crossOverRet = TestShell041Record(SHELL041_CROSS_LEN);

    (VOID)LOS_DmesgClear();

    /* F-Pos: 空缓冲区收到一条超过缓冲区长度的记录, 先写满再整体重写 */
    longRet1 = TestShell041Record(3000); /* 3000: 超过缓冲区长度 */

    /* F-Pos: 缓冲区已满时再收到一条更长的记录, 走整体重写 */
    longRet2 = TestShell041Record(5000); /* 5000: 超过缓冲区长度的两倍 */

    /* F-Pos: 缓冲区已满时写入一条普通记录, 写入位置回绕到缓冲区开头 */
    fullRet = TestShell041Record(150); /* 150: 小于缓冲区剩余空间 */

    /* F-Pos: 读取部分日志后写入, 写入位置回到读指针, 新记录接在末尾 */
    readRet1 = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_LEN);
    readRecRet = TestShell041Record(100); /* 100: 不超过已读出的空间 */

    /* F-Pos: 已读出的空间放不下新记录时, 先写满再整体重写 */
    readRet2 = LOS_DmesgRead(g_dmesg041Read, SHELL041_READ_LEN);
    overRecRet = TestShell041Record(200); /* 200: 超过已读出的空间 */

    /* F-Pos: 缓冲区已满时新记录恰好写到缓冲区末尾, 写入位置归零, 之后的记录从缓冲区开头继续 */
    edgeRet = TestShell041WriteUpToEnd();

    /* F-Neg: 申请的缓冲区尺寸小于控制结构体, 被拒绝 */
    memRet = (INT32)LOS_DmesgMemSet(g_dmesg041Buf, SHELL041_TINY_SIZE);

    /* F-Neg: dmesg -s 申请超出堆容量的缓冲区, 申请失败 */
    sizeRet = OsShellCmdDmesg(3, argvSize); /* 3:count of parameters */

    /* 清理: 恢复默认大小的缓冲区并清空(放在断言之前, 断言失败提前返回时缓冲区也已恢复) */
    restoreRet = LOS_DmesgMemSet(NULL, KERNEL_LOG_BUF_SIZE);
    (VOID)LOS_DmesgClear();

    ICUNIT_ASSERT_EQUAL(setRet, LOS_OK, setRet);
    ICUNIT_ASSERT_EQUAL(crossRecRet, LOS_OK, crossRecRet);
    ICUNIT_ASSERT_EQUAL(crossReadRet, SHELL041_READ_SMALL, crossReadRet);
    ICUNIT_ASSERT_EQUAL(crossOverRet, LOS_OK, crossOverRet);
    ICUNIT_ASSERT_EQUAL(longRet1, LOS_OK, longRet1);
    ICUNIT_ASSERT_EQUAL(longRet2, LOS_OK, longRet2);
    ICUNIT_ASSERT_EQUAL(fullRet, LOS_OK, fullRet);
    ICUNIT_ASSERT_EQUAL(readRet1, SHELL041_READ_LEN, readRet1);
    ICUNIT_ASSERT_EQUAL(readRecRet, LOS_OK, readRecRet);
    ICUNIT_ASSERT_EQUAL(readRet2, SHELL041_READ_LEN, readRet2);
    ICUNIT_ASSERT_EQUAL(overRecRet, LOS_OK, overRecRet);
    ICUNIT_ASSERT_EQUAL(edgeRet, LOS_OK, edgeRet);
    ICUNIT_ASSERT_EQUAL(memRet, LOS_NOK, memRet);
    ICUNIT_ASSERT_EQUAL(sizeRet, LOS_NOK, sizeRet);
    ICUNIT_ASSERT_EQUAL(restoreRet, LOS_OK, restoreRet);

    return LOS_OK;
}

/*
 * @tc.name     ItLosShell041
 * @tc.desc     验证 dmesg 环形缓冲区的回绕写入与尺寸限制: 读出部分日志后新记录越过缓冲区末尾,
 *              剩余部分接到开头; 超长记录先写满再整体重写; 缓冲区已满时写入使位置回绕;
 *              读出部分日志后新记录接在末尾, 空间不足时先写满再整体重写;
 *              缓冲区已满时新记录恰好写到末尾, 写入位置归零, 之后的记录从开头继续;
 *              dmesg -s 申请超出堆容量的尺寸失败
 */
VOID ItLosShell041(VOID)
{
    TEST_ADD_CASE("ItLosShell041", Testcase, TEST_LOS, TEST_FN_KERNELEXT_SHELL, TEST_LEVEL1, TEST_FUNCTION);
}

#endif /* LOSCFG_SHELL_DMESG */
