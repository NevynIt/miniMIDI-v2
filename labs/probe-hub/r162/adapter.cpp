// Explicitly instantiate the real adapter even in headless build tests.
#ifdef PICO_ON_DEVICE
#include "pico_hat.hpp"
template struct hat::Panel<hat::Pico>;
#else
#include "linux_hat.hpp"
template struct hat::Panel<hat::Linux>;
#endif
