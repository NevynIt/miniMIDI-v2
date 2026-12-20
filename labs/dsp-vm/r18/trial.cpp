#include "host.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
namespace footprint {
extern size_t used, peak, calls, releases;
}
using namespace r18;
using Clock = std::chrono::steady_clock;
static unsigned nanos(Clock::time_point t) {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - t).count();
}
static const char *names[] = {"new", "copy", "fade", "cold", "reference"};
static const char *fields[] = {"none", "A", "X", "AX"};
static band::Transfer a, x;
static FILE *logFile;
static FILE *times;
static FILE *trace;
static void check(bool result, const char *why) {
  if (!result) {
    std::fprintf(stderr, "FAILED %s\n", why);
    std::abort();
  }
}
static void ok(const char *error) {
  if (error)
    check(false, error);
}
static uint32_t hash(uint32_t value, const Output &y) {
  const auto *p = reinterpret_cast<const unsigned char *>(&y);
  for (unsigned i = 0; i < sizeof(y); ++i)
    value = (value ^ p[i]) * 16777619u;
  return value;
}
enum Scene { Score, Hold, Impulse };
const char *scenes[] = {"score", "held", "tail"};
void simulate(Scene scene, unsigned mask, unsigned mode, unsigned rep = 0) {
  using namespace footprint;
  size_t base = used;
  Host h;
  size_t active = used - base + sizeof h, armed = 0, scratch = 0;
  auto &v = *h.live;
  const bool raw = mode == Cold;
  auto time = Clock::now();
  unsigned staging = 0;
  if (mode < Cold) {
    peak = used;
    ok(v.stage(mask, &a, &x));
    check(v.compatible(), "paired layouts");
    ok(v.arm(Cue, Policy(mode)));
    staging = nanos(time);
    armed = used - base + sizeof h;
    scratch = peak - base + sizeof h;
  }
  unsigned worst = 0, swap = 0, misses = 0, zeros = 0, maxZero = 0, missingBlocks = 0, clips = 0;
  int first = 0, last = 0, edge = 0, held = 0, ring = 0, fadeCalls = 0, old = 0;
  uint64_t tailPower = 0;
  uint32_t sum = 2166136261u;
  unsigned firstFree = 0, allocs = 0;
  for (unsigned frame = Start; frame < Start + Period; frame += N) {
    List l;
    Sample send[N]{};
    if (scene == Score)
      l.score(frame);
    else if (scene == Hold)
      l.held(frame);
    else if (frame == Cue - N) {
      std::fill_n(send, N, 16000);
    }
    Output y;
    const auto count = calls + releases;
    time = Clock::now();
    if (raw && frame == Cue) {
      if (mask & Synth)
        check(bind(h.rack, h.fx, a, v.ids[0]), "cold A");
      if (mask & Effect)
        check(bind(h.rack, h.fx, x, v.ids[1]), "cold X");
    }
    check(v.process(frame, l.span(), y, send), "valid render");
    const auto elapsed = nanos(time);
    allocs += unsigned(calls + releases - count);
    if (frame == Cue)
      swap = elapsed;
    if (elapsed > 1333333)
      ++misses;
    worst = std::max(worst, elapsed);
    if (frame < Cue)
      check(v.ids[0] == h.ids[0] && v.ids[1] == h.ids[1], "no early install");
    else if (mode != 4) {
      check(v.ids[0] == ((mask & Synth) ? tag(a) : h.ids[0]) &&
                v.ids[1] == ((mask & Effect) ? tag(x) : h.ids[1]),
            "paired IDs");
      if (!firstFree && v.state() == State::Idle)
        firstFree = frame + N;
    }
    sum = hash(sum, y);
    int awake = 0;
    for (const auto &part : h.rack.parts)
      awake += !part.asleep;
    if (frame == Cue) {
      held = awake;
      old = int(v.meter.inherited);
      first = scene == Impulse ? y.wet[0] : y.dry[0];
      edge = std::abs(first - last);
    }
    if (frame >= Cue && frame < Cue + Fade && mode == Blend)
      ++fadeCalls;
    if (frame >= Cue && frame < Cue + (scene == Impulse ? Fade : Delay)) {
      bool silent = true;
      for (unsigned i = 0; i < N; ++i) {
        auto signal = scene == Impulse ? y.wet[i] : y.dry[i];
        zeros = signal ? 0 : zeros + 1;
        if (signal)
          silent = false;
        maxZero = std::max(maxZero, zeros);
        if (frame + i < Cue + Fade) {
          int wet = y.wet[i];
          tailPower += uint64_t(wet * wet);
          if (std::abs(wet) > 16)
            ++ring;
        }
      }
      missingBlocks += silent;
    }
    for (unsigned i = 0; i < N; ++i)
      clips += (std::abs(int(y.dry[i])) >= 32767 || std::abs(int(y.wet[i])) >= 32767);
    if (!rep && (frame == Cue - N || frame == Cue || frame == Cue + 192 || frame == Cue + 256 ||
                 frame == Cue + Delay || frame == 316800 || frame == Start + Period - N)) {
      std::fprintf(trace, "%s,%s,%s,%u,%08x,%08x,%d,%u,%u,%u,%u,%d,%d,%d,%d\n", scenes[scene], fields[mask],
                   names[mode], frame, v.ids[0], v.ids[1], awake, v.meter.inherited, v.meter.fxOwners,
                   v.meter.rendering, v.meter.oldFx, y.dry[0], y.dry[63], y.wet[0], y.wet[63]);
    }
    last = scene == Impulse ? y.wet[N - 1] : y.dry[N - 1];
  }
  if (mode != Cold)
    check(allocs == 0, "allocation or release inside callback");
  if (mode < Cold)
    check(v.meter.applied == 1 && v.meter.committedAt == Cue && firstFree, "exact commit and drain");
  if (scene == Hold) {
    check(raw ? (missingBlocks == Delay / N) : (missingBlocks == 0), "held-note dropout");
    if (mode < Cold)
      check(held == 3, "pedal and held keys survive");
  }
  if (scene == Impulse)
    check(raw ? tailPower == 0 : tailPower > 0, "tail survives");
  if (!rep)
    std::fprintf(logFile, "%s,%s,%s,%08x,%u,%u,%d,%d,%d,%d,%llu,%u,%u,%zu,%zu,%zu,%u,%u\n", scenes[scene],
                 fields[mask], names[mode], sum, maxZero, missingBlocks, edge, held, old, ring,
                 (unsigned long long)tailPower, firstFree, clips, active, armed, scratch, allocs, fadeCalls);
  std::fprintf(times, "%s,%s,%s,%u,%u,%u,%u,%u\n", scenes[scene], fields[mask], names[mode], rep, staging,
               swap, worst, misses);
}
static void reject() {
  Host h, ref;
  auto &v = *h.live;
  auto corrupt = x;
  corrupt.bytes[38] ^= 1;
  check(v.stage(Both, &a, &corrupt), "DVM checksum");
  auto shortImage = a;
  --shortImage.size;
  check(v.stage(Both, &shortImage, &x), "short");
  auto wrong = a;
  wrong.slot = 4;
  check(v.stage(Both, &a, &wrong), "wrong profile");
  band::Transfer packet;
  check(!packet.begin(1, 2049), "too large");
  check(packet.begin(1, 100) && !packet.append("1 42") && !packet.append("0 00r2"), "offset/hex");
  check(!compile("bad instruction", 1, packet).empty(), "unknown opcode");
  auto bad = std::string(presets[1]);
  bad.replace(bad.find("attack:\n"), 8, "attack:\n  jmp attack\n");
  check(compile(bad.c_str(), 1, packet).empty(), "assemble fault case");
  check(v.stage(Synth, &packet, nullptr), "preflight budget");
  auto different = a;
  std::string other = presets[1];
  for (auto p = other.find("depth"); p != std::string::npos; p = other.find("depth"))
    other.replace(p, 5, "indexing");
  check(compile(other.c_str(), 1, different).empty(), "layout draft");
  ok(v.stage(Both, &different, &x));
  check(!v.compatible() && v.arm(Cue, Transfer), "incompatible");
  check(v.discard(), "discard");
  ok(v.stage(Both, &a, &x));
  check(v.arm(Cue + 1, Transfer), "unaligned");
  ok(v.arm(Cue, Transfer));
  check(v.stage(Effect, nullptr, &x) && v.arm(Cue, Transfer), "pending protected");
  v.jumped();
  check(v.meter.skipped == 1 && v.state() == State::Ready, "skip on jump");
  ok(v.arm(Cue, Transfer));
  for (unsigned f = Start; f < Cue + 256; f += N) {
    if (f == Cue)
      continue;
    List l;
    l.score(f);
    Output y, r;
    check(v.process(f, l.span(), y) && ref.live->process(f, l.span(), r), "continued");
    check(!std::memcmp(&y, &r, sizeof y), "unaffected active PCM");
  }
  check(v.meter.skipped == 2 && !v.meter.applied && v.ids[0] == h.ids[0] && v.ids[1] == h.ids[1], "no chase");
}
static void revert(unsigned mask, Policy p, bool incompatible = false) {
  Host h;
  auto &v = *h.live;
  band::Transfer wet = x, voice = a;
  if (incompatible) {
    check(compile(presets[4], 4, wet).empty(), "ember");
    std::string code = presets[1];
    code.insert(0, ".index extra auto 0\n");
    check(compile(code.c_str(), 1, voice).empty(), "extra register");
  }
  ok(v.stage(mask, &voice, &wet));
  ok(v.arm(256, p));
  Output y;
  unsigned returned = 0;
  for (unsigned f = 0; f < 65536; f += N) {
    List l;
    if (f == 0)
      for (int note : {60, 60, 64, 67, 69, 72})
        l.add({0, E::On, 1, 1, note, 73});
    if (f == 256)
      l.add({0, E::On, 1, 1, 75, 92}); // steal the first C
    if (f == 320)
      l.add({0, E::Off, 1, 1, 60, 0}); // the second C must keep playing
    if (f == 384)
      l.add({0, E::CC, 1, 1, 64, 127});
    if (f == 448)
      for (int note : {60, 64, 67, 69, 72, 75})
        l.add({0, E::Off, 1, 1, note, 0});
    if (f == 1024)
      l.add({0, E::CC, 1, 1, 64, 0});
    if (f >= 512 && v.state() == State::Idle && !returned) {
      auto bad = wet;
      bad.bytes[0] ^= 1;
      check(v.stage(Effect, nullptr, &bad), "reject stale candidate");
      check(v.canUndo(), "preserve undo");
      ok(v.arm(f, p, true));
      returned = f;
    }
    auto count = footprint::calls + footprint::releases;
    check(v.process(f, l.span(), y), "rollback render");
    check(footprint::calls + footprint::releases == count, "allocation in swap");
    auto &inst = h.rack.instruments[0];
    if (f == 320)
      check(inst.voices[1].mode == dsp::Voice::Key && inst.voices[0].key == 75, "steal identity");
    if (f == 704)
      for (auto &part : inst.voices)
        check(part.mode == dsp::Voice::Pedal, "sustain retained");
  }
  check(returned && v.meter.rolledBack == 1 && !v.canUndo() && v.ids[0] == h.ids[0] && v.ids[1] == h.ids[1],
        "revert exact");
  check(v.state() == State::Idle && h.rack.instruments[0].held.empty(), "retired");
  for (auto &part : h.rack.parts)
    check(part.asleep && !part.disabled, "sleep");
  check(v.arm(65536, p, true), "one prior only");
}
static void earlyUndo() {
  Host h;
  auto &v = *h.live;
  ok(v.stage(Both, &a, &x));
  ok(v.arm(128, Future));
  for (unsigned f = 0; f <= 512; f += N) {
    List l;
    Output y;
    if (f == 0 || f == 128 || f == 256)
      l.add({0, E::On, 1, 1, int(60 + f / 128), 80});
    if (f == 256)
      ok(v.arm(f, Future, true));
    check(v.process(f, l.span(), y), "early undo");
    if (f == 128)
      check(v.meter.inherited == 1 && v.meter.fxOwners == 1, "old C only");
    if (f == 256)
      check(v.meter.inherited == 2 && v.meter.fxOwners == 2 && v.ids[0] == h.ids[0],
            "only C sharp ringing on the edited version");
  }
}
static void identity() {
  band::Transfer first, second;
  check(compile(presets[0], 1, first).empty() && compile(presets[2], 4, second).empty(), "identity source");
  for (auto mode : {Transfer, Blend}) {
    Host h, ref;
    auto &v = *h.live;
    ok(v.stage(Both, &first, &second));
    ok(v.arm(Cue, mode));
    for (unsigned f = Start; f < Cue + 34048; f += N) {
      Output actual, expected;
      List l;
      l.score(f);
      check(v.process(f, l.span(), actual) && ref.live->process(f, l.span(), expected), "same sound");
      check(!std::memcmp(&actual, &expected, sizeof actual), "unchanged edit is sample exact");
    }
  }
}
// Reverse 512 frames after publication, inside the sustain window. This is
// deliberately earlier than the first post-commit attack and the old tail.
static void measureRollback() {
  constexpr unsigned back = Cue + 512;
  FILE *out = fopen("results/rollback.csv", "w");
  assert(out);
  fprintf(out, "mask,policy,commit,rollback,activeA,activeX,silentDry,silentWet,dryEdge,wetEdge,heapOps\n");
  for (unsigned mask : {Synth, Effect, Both})
    for (auto how : {Future, Transfer, Blend}) {
      Host h;
      auto &edit = *h.live;
      ok(edit.stage(mask, &a, &x));
      ok(edit.arm(Cue, how));
      unsigned dry = 0, wet = 0, ops = 0;
      int first = 0, second = 0;
      Output y;
      for (unsigned frame = Start; frame < Cue + Delay; frame += N) {
        List l;
        l.held(frame);
        if (frame == back) {
          check(edit.meter.committedAt == Cue, "switch before undo");
          ok(edit.arm(back, how, true));
          first = y.dry[N - 1];
          second = y.wet[N - 1];
        }
        auto count = footprint::calls + footprint::releases;
        check(edit.process(frame, l.span(), y), "rollback PCM");
        ops += footprint::calls + footprint::releases - count;
        if (frame == back) {
          first = std::abs(y.dry[0] - first);
          second = std::abs(y.wet[0] - second);
        }
        if (frame >= back) {
          auto isZero = [](Sample x) { return x == 0; };
          dry += std::all_of(y.dry, y.dry + N, isZero);
          wet += std::all_of(y.wet, y.wet + N, isZero);
        }
      }
      check(!dry && !wet && !ops, "gap or allocation on undo");
      check(edit.meter.committedAt == back && edit.meter.rolledBack == 1 && edit.ids[0] == h.ids[0] &&
                edit.ids[1] == h.ids[1],
            "restore prior pair");
      fprintf(out, "%s,%s,%u,%u,%08x,%08x,%u,%u,%d,%d,%u\n", fields[mask], names[how], Cue, back, edit.ids[0],
              edit.ids[1], dry, wet, first, second, ops);
    }
  fclose(out);
}
int main(int argc, char **) {
  check(compile(presets[1], 1, a).empty() && compile(presets[3], 4, x).empty(), "assembly");
  const size_t warmed = footprint::used; // assembler MIDI type map has static lifetime
  measureRollback();
  reject();
  earlyUndo();
  identity();
  for (unsigned mask : {Synth, Effect, Both})
    for (auto mode : {Future, Transfer, Blend})
      revert(mask, mode);
  revert(Both, Blend, true);
  check(footprint::used == warmed, "heap after regressions");
  logFile = fopen("results/trials.csv", "w");
  times = fopen("results/times.csv", "w");
  trace = fopen("results/boundaries.csv", "w");
  assert(logFile && times && trace);
  fprintf(logFile,
          "scene,mask,policy,pcm_fnv32,longestZeroFrames,silentBlocks,edge,awake,oldMask,tailFramesOver16,"
          "tailSumSquares,freeFrame,clips,activeBytes,stagedBytes,peakBytes,heapOps,fadeBlocks\n");
  fprintf(times, "scene,mask,policy,pass,prepareNs,commitBlockNs,peakNs,over1333us\n");
  fprintf(trace, "scene,mask,policy,frame,activeA,activeX,awake,priorMask,sendMask,fadeRemaining,"
                 "tailRemaining,dryFirst,dryLast,wetFirst,wetLast\n");
  for (unsigned pass = 0; pass < (argc > 1 ? 1u : 5u); ++pass) {
    for (auto scene : {Score, Hold, Impulse}) {
      for (auto mask : {Synth, Effect, Both}) {
        if (scene != Score && mask != (scene == Hold ? Synth : Effect))
          continue;
        for (unsigned mode = 0; mode <= 4; ++mode) {
          if (FILE *stop = fopen("/tmp/minimidi-watch-20261219/STOP", "r")) {
            fclose(stop);
            return 2;
          }
          simulate(scene, mask, mode, pass);
          check(footprint::used == warmed, "heap retired");
        }
      }
    }
  }
  fclose(trace);
  fclose(logFile);
  fclose(times);
  puts("25 cases, 20 rollbacks, rejected drafts, jumps, duplicate notes, pedal and steals passed");
}
