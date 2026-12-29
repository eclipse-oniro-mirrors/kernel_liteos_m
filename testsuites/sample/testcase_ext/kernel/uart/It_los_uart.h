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
 * rk3568_m UART driver ICUnit integration tests (LEVEL0): wraps the board
 * UART driver public API into ICUnit cases.  Test port is UART3; the
 * console (UART2, master-shared) is never touched.
 */

#ifndef _IT_LOS_UART_H
#define _IT_LOS_UART_H

#include "los_typedef.h"
#include "los_toolchain.h"
#include "uart_drv.h"
#include "uart_board_cfg.h"

#define UART_TEST_PORT  3  /* product-convention UART3 (M1, 20-pin J9903) */
#define UART_TEST_LEN  64

/* MCR internal loopback: MCR.LOOP (bit 4, 16550) written directly - the
 * driver's loop helper is STATIC, so the register write is done here. */
#define UART3_BASE 0xFE670000UL
#define UART_REG_MCR 0x10
#define UART_MCR_LOOP 0x10

STATIC INLINE VOID UartTestMcrLoopOn(VOID)
{
    volatile UINT32 *mcr = (volatile UINT32 *)(UART3_BASE + UART_REG_MCR);
    *mcr |= UART_MCR_LOOP;
}

STATIC INLINE VOID UartTestMcrLoopOff(VOID)
{
    volatile UINT32 *mcr = (volatile UINT32 *)(UART3_BASE + UART_REG_MCR);
    *mcr &= ~UART_MCR_LOOP;
}

/* standard 8-E-1 line attribute */
STATIC INLINE uart_attr_t UartTestAttrDefault(VOID)
{
    uart_attr_t attr = {
        .baudrate = 115200,
        .data_bits = 8,
        .parity = UART_PARITY_EVEN,
        .stop_bits = 1,
    };
    return attr;
}

VOID ItLosUart001(VOID);
VOID ItLosUart002(VOID);
VOID ItLosUart003(VOID);
VOID ItLosUart004(VOID);
VOID ItLosUart005(VOID);
VOID ItLosUart006(VOID);

#endif /* _IT_LOS_UART_H */
