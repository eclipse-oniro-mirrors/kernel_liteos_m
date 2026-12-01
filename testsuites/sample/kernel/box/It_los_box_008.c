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

#include "It_los_box.h"
#include "los_ringbuf.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#ifdef LOSCFG_BASE_IPC_RINGBUF

static UINT32 Testcase(VOID)
{
    Ringbuf rbuf;
    CHAR fifo[16];
    CHAR out[8];
    Ringbuf rbufOv;
    CHAR fifoOv[16];
    UINT32 ret;
    UINT32 i;

    (VOID)memset_s(&rbuf, sizeof(Ringbuf), 0, sizeof(Ringbuf));
    ICUNIT_ASSERT_EQUAL(LOS_RingbufInit(NULL, fifo, sizeof(fifo), RBUF_NORMAL), LOS_NOK, LOS_NOK);
    ICUNIT_ASSERT_EQUAL(LOS_RingbufInit(&rbuf, NULL, sizeof(fifo), RBUF_NORMAL), LOS_NOK, LOS_NOK);
    ICUNIT_ASSERT_EQUAL(LOS_RingbufInit(&rbuf, fifo, 0, RBUF_NORMAL), LOS_NOK, LOS_NOK);

    ret = LOS_RingbufInit(&rbuf, fifo, sizeof(fifo), RBUF_NORMAL);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(rbuf.status, RBUF_INITED, rbuf.status);
    ICUNIT_ASSERT_EQUAL(rbuf.startIdx, 0, rbuf.startIdx);
    ICUNIT_ASSERT_EQUAL(rbuf.endIdx, 0, rbuf.endIdx);
    ICUNIT_ASSERT_EQUAL(rbuf.size, sizeof(fifo), rbuf.size);
    ICUNIT_ASSERT_EQUAL(rbuf.remain, sizeof(fifo), rbuf.remain);
    ICUNIT_ASSERT_EQUAL(rbuf.flag, RBUF_NORMAL, rbuf.flag);
    ICUNIT_ASSERT_EQUAL(rbuf.fifo, fifo, 0);

    ret = LOS_RingbufWrite(&rbuf, "AB", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ret = LOS_RingbufWrite(&rbuf, "CD", 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ret = LOS_RingbufRead(&rbuf, out, 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_EQUAL(out[0], 'A', out[0]);
    ICUNIT_ASSERT_EQUAL(out[1], 'B', out[1]);

    for (i = 0; i < 8; i++) {
        out[i] = 0;
    }
    ret = LOS_RingbufRead(&rbuf, out, 2);
    ICUNIT_ASSERT_EQUAL(ret, 2, ret);
    ICUNIT_ASSERT_EQUAL(out[0], 'C', out[0]);
    ICUNIT_ASSERT_EQUAL(out[1], 'D', out[1]);
    ICUNIT_ASSERT_EQUAL(LOS_RingbufUsedSize(&rbuf), 0, 0);

    ret = LOS_RingbufInit(&rbufOv, fifoOv, sizeof(fifoOv), RBUF_OVERWRITE);
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);
    ICUNIT_ASSERT_EQUAL(rbufOv.status, RBUF_INITED, rbufOv.status);
    ICUNIT_ASSERT_EQUAL(rbufOv.flag, RBUF_OVERWRITE, rbufOv.flag);

    return LOS_OK;
}

#else

static UINT32 Testcase(VOID)
{
    return LOS_OK;
}

#endif

VOID ItLosBox008(VOID)
{
    TEST_ADD_CASE("ItLosBox008", Testcase, TEST_LOS, TEST_TASK, TEST_LEVEL1, TEST_FUNCTION);
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
