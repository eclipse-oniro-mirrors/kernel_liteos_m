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

/* Summary: CanInit/CanStart/CanSend/CanRecv(&cfg); expects OK, 1=0. */
static UINT32 Testcase(VOID)
{
    canConfig cfg;
    canDevice *dev = NULL;
    canFrame tx[8], rx;
    canStats st;
    uint32_t i, j, got = 0;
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

    /* Alternate send and receive for 8 rounds (a burst beyond the HW RX FIFO depth of 8 loses frames; that
     * overflow is covered by Scn03, this case checks each frame within the FIFO) */
    for (i = 0; i < 8; i++) {
        (void)memset_s(&tx[i], sizeof(tx[i]), 0, sizeof(tx[i]));
        tx[i].id = 0x100 + i;
        tx[i].len = 8;
        for (j = 0; j < 8; j++) {
            tx[i].data[j] = (uint8_t)(i * 16 + j);
        }
        ret = CanSend(dev, &tx[i], 100000);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

        for (j = 0; j < 200; j++) {
            if (CanRecv(dev, &rx) == 0) {
                break;
            }
            LOS_TaskDelay(10);
        }
        if (j >= 200) {
            ICUNIT_GOTO_EQUAL(1, 0, (int)i, EXIT); /* frame i did not arrive */
        }
        ICUNIT_GOTO_EQUAL(rx.id, tx[i].id, rx.id, EXIT);
        ICUNIT_GOTO_EQUAL(rx.len, tx[i].len, rx.len, EXIT);
        if (memcmp(rx.data, tx[i].data, 8) != 0) {
            ICUNIT_GOTO_EQUAL(1, 0, (int)i, EXIT);
        }
        got++;
    }

    ret = CanGetStats(dev, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_EQUAL(st.txAccepted, 8, st.txAccepted, EXIT);
    ICUNIT_GOTO_EQUAL(st.txCompleted, 8, st.txCompleted, EXIT);
    ICUNIT_GOTO_EQUAL(st.rxDelivered, 8, st.rxDelivered, EXIT);
    ICUNIT_GOTO_EQUAL(st.rxDupSuppressed, 0, st.rxDupSuppressed, EXIT);
    (void)got;
    (void)CanStop(dev, 100000);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)CanStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverCan218(VOID)
{
    TEST_ADD_CASE("ItDriverCan218", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_CAN, TEST_LEVEL1, TEST_FUNCTION);
}
