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
 * HT655x SPI NOR flash driver (register level).
 * SPI2: CS=PG.2 CLK=PG.0 MISO=PG.3 MOSI=PD.12 (all AF4), mode 3 (CPOL=1/CPHA=1);
 * page 256B, sector 4K, block 64K, total 16MB; SPI2 clock = PCLK2 = 16MHz (HSI).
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

/* CMU (write protected) */
#define CMU_WPREG              REG32(0x40023800UL)
#define CMU_AHBCLKCTRL         REG32(0x400238A0UL)   /* GPIOx clock gates */
#define CMU_APB2CLKCTRL        REG32(0x400238B8UL)   /* SPI2: bit6 */

#define CMU_AHB_GPIOG          (0x1UL << 6)
#define CMU_AHB_GPIOD          (0x1UL << 3)
#define CMU_APB2_SPI2          (0x1UL << 6)

/* GPIO */
#define GPIOG_BASE             0x40021800UL
#define GPIOD_BASE             0x40020C00UL

#define GPIO_IOCFG_OFS         0x00UL   /* 2 bits per pin: 10b = AF   */
#define GPIO_AFCFG0_OFS        0x04UL   /* 4 bits per pin, pins 0..7  */
#define GPIO_AFCFG1_OFS        0x08UL   /* 4 bits per pin, pins 8..15 */
#define GPIO_PTUD_OFS          0x0CUL   /* 2 bits per pin: 01b = pullup*/
#define GPIO_PTOD_OFS          0x20UL   /* 1 bit per pin: 1 = push-pull*/
#define GPIO_PTSPD_OFS         0x30UL   /* 1 bit per pin: 1 = high speed*/

#define GPIO_MODE_AF           2UL
#define GPIO_AF4               4UL

/* SPI2 */
#define SPI2_BASE              0x40015000UL
#define SPI2_SPICON            REG32(SPI2_BASE + 0x00UL)
#define SPI2_SPISTA            REG32(SPI2_BASE + 0x04UL)
#define SPI2_SPIDAT            REG32(SPI2_BASE + 0x08UL)
#define SPI2_SPISSN            REG32(SPI2_BASE + 0x0CUL)

#define SPICON_SPIEN           (0x1UL << 0)
#define SPICON_MSTR            (0x1UL << 1)
#define SPICON_CPOL            (0x1UL << 2)
#define SPICON_CPHA            (0x1UL << 3)
#define SPICON_SPR_DIV16       (0x3UL << 4)   /* Fspi = PCLK2 / 16  = 1MHz */

#define SPISTA_SPIF            (0x1UL << 3)
#define SPISTA_ALL             0x0FUL

#define SPISSN_SSN0            (0x1UL << 0)   /* soft CS level: 1 = high */
#define SPISSN_SSN1            (0x1UL << 1)   /* 1 = software controls CS */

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

/* The flash is an external 16MB device, reachable only through SPI2. */
#define FLASH_SIZE             (16UL * 1024UL * 1024UL)
#define FLASH_SECTOR_SIZE      4096UL
#define FLASH_PAGE_SIZE        256UL

static void CmuUnlock(void)
{
    for (uint32_t i = 0; i < 16U; i++) {
        CMU_WPREG = 0x0000A55AUL;
        if (CMU_WPREG == 0x0001UL) {
            return;
        }
    }
}

static void GpioSetAf(uint32_t base, uint32_t pin)
{
    uint32_t shift2 = pin * 2UL;
    uint32_t shift4 = (pin & 0x7UL) * 4UL;
    uint32_t afcfg = base + ((pin < 8UL) ? GPIO_AFCFG0_OFS : GPIO_AFCFG1_OFS);

    /* pull-up, push-pull, high speed, AF mode */
    REG32(base + GPIO_PTUD_OFS)  = (REG32(base + GPIO_PTUD_OFS) & ~(0x3UL << shift2)) | (0x1UL << shift2);
    REG32(base + GPIO_PTOD_OFS) |= (0x1UL << pin);
    REG32(afcfg)                 = (REG32(afcfg) & ~(0xFUL << shift4)) | (GPIO_AF4 << shift4);
    REG32(base + GPIO_PTSPD_OFS) |= (0x1UL << pin);
    REG32(base + GPIO_IOCFG_OFS) = (REG32(base + GPIO_IOCFG_OFS) & ~(0x3UL << shift2)) | (GPIO_MODE_AF << shift2);
}

static void SpiCsLow(void)
{
    SPI2_SPISSN = (SPI2_SPISSN | SPISSN_SSN1) & ~SPISSN_SSN0;
}

static void SpiCsHigh(void)
{
    SPI2_SPISSN = (SPI2_SPISSN | SPISSN_SSN1) | SPISSN_SSN0;
}

static void SpiClearFlags(uint32_t flags)
{
    SPI2_SPISTA = ~(flags & SPISTA_ALL);
}

static uint8_t SpiXferByte(uint8_t out)
{
    uint32_t guard = 2000UL;

    SPI2_SPIDAT = out;
    while (guard > 0UL) {
        if ((SPI2_SPISTA & SPISTA_SPIF) != 0UL) {
            break;
        }
        guard--;
    }
    return (uint8_t)(SPI2_SPIDAT & 0xFFUL);
}

static void SpiXfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    /* drop any stale completion flag before starting a new transaction */
    while ((SPI2_SPISTA & SPISTA_SPIF) != 0UL) {
        SpiClearFlags(SPISTA_ALL);
    }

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

static void SpiReconfig(uint32_t modeBits, uint32_t prescaler)
{
    SPI2_SPICON = SPICON_MSTR | modeBits | prescaler;   /* SPIEN kept low */
    SPI2_SPISSN = SPISSN_SSN1 | SPISSN_SSN0;            /* software CS, idle high */
    SpiClearFlags(SPISTA_ALL);
    (void)SPI2_SPISTA;
    (void)SPI2_SPIDAT;
    LOS_UDelay(20);
    SPI2_SPICON |= SPICON_SPIEN;
}

int spi_flash_init(void)
{
    /* clock gates: GPIOG (SCK/CS/MISO), GPIOD (MOSI), SPI2 */
    CmuUnlock();
    CMU_AHBCLKCTRL  |= (CMU_AHB_GPIOG | CMU_AHB_GPIOD);
    CMU_APB2CLKCTRL |= CMU_APB2_SPI2;
    CMU_WPREG = 0x00000000UL;   /* restore write protection */

    /* pin mux: all four pins = AF4 */
    GpioSetAf(GPIOG_BASE, 0U);   /* PG.0  SCK  */
    GpioSetAf(GPIOG_BASE, 2U);   /* PG.2  CS   */
    GpioSetAf(GPIOG_BASE, 3U);   /* PG.3  MISO */
    GpioSetAf(GPIOD_BASE, 12U);  /* PD.12 MOSI */

    /* SPI2 master, mode 3, MSB first, PCLK2/16 = 1MHz: MISO eye closes above 2MHz. */
    SpiReconfig(SPICON_CPOL | SPICON_CPHA, SPICON_SPR_DIV16);

    /* vendor init diagnostics */
    printf("spi_flash_init: sr1=0x%02x dev=0x%04x jedec=0x%06x\n",
           (unsigned int)FlashReadSr1(),
           (unsigned int)SpiFlashReadDevId(),
           (unsigned int)SpiFlashReadJedecId());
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
        printf("spi_flash_chip_erase: timeout\n");
        FlashWriteDisable();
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
