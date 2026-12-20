"""Replace only the startup instrument in the disposable full Studio snapshot."""
from pathlib import Path
import shutil
import subprocess

out = Path("build-r76")
source = Path("build-r64")
root = out / "full/labs/usb-descriptors"
parts = root / "studio/parts"

def copied(rel, *changes):
    data = subprocess.check_output(
        ["git","show",f"68a258cb8d291e708386e02ea72895a77140dd26:labs/usb-descriptors/{rel}"],
        text=True,
    )
    for before, after in changes:
        assert data.count(before) == 1, (before,rel)
        data = data.replace(before,after)
    (root / rel).write_text(data)

for path in ("vm.cpp","native.cpp"):
    shutil.copyfile(source / path,root / "ensemble/dsp-vm/src" / path)
for path in ("sampler/player.hpp","sampler/crc.hpp","sampler/instrument.hpp",
             "r64/starter.hpp","r76/deck.hpp","studio/fx.hpp"):
    local = parts / path
    local.parent.mkdir(exist_ok=True)
    shutil.copyfile(path,local)
# Only difference from Studio is FxImage friend access for the frozen Ember chain.
shutil.copyfile("studio/fx.hpp",parts / "fx.hpp")
(parts / "studio/fx.hpp").write_text('#include "../fx.hpp"\n')
for path in (source / "compact.inc",out / "ember.inc",out / "night.inc",Path("r76/probe.inc")):
    shutil.copyfile(path,parts / path.name)

copied("Makefile", ("test-studio: studio-pack","test-studio:"))
copied("tests/integrated.cpp",("assert(engine::init());",'assert(engine::init());\n#include "probe.inc"'))
copied("studio/engine.cpp",
    ('#include "loader.hpp"','#include "loader.hpp"\n#include "r76/deck.hpp"'),
    ("dsp::Rack rack(engine::rate);","""dsp::Rack rack(engine::rate);
bool preview;
r76::Deck night;"""),
    ("return bank ?", """preview = bank == 2;
    if (preview) {
        night.reset();
        night.mount(r76::Mounted);
        return true;
    }
    return bank ?"""),
    ("return rack.loadPackage(normal) && rack.parts.size() == 5 && band::init();",
     """if (!studio::factory(2) || !band::init()) return false;
    studio::cfg.desk = studio::Desk{};
    studio::publish();
    return true;"""),
    ("rack.reset();","""rack.reset();
    if (preview) {
        night.panic();
        night.choose(r76::Soft);
        night.send(r76::Ember,0);
    }"""),
    ("if (m.port == 3) {","""if (preview && m.port != 3) {
            if (m.port == 4) night.panic();
            else if (m.port == 1 || m.port == 2) {
                if (m.cin == 11 && m.data1 == 91) night.send(r76::Ember,m.data2 >= 64);
                else night.send(m.status,m.data1,m.data2,m.port);
            }
            continue;
        }
        if (m.port == 3) {"""),
    ("if (!rack.begin(frames, nullptr, {list, count}) || !rack.run())",
     "if (!preview && (!rack.begin(frames, nullptr, {list, count}) || !rack.run()))"),
    ("for (auto& part : rack.parts) {","""if (preview) {
        night.tick();
        info = night.selection | ((night.keys.active()+night.player.active()) << 8);
        for (int i=0;i<frames;++i) mix[0][i] = night.player.left[i];
    }
    for (auto& part : rack.parts) {"""))
