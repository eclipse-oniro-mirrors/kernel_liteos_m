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
/* ItDriverNet202: NetInit/NetSend/NetRecv parameter and state validation */
#include "it_driver_net.h"

/* Summary: NetInit/NetSend/NetRecv/NetStart(NULL); expects OK/NET_EINVAL/NET_ENODEV/... */
static UINT32 Testcase(VOID)
{
    netConfig cfg;
    netDevice *dev = NULL;
    uint8_t frame[64];
    uint32_t len;
    int ret;

    ItDriverNetCfgAutoneg(&cfg);
    ret = NetInit(NULL, &dev);
    ICUNIT_GOTO_EQUAL(ret, NET_EINVAL, ret, EXIT);
    ret = NetInit(&cfg, NULL);
    ICUNIT_GOTO_EQUAL(ret, NET_EINVAL, ret, EXIT);

    cfg.portId = 99; /* unknown port */
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, NET_ENODEV, ret, EXIT);

    ItDriverNetCfgAutoneg(&cfg);
    cfg.mode = (NET_MODE_HYBRID + 1); /* invalid mode */
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, NET_EINVAL, ret, EXIT);

    ItDriverNetCfgAutoneg(&cfg);
    cfg.autoneg = 0;
    cfg.speedMbps = 1000; /* 1000BASE-T cannot be forced */
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, NET_EINVAL, ret, EXIT);

    ItDriverNetCfgAutoneg(&cfg);
    cfg.autoneg = 0;
    cfg.speedMbps = 0; /* force mode without a legal speed */
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, NET_EINVAL, ret, EXIT);

    ItDriverNetCfgAutoneg(&cfg);
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* READY (init done, not started): data-path calls must fail -EIO */
    ItDriverNetFillFrame(frame, sizeof(frame));
    ret = NetSend(dev, frame, sizeof(frame));
    ICUNIT_GOTO_EQUAL(ret, NET_EIO, ret, EXIT);
    ret = NetRecv(dev, frame, sizeof(frame), &len);
    ICUNIT_GOTO_EQUAL(ret, NET_EIO, ret, EXIT);

    ret = NetStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* RUNNING: re-init must fail -EBUSY */
    ret = NetInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, NET_EBUSY, ret, EXIT);

    ret = NetStop(dev, 100000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)NetStop(dev, 100000);
    }
    return LOS_NOK;
}

VOID ItDriverNet202(VOID)
{
    TEST_ADD_CASE("ItDriverNet202", Testcase, TEST_LOS, TEST_FN_RK3568SDRVRSV_GMAC, TEST_LEVEL0, TEST_FUNCTION);
}
