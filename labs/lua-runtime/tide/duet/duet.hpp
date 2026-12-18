#pragma once
#include <cstdint>
namespace duet {
void send(int port, int status, int a, int b);
void init();
void fx(unsigned, unsigned);
uint32_t fxState();
void line(const char*);
void poll();
void close();
void disconnect();
uint32_t luaBytes();
uint32_t panel();
} // namespace duet
namespace engine {
uint32_t knobsFor(unsigned port);
}
