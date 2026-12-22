// Disposable transport. Confirm that a suspect command retires the device.
// The low-level exact byte count checks are supplied by R133 msc.protect.
#include <cstdint>
#include <cassert>
#include <cstdio>
static volatile unsigned frames, cost, high;
static uint8_t drive = 1;
static bool aborting = false, lost = false;
static unsigned cfgCRC = 0xe6f42f3a, commands;
static constexpr unsigned MSC_CSW_SIGNATURE = 0x53425355,
                          XFER_RESULT_SUCCESS = 0;
struct Status {
  unsigned signature = MSC_CSW_SIGNATURE, status = 0, data_residue = 0,
           tag = 17;
};
struct tuh_msc_complete_data_t {
  Status *csw, *cbw;
};
using Callback = bool (*)(uint8_t, const tuh_msc_complete_data_t *);
enum Error {
  pass,
  refused,
  timeout,
  detach,
  signature,
  failed,
  residue,
  tag,
  wrongUnit
};
static Error inject;
static unsigned time_us_32() {
  static unsigned t;
  return t += 1000;
}
static void pump() {}
static void say(const char *, ...) {}
static bool tuh_msc_mounted(uint8_t) { return !lost; }
static bool tuh_msc_ready(uint8_t) { return true; }
static unsigned tuh_msc_get_block_count(uint8_t, int) { return 0; }
static int tuh_descriptor_get_serial_string_sync(uint8_t, int, uint8_t *,
                                                 unsigned) {
  return 1;
}
static bool transfer(Callback cb) {
  ++commands;
  if (inject == refused)
    return false;
  if (inject == timeout)
    return true;
  if (inject == detach) {
    lost = true;
    return true;
  }
  Status csw, cbw;
  tuh_msc_complete_data_t info{&csw, &cbw};
  if (inject == signature)
    csw.signature++;
  if (inject == failed)
    csw.status++;
  if (inject == residue)
    csw.data_residue++;
  if (inject == tag)
    csw.tag++;
  cb(inject == wrongUnit ? 2 : drive, &info);
  return true;
}
static bool tuh_msc_test_unit_ready(uint8_t, int, Callback cb, int) {
  return transfer(cb);
}
static bool tuh_msc_read10(uint8_t, int, uint8_t *, unsigned, unsigned,
                           Callback cb, int) {
  return transfer(cb);
}
static bool tuh_msc_write10(uint8_t, int, uint8_t *, unsigned, unsigned,
                            Callback cb, int) {
  return transfer(cb);
}
#include "drive.hpp"
int main() {
  uint8_t src[16384] = {};
  for (auto fault : {pass, refused, timeout, detach, signature, failed, residue,
                     tag, wrongUnit}) {
    Stick test;
    lost = false;
    commands = 0;
    inject = fault;
    test.enabled = true;
    test.epoch = 1;
    test.capacity = 1024;
    test.permit = [](unsigned, const uint8_t *, unsigned) { return true; };
    bool ok = test.put(2, src, 32);
    if (fault == pass) {
      assert(ok && commands == 2 && test.flush());
      continue;
    }
    assert(!ok && !test.writable() && !test.session() && commands == 1);
    // Even a late completion or reappearing interface cannot clear this latch.
    lost = false;
    inject = pass;
    Status s;
    tuh_msc_complete_data_t late{&s, &s};
    complete(drive, &late);
    assert(!test.get(2, src, 1) && !test.put(2, src, 1) && !test.flush() &&
           !test.start() && commands == 1);
    done = good = false;
  }
  puts("Eight transport failures latched before a second command");
}
