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
/* ItDriverCan201: CanInit/Start/Send/Recv/Stop basic loopback flow + stats */
#include "it_driver_can.h"

/* Summary: CanInit/CanStart/CanSend/CanGetStats(&cfg); expects OK, rx.id=0x123. */
static UINT32 Testcase(VOID)
{
    canConfig cfg;
    canDevice *dev = NULL;
    canFrame tx, rx;
    canStats st;
    int ret;

    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.portId = CAN_PORT_CAN1_RK3568;
    cfg.mode = CAN_MODE_IRQ;
    cfg.workMode = CAN_WORK_LOOPBACK;
    cfg.bitrate = 500000;
    ret = CanInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ret = CanStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    ItDriverCanFillFrame(&tx, 0x123, 0, 8);
    ret = CanSend(dev, &tx, 100000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (void)memset(&rx, 0, sizeof(rx));
    ret = ItDriverCanRecvWait(dev, &rx, 100);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(rx.id, 0x123, rx.id, EXIT);
    ICUNIT_GOTO_EQUAL(rx.flags, 0, rx.flags, EXIT);
    ICUNIT_GOTO_EQUAL(rx.len, 8, rx.len, EXIT);
    ICUNIT_GOTO_EQUAL(memcmp(rx.data, tx.data, 8), 0, 1, EXIT);

    ret = CanGetStats(dev, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(st.txAccepted, 1, st.txAccepted, EXIT);
    ICUNIT_GOTO_EQUAL(st.txCompleted, 1, st.txCompleted, EXIT);
    ICUNIT_GOTO_EQUAL(st.rxDelivered, 1, st.rxDelivered, EXIT);
    ICUNIT_GOTO_EQUAL(st.rxDropped, 0, st.rxDropped, EXIT);

    ret = CanStop(dev, 100000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)CanStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverCan201(VOID)
{
    TEST_ADD_CASE("ItDriverCan201", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_CAN, TEST_LEVEL0, TEST_FUNCTION);
}
