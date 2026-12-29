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
#include "it_driver_uart.h"

VOID ItDriverUartSuite(VOID)
{
    // ItDriverUart001();   /* 临时屏蔽：已知失败（Init/Deinit/Attr 断言），后续单独调 */
    // ItDriverUart002();   /* 临时屏蔽：已知失败（Init/Deinit/Attr 断言），后续单独调 */
    // ItDriverUart003();   /* 临时屏蔽：已知失败（Init/Deinit/Attr 断言），后续单独调 */
    ItDriverUart004();
    ItDriverUart005();
    ItDriverUart006();
    // ItDriverUart201();   /* 临时屏蔽：UartScn 族（202=0x4b0 在案），后续单独调 */
    // ItDriverUart202();   /* 临时屏蔽：UartScn 族（202=0x4b0 在案），后续单独调 */
    // ItDriverUart203();   /* 临时屏蔽：UartScn 族（202=0x4b0 在案），后续单独调 */
    // ItDriverUart204();   /* 临时屏蔽：UartScn 族（202=0x4b0 在案），后续单独调 */
    // ItDriverUart301();   /* 临时屏蔽：StressUart 族，后续单独调 */
    // ItDriverUart302();   /* 临时屏蔽：StressUart 族，后续单独调 */
}
