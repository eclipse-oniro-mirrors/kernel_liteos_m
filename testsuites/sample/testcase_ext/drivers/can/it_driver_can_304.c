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

static UINT32 OneBaud(uint32_t baud)
{
    canConfig cfg;
    canDevice *dev = NULL;
    canFrame f, rx;
    uint32_t j;
    int ret;

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.portId = CAN_PORT_CAN1_RK3568;
    cfg.mode = CAN_MODE_POLL;
    cfg.workMode = CAN_WORK_LOOPBACK;
    cfg.bitrate = baud;
    ret = CanInit(&cfg, &dev);
    if (ret != 0) {
        return LOS_NOK;
    }
    ret = CanStart(dev);
    if (ret != 0) {
        (void)CanStop(dev, 100000);
        return LOS_NOK;
    }
    (void)memset_s(&f, sizeof(f), 0, sizeof(f));
    f.id = 0x111;
    f.len = 8;
    (void)memset_s(f.data, 8, 0x5A, 8);
    ret = CanSend(dev, &f, 100000);
    if (ret == 0) {
        for (j = 0; j < 300; j++) {
            if (CanRecv(dev, &rx) == 0) {
                break;
            }
            LOS_TaskDelay(5);
        }
        if (j >= 300 || memcmp(rx.data, f.data, 8) != 0) {
            ret = -1;
        }
    }
    (void)CanStop(dev, 100000);
    return (ret == 0) ? LOS_OK : LOS_NOK;
}

/* Summary: API; expects fails=0. */
static UINT32 Testcase(VOID)
{
    uint32_t i;
    int fails = 0;

    for (i = 0; i < 20; i++) {
        uint32_t baud = (i & 1) ? 1000000 : 500000;

        if (OneBaud(baud) != LOS_OK) {
            dprintf("[StressCan04] #%u baud=%u FAIL\n", i, baud);
            fails++;
        }
    }
    dprintf("[StressCan04] rounds=20 fails=%d\n", fails);
    ICUNIT_GOTO_EQUAL(fails, 0, fails, EXIT);
    return LOS_OK;
EXIT:
    return LOS_NOK;
}

VOID ItDriverCan304(VOID)
{
    TEST_ADD_CASE("ItDriverCan304", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_CAN, TEST_LEVEL2, TEST_FUNCTION);
}
