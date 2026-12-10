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
 * STM32F407VET6 USART1 driver (register level): PA9/PA10 AF7, 115200 8N1,
 * TX polling output.
 * USART1 kernel clock = PCLK2 = SYSCLK/1 = HSI 16MHz (reset default).
 */

#include <stdint.h>
#include "uart.h"
#include "los_config.h"
#include "los_interrupt.h"
#include "los_printf.h"
#include "los_tick.h"
/* Under LOSCFG_BOX, los_base.h renames this driver's UartPuts to SYS_UartPuts
 * (dispatch-table slot); the plain name is the COMMON_TEXT syscall veneer. */
#include "los_base.h"
#include "los_hwi.h"
#include "los_event.h"
#include "los_task.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#if defined(LOSCFG_SHELL)
/* shell input wakeup (shmsg.c): the shell task pends on this event and
 * then polls UartGetc; only the ISR ever writes it. UartGetChar below
 * shares it while a command (ymodem) owns the shell task. */
extern EVENT_CB_S g_shellInputEvent;
#endif

#define REG32(addr)   (*(volatile uint32_t *)(uintptr_t)(addr))

#define RCC_BASE               (0x40023800UL)
#define RCC_AHB1ENR            REG32(RCC_BASE + 0x30UL)   /* GPIOAEN: bit 0 */
#define RCC_APB2ENR            REG32(RCC_BASE + 0x44UL)   /* USART1EN: bit 4 */

/* GPIOA pin bitfields */
#define GPIOA_BASE_ADDR        (0x40020000UL)
#define GPIOA_MODER            REG32(GPIOA_BASE_ADDR + 0x00UL)
#define GPIOA_OSPEEDR          REG32(GPIOA_BASE_ADDR + 0x08UL)
#define GPIOA_PUPDR            REG32(GPIOA_BASE_ADDR + 0x0CUL)
#define GPIOA_AFRH             REG32(GPIOA_BASE_ADDR + 0x24UL)

#define USART1_BASE_ADDR       (0x40011000UL)
#define USART1_SR              REG32(USART1_BASE_ADDR + 0x00UL)
#define USART1_DR              REG32(USART1_BASE_ADDR + 0x04UL)
#define USART1_BRR             REG32(USART1_BASE_ADDR + 0x08UL)
#define USART1_CR1             REG32(USART1_BASE_ADDR + 0x0CUL)
#define USART1_CR3             REG32(USART1_BASE_ADDR + 0x14UL)

#define USART_SR_RXNE          (0x1UL << 5)
#define USART_SR_ORE           (0x1UL << 3)
#define USART_SR_TXE           (0x1UL << 7)
#define USART_SR_IDLE          (0x1UL << 4)
#define USART_CR1_UE           (0x1UL << 13)
#define USART_CR1_TE           (0x1UL << 3)
#define USART_CR1_RE           (0x1UL << 2)
#define USART_CR1_IDLEIE       (0x1UL << 4)
#define USART_CR3_DMAR         (0x1UL << 6)

#define DMA2_BASE_ADDR         (0x40026400UL)
#define DMA2_HIFCR             REG32(DMA2_BASE_ADDR + 0x0CUL)   /* stream4-7 标志清零 */
#define DMA2_S5_CR             REG32(DMA2_BASE_ADDR + 0x88UL)   /* stream5: 0x10 + 0x18*5 */
#define DMA2_S5_NDTR           REG32(DMA2_BASE_ADDR + 0x8CUL)
#define DMA2_S5_PAR            REG32(DMA2_BASE_ADDR + 0x90UL)
#define DMA2_S5_M0AR           REG32(DMA2_BASE_ADDR + 0x94UL)
#define DMA2_S5_CHSEL          (0x4UL << 25)   /* channel 4 = USART1_RX */
#define DMA2_S5_CLEAR_MASK     (0x55400UL)     /* FEIF/DMEIF/TEIF/HTIF/TCIF of stream5 */

#define UART_BAUDRATE          115200UL
#define UART_PCLK              16000000UL /* HSI default, APB2 prescaler = 1 */

INT32 UartPutc(INT32 c, VOID *file)
{
    (void)file;
    while ((USART1_SR & USART_SR_TXE) == 0) {
    }
    USART1_DR = (uint8_t)c;
    return c;
}

#if defined(LOSCFG_SHELL)
#define UART_RX_RING_LEN 256U
STATIC volatile UINT8 g_rxRing[UART_RX_RING_LEN];
STATIC volatile UINT16 g_rxTail = 0;

/* DMA 实时写入位置 (环内偏移): NDTR 从 256 递减, 到 0 后重装 */
STATIC UINT16 UartRxDmaHead(VOID)
{
    return (UINT16)((UART_RX_RING_LEN - (DMA2_S5_NDTR & 0xFFFFUL)) % UART_RX_RING_LEN);
}

VOID UartRxFlush(VOID)
{
    g_rxTail = UartRxDmaHead();
}

INT32 UartGetc(VOID)
{
    UINT8 c;
    UINT16 head = UartRxDmaHead();
    UINT16 tail = g_rxTail;
    if (tail == head) {
        return 0;
    }
    c = g_rxRing[tail];
    g_rxTail = (UINT16)((tail + 1U) % UART_RX_RING_LEN);
    return (INT32)c;
}
#else
INT32 UartGetc(VOID)
{
    if ((USART1_SR & USART_SR_RXNE) == 0) {
        return 0;
    }
    return (INT32)(USART1_DR & 0xFFUL);
}
#endif /* LOSCFG_SHELL */

#if defined(LOSCFG_SHELL)
/* SHELL 下字节由 DMA 存入环；非 SHELL 时直接看 RXNE。 */
BOOL UartRxReady(VOID)
{
    return (g_rxTail != UartRxDmaHead()) ? TRUE : FALSE;
}
#else
BOOL UartRxReady(VOID)
{
    return ((USART1_SR & USART_SR_RXNE) != 0) ? TRUE : FALSE;
}
#endif /* LOSCFG_SHELL */

VOID UartPutChar(UINT8 ch)
{
    (VOID)UartPutc((INT32)ch, NULL);
}

BOOL UartGetChar(UINT8 *ch, UINT32 timeoutMs)
{
    UINT32 timeoutTicks;
    UINT32 startTick;

    if (ch == NULL) {
        return FALSE;
    }
    timeoutTicks = LOS_MS2Tick(timeoutMs);
    if (timeoutTicks == 0U) {
        timeoutTicks = 1U;
    }
    startTick = LOS_TickCountGet();
    while (!UartRxReady()) {
        if ((LOS_TickCountGet() - startTick) >= timeoutTicks) {
            return FALSE;
        }
#if defined(LOSCFG_SHELL)
        (VOID)LOS_EventRead(&g_shellInputEvent, 0x1U, LOS_WAITMODE_OR | LOS_WAITMODE_CLR,
                            timeoutTicks);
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
    uint32_t brr;

    RCC_AHB1ENR |= 0x1UL;          /* GPIOAEN */
    RCC_APB2ENR |= (0x1UL << 4);   /* USART1EN */

    /* PA9 (TX) / PA10 (RX): AF mode, high speed, pull up, AF7 = USART1 */
    GPIOA_MODER &= ~((0x3UL << 18) | (0x3UL << 20));
    GPIOA_MODER |= (0x2UL << 18) | (0x2UL << 20);
    GPIOA_OSPEEDR |= (0x3UL << 18) | (0x3UL << 20);
    GPIOA_PUPDR &= ~((0x3UL << 18) | (0x3UL << 20));
    GPIOA_PUPDR |= (0x1UL << 18) | (0x1UL << 20);
    GPIOA_AFRH &= ~((0xFUL << 4) | (0xFUL << 8));
    GPIOA_AFRH |= (0x7UL << 4) | (0x7UL << 8);

    /* 115200 8N1; BRR = fPCLK / baud with OVER8 = 0 */
    brr = (UART_PCLK + UART_BAUDRATE / 2) / UART_BAUDRATE;
    USART1_BRR = brr;

    USART1_CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;

#if defined(LOSCFG_SHELL)
    /* RX 走 DMA2 Stream5 Ch4 循环搬运: 配置完再开 DMAR 让请求流动 */
    RCC_AHB1ENR |= (0x1UL << 22);          /* DMA2EN */
    DMA2_S5_CR = 0;
    DMA2_HIFCR = DMA2_S5_CLEAR_MASK;       /* 清 stream5 历史标志 */
    DMA2_S5_PAR = (USART1_BASE_ADDR + 0x04UL);          /* periph: USART1_DR */
    DMA2_S5_M0AR = (uint32_t)(uintptr_t)g_rxRing;       /* mem: RX 环 (主 SRAM) */
    DMA2_S5_NDTR = UART_RX_RING_LEN;
    DMA2_S5_CR = DMA2_S5_CHSEL | (0x1UL << 10) | (0x1UL << 8);  /* MINC | CIRC, P2M byte */
    DMA2_S5_CR |= 0x1UL;                   /* EN: 环形 DMA 起转 */
    USART1_CR3 |= USART_CR3_DMAR;          /* USART1 RX 请求交给 DMA */
#endif
}

#if defined(LOSCFG_SHELL)
#define USART1_IRQn_NUM    37U

STATIC VOID Uart1IdleIrqHandler(VOID)
{
    UINT32 sr = USART1_SR;

    if ((sr & USART_SR_IDLE) != 0UL) {
        if ((sr & USART_SR_RXNE) == 0UL) {
            (VOID)USART1_DR;
        }

        (VOID)LOS_EventWrite(&g_shellInputEvent, 0x1);
    }
}

VOID UartRxIrqRegister(VOID)
{
    (VOID)LOS_HwiCreate(USART1_IRQn_NUM, 0, 0, (HWI_PROC_FUNC)Uart1IdleIrqHandler, 0);
    LOS_HwiEnable(USART1_IRQn_NUM);
    USART1_CR1 |= USART_CR1_IDLEIE;         /* unmask IDLE-line interrupts */
}
#endif /* LOSCFG_SHELL */
