/*
 * Copyright (c) 2026-2026 Huawei Device Co., Ltd. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided the following conditions are met:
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
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
 * ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * W25Q16 (2MB SPI NOR) driver, register level, structurally the ht6553
 * spi_flash.c (command layer verbatim) with the STM32F407 SPI1 register
 * layer: SCK=PB3, MISO=PB4, MOSI=PB5 (AF5), CS=PB0 (GPIO); mode 3
 * (CPOL=1/CPHA=1), MSB first; SPI1 clock = PCLK2 = 16MHz (HSI reset
 * default, same as the USART1 driver), prescaler /2 = 8MHz.
 */

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

#include "spi_flash.h"
#include "los_tick.h"
#include "los_printf.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

#define REG32(addr)   (*(volatile uint32_t *)(uintptr_t)(addr))

/* RCC */
#define RCC_BASE               (0x40023800UL)
#define RCC_AHB1ENR            REG32(RCC_BASE + 0x30UL)   /* GPIOBEN: bit 1 */
#define RCC_APB2ENR            REG32(RCC_BASE + 0x44UL)   /* SPI1EN:  bit 12 */
#define RCC_APB2RSTR           REG32(RCC_BASE + 0x0CUL)   /* SPI1RST: bit 12 */

#define RCC_AHB1_GPIOB         (0x1UL << 1)
#define RCC_APB2_SPI1          (0x1UL << 12)

/* GPIOB: PB3 SCK, PB4 MISO, PB5 MOSI (AF5), PB0 CS (output) */
#define GPIOB_BASE             (0x40020400UL)
#define GPIOB_MODER            REG32(GPIOB_BASE + 0x00UL)
#define GPIOB_OTYPER           REG32(GPIOB_BASE + 0x04UL)
#define GPIOB_OSPEEDR          REG32(GPIOB_BASE + 0x08UL)
#define GPIOB_PUPDR            REG32(GPIOB_BASE + 0x0CUL)
#define GPIOB_ODR              REG32(GPIOB_BASE + 0x14UL)
#define GPIOB_BSRR             REG32(GPIOB_BASE + 0x18UL)
#define GPIOB_AFRL             REG32(GPIOB_BASE + 0x20UL)

#define GPIO_MODE_OUT          1UL
#define GPIO_MODE_AF           2UL
#define GPIO_AF5_SPI1          5UL
#define GPIO_SPEED_HIGH        3UL    /* 2 bits per pin */
#define GPIO_PULL_UP           1UL    /* 2 bits per pin */

/* SPI1 */
#define SPI1_BASE              (0x40013000UL)
#define SPI1_CR1               REG32(SPI1_BASE + 0x00UL)
#define SPI1_CR2               REG32(SPI1_BASE + 0x04UL)
#define SPI1_SR                REG32(SPI1_BASE + 0x08UL)
#define SPI1_DR                REG32(SPI1_BASE + 0x0CUL)

#define SPI_CR1_SPE            (0x1UL << 6)
#define SPI_CR1_MSTR           (0x1UL << 2)
#define SPI_CR1_CPOL           (0x1UL << 1)
#define SPI_CR1_CPHA           (0x1UL << 0)
#define SPI_CR1_SSM            (0x1UL << 9)
#define SPI_CR1_SSI            (0x1UL << 8)
#define SPI_CR1_BR_DIV2        (0x0UL << 3)   /* Fspi = PCLK2 / 2 = 8MHz */

#define SPI_SR_RXNE            (0x1UL << 0)
#define SPI_SR_TXE             (0x1UL << 1)
#define SPI_SR_BSY             (0x1UL << 7)

/* SPI NOR flash commands */
#define CMD_WRITE_DIS          0x04
#define CMD_WRITE_EN           0x06
#define CMD_PAGE_PROGRAM       0x02
#define CMD_SECTOR_ERASE       0x20      /* 4K  */
#define CMD_CHIP_ERASE         0x60
#define CMD_READ_DATA          0x03
#define CMD_READ_SR1           0x05
#define CMD_READ_ID            0x90
#define CMD_JEDEC_ID           0x9F

#define SR1_BUSY               (0x1UL << 0)

/* poll timeouts (ms) */
#define TIMEOUT_WREN           200
#define TIMEOUT_PAGE_PROGRAM   100
#define TIMEOUT_SECTOR_ERASE   2000
#define TIMEOUT_CHIP_ERASE     60000

/* The flash is an external 2MB W25Q16, reachable only through SPI1. */
#define FLASH_SIZE             SPI_FLASH_SIZE
#define FLASH_SECTOR_SIZE      SPI_FLASH_SECTOR_SIZE
#define FLASH_PAGE_SIZE        SPI_FLASH_PAGE_SIZE

static void GpioInitForSpi1(void)
{
    /* clocks */
    RCC_AHB1ENR |= RCC_AHB1_GPIOB;
    RCC_APB2ENR |= RCC_APB2_SPI1;

    /* PB0: CS, push-pull output, high (deselected), pull-up, fast */
    GPIOB_MODER   = (GPIOB_MODER   & ~(0x3UL << (0 * 2)))  | (GPIO_MODE_OUT   << (0 * 2));
    GPIOB_OTYPER  = GPIOB_OTYPER & ~(0x1UL << 0);
    GPIOB_OSPEEDR = (GPIOB_OSPEEDR & ~(0x3UL << (0 * 2)))  | (GPIO_SPEED_HIGH << (0 * 2));
    GPIOB_PUPDR   = (GPIOB_PUPDR   & ~(0x3UL << (0 * 2)))  | (GPIO_PULL_UP    << (0 * 2));
    GPIOB_ODR    |= (0x1UL << 0);      /* CS idle high */

    /* PB3/PB4/PB5: AF5 (SPI1), push-pull, pull-up, high speed */
    for (uint32_t pin = 3UL; pin <= 5UL; pin++) {
        GPIOB_MODER   = (GPIOB_MODER   & ~(0x3UL << (pin * 2)))  | (GPIO_MODE_AF    << (pin * 2));
        GPIOB_OTYPER  = GPIOB_OTYPER & ~(0x1UL << pin);
        GPIOB_OSPEEDR = (GPIOB_OSPEEDR & ~(0x3UL << (pin * 2)))  | (GPIO_SPEED_HIGH << (pin * 2));
        GPIOB_PUPDR   = (GPIOB_PUPDR   & ~(0x3UL << (pin * 2)))  | (GPIO_PULL_UP    << (pin * 2));
        GPIOB_AFRL    = (GPIOB_AFRL    & ~(0xFUL << (pin * 4)))  | (GPIO_AF5_SPI1   << (pin * 4));
    }
}

static void SpiCsLow(void)
{
    GPIOB_BSRR = (0x1UL << (0 + 16));    /* BR0: reset PB0 */
}

static void SpiCsHigh(void)
{
    GPIOB_BSRR = (0x1UL << 0);           /* BS0: set PB0 */
}

/* mode: 3 = CPOL/CPHA set; 0 = both clear. prescaler: BR value << 3. */
static void Spi1Init(uint32_t mode, uint32_t prescaler)
{
    /* reset the peripheral, clearing any stale state */
    RCC_APB2RSTR |= RCC_APB2_SPI1;
    RCC_APB2RSTR &= ~RCC_APB2_SPI1;

    SPI1_CR1 = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI | mode | prescaler;
    SPI1_CR1 |= SPI_CR1_SPE;

    (void)SPI1_DR;   /* clear any stale RXNE */
}

/* W25Q16 genuine (EF4014) and compat dice reporting the W25Q32 capacity code
 * (EF4015) are both addressed as 2MB by this driver. */
static int JedecAccepted(uint32_t jedec)
{
    return (jedec == SPI_FLASH_JEDEC_W25Q16) || (jedec == SPI_FLASH_JEDEC_W25Q32);
}

static uint8_t SpiXferByte(uint8_t out)
{
    uint32_t guard = 200000UL;

    while (guard > 0UL) {
        if ((SPI1_SR & SPI_SR_TXE) != 0UL) {
            break;
        }
        guard--;
    }
    SPI1_DR = out;
    guard = 200000UL;
    while (guard > 0UL) {
        if ((SPI1_SR & SPI_SR_RXNE) != 0UL) {
            break;
        }
        guard--;
    }
    return (uint8_t)(SPI1_DR & 0xFFUL);
}

static void SpiXfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    while (len-- > 0UL) {
        uint8_t out = (tx != NULL) ? *tx++ : 0xFFU;
        uint8_t in = SpiXferByte(out);
        if (rx != NULL) {
            *rx++ = in;
        }
    }
}

static uint8_t FlashReadSr1(void)
{
    uint8_t tx[2] = { CMD_READ_SR1, 0xFFU };
    uint8_t rx[2] = { 0U, 0U };

    SpiCsLow();
    SpiXfer(tx, rx, sizeof(tx));
    SpiCsHigh();
    return rx[1];
}

static int FlashWaitReady(uint32_t timeoutMs)
{
    for (uint32_t i = 0; i < timeoutMs; i++) {
        if ((FlashReadSr1() & SR1_BUSY) == 0U) {
            return 0;
        }
        LOS_MDelay(1);
    }
    return -1;
}

static void FlashWriteEnable(void)
{
    uint8_t cmd = CMD_WRITE_EN;

    SpiCsLow();
    SpiXfer(&cmd, NULL, 1);
    SpiCsHigh();
    (void)FlashWaitReady(TIMEOUT_WREN);
}

static void FlashWriteDisable(void)
{
    uint8_t cmd = CMD_WRITE_DIS;

    SpiCsLow();
    SpiXfer(&cmd, NULL, 1);
    SpiCsHigh();
    (void)FlashWaitReady(TIMEOUT_WREN);
}

static void FlashSendAddrCmd(uint8_t cmd, uint32_t addr)
{
    uint8_t tx[4];

    tx[0] = cmd;
    tx[1] = (uint8_t)((addr >> 16) & 0xFFUL);
    tx[2] = (uint8_t)((addr >> 8) & 0xFFUL);
    tx[3] = (uint8_t)(addr & 0xFFUL);

    SpiCsLow();
    SpiXfer(tx, NULL, sizeof(tx));
    SpiCsHigh();
}

uint8_t SpiFlashReadStatus1(void)
{
    return FlashReadSr1();
}

uint16_t SpiFlashReadDevId(void)
{
    uint8_t tx[6] = { CMD_READ_ID, 0x00U, 0x00U, 0x00U, 0xFFU, 0xFFU };
    uint8_t rx[6] = { 0U };

    SpiCsLow();
    SpiXfer(tx, rx, sizeof(tx));
    SpiCsHigh();
    return (uint16_t)(((uint16_t)rx[4] << 8) | rx[5]);
}

uint32_t SpiFlashReadJedecId(void)
{
    uint8_t tx[4] = { CMD_JEDEC_ID, 0x00U, 0x00U, 0x00U };
    uint8_t rx[4] = { 0U };

    SpiCsLow();
    SpiXfer(tx, rx, sizeof(tx));
    SpiCsHigh();
    return ((uint32_t)rx[1] << 16) | ((uint32_t)rx[2] << 8) | (uint32_t)rx[3];
}

int spi_flash_init(void)
{
    uint32_t jedec;

    GpioInitForSpi1();

    /* dummy byte primes the shift register (example-24 practice) */
    Spi1Init(SPI_CR1_CPOL | SPI_CR1_CPHA, SPI_CR1_BR_DIV2);
    (void)SpiXferByte(0xFFU);

    jedec = SpiFlashReadJedecId();
    /* vendor init diagnostics (same line format as the ht6553 driver) */
    printf("spi_flash_init: sr1=0x%02x dev=0x%04x jedec=0x%06x\n",
           (unsigned int)FlashReadSr1(),
           (unsigned int)SpiFlashReadDevId(),
           (unsigned int)jedec);
    if (!JedecAccepted(jedec)) {
        printf("spi_flash_init: unexpected JEDEC id (want 0x%06x)\n",
               (unsigned int)SPI_FLASH_JEDEC_W25Q16);
        return -1;
    }
    return 0;
}

int spi_flash_read(uint32_t addr, uint8_t *buf, size_t size)
{
    uint8_t tx[4];

    if ((buf == NULL) || (size == 0U) || (addr >= FLASH_SIZE) ||
        ((uint64_t)addr + (uint64_t)size > (uint64_t)FLASH_SIZE)) {
        printf("spi_flash_read: bad args addr=0x%x size=0x%x\n",
               (unsigned int)addr, (unsigned int)size);
        return -1;
    }

    tx[0] = CMD_READ_DATA;
    tx[1] = (uint8_t)((addr >> 16) & 0xFFUL);
    tx[2] = (uint8_t)((addr >> 8) & 0xFFUL);
    tx[3] = (uint8_t)(addr & 0xFFUL);

    SpiCsLow();
    SpiXfer(tx, NULL, sizeof(tx));
    SpiXfer(NULL, buf, size);
    SpiCsHigh();

    return (int)size;
}

static int FlashPageProgram(uint32_t addr, const uint8_t *buf, size_t size)
{
    uint8_t tx[4];

    if (FlashWaitReady(TIMEOUT_PAGE_PROGRAM) != 0) {
        printf("spi_flash_write: busy before program @0x%x\n", (unsigned int)addr);
        return -1;
    }

    FlashWriteEnable();

    tx[0] = CMD_PAGE_PROGRAM;
    tx[1] = (uint8_t)((addr >> 16) & 0xFFUL);
    tx[2] = (uint8_t)((addr >> 8) & 0xFFUL);
    tx[3] = (uint8_t)(addr & 0xFFUL);

    SpiCsLow();
    SpiXfer(tx, NULL, sizeof(tx));
    SpiXfer(buf, NULL, size);
    SpiCsHigh();

    if (FlashWaitReady(TIMEOUT_PAGE_PROGRAM) != 0) {
        printf("spi_flash_write: program timeout @0x%x\n", (unsigned int)addr);
        FlashWriteDisable();
        return -1;
    }
    FlashWriteDisable();
    return 0;
}

int spi_flash_write(uint32_t addr, const uint8_t *buf, size_t size)
{
    uint32_t cur = addr;
    const uint8_t *p = buf;
    size_t remain = size;

    if ((buf == NULL) || (size == 0U) ||
        ((uint64_t)addr + (uint64_t)size > (uint64_t)FLASH_SIZE)) {
        printf("spi_flash_write: bad args addr=0x%x size=0x%x\n",
               (unsigned int)addr, (unsigned int)size);
        return -1;
    }

    while (remain > 0U) {
        uint32_t pageOff = cur % FLASH_PAGE_SIZE;
        size_t chunk = FLASH_PAGE_SIZE - pageOff;

        if (chunk > remain) {
            chunk = remain;
        }
        if (FlashPageProgram(cur, p, chunk) != 0) {
            return -1;
        }
        cur += (uint32_t)chunk;
        p += chunk;
        remain -= chunk;
    }

    return (int)size;
}

int spi_flash_erase(uint32_t addr, size_t size)
{
    uint32_t cur;
    uint32_t end;

    if ((size == 0U) || ((uint64_t)addr + (uint64_t)size > (uint64_t)FLASH_SIZE)) {
        printf("spi_flash_erase: bad args addr=0x%x size=0x%x\n",
               (unsigned int)addr, (unsigned int)size);
        return -1;
    }

    cur = addr & ~(FLASH_SECTOR_SIZE - 1UL);   /* align down to 4K */
    end = addr + (uint32_t)size;

    while (cur < end) {
        if (FlashWaitReady(TIMEOUT_SECTOR_ERASE) != 0) {
            printf("spi_flash_erase: busy before erase @0x%x\n", (unsigned int)cur);
            return -1;
        }
        FlashWriteEnable();
        FlashSendAddrCmd(CMD_SECTOR_ERASE, cur);
        if (FlashWaitReady(TIMEOUT_SECTOR_ERASE) != 0) {
            printf("spi_flash_erase: erase timeout @0x%x\n", (unsigned int)cur);
            FlashWriteDisable();
            return -1;
        }
        cur += FLASH_SECTOR_SIZE;
    }

    FlashWriteDisable();
    return 0;
}

int spi_flash_chip_erase(void)
{
    uint8_t cmd = CMD_CHIP_ERASE;

    if (FlashWaitReady(TIMEOUT_SECTOR_ERASE) != 0) {
        return -1;
    }
    FlashWriteEnable();
    SpiCsLow();
    SpiXfer(&cmd, NULL, 1);
    SpiCsHigh();
    if (FlashWaitReady(TIMEOUT_CHIP_ERASE) != 0) {
        return -1;
    }
    FlashWriteDisable();
    return 0;
}

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
