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

#ifndef _SPI_FLASH_H
#define _SPI_FLASH_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

/* External SPI NOR on the F407VET6 board (example-24 wiring, W25Q16):
 * 2MB, page 256B, sector 4K. SPI1: SCK=PB3, MISO=PB4, MOSI=PB5 (AF5),
 * CS=PB0 (GPIO, software-controlled), mode 3. JEDEC id 0xEF4014 (3-byte: EF 40 14). */
#define SPI_FLASH_SIZE              (2UL * 1024UL * 1024UL)
#define SPI_FLASH_SECTOR_SIZE       4096UL
#define SPI_FLASH_PAGE_SIZE         256UL
#define SPI_FLASH_JEDEC_W25Q16      0x00EF4014UL
/* compat dice on this board report the W25Q32 capacity code (EF4015) while
 * keeping the W25Q16 device id (EF14); the driver addresses 2MB either way. */
#define SPI_FLASH_JEDEC_W25Q32      0x00EF4015UL

/* 0 = ok, <0 = error */
int spi_flash_init(void);
int spi_flash_read(uint32_t addr, uint8_t *buf, size_t size);
int spi_flash_write(uint32_t addr, const uint8_t *buf, size_t size);
int spi_flash_erase(uint32_t addr, size_t size);
int spi_flash_chip_erase(void);

/* diagnostics used by the board self test */
uint8_t  SpiFlashReadStatus1(void);
uint16_t SpiFlashReadDevId(void);
uint32_t SpiFlashReadJedecId(void);

/* littlefs over VFS (board/driver/flash_bd.c): 0 = ok, <0 = error.
 * Mount does NOT format: an unformatted/invalid partition returns an error. */
int SpiFlashLittlefsMount(void);
int SpiFlashLittlefsUmount(void);
int SpiFlashLittlefsFormat(void);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif

#endif /* _SPI_FLASH_H */
