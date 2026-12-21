"""One Studio linked image with the same four comparable 8-voice banks plus stock Duo."""
from pathlib import Path
import shutil
import subprocess

out=Path("build-r82")
b=Path("build-r64")
root=out/"full/labs/usb-descriptors"
vm=root/"ensemble/dsp-vm/src"
studio=root/"studio"
def stage(rel,*pairs):
    text=subprocess.check_output(["git","show",f"68a258cb8d291e708386e02ea72895a77140dd26:labs/usb-descriptors/{rel}"],text=True)
    for old,new in pairs:
        assert text.count(old)==1,(rel,old)
        text=text.replace(old,new)
    (root/rel).write_text(text)
for name in ("compact.inc","vm.cpp"):
    shutil.copyfile(b/name,vm/name)
for name in ("duo.inc","quiet.inc"):
    shutil.copyfile(b/name,studio/name)
shutil.copyfile("r64/starter.hpp",vm/"starter.hpp")
(vm/"native.cpp").write_text((b/"native.cpp").read_text()+"\n"+Path("r82/studio.inc").read_text())
stage("studio/engine.cpp",
      ('#include "loader.hpp"', '''#include "loader.hpp"
namespace starter { void prepare(unsigned); unsigned runKeys(unsigned,int*,const dsp::Event*,unsigned); }'''),
      ('dsp::Rack rack(engine::rate);','''dsp::Rack rack(engine::rate);
unsigned testBank;
bool useKeys() {return testBank>=2 && testBank<=4;}'''),
      ('return bank ?', '''testBank=bank;
    if (useKeys()) {starter::prepare(bank);return true;}
    if (bank==5) {
        static constexpr uint8_t bytes[] = {
#include "quiet.inc"
        };
        return rack.loadPackage(bytes);
    }
    if (bank==6) {
        static constexpr uint8_t bytes[] = {
#include "duo.inc"
        };
        return rack.loadPackage(bytes);
    }
    return bank ?'''),
      ("return rack.loadPackage(normal) && rack.parts.size() == 5 && band::init();", """if (!studio::factory(2) || !band::init()) return false;
    studio::cfg.desk = studio::Desk{};
    studio::publish();
    return true;"""),
      ("rack.reset();","rack.reset();\n    starter::prepare(testBank);"),
      ("if (!rack.begin(frames, nullptr, {list, count}) || !rack.run())",
       "if (!useKeys() && (!rack.begin(frames, nullptr, {list, count}) || !rack.run()))"),
      ("for (auto& part : rack.parts) {","if (useKeys()) info += starter::runKeys(testBank,mix[0],list,count) << 8;\n    for (auto& part : rack.parts) {"),
      ("if (part.group < 0 || part.asleep)", "if (part.group < 0 || (part.asleep && testBank < 5))"),
      ("info += 1u <<","if (!part.asleep) info += 1u <<"))
# Exercise the exact R64 two-source attack/release/panic probe at each cold startup.
probe=Path("r64/probe.inc").read_text()
body,reset=probe.split("  assert(factory(0));")
body=body[body.index("{")+1:].replace("R64 Studio stereo %08x","R82 Studio bank %u stereo %08x")
body=body.replace('", hash, attack','", bank, hash, attack')
(studio/"r82.inc").write_text("""
{
  unsigned expected[]={0,0,0x89633ce8,0x89633ce8,0xba929a02,0xba929a02,0xc3187e32};
  for(unsigned bank=2;bank<=6;bank++){
    assert(factory(bank));
    engine::reset();
""" + body + """
    assert(hash == expected[bank]);
  }
  assert(factory(0));""" + reset)
stage("Makefile", ("test-studio: studio-pack","test-studio:"))
stage("tests/integrated.cpp",("assert(engine::init());",'assert(engine::init());\n#include "r82.inc"'))
