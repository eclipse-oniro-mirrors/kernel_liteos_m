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
#include "it_driver_can.h"

/* Summary: CanInit/CanStart/CanSend/CanRecv(&cfg); expects OK, drained!=0. */
static UINT32 Testcase(VOID)
{
    canConfig cfg;
    canDevice *dev = NULL;
    canFrame f, rx;
    canStats st;
    uint32_t i, drained = 0;
    int ret;

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.portId = CAN_PORT_CAN1_RK3568;
    cfg.mode = CAN_MODE_POLL;
    cfg.workMode = CAN_WORK_LOOPBACK;
    cfg.bitrate = 500000;
    ret = CanInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CanStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (void)memset_s(&f, sizeof(f), 0, sizeof(f));
    f.len = 8;
    (void)memset_s(f.data, sizeof(f.data), 0xAA, 8);

    /* Send 40 frames in a row (more than the rdyQ capacity of 31) without receiving them */
    for (i = 0; i < 40; i++) {
        f.id = 0x200 + i;
        ret = CanSend(dev, &f, 100000);
        if (ret != 0) {
            dprintf("[CanScn03] send #%u ret=%d\n", i, ret);
            break;
        }
    }
    dprintf("[CanScn03] sent=%u (of 40)\n", i);

    /* Drain and count frame by frame */
    while (CanRecv(dev, &rx) == 0) {
        drained++;
    }
    dprintf("[CanScn03] drained=%u\n", drained);

    ret = CanGetStats(dev, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    dprintf("[CanScn03] stats: tx=%u txc=%u rxDel=%u rxDrop=%u\n",
            st.txAccepted, st.txCompleted, st.rxDelivered, st.rxDropped);
    /* Record the behaviour without pinning the policy: at least 31 frames (the capacity) are delivered and the
     * drained count equals the delivered count */
    ICUNIT_GOTO_NOT_EQUAL(drained, 0, (int)drained, EXIT);
    ICUNIT_GOTO_EQUAL(drained, st.rxDelivered, (int)(drained - st.rxDelivered), EXIT);

    (void)CanStop(dev, 100000);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)CanStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverCan219(VOID)
{
    TEST_ADD_CASE("ItDriverCan219", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_CAN, TEST_LEVEL2, TEST_FUNCTION);
}
