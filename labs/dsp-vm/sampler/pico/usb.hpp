#pragma once
extern "C" char uid[17];
namespace usb {
extern bool streaming;
extern unsigned packets, bad, maxGap;
void start();
void service();
} // namespace usb
namespace live {
void service();
void pull(int16_t *);
} // namespace live
