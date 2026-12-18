/*
 * Copyright (c) 2026 Huawei Device Co., Ltd. All rights reserved.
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
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to
 *    endorse or promote products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR
 * ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR
 * TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * los/queue_dtfuzz.c -- LOS 消息队列族 5 目标（1:1 移植 sample/fuzz/los/queue）。
 * 尺寸/深度/读写长度全部字节驱动；队列本 exec 创建本 exec 删除。
 */

#include "dtfuzz.h"
#include "osTest.h"
#include "los_queue.h"
#include <string.h>

/* ---- queue_create: 深度/节点尺寸变异 ---- */
static int QueueCreateOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 qid = 0;
    UINT16 len = (UINT16)(DtfuzzRdU32(data, size, 0) % 32 + 1);
    UINT16 msgSize = (UINT16)(DtfuzzRdU32(data, size, 4) % 64 + 1);
    if (LOS_QueueCreate("FzQ", len, &qid, 0, msgSize) == LOS_OK) {
        (VOID)LOS_QueueDelete(qid);
    }
    return 0;
}
static const UINT8 kQueueCreateSeed[] = { 0x04, 0, 0, 0, 0x08, 0, 0, 0 };
static const DtfuzzTarget kQueueCreate = {
    "queue_create", QueueCreateOneInput, kQueueCreateSeed, sizeof(kQueueCreateSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosQueueCreate, "ItDtfuzzLosQueueCreate", kQueueCreate, TEST_LOS, TEST_FN_KERNEL_MSGQUEUE)

/* ---- queue_infoget: 创建参数变异 + InfoGet ---- */
static int QueueInfoGetOneInput(const uint8_t *data, size_t size)
{
    if (size < 8) { return 0; }
    UINT32 qid = 0;
    UINT16 len = (UINT16)(DtfuzzRdU32(data, size, 0) % 8 + 1);
    UINT16 msgSize = (UINT16)(DtfuzzRdU32(data, size, 4) % 16 + 1);
    if (LOS_QueueCreate("FzQ", len, &qid, 0, msgSize) != LOS_OK) { return 0; }
    QUEUE_INFO_S info;
    (VOID)LOS_QueueInfoGet(qid, &info);
    (VOID)LOS_QueueDelete(qid);
    return 0;
}
static const UINT8 kQueueInfoGetSeed[] = { 0x04, 0, 0, 0, 0x08, 0, 0, 0 };
static const DtfuzzTarget kQueueInfoGet = {
    "queue_infoget", QueueInfoGetOneInput, kQueueInfoGetSeed, sizeof(kQueueInfoGetSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosQueueInfoGet, "ItDtfuzzLosQueueInfoGet", kQueueInfoGet, TEST_LOS, TEST_FN_KERNEL_MSGQUEUE)

/* ---- queue_readcopy: 读缓冲尺寸变异 ---- */
static int QueueReadCopyOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 qid = 0;
    if (LOS_QueueCreate("FzQ", 4, &qid, 0, 8) != LOS_OK) { return 0; }
    UINT8 buf[16];
    UINT32 sz = DtfuzzRdU32(data, size, 0) % 17;
    (VOID)LOS_QueueReadCopy(qid, buf, &sz, 0);
    (VOID)LOS_QueueDelete(qid);
    return 0;
}
static const UINT8 kQueueReadCopySeed[] = { 0x08, 0, 0, 0 };
static const DtfuzzTarget kQueueReadCopy = {
    "queue_readcopy", QueueReadCopyOneInput, kQueueReadCopySeed, sizeof(kQueueReadCopySeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosQueueReadCopy, "ItDtfuzzLosQueueReadCopy", kQueueReadCopy, TEST_LOS, TEST_FN_KERNEL_MSGQUEUE)

/* ---- queue_writecopy: 写长度变异 + 写读回环数据完整性契约 ---- */
static int QueueWriteCopyOneInput(const uint8_t *data, size_t size)
{
    if (size < 6) { return 0; }
    UINT32 qid = 0;
    if (LOS_QueueCreate("FzQ", 4, &qid, 0, 8) != LOS_OK) { return 0; }
    UINT8 buf[8];
    for (UINT32 i = 0; i < sizeof(buf); i++) { /* 数据取自输入字节 */
        buf[i] = (size > (size_t)(5 + i)) ? data[5 + i] : (UINT8)(i * 31 + 7);
    }
    UINT32 len = (DtfuzzRdU32(data, size, 0) & 0x3F) + 1;
    UINT32 wret = LOS_QueueWriteCopy(qid, buf, len, 1);
    if ((wret == LOS_OK) && (len <= sizeof(buf))) {
        /* 契约：写成功必能读回同长度同内容 */
        UINT8 rbuf[8] = {0};
        UINT32 rlen = sizeof(rbuf);
        UINT32 rret = LOS_QueueReadCopy(qid, rbuf, &rlen, 0);
        if ((rret != LOS_OK) || (rlen != len) || (memcmp(rbuf, buf, len) != 0)) {
            (VOID)LOS_QueueDelete(qid);
            return 3; /* 契约违约：回环长度/内容不一致 */
        }
    }
    (VOID)LOS_QueueDelete(qid);
    if (data[4] & 1) { /* 指针模式 write/read 段（独立队列，不混模式） */
        UINT32 q2 = 0;
        if (LOS_QueueCreate("FzQ2", 2, &q2, 0, 8) == LOS_OK) {
            UINT8 b2[8] = { 0 };
            UINT32 sz2 = 8;
            (VOID)LOS_QueueWrite(q2, b2, 8, 0);
            (VOID)LOS_QueueWriteHead(q2, b2, 8, 0);
            (VOID)LOS_QueueRead(q2, b2, sz2, 0);
            (VOID)LOS_QueueDelete(q2);
        }
    }
    return 0;
}
static const UINT8 kQueueWriteCopySeed[] = { 0x08, 0, 0, 0, 0x00, 0x00 };
static const DtfuzzTarget kQueueWriteCopy = {
    "queue_writecopy", QueueWriteCopyOneInput, kQueueWriteCopySeed, sizeof(kQueueWriteCopySeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosQueueWriteCopy, "ItDtfuzzLosQueueWriteCopy", kQueueWriteCopy, TEST_LOS, TEST_FN_KERNEL_MSGQUEUE)

/* ---- queue_writehead: 头插长度变异 ---- */
static int QueueWriteHeadOneInput(const uint8_t *data, size_t size)
{
    if (size < 4) { return 0; }
    UINT32 qid = 0;
    if (LOS_QueueCreate("FzQ", 4, &qid, 0, 8) != LOS_OK) { return 0; }
    UINT8 buf[8] = { 0 };
    UINT32 len = (DtfuzzRdU32(data, size, 0) & 0x7) + 1;
    (VOID)LOS_QueueWriteHead(qid, buf, len, 1);
    (VOID)LOS_QueueDelete(qid);
    return 0;
}
static const UINT8 kQueueWriteHeadSeed[] = { 0x08, 0, 0, 0 };
static const DtfuzzTarget kQueueWriteHead = {
    "queue_writehead", QueueWriteHeadOneInput, kQueueWriteHeadSeed, sizeof(kQueueWriteHeadSeed), 0, 0,
};
DTFUZZ_CASE(ItDtfuzzLosQueueWriteHead, "ItDtfuzzLosQueueWriteHead", kQueueWriteHead, TEST_LOS, TEST_FN_KERNEL_MSGQUEUE)

VOID ItSuiteDtfuzzLosQueue(VOID)
{
    ItDtfuzzLosQueueCreate();
    ItDtfuzzLosQueueInfoGet();
    ItDtfuzzLosQueueReadCopy();
    ItDtfuzzLosQueueWriteCopy();
    ItDtfuzzLosQueueWriteHead();
}
