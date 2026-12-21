#pragma once
#include "profile.hpp"
namespace r88 {
void boot();
void alive();
void poll();
void receive(int c, void (*ordinary)(const char*));
void detached(bool bus);
bool command(const char*);
inline constexpr bool both =
#ifdef R88_BOTH
    true;
#else
    false;
#endif
bool solo();
#if defined(R88_BOTH) || defined(R88_MIN)
[[noreturn]] void startSolo(uint32_t* stack, unsigned size);
bool transmit();
void closeStream();
void disconnect(bool bus);
const uint8_t* device();
const uint8_t* config();
const uint16_t* string(uint8_t);
#endif
} // namespace r88
