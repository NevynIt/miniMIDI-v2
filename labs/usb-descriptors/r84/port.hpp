#pragma once
#include <cstddef>
namespace port {
unsigned space();
size_t write(const char*, size_t);
void advance();
} // namespace port
