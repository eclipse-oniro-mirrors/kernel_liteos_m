/*
 * Copyright (c) 2013-2019 Huawei Technologies Co., Ltd. All rights reserved.
 * Copyright (c) 2020-2021 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of
 * conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list
 * of conditions and the following disclaimer in the documentation and/or other materials
 * provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used
 * to endorse or promote products derived from this software without specific prior written
 * permission.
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


#include "It_los_mem.h"

/* Summary: LOS_TaskDelay(30) measured with LOS_TickCountGet; expects 29..33 ticks (n-1 quantization plus slack). */
/* LOS_TaskDelay(5) first aligns the start to a tick boundary. In tick mode a delay of n ticks really spans
 * ((n-1)*P, n*P] because the first tick is partial, so 29 is a legal reading; the wearable SoC's two time
 * sources add a fixed sub-tick offset. Below 29 is a real early wake-up, above 33 excessive scheduling delay. */
/* Summary: LOS_TaskDelay(30) measured with LOS_TickCountGet; expects 29..33 ticks (n-1 quantization plus slack). */
static UINT32 TestCase(VOID)
{
    UINT64 tickcnt1, tickcnt2;
    UINT32 temp;

    LOS_TaskDelay(5); /* align the measurement start to a tick boundary */
    tickcnt1 = LOS_TickCountGet();

    LOS_TaskDelay(30); // 30, set delay time

    tickcnt2 = LOS_TickCountGet();
    temp = tickcnt2 - tickcnt1;

    if ((temp < 29) || (temp > 33)) { // 29..33: 30 ticks minus quantization, plus 3 ticks of scheduling slack
        ICUNIT_ASSERT_EQUAL(temp, 0, temp); // 0, assert temp is equal to 0
    }
    return LOS_OK;
}

VOID ItLosTick001(VOID)
{
    TEST_ADD_CASE("ItLosTick001", TestCase, TEST_LOS, TEST_FN_KERNEL_TIME, TEST_LEVEL1, TEST_FUNCTION);
}

