#pragma once
#include "ports.hpp"
namespace r163 {
// Keys for the example. Override as needed to match the saved R158 project.
struct Roles {
  Key music = 0x16301, panel = 0x16302, fromPC = 0x16303, toPC = 0x16304,
      din = 0x16305, sd = 0x16306;
  bool rawMusic = false;
};
struct Route {
  Choice choice{};
  Code status = Code::Absent;
  uint32_t epoch{};
};
// Core 0 only, static lifetime. No USB interrupts call the graph.
struct Ports {
  Discovery devices;
  Plan plan{Board(R163_BOARD)};
  Roles ids;
  Frame now{};
  Ticket native[4]{}, serial{}, sd{};
  Decoder decoder{};
  Route routes[ports]{};
  Sector drive{}, card{};
  uint32_t errors{};
  bool running{}, host{}, connected{}, sendPCM{}, receivePCM{}, inputAlt{},
      outputAlt{};
  explicit Ports(Graph &g, Roles r = {}) : devices(g), ids(r) {}
  bool start();
  void poll(Frame at);
  Code enable(Service);
  Code disable(Service);
  Code assign(Choice);
  Code forget(Key);
  Code prefetch(Key, uint32_t sector);
  Code arm(Key, unsigned ms);
  void mute();
  bool i2c(Byte address, const Byte *tx, unsigned bytes, Byte *rx,
           unsigned read);
  void snapshot(const Byte *image, uint32_t sectors);
  void reboot(bool rom);
};
} // namespace r163
