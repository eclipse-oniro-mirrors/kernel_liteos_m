/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2026 Huawei Device Co., Ltd. All rights reserved.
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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

/* ItLosBoxUsrSecQueue001 - queue user-address checks.
 *
 * Runs in boxA USER mode. Every pointer a box hands to the queue API is
 * checked before the kernel uses it: a read-only address is refused as a
 * read buffer, as the size pointer and as the ID output, and is accepted as
 * the source of a write (the kernel only reads it). A name with no
 * terminator is refused as well: the kernel copies a user name into kernel
 * memory and cannot copy one it cannot find the end of. */

#include "osTest.h"
#include "syscalls.h"

#ifdef LOS_QueueCreate
#error "usr test TU compiled under the kernel rename root: check BUILD.gn configs"
#endif

static UINT32 TestCase(VOID)
{
    /* read-only storage: in flash, the box cannot write to it */
    static const UINT32 msgOut = 0xA5A51234U;
    CHAR badName[LOS_TASK_NAMELEN] __attribute__((aligned(4))); /* aligned: word accesses on it must not trap on this target */
    UINT32 queueID = 0;
    UINT32 msgIn = 0;
    UINT32 readSize = sizeof(UINT32);
    UINT32 badId = 0;
    UINT32 i;
    UINT32 fails = 0;
    UINT32 ret;

    ret = LOS_QueueCreate("usrSecQ", 4, &queueID, 0, sizeof(UINT32));
    ICUNIT_ASSERT_EQUAL(ret, LOS_OK, ret);

    /* ---- read: the target buffer and the size pointer must be writable ----
     * The queue is empty, so a read that slipped through would return
     * "queue empty" without writing anything; the pointer error is the only
     * way to tell that the address was refused. */
    ret = LOS_QueueReadCopy(queueID, (VOID *)(UINTPTR)&msgOut, &readSize, LOS_NO_WAIT);
    if ((ret != LOS_ERRNO_QUEUE_READ_PTR_NULL) || (readSize != sizeof(msgIn))) {
        fails++;
        LOS_PrintStr("sec queue: read-only read buffer NOT refused\n");
    }
    ret = LOS_QueueReadCopy(queueID, &msgIn, (UINT32 *)(UINTPTR)&msgOut, LOS_NO_WAIT);
    if (ret != LOS_ERRNO_QUEUE_READ_PTR_NULL) {
        fails++;
        LOS_PrintStr("sec queue: read-only size pointer NOT refused\n");
    }

    /* ---- write: the source only has to be readable ---- */
    ret = LOS_QueueWriteCopy(queueID, (VOID *)(UINTPTR)&msgOut, sizeof(msgOut), LOS_NO_WAIT);
    if (ret != LOS_OK) {
        fails++;
        LOS_PrintStr("sec queue: read-only write source FAIL\n");
    } else {
        ret = LOS_QueueReadCopy(queueID, &msgIn, &readSize, LOS_NO_WAIT);
        if ((ret != LOS_OK) || (msgIn != msgOut) || (readSize != sizeof(UINT32))) {
            fails++;
            LOS_PrintStr("sec queue: read back FAIL\n");
        }
    }

    /* ---- create: the ID output must be writable ----
     * The box queue pool holds one control block and it is in use, so a
     * create that slipped through would fail on the pool and could not store
     * an ID: the pointer error is the only way to tell. */
    ret = LOS_QueueCreate(NULL, 1, (UINT32 *)(UINTPTR)&msgOut, 0, sizeof(UINT32));
    if (ret != LOS_ERRNO_QUEUE_CREAT_PTR_NULL) {
        fails++;
        LOS_PrintStr("sec queue: read-only ID output NOT refused\n");
    }

    /* ---- create: a name with no terminator is refused, no queue is made ---- */
    for (i = 0U; i < sizeof(badName); i++) {
        badName[i] = 'q';
    }
    ret = LOS_QueueCreate(badName, 1, &badId, 0, sizeof(UINT32));
    if ((ret == LOS_OK) || (badId != 0U)) {
        fails++;
        LOS_PrintStr("sec queue: unterminated name NOT refused\n");
        if (ret == LOS_OK) {
            (VOID)LOS_QueueDelete(badId);
        }
    }

    ret = LOS_QueueDelete(queueID);
    if (ret != LOS_OK) {
        fails++;
        LOS_PrintStr("sec queue: delete FAIL\n");
    }

    ICUNIT_ASSERT_EQUAL(fails, 0, fails);
    return LOS_OK;
}

VOID ItLosBoxUsrSecQueue001(VOID)
{
    TEST_ADD_CASE("ItLosBoxUsrSecQueue001", TestCase, TEST_LOS, TEST_LOS_USR, TEST_LEVEL1, TEST_FUNCTION);
}
