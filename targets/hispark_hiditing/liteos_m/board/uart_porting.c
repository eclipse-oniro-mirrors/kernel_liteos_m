/*
 * Copyright (c) 2026 HiSilicon (Shanghai) Technologies Co., Ltd.
 * Description: HI3322 UART porting (mirror WS63 uart_porting.c)
 *
 * Provides UartPuts, sram_put_byte/get_byte, HalConsoleOutput and, when the
 * shell is enabled, the interrupt-driven console input (UartGetc, UartRxIrqInit).
 *
 * NOTE: securec (libboundscheck) already provides strong definitions of
 * vsnprintf_s / memset_s / memcpy_s and is linked into OHOS_Image. An
 * earlier version of this file declared weak overrides of those three
 * functions as a fallback "in case securec gets excluded"; measurements
 * showed securec was always linked so the weak overrides were dead code
 * (confirmed by llvm-nm: final image has the securec versions as `t`,
 * weak overrides never applied). Removed to avoid drift and the known
 * %lld / %p bugs in the hand-rolled vsnprintf_s.
 *
 * Original version used word-aligned read-modify-write for byte access
 * (sram_put_byte/sram_get_byte). That triggers traps on certain DTCM/flash
 * addresses (likely because word read crosses a PMP sub-region boundary or
 * hits a read-only region). hs-fbb uses plain byte accesses via musl's
 * vsnprintf + standard libc memset, with no such issue. Switched here to
 * direct byte pointer access to match hs-fbb behavior.
 */

#include "los_compiler.h"
#include "los_debug.h"
#include "soc.h"
#include "board.h"
#include "uart.h"
#include <stdarg.h>
#ifdef LOSCFG_SHELL
#include "los_event.h"
#include "los_interrupt.h"
#endif

void sram_put_byte(void *addr, uint8_t c)
{
    *(volatile uint8_t *)addr = c;
}

uint8_t sram_get_byte(const void *addr)
{
    return *(const volatile uint8_t *)addr;
}

VOID UartPuts(const CHAR *s, UINT32 len, BOOL isLock)
{
    (VOID)isLock;
    UINT32 i;
    for (i = 0; i < len; i++) {
        while (UART0_FIFO_STATUS & UART_TX_FIFO_FULL) {}
        UART0_DATA = (uint32_t)sram_get_byte(&s[i]);
    }
}

#ifdef LOSCFG_SHELL
/*
 * Console input for the shell, modeled on the uart driver of the LiteOS in the
 * fbb SDK (drivers/uart/hq_uart_v5xx/hq_uart_driver.c): the uart receive
 * interrupt handler moves the hardware FIFO into a software ring buffer and
 * notifies the reader, and the reader waits for that notification instead of
 * polling the hardware. The reader is ShellStdinLoop() of the kernel shell,
 * which waits for g_shellInputEvent and then calls UartGetc().
 */
#define UART_RX_RING_SIZE       256     /* power of two */
#define UART_RX_RING_MASK       (UART_RX_RING_SIZE - 1)
#define UART_RX_IRQ_PRIO        1       /* above the tick interrupt (prio 2), so the RX FIFO never overruns */

extern EVENT_CB_S g_shellInputEvent;

STATIC CHAR g_uartRxRing[UART_RX_RING_SIZE];
STATIC volatile UINT16 g_uartRxHead;    /* advanced by the interrupt handler */
STATIC volatile UINT16 g_uartRxTail;    /* advanced by the reader */

STATIC VOID UartRecvData(CHAR ch)
{
    UINT16 next = (UINT16)((g_uartRxHead + 1) & UART_RX_RING_MASK);

    if (next != g_uartRxTail) {         /* a full buffer drops the new byte */
        g_uartRxRing[g_uartRxHead] = ch;
        g_uartRxHead = next;
    }
}

STATIC VOID UartDataNotify(VOID)
{
    (VOID)LOS_EventWrite(&g_shellInputEvent, 0x1);
}

STATIC UINT32 UartRecvFifo(VOID)
{
    UINT32 received = 0;

    /* Reading the data register clears the "data available" and "character timeout" interrupts. */
    while ((UART0_FIFO_STATUS & UART_RX_FIFO_EMPTY) == 0) {
        UartRecvData((CHAR)(UART0_DATA & 0xFF));
        received++;
    }
    return received;
}

STATIC VOID UartIrqHandler(VOID)
{
    UINT32 intrEn = UART0_INTR_EN;
    UINT32 received;

    UART0_INTR_EN = 0;                  /* mask all uart interrupts */
    if ((UART0_INTR_ID & UART_INTR_ID_MASK) == UART_INTR_ID_LINE_STATUS) {
        (VOID)UART0_LINE_STATUS;        /* reading the line status register clears this interrupt */
    }
    received = UartRecvFifo();
    UART0_INTR_EN = intrEn;             /* restore the interrupt mask */

    if (received != 0) {
        UartDataNotify();
    }
}

UINT32 UartRxIrqInit(VOID)
{
    UINT32 ret;

    (VOID)UART0_LINE_STATUS;            /* clear stale error states */
    (VOID)UartRecvFifo();               /* discard what arrived before the interrupt was enabled */
    g_uartRxHead = 0;
    g_uartRxTail = 0;

    /* Only the receive interrupt is used; it covers "data available" and "character timeout". */
    UART0_INTR_EN = UART_INTR_RX_EN;

    ret = LOS_HwiCreate(NUM_HAL_INTERRUPT_UART, UART_RX_IRQ_PRIO, 0, (HWI_PROC_FUNC)UartIrqHandler, NULL);
    if (ret != LOS_OK) {
        return ret;
    }
    (VOID)LOS_HwiEnable(NUM_HAL_INTERRUPT_UART);
    /* The CLIC latches an interrupt on its rising edge. Run the handler once in case the
     * uart already signals data that arrived before the interrupt was enabled. */
    (VOID)LOS_HwiTrigger(NUM_HAL_INTERRUPT_UART);
    return LOS_OK;
}
#endif /* LOSCFG_SHELL */

/* Non-blocking: returns one buffered byte, or -1 when there is none. */
INT32 UartGetc(VOID)
{
#ifdef LOSCFG_SHELL
    INT32 ret = -1;

    if (g_uartRxTail != g_uartRxHead) {
        ret = (INT32)(UINT8)g_uartRxRing[g_uartRxTail];
        g_uartRxTail = (UINT16)((g_uartRxTail + 1) & UART_RX_RING_MASK);
        if (g_uartRxTail != g_uartRxHead) {
            /* More bytes are buffered: let the shell read the next one without waiting
             * for another interrupt. */
            UartDataNotify();
        }
    }
    return ret;
#else
    if (UART0_FIFO_STATUS & UART_RX_FIFO_EMPTY) {
        return -1;
    }
    return (INT32)(UART0_DATA & 0xFF);
#endif
}

void hi3322_board_init(void)
{
}

VOID HalConsoleOutput(LogModuleType type, INT32 level, const CHAR *fmt, ...)
{
    (VOID)type;
    (VOID)level;
    CHAR buf[256];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf_s(buf, sizeof(buf), sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    if (len > 0) {
        UartPuts(buf, len, FALSE);
    }
}
