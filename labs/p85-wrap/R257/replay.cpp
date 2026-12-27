#include "i02.hpp"
#include <cassert>
#include <cstdio>
using namespace i02;
struct Probe {
  int keys, pedals, port;
  int live[128]{}, drums = 0, record = 0;
  void log(unsigned frame, const char *label, int a, int b, int c) {
    printf("%d,%d,%u,%d,%s,%d,%d,%d\n", keys, pedals, frame, port, label, a, b,
           c);
  }
  static void sink(void *ctx, const p85::Event &e) {
    auto &p = *static_cast<Probe *>(ctx);
    const char *names[] = {"Part", "Kit",   "Out",   "Sustain", "Record",
                           "Step", "Flash", "Pulse", "Error"};
    p.log(e.frame, names[int(e.kind)], e.target, e.data1, e.data2);
    if (e.kind == p85::Kind::Local && e.data2)
      assert(e.target == (e.data1 < 60 ? 1 : 2));
    if (e.kind == p85::Kind::Local)
      p.live[e.data1] += e.data2 ? 1 : -1;
    if (e.kind == p85::Kind::Drum && e.data2)
      p.drums++;
    if (e.kind == p85::Kind::Record)
      p.record++;
  }
};
bool accept(uint32_t, uint32_t v, uint32_t *actual) {
  *actual = v;
  return true;
}
void run(int n, int pedals) {
  p85::Profile p;
  p.device = p85::usb(1, 2);
  p.count = n;
  p.first = 60 - n / 2;
  p.pedals = pedals;
  p.recordPedal = 1;
  alignas(64) mm_cell cells[AQ_DEPTH];
  mm_arena arena;
  action_hub h{};
  action_peer peer;
  action_state state;
  action_spec spec{257, 0, accept};
  uint32_t seq = 0;
  assert(mm_init(&arena, cells, AQ_DEPTH) &&
         action_init(&h, &arena, 1, &spec, 1) &&
         action_connect(&h, 0, &peer, &state));
  mc_link link{};
  mc_session id{7, 1};
  mc_reset(&link, id);
  Probe a{n, pedals, 0}, b{n, pedals, 1};
  // Full chart starts at A0.
  if (n == 88)
    p.first = 21;
  Keyboard k(id, 0, 0, p, Probe::sink, &a), other(id, 1, 0, p, Probe::sink, &b);
  unsigned t = 0;
  auto publish = [&]() {
    assert(k.publish(h, peer, 257, seq) == L03_QUEUED);
    action_result r{};
    auto status = action_step(&h, &r);
    assert((status == L03_APPLIED || status == L03_UNCHANGED) &&
           r.state.values[0] == k.value());
    a.log(t, "Applied", r.state.revision, r.state.values[0], status);
  };
  auto send = [&](int s, int key, int v, int cable = 0) {
    mc_packet packet{uint8_t(cable * 16 + (s >> 4)), uint8_t(s), uint8_t(key),
                     uint8_t(v)};
    assert(mc_usb_rx(&link, id, {t, 48000, 32}, &packet, 1) == MC_OK);
    mc_window w{};
    assert(mc_get_midi(&link, id, MC_RX, &w) == MC_OK);
    (cable ? b : a).log(t, "MIDI", s, key, v);
    assert(k.process({7, 2}, w) == Result::offline);
    assert(k.process(id, w) == Result::ok &&
           other.process(id, w) == Result::ok);
    assert(k.process(id, w) == Result::clock);
    publish();
    t += 32;
  };
  auto tap = [&](int x) {
    send(144, x, 85);
    send(128, x, 0);
  };
  send(144, 60, 90, 1);
  if (pedals >= 2)
    send(176, 67, 127);
  assert(k.view().state().commands() == (pedals >= 2));
  send(144, 59, 80);
  send(144, 60, 95);
  assert(a.live[59] == 1 && a.live[60] == 1 && b.live[60] == 1);
  send(128, 59, 0);
  send(144, 60, 0);
  if (pedals == 3) {
    send(176, 66, 127);
    send(176, 66, 0);
    assert(a.record == 1);
  }
  {
    if (pedals < 2) {
      int top = p.first + n - 1;
      send(144, top, 91);
      for (int i = 0; i < 675; i++) {
        mc_window empty{};
        empty.clock = {t, 48000, 32};
        assert(k.process(id, empty) == Result::ok &&
               other.process(id, empty) == Result::ok);
        t += 32;
      }
      send(128, top, 0);
      assert(k.view().state().commands());
    }
    int lo = p.first, hi = lo + n - 1;
    // Play the entire reserved centre while commands remain engaged.
    int end = n == 88 ? 72 : hi - 7;
    for (int first = n == 88 ? 48 : lo + 5; first < end; first += 16) {
      unsigned count = end - first > 16 ? 16 : end - first;
      for (bool down : {true, false}) {
        mc_packet packets[16]{};
        for (unsigned j = 0; j < count; ++j) {
          packets[j] = {9, 144, uint8_t(first + j), uint8_t(down ? 90 : 0)};
          a.log(t, "MIDI", 144, first + j, packets[j].b);
        }
        fw_clock clock{t, 48000, 32};
        assert(mc_usb_rx(&link, id, clock, packets, 17) == MC_INVALID);
        assert(mc_usb_rx(&link, id, clock, packets, count) == MC_OK);
        mc_window w{};
        assert(mc_get_midi(&link, id, MC_RX, &w) == MC_OK);
        assert(k.process(id, w) == Result::ok &&
               other.process(id, w) == Result::ok);
        for (unsigned j = 0; j < count; j++)
          assert(a.live[first + j] == int(down));
        assert(k.view().state().commands() && b.live[60] == 1);
        publish();
        t += 32;
      }
    }
    tap(lo + 2);
    assert(k.view().state().hand == 1);
    send(144, lo + 1, 100);
    tap(lo + 3);
    send(128, lo + 1, 0);
    assert(k.view().profile().saved == 1);
    if (n < 88)
      tap(lo + 4);
    int arp = n == 88 ? 96 : hi - 7;
    tap(arp);
    assert(k.view().profile().scene.parts[1].arp);
    tap(60);
    if (n < 88)
      for (int i = 0; i < 5; i++)
        tap(lo + 4);
    tap(lo + 3);
    assert(!k.view().profile().scene.parts[1].arp);
    if (n < 88)
      tap(lo + 4);
    tap(n == 88 ? 101 : hi);
    assert(k.view().state().drums);
    tap(n == 88 ? 36 : lo + 2);
    assert(a.drums);
    tap(hi - 7);
    if (pedals >= 2)
      send(176, 67, 0);
    else {
      send(144, lo, 85);
      tap(lo + 2);
      send(128, lo, 0);
    }
  }
  send(144, 60, 91);
  assert(a.live[60] == 1);
  if (pedals)
    send(176, 64, 127);
  for (unsigned i = 0; i < AQ_DEPTH; i++)
    assert(k.publish(h, peer, 257, seq) == L03_QUEUED);
  auto before = seq;
  assert(k.publish(h, peer, 257, seq) == L03_BUSY && before == seq);
  a.log(t, "Busy", seq, 0, 0);
  k.close();
  assert(!a.live[60] && b.live[60] == 1);
  action_result r{};
  for (unsigned i = 0; i < AQ_DEPTH; i++)
    assert(action_step(&h, &r) == L03_UNCHANGED);
  publish();
  assert(!k.value());
  other.close();
  assert(!b.live[60]);
  for (int x : a.live)
    assert(!x);
}
extern "C" {
unsigned instance_bytes = sizeof(Keyboard);
}
int main() {
  puts("keys,pedals,frame,cable,event,a,b,c");
  for (int n = 25; n <= 88; n++)
    for (int p = 0; p <= 3; p++)
      run(n, p);
  return 0;
}
