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
#include "it_driver_net.h"

/* Summary: NetInit/NetStart/NetStop/NetGetLinkInfo(&cfg); expects fails=0. */
static UINT32 Testcase(VOID)
{
    netConfig cfg;
    netDevice *dev = NULL;
    netLinkInfo info;
    int i, ret, fails = 0;

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.portId = NET_PORT_GMAC1_RK3568;
    cfg.mode = NET_MODE_POLL;
    cfg.autoneg = 0;
    cfg.speedMbps = 100;
    cfg.fullDuplex = 1;

    for (i = 0; i < 30; i++) {
        ret = NetInit(&cfg, &dev);
        if (ret != 0) {
            dprintf("[StressNet02] #%d init=%d\n", i, ret);
            fails++;
            break;
        }
        ret = NetStart(dev);
        if (ret != 0) {
            fails++;
            break;
        }
        ret = NetStop(dev, 100000);
        if (ret != 0) {
            dprintf("[StressNet02] #%d stop=%d\n", i, ret);
            fails++;
            break;
        }
        /* sample the link every 5 rounds */
        if ((i % 5) == 4) {
            ret = NetInit(&cfg, &dev);
            if (ret == 0) {
                (VOID)NetStart(dev);
                ret = NetGetLinkInfo(dev, &info);
                if (ret != 0 || info.valid != 1 || info.linkUp != 1) {
                    dprintf("[StressNet02] #%d link v=%u up=%u\n", i, info.valid, info.linkUp);
                    fails++;
                }
                (VOID)NetStop(dev, 100000);
            }
        }
    }
    dprintf("[StressNet02] rounds=%d fails=%d (ResLeak watch)\n", i, fails);
    ICUNIT_GOTO_EQUAL(fails, 0, fails, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (VOID)NetStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverNet302(VOID)
{
    TEST_ADD_CASE("ItDriverNet302", Testcase, TEST_LOS, TEST_FN_RK3568SDRVRSV_GMAC, TEST_LEVEL1, TEST_FUNCTION);
}
