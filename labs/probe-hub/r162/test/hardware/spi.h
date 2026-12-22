#pragma once
enum { spi1 = 1, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST };
inline void spi_init(int, unsigned) {}
inline void spi_set_format(int, int, int, int, int) {}
inline void spi_deinit(int) {}
int spi_write_blocking(int, const uint8_t *, unsigned);
