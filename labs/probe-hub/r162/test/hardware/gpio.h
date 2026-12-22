#pragma once
enum { GPIO_FUNC_I2C, GPIO_FUNC_SPI, GPIO_OUT };
void gpio_put(unsigned, bool);
void gpio_init(unsigned);
void gpio_set_function(unsigned, int);
void gpio_deinit(unsigned);
inline void gpio_set_dir(unsigned, int) {}
