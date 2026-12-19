#pragma once
#include "engine.hpp"
namespace usb {
extern mm::Capture track;
extern bool streaming, finished;
extern unsigned packets, bad, maxGap;
extern char serial[17];
void reset();
void service();
void start();
} // namespace usb
