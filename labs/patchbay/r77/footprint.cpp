#include "order.hpp"
patchbay::Engine engine;
unison::Ordered order;
unison::Bridge bridge(engine, &order);
