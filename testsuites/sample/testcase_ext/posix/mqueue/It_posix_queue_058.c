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

#include "It_posix_queue.h"
#include <mqueue.h>
#include <fcntl.h>
#include <errno.h>
#include "los_memory.h"

#define MQ058_NAME_LEN     254
#define MQ058_DRAIN_BIG    8192
#define MQ058_DRAIN_MID    256
#define MQ058_DRAIN_SMALL  64
#define MQ058_MAX_BLOCKS   4096
#define MQ058_FILL_SIZE    192
#define MQ058_NAME_NODE    0x110

static VOID Mq058DrainPass(UINT32 size, VOID **blocks, UINT32 *used, UINT32 cap)
{
    UINT32 i;

    for (i = 0; i < cap; i++) {
        VOID *p = LOS_MemAlloc(m_aucSysMem0, size);
        if (p == NULL) {
            break;
        }
        blocks[(*used)++] = p;
    }
}

/* Summary: mq_open/mq_close/mq_unlink(mqName); expects queueAfter=queueBefore. */
static UINT32 Testcase(VOID)
{
    mqd_t mqd;
    struct mq_attr attr;
    UINT32 i;
    UINT32 queueBefore;
    UINT32 queueAfter;
    UINT32 drainUsed = 0;
    CHAR mqName[MQ058_NAME_LEN + 2];
    static VOID *drainBlocks[MQ058_MAX_BLOCKS];
    LOS_MEM_POOL_STATUS memSt = {0};

    mqName[0] = '/';
    for (i = 1; i <= MQ058_NAME_LEN; i++) {
        mqName[i] = 'n';
    }
    mqName[MQ058_NAME_LEN + 1] = '\0';

    queueBefore = QueueUsedCountGet();

    Mq058DrainPass(MQ058_DRAIN_BIG, drainBlocks, &drainUsed, MQ058_MAX_BLOCKS);
    Mq058DrainPass(MQ058_DRAIN_MID, drainBlocks, &drainUsed, MQ058_MAX_BLOCKS);
    Mq058DrainPass(MQ058_DRAIN_SMALL, drainBlocks, &drainUsed, MQ058_MAX_BLOCKS);

    if (drainUsed > 0) {
        (VOID)LOS_MemFree(m_aucSysMem0, drainBlocks[drainUsed - 1]);
        drainBlocks[drainUsed - 1] = NULL;
    }
    while (drainUsed < MQ058_MAX_BLOCKS) {
        if ((LOS_MemInfoGet(m_aucSysMem0, &memSt) != LOS_OK) ||
            (memSt.maxFreeNodeSize < MQ058_NAME_NODE)) {
            break;
        }
        VOID *filler = LOS_MemAlloc(m_aucSysMem0, MQ058_FILL_SIZE);
        if (filler == NULL) {
            break;
        }
        drainBlocks[drainUsed++] = filler;
    }
    (VOID)LOS_MemInfoGet(m_aucSysMem0, &memSt);
    dprintf("[Queue058] hole ready: maxFreeNode=0x%x (expect < 0x110)\n", memSt.maxFreeNodeSize);

    attr.mq_maxmsg = 1;
    attr.mq_msgsize = 1;
    attr.mq_flags = 0;
    mqd = mq_open(mqName, O_CREAT | O_RDWR, 0666, &attr); /* 0666: mode */
    dprintf("[Queue058] mq_open failed=%d errno=%d (expect failed=1/ENOMEM=12, no queue residue)\n",
            (mqd == (mqd_t)-1) ? 1 : 0, errno);

    queueAfter = QueueUsedCountGet();
    dprintf("[Queue058] queueUsed before=%u after=%u (expect equal)\n", queueBefore, queueAfter);

    for (i = 0; i < drainUsed; i++) {
        if (drainBlocks[i] != NULL) {
            (VOID)LOS_MemFree(m_aucSysMem0, drainBlocks[i]);
            drainBlocks[i] = NULL;
        }
    }

    if (mqd != (mqd_t)-1) {
        (VOID)mq_close(mqd);
        (VOID)mq_unlink(mqName);
    }

    ICUNIT_ASSERT_EQUAL(queueAfter, queueBefore, queueAfter);

    return LOS_OK;
}

VOID ItPosixQueue058(VOID)
{
    TEST_ADD_CASE("ItPosixQueue058", Testcase, TEST_LIB, TEST_FN_COMPAT_POSIX, TEST_LEVEL0, TEST_FUNCTION);
}
