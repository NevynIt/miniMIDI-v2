#include "numeric208.h"
#ifndef FLOAT_ONLY
static const uint32_t wave[256] = {
#include "wave.inc"
};
int sat208(int x) { return mm208_sat(x); }
int add208(int a, int b) { return mm208_add(a, b); }
int sub208(int a, int b) { return mm208_sub(a, b); }
int mul208(int a, int b) { return mm208_mul(a, b); }
int osc208(uint32_t phase) { return mm208_lookup(wave, phase); }
#endif
#ifndef FIXED_ONLY
float decode208(int x) { return mm208_float(x); }
int encode208(float x) { return mm208_fixed(x); }
float gain208(float x, float gain) { return mm208_gain(x, gain); }
#endif
