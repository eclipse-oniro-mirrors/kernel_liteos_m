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
#include "uart_drv.h"
#include "uart_soc_rk3568.h"

#define UART_TEST_PORT 1
#define UART1_MCR ((volatile uint32_t *)(RK3568_UART1_BASE + 0x10))

/* Summary: write with timeout 0 accepts data without draining; expects OK and 64 bytes written. */
static UINT32 Testcase(VOID)
{
    uart_attr_t a;
    static uint8_t txbuf[64];
    static uint8_t rxbuf[64];
    int32_t ret, i;

    a.baudrate = 1200; /* a slow rate keeps bytes in flight */
    a.data_bits = 8;
    a.parity = UART_PARITY_EVEN; /* valid line settings E-1 (N requires 2 stop bits) */
    a.stop_bits = 1;

    ret = uart_init(UART_TEST_PORT, &a);
    ICUNIT_GOTO_EQUAL(ret, 0, ret, EXIT);

    for (i = 0; i < 64; i++) {
        txbuf[i] = (uint8_t)(i * 3);
    }

    /* MCR internal loopback */
    *UART1_MCR |= 0x10;

    /* write(timeout=0) only accepts the data; TX is still draining in the loop (64 bytes at 1200 baud take about
     * 0.53 s). A 100 ms read catches part of the data while draining (the blocking write waits for TEMT). */
    ret = uart_write(UART_TEST_PORT, txbuf, 64, 0);
    ICUNIT_GOTO_EQUAL(ret, 64, ret, EXIT);
    ret = uart_read(UART_TEST_PORT, rxbuf, 64, 100);
    dprintf("[ApiUartRw02] write(0)+read(100ms) ret=%d (loop-delay probe)\n", ret);
    ICUNIT_GOTO_NOT_EQUAL(ret, 0, ret, EXIT); /* at least some bytes read */
    ICUNIT_GOTO_EQUAL((ret < 64), 1, ret, EXIT); /* still draining (100 ms at 1200 baud < 0.53 s) */

    /* read the rest with a long timeout */
    {
        int32_t total = ret;
        int32_t remain = 64 - total;

        while (remain > 0) {
            ret = uart_read(UART_TEST_PORT, rxbuf + total, (uint16_t)remain, 2000);
            if (ret <= 0) {
                break;
            }
            total += ret;
            remain -= ret;
        }
        dprintf("[ApiUartRw02] total=%d\n", total);
        ICUNIT_GOTO_EQUAL(total, 64, total, EXIT);
        if (memcmp(rxbuf, txbuf, 64) != 0) {
            ICUNIT_GOTO_EQUAL(1, 0, -1, EXIT);
        }
    }

    *UART1_MCR &= ~0x10U;
    (VOID)uart_deinit(UART_TEST_PORT);
    return LOS_OK;
EXIT:
    *UART1_MCR &= ~0x10U;
    (VOID)uart_deinit(UART_TEST_PORT);
    return LOS_NOK;
}

VOID ItDriverUart006(VOID)
{
    TEST_ADD_CASE("ItDriverUart006", Testcase, TEST_LOS, TEST_FN_RK3568SDRV_UART, TEST_LEVEL1, TEST_FUNCTION);
}
