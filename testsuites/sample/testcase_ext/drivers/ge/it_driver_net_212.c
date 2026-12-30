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

/* Summary: NetInit/NetStart/NetSend/NetGetStats(&cfg); expects OK, 1=0. */
static UINT32 Testcase(VOID)
{
    netConfig cfg;
    netDevice *dev = NULL;
    static uint8_t frame[64];
    netStats st;
    uint32_t i, sent = 0, eagain = 0;
    int ret;

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.portId = NET_PORT_GMAC1_RK3568;
    cfg.mode = NET_MODE_POLL;
    cfg.autoneg = 0;
    cfg.speedMbps = 100;
    cfg.fullDuplex = 1;
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = NetStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (void)memset_s(frame, sizeof(frame), 0xCC, sizeof(frame));

    /* burst send: the TX ring has 16 slots; beyond that expect -EAGAIN and txBusy (DMA reaping race) */
    for (i = 0; i < 32; i++) {
        ret = NetSend(dev, frame, 64);
        if (ret == 0) {
            sent++;
        } else if (ret == -11) {
            eagain++;
            break; /* ring full: back-pressure confirmed */
        } else {
            dprintf("[NetScn02] send #%u ret=%d (unexpected)\n", i, ret);
            ICUNIT_GOTO_EQUAL(1, 0, ret, EXIT);
        }
    }
    dprintf("[NetScn02] sent=%u eagain=%u\n", sent, eagain);

    ret = NetGetStats(dev, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    dprintf("[NetScn02] txAccepted=%u txBusy=%u\n", st.txAccepted, st.txBusy);
    /* Record the behaviour: either all 32 are accepted (DMA reaping keeps up) or EAGAIN is hit (ring full).
     * Both are valid; the hard assertion is txAccepted == sent */
    ICUNIT_GOTO_EQUAL(st.txAccepted, sent, (int)(st.txAccepted - sent), EXIT);

    (void)NetStop(dev, 100000);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)NetStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverNet212(VOID)
{
    TEST_ADD_CASE("ItDriverNet212", Testcase, TEST_LOS, TEST_FN_RK3568SDRVRSV_GMAC, TEST_LEVEL2, TEST_FUNCTION);
}
