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
/* ItDriverCan208: CAN FD legal DLC length sweep (0..8/12/16/20/24/32/48/64) */
#include "it_driver_can.h"

/* Summary: CanInit/CanStart/CanSend/CanStop(&cfg); expects OK, rx.len=lens[i]. */
static UINT32 Testcase(VOID)
{
    static const uint8_t lens[] = {0, 1, 8, 12, 16, 20, 24, 32, 48, 64};
    canConfig cfg;
    canDevice *dev = NULL;
    canFrame tx, rx;
    uint32_t i;
    int ret;

    (void)memset(&cfg, 0, sizeof(cfg));
    cfg.portId = CAN_PORT_CAN1_RK3568;
    cfg.mode = CAN_MODE_POLL;
    cfg.workMode = CAN_WORK_LOOPBACK;
    cfg.bitrate = 500000;
    cfg.fdEnable = 1;
    ret = CanInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = CanStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    for (i = 0; i < sizeof(lens) / sizeof(lens[0]); i++) {
        ItDriverCanFillFrame(&tx, 0x310, CAN_FRAME_FDF, lens[i]);
        ret = CanSend(dev, &tx, 100000);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        ret = ItDriverCanRecvWait(dev, &rx, 100);
        ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
        ICUNIT_GOTO_EQUAL(rx.len, lens[i], rx.len, EXIT);
    }

    ret = CanStop(dev, 100000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)CanStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverCan208(VOID)
{
    TEST_ADD_CASE("ItDriverCan208", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_CAN, TEST_LEVEL0, TEST_FUNCTION);
}
