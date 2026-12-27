#include "support.hpp"
namespace bench {
extern "C" __attribute__((section(".pulse"), noinline)) Sample
pulse(unsigned phase, unsigned width) noexcept {
  return phase < width ? 4096 : -4096;
}
} // namespace bench
