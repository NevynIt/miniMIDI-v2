// Reserve only the shared processing state. Host observation and replay are separate.
#include "bridge.hpp"
patchbay::Engine engine;
unison::Bridge bridge(engine);
