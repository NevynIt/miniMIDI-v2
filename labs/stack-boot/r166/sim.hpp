#pragma once
#define R163_REPLAY 1
#define Status R163MockStatus
#include "rp.cpp"
#undef Status
#include "rig.hpp"
namespace sim {
using namespace crossing;
struct Fixture {
  const char *name;
  uint16_t vid, pid;
  unsigned hz;
  const char *source;
  bridge::Bytes config;
};
#include "captures.inc"
inline uint32_t mount(int a, int port, unsigned index) {
  auto &f = fixtures[index];
  fake::hubPort[a] = port;
  fake::vid[a] = f.vid;
  fake::pid[a] = f.pid;
  alignas(4) Byte bytes[1024]{};
  memcpy(bytes, f.config.data(), f.config.size());
  assert(tuh_enum_descriptor_configuration_cb(
      a, 0, reinterpret_cast<tusb_desc_configuration_t *>(bytes)));
  tuh_mount_cb(a);
  return r163::epoch[a];
}
inline void pcOpen() {
  tusb_control_request_t alt{};
  alt.wIndex = 2;
  alt.wValue = 1;
  assert(tud_audio_set_itf_cb(0, &alt));
}
struct Session {
  Rig &rig;
  explicit Session(Rig &r) : rig(r) {
    assert(rig.start() && rig.io.enable(Host) == Code::Ok);
  }
  void attach() {
    tud_mount_cb();
    pcOpen();
    rig.io.sendPCM = true;
    auto apc = mount(1, 1, 2), keys = mount(2, 2, 4), piano = mount(3, 3, 4);
    assert(rig.bind(101, keys, 0) == Code::Ok);
    assert(rig.bind(102, apc, 0) == Code::Ok &&
           rig.bind(103, apc, 2) == Code::Ok);
    assert(rig.bind(104, piano, 0) == Code::Ok);
    assert(rig.paint(0) && rig.paint(1) && rig.paints == 110);
  }
  bool input(unsigned role, Byte st, Byte a, Byte b) {
    auto i = role == 101   ? (r163::epoch[2] ? 1 : 3)
             : role == 104 ? 2
             : role >= 105 ? 4
                           : 0;
    auto cable = role == 103 || role == 106;
    fake::rx[i].push_back({Byte((cable << 4) | cin(st)), st, a, b});
    rig.last = Code::Absent;
    rig.poll();
    return rig.last == Code::Ok;
  }
  bool render(short *d, unsigned frames) {
    while (frames) {
      auto n = std::min(frames, 48u);
      rig.poll();
      if (!rig.render(n))
        return false;
      memcpy(d, rig.block, n * 4);
      d += 2 * n;
      frames -= n;
    }
    return true;
  }
  bool loss() {
    tuh_umount_cb(2);
    return !rig.roles[0].generation;
  }
  bool retry() {
    mount(4, 2, 4);
    rig.poll();
    return rig.roles[0].generation;
  }
  void summary() {
    assert(!rig.refused && !rig.io.errors && !rig.drops);
    printf("%s host keyboard + APC + piano, native second APC, %u lamp "
           "packets, %u native bytes, stale lease retired, 0 drops\n",
           board[profile].name, rig.paints, fake::pcBytes);
  }
};
} // namespace sim
