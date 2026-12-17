#include "station.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
using namespace mm;
static size_t checks = 0;
#define CHECK(x)                                                                                         \
  do {                                                                                                   \
    ++checks;                                                                                            \
    if (!(x)) {                                                                                          \
      std::cerr << "line " << __LINE__ << " failed: " #x "\n";                                           \
      std::abort();                                                                                      \
    }                                                                                                    \
  } while (false)
struct Test : Station {
  using Station::Station;
  void drain(int p = 0) {
    int i = 0;
    while (running(p) && ++i < 50000)
      step(now + 1);
    CHECK(!running(p));
  }
  std::string cmd(View text, int p = 0) {
    line(p, text);
    drain(p);
    return take(p);
  }
  std::string execute(View code) {
    exec(0, code);
    drain();
    return take(0);
  }
  void good(View code) {
    auto e = errors;
    auto out = execute(code);
    if (e != errors) std::cerr << code << " => " << out;
    CHECK(e == errors);
    CHECK(!synth.memory.lua);
  }
  void bad(View code) {
    auto e = errors;
    auto out = execute(code);
    if (e == errors) std::cerr << code << " => " << out;
    CHECK(e != errors);
    CHECK(out.find("ERR") != std::string::npos);
    CHECK(!synth.memory.lua);
  }
};
static void packing() {
  Library f;
  Test t(f);
  t.good(R"(
    local fmt=mm.lua.compile("le:'n'B 'flags'<1:3:4> 'notes'{'pitch'h 'vol'B}['n'] 2x ? p c s")
    local data={n=2,flags={1,3,7},notes={{pitch=-300,vol=4},{pitch=512,vol=127}},[4]=true,[5]="x\0y",[6]="!",[7]="ok"}
    local b,next=fmt:pack(data)
    assert(mm.lua.hex(b)=="0277d4fe0400027f00000103780079216f6b00")
    assert(fmt:size(data)==#b and next==#b+1)
    local record,offset=fmt:unpack("@"..b.."x",2)
    assert(record.__size==#b and record.flags[3]==7 and record.notes[1].pitch==-300)
    assert(offset==#b+2 and fmt:pack(record)==b and record[5]=="x\0y")
    local a=mm.lua.compile("be:H")
    assert(a:pack({4660},"ABCD",2)=="A\18\52D")
    assert(a:unpack("A\18\52D",2)[1]==4660)
    local edges=mm.lua.compile("q Q <64> fd 2B 'a'B[1] 'b'B[0]")
    local u="18446744073709551615"
    local x=edges:unpack((edges:pack({math.mininteger,u,{u},1.25,2.5,2,3,a={5},b={}})))
    assert(x[1]==math.mininteger and x[2]==u and x[3][1]==u and x[4]==1.25 and x[5]==2.5 and x.a[1]==5 and #x.b==0)
    local n=mm.lua.compile("'n'B 'x'h['n']")
    assert(#n:unpack("\0").x==0)
    assert(mm.lua.unhex("Ad 00 0f")=="\173\0\15")
    assert(mm.lua.doString("return 3+4")==7)
    assert(io==nil and os==nil and package==nil and load==nil and debug==nil and mm.lua.ptr==nil)
  )");
  for (auto code : {"mm.lua.compile('')",
                    "mm.lua.compile('P')",
                    "mm.lua.compile('B}')",
                    "mm.lua.compile('X{')",
                    "mm.lua.compile('I[99999999]')",
                    "mm.lua.compile('B[0'):size({})",
                    "mm.lua.compile('<0>')",
                    "mm.lua.compile('<32:33>')",
                    "mm.lua.compile('B'):pack({256})",
                    "mm.lua.compile('h'):pack({-32769})",
                    "mm.lua.compile('Q'):pack({'18446744073709551616'})",
                    "mm.lua.compile('f'):unpack('123')",
                    "mm.lua.compile('B'):unpack('a',0)",
                    "mm.lua.compile('s'):unpack('bad')",
                    "mm.lua.compile('p'):unpack('\\9abc')",
                    "mm.lua.compile('p'):pack({string.rep('x',256)})",
                    "mm.lua.compile(\"'n'B B['n']\"):pack({n=2,[2]={1}})",
                    "mm.lua.compile(\"B['next']\")",
                    "mm.lua.compile(\"'a'B 'a'B\")",
                    "mm.lua.compile('B'):pack({1},'')",
                    "mm.lua.unhex('a')",
                    "mm.lua.compile('B[9000]')",
                    "mm.lua.compile('<1:2>'):pack({{0,4}})"})
    t.bad(code);
  // Malformed format corpus, including deep groups and truncated length specifications.
  t.good(R"(
    math.randomseed(124)
    local chars="bBhHiIQXfsxp?<>:0123459[]'a{} "
    for n=1,1500 do
      local s=""
      for i=1,n%17+1 do local p=math.random(#chars);s=s..chars:sub(p,p) end
      pcall(function() mm.lua.compile(s):unpack("\0\1\2\3\4") end)
    end
  )");
}
static void consoles() {
  Library f;
  Test t(f);
  for (int p = 0; p < 3; p++) {
    t.cmd("lua", p);
    t.cmd(std::string("x=") + std::to_string(p), p);
    t.cmd("mm.synth.set('gain',x)", p);
  }
  for (int p = 0; p < 3; p++) {
    CHECK(t.cmd("?x", p) == std::to_string(p) + "\n");
    CHECK(t.cmd("?mm.synth.get('gain')", p) == "2.0\n");
    CHECK(t.cmd("history", p).find(std::string("x=") + std::to_string(p)) != std::string::npos);
  }
  CHECK(t.cmd("for i=1,2 do").starts_with("..."));
  t.cmd("print(i)");
  CHECK(t.cmd("end") == "1\n2\n");
  t.line(1, "while true do end");
  t.line(2, "for i=1,4000 do print('refuse') end");
  CHECK(t.cmd("?2+3") == "5\n");
  CHECK(t.running(1));
  t.line(0, ":stop 1");
  CHECK(!t.running(1));
  t.drain(2);
  CHECK(t.ports[2].dropped);
  t.disconnect(2);
  CHECK(!t.ports[2].history.size() && !t.jobs[2]);
  t.line(0, ":timeout 10");
  t.step(t.now + 11);
  CHECK(!t.synth.memory.lua);
  CHECK(!t.openMask);
  CHECK(!t.synth.memory.contexts);
  t.take(0);
  t.bad("while true do end");
  t.bad("error({})");
  t.bad("mm.midi.send(1,1111,0)");
  t.bad("mm.buffer.write('wave1',1024,0)");
  t.bad("mm.synth.set('gain',0/0)");
  t.bad("local a=string.rep('a',999999)");
  t.bad("mm.dsp.set('missing',0)");
  t.bad("mm.dsp.patch('unknown')");
  t.bad("mm.synth.set('gain',0.25);error('oops')");
  CHECK(t.synth.live.gain == .25);
  t.good("mm.synth.note(61,100)");
  CHECK(t.synth.active() == 1);
  t.cmd("panic");
  CHECK(t.synth.active() == 0);
  t.cmd("upload /sd/test.lua");
  t.cmd("while true do mm.sleep(5) end");
  t.cmd(".end");
  t.cmd("start /sd/test.lua");
  t.disconnect(0);
  t.step(t.now + 1);
  CHECK(t.running(3));
  t.cmd("stop 3", 1);
  CHECK(!t.synth.memory.lua);
  t.cmd("uart 1 binary");
  t.feed(2, View("A\0B", 3));
  t.good("assert(mm.uart.read(1)=='A\\0B');assert(mm.uart.write(1,'\\0\\255')==2)");
  CHECK(t.take(2) == std::string("\0\xff", 2));
  t.cmd("uart 1 console");
  CHECK(!t.ports[2].binary);
}
// A provider with unrelated mount names verifies that Station never opens a
// host file or interprets a device name inside a path.
struct Rom : Sources {
  View startup() const override { return "/factory/main"; }
  View settings() const override { return "/state/voice"; }
  bool read(View name, View &out) const override {
    if (name != "/factory/main") return false;
    out = "mm.synth.set('gain',0.75)";
    return true;
  }
  bool put(View, View) override { return false; }
  bool remove(View) override { return false; }
  bool list(View name, std::vector<Listing> &out) const override {
    if (name != "/factory") return false;
    out = {{"main", 25, false}};
    return true;
  }
};
static void storage() {
  Rom rom;
  Test remote(rom);
  remote.cmd("boot");
  CHECK(remote.synth.live.gain == .75f);
  CHECK(remote.cmd("cd /factory") == "/factory\n");
  CHECK(remote.cmd("ls") == "main\n");
  CHECK(remote.cmd("save").starts_with("ERR"));
  Library f;
  Test t(f);
  CHECK(resolve("/sd/music", "../song.lua") == "/sd/song.lua");
  CHECK(resolve("/", "../bad").empty());
  CHECK(!f.put("/flash/b", "no"));
  CHECK(f.put("/sd/foo/foo.lua", "print(42)"));
  CHECK(!f.put("/sd/foo", "bad"));
  t.cmd("cd /sd/foo");
  CHECK(t.cmd("run foo.lua") == "42\n");
  t.good("mm.fs.write('a','ok');assert(mm.fs.read('a')=='ok');assert(mm.fs.remove('a'));assert(#mm.fs."
         "list('/')==2)");
  t.cmd("uploadhex /sd/wire");
  t.cmd("00 7f");
  t.cmd("80FF");
  t.cmd(".end");
  View raw;
  CHECK(f.read("/sd/wire", raw) && raw == View("\0\x7f\x80\xff", 4));
  t.cmd("uploadhex /sd/wire");
  CHECK(t.cmd("bad").find("ERR") != std::string::npos);
  CHECK(f.read("/sd/wire", raw) && raw.size() == 4);
  CHECK(f.put("/sd/boot.lua", "mm.synth.set('gain',0.2);mm.config.set('tag','\\0x')"));
  t.cmd("boot");
  CHECK(t.synth.live.gain == .2f);
  CHECK(!t.synth.memory.lua);
  t.cmd("save");
  View saved;
  CHECK(f.read(t.saveFile, saved));
  std::string data(saved);
  CHECK(f.put(t.bootFile, "mm.synth.set('gain',0.8);mm.midi.send(1,144,61,80);error('bad')"));
  CHECK(t.cmd("boot").find("discarded") != std::string::npos);
  CHECK(t.synth.live.gain == .2f && t.synth.active() == 1);
  t.good("assert(mm.config.get('tag')=='\\0x');mm.config.install(mm.config.export())");
  for (size_t n = 0; n < data.size(); n++)
    CHECK(!t.restore(View(data).substr(0, n)));
  for (size_t k = 0; k < data.size(); k += 21) {
    auto bad = data;
    bad[k] ^= 1;
    CHECK(!t.restore(bad));
  }
  CHECK(t.synth.live.encode() == data);
  CHECK(f.put(t.saveFile, "broken"));
  CHECK(f.remove(t.bootFile));
  t.cmd("boot");
  CHECK(t.synth.live.gain == .4f);
}
static void audio() {
  Library f;
  Test t(f);
  float buf[frames];
  for (auto sample : {"orbit", "tuning", "atlas", "glass", "packet", "wire", "probe"}) {
    auto err = t.errors;
    t.cmd("run /flash/" + std::string(sample) + ".lua");
    CHECK(!t.synth.memory.lua && err == t.errors);
  }
  for (auto &p : patches) {
    t.good("mm.dsp.patch('" + std::string(p.name) + "')");
    float power = 0;
    for (int i = 0; i < 32; i++) {
      t.synth.render(buf);
      for (float v : buf) {
        CHECK(std::isfinite(v));
        power += v * v;
      }
    }
    CHECK(power > 0 && t.synth.faults == 0);
  }
  t.cmd("start /flash/sweep.lua");
  t.step(20 + t.now);
  CHECK(t.running(3));
  auto a = t.synth.live.a;
  t.step(t.now + 100);
  CHECK(t.synth.live.a != a);
  t.cmd("stop 3");
  t.cmd("panic");
  t.synth.render(buf);
  for (float x : buf)
    CHECK(x == 0);
}
static void dormantControls() {
  Library f;
  Test t(f);
  CHECK(t.cmd("boot /flash/atlas.lua").find("boot applied") != std::string::npos);
  CHECK(t.synth.live.count == 32 && t.synth.live.cable == 1);
  CHECK(!t.openMask && !t.synth.memory.contexts && !t.synth.memory.lua);
  t.cmd("panic");
  // Tap the native voice once. Echo is 9,600 samples (150 blocks) later.
  auto echo = [&] {
    auto &s = t.synth;
    float buf[frames];
    s.note(64, 100);
    s.render(buf);
    s.note(64, 0);
    for (int i = 0; i < 150; ++i)
      s.render(buf);
    float power = 0;
    for (float v : buf)
      power += v * v;
    return power;
  };
  auto first = echo();
  CHECK(first > .01f);
  t.synth.midi(2, 0xb0, 1, 0);
  CHECK(t.synth.live.b == .55f);
  t.cmd("panic");
  t.synth.midi(1, 0xb0, 1, 0);
  CHECK(t.synth.live.b == 0 && echo() == 0);
  t.synth.midi(1, 0xb0, 1, 127);
  t.cmd("panic");
  CHECK(echo() > first && !t.openMask);
  t.cmd("boot");
  CHECK(t.synth.live.patch == 0 && echo() == 0);
}
static void memory() {
  Library f;
  Test t(f);
  for (int n = 0; n < 460; n++) {
    t.limits.failAfter = n;
    t.execute("local t={} for i=1,500 do t[i]=i end mm.lua.compile('h[500]'):pack({t})");
    CHECK(!t.synth.memory.lua);
    CHECK(!t.openMask);
    CHECK(!t.synth.memory.contexts);
  }
  t.limits.failAfter = -1;
  for (int n = 0; n < 1000; n++) {
    t.cmd("lua");
    t.cmd(n % 2 ? "x=3" : "error('stop')");
    t.cmd("exit");
    CHECK(!t.synth.memory.lua);
  }
  auto &s = t.synth;
  s.memory.capacity = 65536;
  t.cmd("lua");
  CHECK(!s.reserveDelay(32768));
  t.cmd("exit");
  CHECK(s.reserveDelay(32768));
  s.note(72, 127);
  CHECK(t.cmd("lua").find("RAM") != std::string::npos);
  CHECK(s.active() == 1);
  CHECK(t.cmd("status").find("free 0") != std::string::npos);
  CHECK(s.reserveDelay(0));
  t.good("print('back')");
  t.cmd("lua");
  t.cmd("x=3;local image=mm.config.export();mm.fs.write('/sd/test',image)");
  t.cmd("x=mm.fs.read('/sd/test')");
  t.cmd("exit");
  CHECK(!t.jobs[0] && t.synth.memory.contexts == 0);
  CHECK(t.ports[0].history.capacity() == std::string{}.capacity());
}
int main() {
  packing();
  consoles();
  storage();
  audio();
  dormantControls();
  memory();
  std::cout << checks << " checks passed\n";
}
