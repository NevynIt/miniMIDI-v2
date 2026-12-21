// Compile every optional RP2350 reader method against the SDK. No entry point.
#include "spi1.hpp"
template class r114::SdReader<r114::AlphaSpi>;
static_assert(sizeof(r114::SdReader<r114::AlphaSpi>) <= 560);
