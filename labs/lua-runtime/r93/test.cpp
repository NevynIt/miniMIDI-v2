#include "report.hpp"
#include <cassert>
#include <memory>
#include <string>

using namespace routing;
namespace {
void completed(const mm::Station &s) {
  auto &m = s.synth.memory;
  assert(!s.openMask && !m.lua && !m.contexts && !m.stack && !s.busy());
}
Bank prepare(mm::Station &s) {
  auto rack = std::make_unique<Rack>(s);
  auto captured = learn(*rack);
  assert(captured.pad[0].edits[0].value == (Link | Main | Bed));
  assert(captured.pad[1].count == 3 && rack->read().revision == 4);
  Bank bank;
  for (unsigned i : {0, 1}) {
    auto text = exportLua(captured.pad[i]);
    assert(!compile(s, text, bank.pad[i]));
    completed(s);
    assert(text == exportLua(bank.pad[i]));
  }
  return bank;
}
void scripts(mm::Station &s, const Bank &bank) {
  auto keep = bank.pad[1];
  for (auto code :
       {"", "mm.patch.at(0,'wrong',true)", "mm.patch.at(0,'bed',1)", "mm.patch.at(33,'main',true)",
        "mm.patch.at(0,'cue',true); mm.patch.at(0,'cue',false)", "mm.patch.scene{link='USB'}",
        "mm.patch.at(0,'main',false); while true do end", "for i=0,8 do mm.patch.at(i*32,'cue',true) end",
        "mm.patch.set('bed',false)", "local x='1234'; for i=1,16 do x=x..x end", "return 4", "bad ..."}) {
    assert(compile(s, code, keep));
    assert(exportLua(keep) == exportLua(bank.pad[1]));
    completed(s);
  }
  assert(compile(s, std::string(2049, '!'), keep));
  for (int n = 0; n < 128; ++n) {
    s.limits.failAfter = n;
    compile(s, exportLua(bank.pad[1]), keep);
    s.limits.failAfter = -1;
    completed(s);
    assert(exportLua(keep) == exportLua(bank.pad[1]));
  }
}
void controls(mm::Station &s, const Bank &bank) {
  auto p = std::make_unique<Rack>(s);
  auto &r = *p;
  auto window = [&](unsigned i) { assert(r.begin(i) && r.render() && r.aligned()); };
  window(0);
  Recorder rec;
  assert(teach(r, rec, {0, Main, Main}, 1) && rec.take.count == 0);
  assert(!teach(r, rec, {0, Link, Link}, 2, true) && rec.take.count == 0);
  assert(r.read().revision == 1);
  assert(r.panel(24, 127, 96, bank) == Status::Submitted);
  assert(r.panel(24, 127, 96, bank) == Status::Ignored);
  assert(r.panel(25, 75, 96, bank) == Status::Busy);
  assert(r.due(96) == Status::Submitted);
  assert(r.apply({0, Link, 0}, true) == Status::Rejected);
  assert(r.read().revision == 1 && r.requested() == (Link | Main | Bed));
  window(3);
  assert(r.read().revision == 2 && r.read().graph == (Link | Main | Bed));
  r.panel(25, 0, 96, bank);
  assert(r.panel(25, 95, 128, bank) == Status::Submitted);
  assert(r.due(128) == Status::Submitted);
  window(4);
  assert(r.read().graph == All);
  assert(r.due(128 + 288) == Status::Idle && !r.running()); // jump skips the closing edit
  window(13);
  assert(r.read().graph == All);
  r.panel(25, 0, 448, bank);
  assert(r.panel(25, 95, 448, bank) == Status::Submitted);
  assert(r.begin(14) && r.send({1, 1, 0, r48::USB, 144, 60, 96}) && r.render());
  assert(r.link().gates() == 1);
  s.line(1, ":panic");
  assert(s.take(1) == "silenced\n" && !r.running() && !r.link().gates());
  window(15);
  assert(!peak(r.mainPCM()) && !peak(r.cuePCM()));
  s.line(1, ":resume");
  assert(s.take(1) == "resumed\n");
  window(16);
  assert(!r.link().gates());
  for (unsigned i = 0; i < capacity; i++)
    assert(teach(r, rec, {0, Bed, uint8_t(i % 2 ? Bed : 0)}, 17 + i));
  assert(!teach(r, rec, {0, Bed, 0}, 25) && rec.full && rec.take.count == capacity);
  completed(s);
}
void replyLost(mm::Station &s) {
  auto p = std::make_unique<Rack>(s);
  auto &r = *p;
  assert(r.begin(0) && r.render());
  assert(s.exec(0, "local a=mm.patch.set('link','TDM');mm.sleep(600);print(a)"));
  assert(s.step(1) && s.running(0) && r.read().revision == 1 && r.requested() == 11);
  assert(r.begin(1) && r.render() && r.read().revision == 2);
  s.disconnect(0);
  assert(s.take(0).empty());
  completed(s);
  auto run = [&](int port, mm::View code) {
    assert(s.exec(port, code));
    for (unsigned i = 0; s.busy() && i < 12; i++)
      s.step(s.now + 1);
    completed(s);
    return s.take(port);
  };
  auto read = run(0, "print(mm.patch.read())");
  assert(read == "read\t2\tTDM\ttrue\tfalse\ttrue\n");
  assert(run(1, "print(mm.patch.read())") == read);
  assert(run(0, "print(mm.patch.set('link','TDM'))").starts_with("unchanged\t2"));
  assert(r.begin(2) && r.render() && r.read().revision == 2);
  assert(run(2, "print(mm.patch.set('main',false))").starts_with("submitted\t2\tTDM\ttrue"));
  assert(r.begin(3) && r.render() && r.read().revision == 3);
  assert(run(0, "print(mm.patch.read())") == "read\t3\tTDM\tfalse\tfalse\ttrue\n");
}
// Vary Studio's write across every attack, held and release boundary. The
// oracle uses the authored changes directly, without calling the plan runner.
void interleave(mm::Station &s, const Bank &bank) {
  constexpr Edit peers[] = {{0, Link, Link},       {0, Link, 0},        {0, Main, Main}, {0, Main, 0},
                            {0, Cue, Cue},         {0, Cue, 0},         {0, Bed, Bed},   {0, Bed, 0},
                            {0, Main | Cue, Main}, {0, Main | Cue, Cue}};
  unsigned count = 0;
  for (unsigned pad : {0, 1})
    for (auto edit : peers)
      for (unsigned at = 2160; at <= 2240; at++) {
        auto rack = std::make_unique<Rack>(s);
        Scenario scenario{"probe", edit, at, false, true};
        unsigned graph = initial, rev = 1;
        Replay replay;
        for (unsigned i = first; i <= 2241; i++) {
          unsigned next = graph;
          if (i == 2197) next = pad ? graph | Cue : Link | Main | Bed;
          if (pad && i == 2201) next |= Link;
          if (pad && i == 2205) next &= ~Cue;
          unsigned expected = i == at ? (next & ~edit.mask) | edit.value : next;
          if (graph != next || next != expected) ++rev;
          Tick r{i};
          assert(replay.tick(*rack, bank, pad, scenario, r));
          assert(r.applied.graph == expected && r.applied.revision == rev);
          if (i == at)
            assert(r.peer.revision == r.before.revision && r.peer.graph == graph);
          else
            assert(r.peer.revision == rev && r.peer.graph == expected);
          assert(r.gates == (i < 2160 ? 0u : i < 2210 ? 3u : i < 2240 ? 2u : 0u));
          graph = expected;
        }
        assert(rack->link().releases == 2 && !rack->stats().rejected && !rack->stats().dropped);
        completed(s);
        ++count;
      }
  assert(count == 1620);
}
void play(mm::Station &s, const Bank &bank, unsigned pad, const Scenario &scenario) {
  auto rack = std::make_unique<Rack>(s);
  Replay replay;
  Report report;
  auto &r = *rack;
  for (unsigned i = first; i < limit; ++i) {
    Tick row{i};
    assert(replay.tick(r, bank, pad, scenario, row));
    assert(row.gates == (i < 2160 ? 0u : i < 2210 ? 3u : i < 2240 ? 2u : 0u) && row.down == row.gates);
    assert(row.generation >= 1 && row.generation <= 3);
    assert(row.routed ==
           ((i == 2160) ? 2u
            : (i == 2210 || i == 2240 || (scenario.stale && (i == 2199 || i == 2201 || i == 2204)))
                ? 1u
                : 0u));
    if (i == 2241) assert(!row.dryPeak);
    if (row.pad == Status::Rejected) assert(row.before.revision == row.applied.revision);
    for (unsigned j = 0; j < period; j++) {
      int dry = r.dryPCM()[j];
      int main = (row.applied.graph & Main) ? dry : 0;
      if (row.applied.graph & Bed) main += bed[i - first][j];
      assert(r.mainPCM()[j] == main);
      assert(r.cuePCM()[j] == ((row.applied.graph & Cue) ? dry : 0));
      assert(r.drivePCM()[j] == dry * ((row.applied.graph & Link) ? 2 : 1));
    }
    report.sample(r, row);
    if (i == first || i == limit - 1 || i == 2159 || i == 2196 || i == 2198 || i == 2241 || row.press ||
        row.pad != Status::Idle || row.studio != Status::Idle || row.routed || row.reply[0] == 'r') {
      char output[320];
      report.row(output, scenario, pad, row);
      puts(output);
    }
    completed(s);
  }
  assert(!r.running() && r.link().attacks == 2 && r.link().releases == 2 && !r.link().gates() &&
         !r.stats().dropped);
}
} // namespace
int main(int argc, char **) {
  mm::Library files;
  mm::Station s(files);
  auto bank = prepare(s);
  if (argc > 1) {
    for (auto &plan : bank.pad)
      printf("%s", exportLua(plan).c_str());
    return 0;
  }
  scripts(s, bank);
  controls(s, bank);
  replyLost(s);
  interleave(s, bank);
  puts(columns);
  for (auto &scenario : scenarios)
    for (unsigned i : {0, 1})
      play(s, bank, i, scenario);
}
