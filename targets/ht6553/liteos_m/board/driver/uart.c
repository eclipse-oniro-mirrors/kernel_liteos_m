/*
 * HT655x console UART driver (register level).
 *
 * Two console ports are selectable at build time:
 *
 *   HT655X_CONSOLE_UART1 = 0 (default): UART6
 *     PG.12 = AF8 UART6_TX, PG.11 = AF8 UART6_RX, UART6 @ 0x40007800,
 *     APB1CLKCTRL.UART6_EN = bit12, GPIOG clock = AHBCLKCTRL bit6.
 *
 *   HT655X_CONSOLE_UART1 = 1: USART1 (new board)
 *     PC.0 = AF7 USART1_TX, PC.1 = AF7 USART1_RX (per the pin-mux table:
 *     PC.0 AF7 = TX1, PC.1 AF7 = RX1), USART1 @ 0x40004400,
 *     APB1CLKCTRL.USART1_EN = bit8, GPIOC clock = AHBCLKCTRL bit2
 *     (AHBCLKCTRL: GPIOA=bit0, GPIOB=1, GPIOC=2, GPIOD=3, GPIOE=4,
 *      GPIOG=6, GPIOH=7; bit5 unused on this package).
 *     GPIOC: IOCFG @ 0x40020800, AFCFG0 @ 0x40020804 (PC.0..PC.7).
 *
 * Common: 115200 8N1, TX polling (RX polled by ShellInputTask), Pclk1 = 16MHz
 * (HSI reset default, no PLL) -> SREL = 0x8B.
 * CMU registers are write-protected: WPREG @ 0x40023800, unlock 0xA55A.
 */

#include <stdint.h>
#include "uart.h"
#include "los_interrupt.h"
#include "los_printf.h"
#include "los_base.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

/* Temporary bring-up switch: route the console to USART1 (PC.0/PC.1) instead
 * of UART6 (PG.11/PG.12). Set to 0 to go back to the old board. */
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

/* 115200 @ 16MHz: divider config = 0x8B (man<<4 | fra) */
#define UART_SREL_115200_16M   0x8BUL

/* Unlock CMU write protection; retry because a board-level glitch can drop it. */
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
    /* 1. unlock CMU, enable console GPIO port and console UART clocks */
    CmuUnlock();
    AHBCLKCTRL |= (0x1UL << CONSOLE_GPIO_CLK_BIT);
    APB1CLKCTRL |= (0x1UL << CONSOLE_CLK_BIT);
    CmuUnlock();

#if HT655X_CONSOLE_UART1
    /* 2. pin mux: PC.1 TX / PC.0 RX -> AF mode (10b), PTAF = 7 (UART0/1/2) */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 2)) | (0x2UL << 2);   /* PC.1 */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 0)) | (0x2UL << 0);   /* PC.0 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 4)) | (CONSOLE_AF << 4); /* PC.1 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 0)) | (CONSOLE_AF << 0); /* PC.0 */
#else
    /* 2. pin mux: PG.12 TX / PG.11 RX -> AF mode (10b), PTAF = 8 (UART6) */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 24)) | (0x2UL << 24);   /* PG.12 */
    CONSOLE_IOCFG = (CONSOLE_IOCFG & ~(0x3UL << 22)) | (0x2UL << 22);   /* PG.11 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 16)) | (CONSOLE_AF << 16); /* PG.12 */
    CONSOLE_AFCFG = (CONSOLE_AFCFG & ~(0xFUL << 12)) | (CONSOLE_AF << 12); /* PG.11 */
#endif

    /* 3. baud rate + enable TX/RX */
    CONSOLE_SREL = UART_SREL_115200_16M;
    CONSOLE_CON1 = UART_CON1_USEN | UART_CON1_TXEN | UART_CON1_RXEN;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
