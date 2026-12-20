// Feed the exact same C++ body to WASM and the CPU reference. No Arm execution here.
#include "loader.hpp"
#define play r17_dry
#include "voice.cpp"
#undef play
#define HELPER
#define play r17_wet
#include "voice.cpp"
#undef play
#undef HELPER
void r17::dry(Context *c) { r17_dry(c); }
void r17::wet(Context *c) { r17_wet(c); }
