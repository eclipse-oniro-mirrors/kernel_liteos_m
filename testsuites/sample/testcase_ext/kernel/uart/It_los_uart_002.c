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
 * ItLosUart002 L0: API error paths (no hardware I/O)
 */

#include "It_los_uart.h"
#include "iCunit.h"
#include "osTest.h"

/* Summary: UartCase002/UartTestAttrDefault(VOID); expects UART_ERR_NOT_SUP/UART_ERR_PARAM/... */
static UINT32 UartCase002(VOID)
{
    UINT32 ret;
    uart_attr_t attr = UartTestAttrDefault();
    UINT8 buf[4];

    /* invalid port numbers */
    ret = (UINT32)uart_init(0, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_NOT_SUP, ret);
    ret = (UINT32)uart_init(10, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_NOT_SUP, ret);
    ret = (UINT32)uart_deinit(0);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_NOT_SUP, ret);

    /* NULL attr */
    ret = (UINT32)uart_init(UART_TEST_PORT, NULL);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);

    /* invalid baud (below 23: outside the 24MHz/16 divisor range) */
    attr.baudrate = 10;
    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);

    /* invalid data_bits */
    attr = UartTestAttrDefault();
    attr.data_bits = 9;
    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);

    /* invalid stop_bits */
    attr = UartTestAttrDefault();
    attr.stop_bits = 3;
    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);

    /* invalid parity enum value */
    attr = UartTestAttrDefault();
    attr.parity = (uart_parity_t)99;
    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);

    /* negative timeout not supported */
    attr = UartTestAttrDefault();
    ret = (UINT32)uart_init(UART_TEST_PORT, &attr);
    ICUNIT_ASSERT_EQUAL(ret, UART_OK, ret);
    ret = (UINT32)uart_write(UART_TEST_PORT, buf, 1, -1);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_NOT_SUP, ret);
    ret = (UINT32)uart_read(UART_TEST_PORT, buf, 1, -1);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_NOT_SUP, ret);

    /* NULL buffer on inited port */
    ret = (UINT32)uart_write(UART_TEST_PORT, NULL, 1, 100);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);
    ret = (UINT32)uart_read(UART_TEST_PORT, NULL, 1, 100);
    ICUNIT_ASSERT_EQUAL(ret, UART_ERR_PARAM, ret);

    (VOID)uart_deinit(UART_TEST_PORT);
    return LOS_OK;
}

VOID ItLosUart002(VOID)
{
    TEST_ADD_CASE("ItLosUart002", UartCase002, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL0, TEST_FUNCTION);
}
