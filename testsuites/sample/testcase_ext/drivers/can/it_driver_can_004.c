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

/* Summary: CanInit/CanSend/CanStart/CanStop(&cfg); expects OK/-5/-22. */
static UINT32 Testcase(VOID)
{
    canConfig cfg;
    canDevice *dev = NULL;
    canFrame f;
    int ret;

    (void)memset_s(&cfg, sizeof(cfg), 0, sizeof(cfg));
    cfg.portId = CAN_PORT_CAN1_RK3568;
    cfg.mode = CAN_MODE_POLL;
    cfg.workMode = CAN_WORK_LOOPBACK;
    cfg.bitrate = 500000;
    cfg.fdEnable = 1; /* the RTR+FD combination needs the FD path */
    ret = CanInit(&cfg, &dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (void)memset_s(&f, sizeof(f), 0, sizeof(f));
    f.id = 0x123;
    f.len = 8;
    (void)memset_s(f.data, sizeof(f.data), 0x55, 8);

    /* Send while not RUNNING: -EIO */
    ret = CanSend(dev, &f, 100000);
    ICUNIT_GOTO_EQUAL(ret, -5, ret, EXIT);

    /* frame NULL -> -EINVAL */
    ret = CanSend(dev, NULL, 100000);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    ret = CanStart(dev);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    /* EFF id out of range (>0x1fffffff): -EINVAL */
    f.flags = CAN_FRAME_EFF;
    f.id = 0x20000000;
    ret = CanSend(dev, &f, 100000);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    /* standard id out of range (>0x7ff): -EINVAL */
    f.flags = 0;
    f.id = 0x800;
    ret = CanSend(dev, &f, 100000);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    /* RTR + FDF combination: -EINVAL */
    f.id = 0x123;
    f.flags = CAN_FRAME_RTR | CAN_FRAME_FDF;
    ret = CanSend(dev, &f, 100000);
    ICUNIT_GOTO_EQUAL(ret, -22, ret, EXIT);

    /* control: a valid frame returns 0 */
    f.flags = 0;
    f.id = 0x123;
    ret = CanSend(dev, &f, 100000);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    (void)CanStop(dev, 100000);
    return LOS_OK;
EXIT:
    if (dev != NULL) {
        (void)CanStop(dev, 100000); /* stop here so a RUNNING device does not leak into later cases */
    }
    return LOS_NOK;
}

VOID ItDriverCan004(VOID)
{
    TEST_ADD_CASE("ItDriverCan004", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_CAN, TEST_LEVEL1, TEST_FUNCTION);
}
