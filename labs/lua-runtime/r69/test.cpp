#include "../pico/operator_line.hpp"
#include "../pico/streams.hpp"
#include "night.hpp"
#include "record.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif
namespace {
mm::Library files(8192);
mm::Station station(files);
lab::Streams io{station};
mini::CueTrack score;
constexpr unsigned usb = 0, a = lab::uartPort(0), b = lab::uartPort(1);
const char *labels[] = {"CDC", "UART0", "UART1"};
void feed(unsigned p, mm::View data) {
  for (char ch : data)
    io.receive(p, ch);
}
void step() {
  unsigned n = 0;
  while (station.busy() && n++ < 40000)
    station.step(station.now + 1);
  assert(!station.busy());
}
std::string pull(unsigned p) {
  std::string result;
  while (!station.ports[p].output.empty()) {
    auto n = io.drain(p, 16, [&](const char *data, size_t size) {
      auto k = std::min<size_t>(2, size);
      result.append(data, k);
      return k;
    });
    assert(n);
  }
  return result;
}
void verify(unsigned p, const char *expected) {
  auto out = pull(p);
  if (out != expected) fprintf(stderr, "port %u expected [%s] got [%s]\n", p, expected, out.c_str());
  assert(out == expected);
}
void line(unsigned p, const char *text, const char *expected) {
  printf("%s > %s\n", labels[p], text);
  feed(p, text);
  feed(p, "\r\n");
  step();
  verify(p, expected);
  if (*expected) printf("%s < %s", labels[p], expected);
}
const char *mode(mini::RecordStart v) {
  return v == mini::RecordStart::Play ? "play" : "firstNote";
}
void readback(const char *status, mini::Settings saved) {
  auto r = recording::owner().read();
  printf("@ %s %s %u %d %d %llu %s\n", status, mode(r.settings.start), r.revision, r.armed.track,
         r.transport.recorder, (unsigned long long)r.transport.frame, mode(saved.start));
}
void settings() {
  using namespace recording;
  auto &deck = owner();
  auto saved = deck.read().settings;
  line(usb, "mm.seq.recordStart()", "read\tplay\t0\n");
  readback("read", saved);
  feed(usb, "mm.seq.recordStart('first");
  puts("CDC > mm.seq.recordStart('first   [disconnect]");
  io.reset(usb);
  readback("incomplete", saved);
  auto apc = saved;
  apc.start = mini::RecordStart::FirstNote;
  assert(deck.configure(apc));
  readback("applied", saved);
  line(usb, "return mm.seq.recordStart()", "read\tfirstNote\t1\n");
  readback("read", saved);
  feed(usb, "return mm.seq.recordStart('pl");
  line(a, "mm.seq.recordStart()", "read\tfirstNote\t1\n");
  puts("CDC > return mm.seq.recordStart('pl   [partial]");
  line(usb, "ay')", "applied\tplay\t2\n");
  readback("applied", saved);
  assert(deck.record(3));
  readback("applied", saved);
  assert(deck.play());
  song.advance(11520);
  assert(deck.input(mini::Midi::note(50, 74)));
  line(usb, "mm.seq.recordStart('firstNote')", "busy\tplay\t2\n");
  readback("busy", saved);
  deck.stop();
  line(usb, "mm.seq.recordStart('firstNote')", "applied\tfirstNote\t3\n");
  readback("applied", saved);
  line(b, "mm.seq.recordStart()", "read\tfirstNote\t3\n");
  saved = deck.read().settings;
  readback("saved", saved);
  mini::Sequencer cold;
  mini::CueTrack cues;
  assert(night::load(cold, cues));
  mini::Performance<8> restored(cold, 7);
  assert(restored.configure(saved));
  auto coldState = restored.read();
  assert(coldState.armed.track == mini::none && !coldState.transport.playing);
  printf("@ cold %s false false\n", mode(coldState.settings.start));
}
void streams() {
  lab::OperatorLine op;
  std::string command;
  auto sink = [&](const char *text) { command = text; };
  for (char c : mm::View("!pro"))
    assert(op.consume(c, true, sink));
  op.reset();
  assert(!op.consume('b', true, sink) && command.empty());
  for (char c : mm::View("!probe\n"))
    assert(op.consume(c, true, sink));
  assert(command == "probe");

  const char *text[] = {"x=11", "x=22", "x=33"};
  for (int i = 0; i < 4; i++)
    for (unsigned p : {usb, a, b})
      io.receive(p, text[p][i]);
  for (unsigned p : {b, usb, a})
    io.receive(p, '\n');
  step();
  for (unsigned p : {usb, a, b})
    feed(p, "x+1\n");
  step();
  verify(a, "23\n");
  verify(usb, "12\n");
  verify(b, "34\n");
  puts("CDC / UART0 / UART1 > interleaved x=11 / x=22 / x=33 then x+1");
  puts("CDC / UART0 / UART1 < 12 / 23 / 34");
  feed(usb, "for i=1,16 do print(string.rep('Z',127)) end\n");
  step();
  assert(station.ports[usb].output.size() == 1024 && station.ports[usb].dropped == 1024);
  assert(io.drain(usb, 128, [](auto, auto) { return size_t(0); }) == 0);
  puts("CDC blocked, output bounded and excess counted");
  line(a, "x", "22\n");
  line(b, "x", "33\n");
  io.reset(usb);
  line(usb, "x", "nil\n");
  line(usb, "mm.seq.recordStart()", "read\tfirstNote\t3\n");
  for (unsigned p : {a, b}) {
    feed(p, "print('old')\n");
    step();
    feed(p, "x=99");
    io.receive(p, 0x1d);
    line(p, "x", "nil\n");
  }
  feed(a, "while true do end\n");
  station.step(station.now + 1);
  feed(a, "\3");
  verify(a, "interrupted\n");
  feed(a, ":status\n");
  assert(!pull(a).empty() && !station.jobs[a]);
  puts("UART0 > Ctrl-C then :status [native recovery]");
}
} // namespace
API void sendChunk(int p, const char *bytes) {
  if (unsigned(p) < 3) feed(p, bytes);
}
API void detach(int p) {
  if (unsigned(p) < 3) io.reset(p);
}
API void service() {
  // The simulator supplies 25 ms per tick, independent of Lua job lifetime.
  if (recording::song.transport().playing) recording::song.advance(25 * 48);
  for (int i = 0; i < 12 && station.busy(); i++)
    station.step(station.now + 1);
}
API double frame() {
  return recording::song.transport().frame;
}
API const char *receiveChunk(int p) {
  static std::string result;
  result.clear();
  if (unsigned(p) < 3)
    io.drain(p, 12, [](const char *d, size_t n) {
      result.assign(d, n);
      return n;
    });
  return result.c_str();
}
API int revision() {
  return recording::owner().read().revision;
}
API int firstNote() {
  return recording::owner().read().settings.start == mini::RecordStart::FirstNote;
}
API int heapBytes() {
  return station.synth.memory.lua;
}
int main() {
  station.limits.slice = 128;
  assert(night::load(recording::song, score));
  settings();
  streams();
  for (unsigned p : {usb, a, b})
    io.reset(p);
  assert(!station.openMask && !heapBytes());
  puts("All sessions released. Lua heap 0 B.");
  return 0;
}
