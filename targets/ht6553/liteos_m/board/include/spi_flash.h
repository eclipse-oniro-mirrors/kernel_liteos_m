#ifndef _SPI_FLASH_H
#define _SPI_FLASH_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

/* external SPI NOR on HT655x: 16MB, page 256B, sector 4K */
#define SPI_FLASH_SIZE              (16UL * 1024UL * 1024UL)
#define SPI_FLASH_SECTOR_SIZE       4096UL
#define SPI_FLASH_PAGE_SIZE         256UL

/* reference driver API (drv_spi_flash.h): 0 = ok, <0 = error */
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
