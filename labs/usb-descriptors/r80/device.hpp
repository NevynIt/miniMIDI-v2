#pragma once
#include <stdint.h>
namespace r80 {
void init();
bool busy();
void disconnect();
void incoming(int c, void (*command)(const char*), void (*quiet)());
void poll(bool ready, uint32_t pulse, void (*quiet)());
} // namespace r80
