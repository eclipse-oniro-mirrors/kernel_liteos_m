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

/*
 * ItLosUart004 L0: write timeout=0 (accept-only) + tx_flush
 */

#include "It_los_uart.h"
#include "iCunit.h"
#include "osTest.h"

/* Summary: UartCase004/UartTestAttrDefault/UartTestMcrLoopOn(VOID); expects UART_OK/UART_TEST_LEN. */
static UINT32 UartCase004(VOID)
{
    UINT32 ret;
    uart_attr_t attr = UartTestAttrDefault();
    UINT8 buf[UART_TEST_LEN];

    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    UartTestMcrLoopOn();

    /* timeout=0: accept-only */
    ret = (UINT32)uart_write(UART_TEST_PORT, buf, UART_TEST_LEN, 0);
    if (ret != (UINT32)UART_TEST_LEN) {
        UartTestMcrLoopOff();
        (VOID)uart_deinit(UART_TEST_PORT);
        ICUNIT_ASSERT_EQUAL(ret, UART_TEST_LEN, ret);
        return LOS_OK;
    }

    /* tx_flush blocks until wire empty */
    ret = (UINT32)uart_tx_flush(UART_TEST_PORT);
    UartTestMcrLoopOff();
    (VOID)uart_deinit(UART_TEST_PORT);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);

    return LOS_OK;
}

VOID ItLosUart004(VOID)
{
    TEST_ADD_CASE("ItLosUart004", UartCase004, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL0, TEST_FUNCTION);
}
