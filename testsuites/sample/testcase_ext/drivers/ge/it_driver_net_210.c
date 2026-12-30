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
/* ItDriverNet210: rx path with live traffic (PRECONDITION: the peer host on the
 * GMAC1 segment generates broadcast traffic, e.g. pings any address of the
 * 192.168.101.0/24 subnet; ambient SSDP/ARP traffic usually suffices) */
#include "it_driver_net.h"

/* Summary: NetInit/NetStart/NetGetLinkInfo/NetRecv(&cfg); expects OK/1, linkUp=1. */
static UINT32 Testcase(VOID)
{
    netConfig cfg;
    netDevice *dev = NULL;
    netLinkInfo li;
    uint8_t frame[NET_FRAME_SIZE];
    uint32_t len = 0;
    netStats st;
    int linkUp = 0;
    int got = 0;
    int poll;
    int ret;

    ItDriverNetCfgAutoneg(&cfg);
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ret = NetStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* NetInit(autoneg) restarts autonegotiation: the link bounces for ~3s
     * before it is usable again. Wait for it first (tick = 1ms). */
    for (poll = 0; poll < 500; poll++) { /* up to ~5s */
        if ((NetGetLinkInfo(dev, &li) == 0) && li.linkUp) {
            linkUp = 1;
            break;
        }
        LOS_TaskDelay(10);
    }
    ICUNIT_GOTO_EQUAL(linkUp, 1, linkUp, EXIT);

    for (poll = 0; poll < 150; poll++) { /* up to ~15s */
        ret = NetRecv(dev, frame, sizeof(frame), &len);
        if (ret == 0) {
            got = 1;
            break;
        }
        LOS_TaskDelay(100); /* 100ms per iteration (tick = 1ms) */
    }
    ICUNIT_GOTO_EQUAL(got, 1, got, EXIT);
    ICUNIT_GOTO_EQUAL((len >= 60) && (len <= 1514), 1, len, EXIT);

    ret = NetGetStats(dev, &st);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    ICUNIT_GOTO_NOT_EQUAL(st.rxDelivered, 0, st.rxDelivered, EXIT);

    ret = NetStop(dev, 100000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)NetStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverNet210(VOID)
{
    TEST_ADD_CASE("ItDriverNet210", Testcase, TEST_LOS, TEST_FN_RK3568SDRVRSV_GMAC, TEST_LEVEL0, TEST_FUNCTION);
}
