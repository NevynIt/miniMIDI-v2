#include "r79/fixtures.hpp"
#include "stock.hpp"
#include <cassert>
#include <cstdio>

using namespace stock;
namespace usb = bridge::inventory;

static uint32_t mount(Hub &hub, unsigned path, unsigned fixture,
                      unsigned address) {
  auto f = replay::fixtures[fixture];
  uint32_t epoch;
  assert(hub.attach(path, address, f.vid, f.pid, f.config, f.clock, epoch) ==
         usb::Result::Ok);
  return epoch;
}

static void ignore(void *, unsigned, unsigned, const Event &, Why) {}

static void inventory() {
  Hub hub{};
  Rig rig(hub, {}, ignore, nullptr);
  assert(rig.attach(A, mount(hub, 2, 4, 1)));
  assert(rig.attach(B, mount(hub, 3, 5, 2)));
  assert(rig.attach(Stage, mount(hub, 260, 1, 3)));
  auto u = hub.usage();
  assert(u.streams == 10 && u.pipes == 6 && u.reserved == 2560);
  assert(rig.begin(32));
  for (unsigned s = 0; s < Sources; ++s) {
    for (unsigned d = 0; d <= Local; ++d)
      assert(rig.state(s, d) ==
             (d == device(s) ? patchbay::State::off : patchbay::State::live));
    assert(rig.receive(s, rig.input[s].lease,
                       {Byte(cable(s) * 16 + 9), 159, 60, 100}, s));
  }
  assert(rig.finish());
  assert(rig.keys.held == 7 && rig.pcm()[31] > 0);
  printf("Rig %zu, R79 %zu, Soft Keys %zu, Patchbay %zu\n", sizeof rig,
         sizeof hub, sizeof rig.keys, sizeof rig.graph);
}

static void inputOnly() {
  // Remove just the OUT endpoint pair of R79's one-cable adapter.
  Byte desc[87];
  auto cfg = replay::fixtures[4].config;
  assert(cfg[73] == 9 && cfg[74] == 5 && cfg[87] == 9 && cfg[88] == 5);
  std::copy_n(cfg.begin(), 73, desc);
  std::copy_n(cfg.begin() + 87, 14, desc + 73);
  desc[2] = sizeof desc;
  desc[31] = 1;
  desc[41] -= 14;
  Hub hub{};
  Rig r(hub, {}, ignore, nullptr);
  uint32_t epoch;
  assert(hub.attach(1, 1, 0x1234, 0xabcd, desc, 0, epoch) == usb::Result::Ok);
  assert(r.attach(A, epoch));
  assert(!r.output[A].lease);
  assert(r.begin(32));
  auto lease = r.input[0].lease;
  assert(!r.receive(0, lease, {25, 144, 60, 101}, 0)); // wrong cable
  assert(!r.receive(0, lease, {8, 144, 60, 101}, 0));  // wrong CIN
  assert(!r.receive(0, lease, {9, 144, 128, 101}, 0)); // bad key
  assert(!r.receive(0, lease, {9, 144, 60, 101}, 32)); // outside this block
  assert(r.receive(0, lease, {9, 144, 60, 101}, 0));
  assert(r.finish() && r.keys.held == 1 && r.pcm()[31] > 0);
  assert(r.detach(A));
  assert(r.keys.held == 0 && !hub.usage().streams);
}

static void stress() {
  Hub hub{};
  Rig r(hub, {}, ignore, nullptr);
  assert(r.attach(Stage, mount(hub, 4, 1, 4)));
  assert(r.attach(B, mount(hub, 3, 4, 3)));
  Packet hit{9, 144, 60, 101}, pedal{11, 176, 64, 127}, off{9, 144, 60, 0};
  assert(r.attach(A, mount(hub, 6, 4, 1)));
  uint32_t survivor = r.input[1].lease, stale = r.input[0].lease;
  assert(r.detach(A) && stale);
  assert(r.begin(32) && r.receive(1, survivor, hit, 0) && r.finish());
  for (unsigned i = 0; i < 2000; ++i) {
    // Twins with the same VID and PID. Reuse an address and change sockets.
    assert(r.attach(A, mount(hub, 5 + (i % 2), 4, 1)));
    assert(r.begin(32));
    auto now = r.input[0].lease;
    assert(now && now != stale && survivor == r.input[1].lease);
    assert(!r.receive(0, survivor, off, 1));
    assert(!r.receive(0, stale, hit, 1));
    assert(!r.receive(0, stale, off, 1));
    assert(r.receive(0, now, hit, 2) && r.receive(0, now, pedal, 3));
    if (i & 1)
      assert(r.receive(0, now, off, 4));
    assert(r.finish() && r.keys.active() == 2);
    assert(r.detach(A));
    assert(r.begin(32) && r.finish() && r.keys.active() == 1 &&
           r.keys.held == 1);
    assert(!r.keys.pedalCount && r.keys.down[0].route == 65);
    stale = now;
  }
  assert(r.begin(32) && r.receive(1, survivor, off, 0) && r.finish());
  assert(r.detach(B) && r.detach(Stage) && !hub.usage().streams && !hub.used);
  assert(!r.keys.active());
}

static void pressure() {
  Hub hub{};
  Rig r(hub, {}, ignore, nullptr);
  assert(r.attach(A, mount(hub, 1, 4, 1)));
  assert(r.attach(Stage, mount(hub, 3, 1, 3)));
  auto send = [&](unsigned note) {
    return r.receive(0, r.input[0].lease, {9, 144, Byte(note), 90}, 0);
  };
  assert(r.begin(32));
  for (unsigned i = 0; i < 32; ++i)
    assert(send(i));
  assert(r.finish() && r.keys.held == 32);
  assert(r.begin(32));
  for (unsigned i = 0; i < 32; ++i)
    assert(send(i));
  assert(!send(33) && r.graph.muted() && r.overloads == 1 && r.finish());
  assert(!r.keys.active() && !r.pcm()[31]);
  r.resume();
  assert(r.begin(32) && r.finish() && !r.keys.active());
  assert(r.begin(32) && send(60) && r.finish() && r.keys.held == 1);
}

static void alternateMissing() {
  Hub hub{};
  Rig r(hub, {Setup::Saved, {4, 8}, {0, 0, 1}}, ignore, nullptr);
  assert(r.attach(A, mount(hub, 2, 4, 1)));
  assert(r.attach(Stage, mount(hub, 3, 4, 2))); // lacks the saved second cable
  assert(r.begin(32) && !r.output[Stage].lease);
  assert(r.state(0, Stage) == patchbay::State::pending &&
         r.state(0, Local) == patchbay::State::off);
  assert(r.receive(0, r.input[0].lease, {9, 144, 60, 101}, 0) && r.finish());
  assert(r.detach(Stage) && r.attach(Stage, mount(hub, 4, 1, 3)));
  assert(r.begin(32) && r.finish());
  assert(r.state(0, Stage) == patchbay::State::live);
  assert(!r.graph.block(r.output[Stage].port).count);
}

// A second controller with software MIDI Thru is a real additional source.
// Replay its outgoing bytes exactly once. Bound the test at a single hop.
static void echo(bool factory) {
  struct Monitor {
    unsigned local{}, stage{}, back{}, count{};
    Packet reply{};
  } result;
  Hub hub{};
  Setup saved{Setup::Saved, {12, 12}};
  Rig rig(
      hub, factory ? Setup{} : saved,
      [](void *ctx, unsigned dest, unsigned, const Event &event, Why) {
        auto &m = *static_cast<Monitor *>(ctx);
        if (dest == B) {
          m.reply = {Byte(event.status >> 4), event.status, event.a, event.b};
          ++m.count;
        }
        if (event.attack()) {
          m.local += dest == Local;
          m.stage += dest == Stage;
          m.back += dest == A;
        }
      },
      &result);
  assert(rig.attach(A, mount(hub, 1, 4, 1)));
  assert(rig.attach(B, mount(hub, 2, 4, 2)));
  assert(rig.attach(Stage, mount(hub, 3, 1, 3)));
  for (Packet p : {Packet{9, 145, 60, 101}, Packet{8, 129, 60, 19}}) {
    assert(rig.begin(32) && rig.receive(0, rig.input[0].lease, p, 0) &&
           rig.finish());
    if (result.count) {
      assert(result.count == 1 && rig.begin(32));
      assert(rig.receive(1, rig.input[1].lease, result.reply, 0) &&
             rig.finish());
      result.count = 0;
    }
  }
  assert(!rig.keys.held);
  assert(result.local == 1u + factory && result.stage == 1u + factory &&
         result.back == unsigned(factory));
  printf("%s with one Thru hop: %u local, %u stage, %u returned attack.\n",
         factory ? "Factory" : "Saved layer", result.local, result.stage,
         result.back);
}

int main() {
  inventory();
  echo(true);
  echo(false);
  inputOnly();
  stress();
  pressure();
  alternateMissing();
  std::puts("Input only, two identical players, 2000 cycles, 4000 old packets, "
            "burst limit and missing cable passed.");
}
