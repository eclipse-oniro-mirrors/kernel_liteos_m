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
 * HT655x console UART driver (register level).
 * 115200 8N1, TX polling, Pclk1 = 16MHz -> SREL = 0x8B.
 * CMU write-protected: WPREG @ 0x40023800, unlock 0xA55A.
 * CONSOLE_UART1=1: USART1 @0x40004400, PC.0/PC.1 AF7, APB1 bit8, GPIOC AHB bit2.
 * CONSOLE_UART1=0: UART6 @0x40007800, PG.11/PG.12 AF8, APB1 bit12, GPIOG AHB bit6.
 */

#include <stdint.h>
#include "uart.h"
#include "los_config.h"
#include "los_interrupt.h"
#include "los_printf.h"
#include "los_base.h"
#include "los_tick.h"
#include "los_hwi.h"
#include "los_event.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#if defined(LOSCFG_SHELL)
/* shell input wakeup: shmsg.c 的 shell 任务挂起在这个事件上; 由 RX 中断写入 */
extern EVENT_CB_S g_shellInputEvent;
#endif

/* Console port select: 1 = USART1 (PC.0/PC.1), 0 = UART6 (PG.11/PG.12). */
#ifndef HT655X_CONSOLE_UART1
#define HT655X_CONSOLE_UART1 1
#endif

#define REG32(addr)   (*(volatile uint32_t *)(uintptr_t)(addr))

/* CMU (write-protected) */
#define WPREG                  REG32(0x40023800UL)
#define AHBCLKCTRL             REG32(0x400238A0UL)
#define APB1CLKCTRL            REG32(0x400238B0UL)

#if HT655X_CONSOLE_UART1
/* USART1 console: GPIOC (AHB bit2) + APB1 bit8, PC.0 RX / PC.1 TX, AF7 */
#define CONSOLE_GPIO_CLK_BIT   2UL
#define CONSOLE_CLK_BIT        8UL
#define CONSOLE_IOCFG          REG32(0x40020800UL)
#define CONSOLE_AFCFG          REG32(0x40020804UL)
#define CONSOLE_AF             0x7UL
#define CONSOLE_STA            REG32(0x40004400UL)
#define CONSOLE_SBUF           REG32(0x40004404UL)
#define CONSOLE_SREL           REG32(0x40004408UL)
#define CONSOLE_CON1           REG32(0x4000440CUL)
#else
/* UART6 console: GPIOG (AHB bit6) + APB1 bit12, PG.11 RX / PG.12 TX, AF8 */
#define CONSOLE_GPIO_CLK_BIT   6UL
#define CONSOLE_CLK_BIT        12UL
#define CONSOLE_IOCFG          REG32(0x40021800UL)
#define CONSOLE_AFCFG          REG32(0x40021808UL)   /* AFCFG1: PG.8..PG.15 */
#define CONSOLE_AF             0x8UL
#define CONSOLE_STA            REG32(0x40007800UL)
#define CONSOLE_SBUF           REG32(0x40007804UL)
#define CONSOLE_SREL           REG32(0x40007808UL)
#define CONSOLE_CON1           REG32(0x4000780CUL)
#endif

#define UART_STA_TXDE          (0x1UL << 7)
#define UART_STA_RXDNE         (0x1UL << 5)
#define UART_CON1_USEN         (0x1UL << 13)
#define UART_CON1_TXEN         (0x1UL << 3)
#define UART_CON1_RXEN         (0x1UL << 2)
#define UART_CON1_RXDNEIE      (0x1UL << 5)   /* RX 数据就绪中断使能 */
#define UART_CON1_IDLEIE       (0x1UL << 4)   /* 空闲线中断使能 */

/* 控制台 UART 全局中断号 (手册 8.3 中断向量表) */
#if HT655X_CONSOLE_UART1
#define CONSOLE_IRQ_NUM        37U   /* USART1, 向量 0x000000D4 */
#else
#define CONSOLE_IRQ_NUM        42U   /* UART6,  向量 0x000000E8 */
#endif

/* 115200 @ 16MHz: divider config = 0x8B (man<<4 | fra) */
#define UART_SREL_115200_16M   0x8BUL

/* Unlock CMU write protection (retry: a glitch can drop it). */
static VOID CmuUnlock(VOID)
{
    for (UINT32 i = 0; i < 16U; i++) {
        WPREG = 0x0000A55AUL;
        if (WPREG == 0x0001UL) {
            return;
        }
    }
}

INT32 UartPutc(INT32 c, VOID *file)
{
    (void)file;
    for (UINT32 t = 0; t < 200000UL; t++) {
        if ((CONSOLE_STA & UART_STA_TXDE) != 0UL) {
            CONSOLE_SBUF = (uint32_t)(uint8_t)c;
            return c;
        }
    }
    return c;   /* never block forever */
}

#if defined(LOSCFG_SHELL)
#define UART_RX_RING_LEN 256U
static volatile UINT8  g_rxRing[UART_RX_RING_LEN];
static volatile UINT16 g_rxHead = 0;
static volatile UINT16 g_rxTail = 0;

INT32 UartGetc(VOID)
{
    UINT16 tail = g_rxTail;
    UINT8 c;

    if (tail == g_rxHead) {
        return 0;
    }
    c = g_rxRing[tail];
    g_rxTail = (UINT16)((tail + 1U) % UART_RX_RING_LEN);
    return (INT32)c;
}

BOOL UartRxReady(VOID)
{
    return (g_rxTail != g_rxHead) ? TRUE : FALSE;
}
#else
INT32 UartGetc(VOID)
{
    if ((CONSOLE_STA & UART_STA_RXDNE) == 0UL) {
        return 0;
    }
    return (INT32)(CONSOLE_SBUF & 0xFFUL);
}

BOOL UartRxReady(VOID)
{
    return ((CONSOLE_STA & UART_STA_RXDNE) != 0UL) ? TRUE : FALSE;
}
#endif /* LOSCFG_SHELL */

VOID UartPutChar(UINT8 ch)
{
    (VOID)UartPutc((INT32)ch, NULL);
}

/* 丢弃 RX 环中已到达的残留字节 (YMODEM 会话首尾清理用)。 */
VOID UartRxFlush(VOID)
{
#if defined(LOSCFG_SHELL)
    g_rxTail = g_rxHead;
#else
    for (UINT32 i = 0; i < 64U; i++) {
        if ((CONSOLE_STA & UART_STA_RXDNE) == 0UL) {
            break;
        }
        (VOID)(CONSOLE_SBUF & 0xFFUL);
    }
#endif
}

BOOL UartGetChar(UINT8 *ch, UINT32 timeoutMs)
{
    UINT32 stepMs = 1000U / LOSCFG_BASE_CORE_TICK_PER_SECOND;
    UINT32 ticks;
    UINT32 start;

    if (ch == NULL) {
        return FALSE;
    }
    if (stepMs == 0U) {
        stepMs = 1U;
    }
    ticks = timeoutMs / stepMs + 1U;
    start = LOS_TickCountGet();
    while (!UartRxReady()) {
        if ((LOS_TickCountGet() - start) >= ticks) {
            return FALSE;
        }
#if defined(LOSCFG_SHELL)
        (VOID)LOS_EventRead(&g_shellInputEvent, 0x1U, LOS_WAITMODE_OR | LOS_WAITMODE_CLR,
                            ticks);
#else
        (VOID)LOS_TaskDelay(1);
#endif
    }
    *ch = (UINT8)UartGetc();
    return TRUE;
}

VOID UartPuts(const CHAR *s, UINT32 len, BOOL isLock)
{
    UINT32 intSave = 0;
    if (isLock == UART_WITH_LOCK) {
        intSave = LOS_IntLock();
    }
    for (UINT32 i = 0; i < len; i++) {
        UartPutc((INT32)s[i], NULL);
    }
    if (isLock == UART_WITH_LOCK) {
        LOS_IntRestore(intSave);
    }
}

VOID UartInit(VOID)
{
    /* unlock CMU, enable console GPIO port and console UART clocks */
    CmuUnlock();
    AHBCLKCTRL |= (0x1UL << CONSOLE_GPIO_CLK_BIT);
    APB1CLKCTRL |= (0x1UL << CONSOLE_CLK_BIT);
    CmuUnlock();

#if HT655X_CONSOLE_UART1
    /* pin mux: PC.1 TX / PC.0 RX -> AF mode (10b), PTAF = 7 (UART0/1/2) */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 2)) | (0x2UL << 2);   /* PC.1 */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 0)) | (0x2UL << 0);   /* PC.0 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 4)) | (CONSOLE_AF << 4); /* PC.1 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 0)) | (CONSOLE_AF << 0); /* PC.0 */
#else
    /* pin mux: PG.12 TX / PG.11 RX -> AF mode (10b), PTAF = 8 (UART6) */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 24)) | (0x2UL << 24);   /* PG.12 */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 22)) | (0x2UL << 22);   /* PG.11 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 16)) | (CONSOLE_AF << 16); /* PG.12 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 12)) | (CONSOLE_AF << 12); /* PG.11 */
#endif

    /* baud rate + enable TX/RX */
    CONSOLE_SREL = UART_SREL_115200_16M;
    CONSOLE_CON1 = UART_CON1_USEN | UART_CON1_TXEN | UART_CON1_RXEN;
}

#if defined(LOSCFG_SHELL)
STATIC VOID Uart1RxIrqHandler(VOID)
{
    UINT32 sta = CONSOLE_STA;

    if ((sta & UART_STA_RXDNE) != 0UL) {
        UINT8 c = (UINT8)(CONSOLE_SBUF & 0xFFUL);
        UINT16 next = (UINT16)((g_rxHead + 1U) % UART_RX_RING_LEN);

        if (next != g_rxTail) {              /* 环满则丢弃该字节 */
            g_rxRing[g_rxHead] = c;
            g_rxHead = next;
        }
        (VOID)LOS_EventWrite(&g_shellInputEvent, 0x1U);
    }
}

/* 在 shell 任务启动前注册 (向量表已由 HalHwiInit 重定向到 RAM 的 g_hwiForm)。 */
VOID UartRxIrqRegister(VOID)
{
    (VOID)LOS_HwiCreate(CONSOLE_IRQ_NUM, 0, 0, (HWI_PROC_FUNC)Uart1RxIrqHandler, 0);
    LOS_HwiEnable(CONSOLE_IRQ_NUM);
    CONSOLE_CON1 |= UART_CON1_RXDNEIE;       /* 开 RX 数据就绪中断 */
}
#endif /* LOSCFG_SHELL */

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
