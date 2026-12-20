// Compile-only, expose the memory reserved by the router and binding.
#include "group.hpp"
patchbay::Engine engine;
glasshouse::Group group;
patchbay::Error stage(patchbay::Insert fx, unsigned side) { return group.select(engine, fx, side); }
