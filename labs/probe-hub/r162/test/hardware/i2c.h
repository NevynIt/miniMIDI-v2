#pragma once
enum { i2c0 = 0 };
inline void i2c_init(int, unsigned) {}
inline void i2c_deinit(int) {}
int i2c_write_timeout_us(int, int, const uint8_t *, int, bool, int);
int i2c_read_timeout_us(int, int, uint8_t *, int, bool, int);
