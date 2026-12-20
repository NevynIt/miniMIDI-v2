// Compile only. Inspect these symbols with arm-none-eabi-nm.
#include "route.hpp"
inspect::Engine synthetic;
inspect::Take full;
inspect::Window<2048> reduced;
void produce() { synthetic.step(&full); }
