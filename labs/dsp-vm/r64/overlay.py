"""Inject one cold-start choice in an otherwise complete, disposable Studio tree."""
import shutil
import subprocess
import sys
from pathlib import Path

mode = sys.argv[1]
assert mode in ("duo", "next", "compact", "shared")
b = Path("build-r64")
root = b / "full/labs/usb-descriptors"
studio = root / "studio"
vm = root / "ensemble/dsp-vm/src"


def original(rel):
    return subprocess.check_output(
        ["git", "show", f"68a258cb8d291e708386e02ea72895a77140dd26:labs/usb-descriptors/{rel}"],
        text=True,
    )


def edit(rel, *changes):
    text = original(rel)
    for before, after in changes:
        assert text.count(before) == 1, (before, rel)
        text = text.replace(before, after)
    (root / rel).write_text(text)


edit("Makefile", ("test-studio: studio-pack", "test-studio:"))
edit("tests/integrated.cpp", ("assert(engine::init());\n    engine::reset();",
    'assert(engine::init());\n    engine::reset();\n#include "probe.inc"'))
shutil.copyfile("r64/probe.inc", studio / "probe.inc")
# The stock factory switch remains available after trying the built-in.
changes = [("dsp::Rack rack(engine::rate);", "dsp::Rack rack(engine::rate);\nbool starterActive;"),
           ("bool factory(unsigned bank) {", "bool factory(unsigned bank) {\n    starterActive = bank == 2;"),
           ("return rack.loadPackage(normal) && rack.parts.size() == 5 && band::init();",
            """if (!studio::factory(2) || !band::init()) return false;
    studio::cfg.desk = studio::Desk{};
    studio::publish();
    return true;""")]
if mode == "duo":
    for name in ("native.cpp", "vm.cpp"):
        path = "ensemble/dsp-vm/src/" + name
        (root / path).write_text(original(path))
    shutil.copyfile(b / "duo.inc", studio / "duo.inc")
    changes += [
        ("return bank ?", """if (starterActive) {
        static constexpr uint8_t duo[] = {
#include "duo.inc"
        };
        return rack.loadPackage(duo);
    }
    return bank ?"""),
        # Each buffer is cleared at begin(). A voice can finish partway through this block.
        ("if (part.group < 0 || part.asleep)", "if (part.group < 0 || (part.asleep && !starterActive))"),
        ("info += 1u <<", "if (!part.asleep) info += 1u <<"),
    ]
else:
    for name in ("native.cpp", "vm.cpp", "compact.inc"):
        shutil.copyfile(b / name, vm / name)
    shutil.copyfile("r64/starter.hpp", vm / "starter.hpp")
    # Keep the new kernel in the same hot translation unit as Studio FM.
    with (vm / "native.cpp").open("a") as out:
        out.write("""
#include "starter.hpp"
namespace starter {
static Keys<""" + mode.capitalize() + """> keys;
void reset() { keys.reset(); }
unsigned play(int *mix, const Event *events, unsigned n) {
    keys.render({mix,64},{events,n});
    return keys.active();
}
}
""")
    changes += [
        ('#include "loader.hpp"', """#include "loader.hpp"
namespace starter { void reset(); unsigned play(int*, const dsp::Event*, unsigned); }"""),
        ("return bank ?", "if (starterActive) { starter::reset(); return true; }\n    return bank ?"),
        ("rack.reset();", "rack.reset();\n    starter::reset();"),
        ("if (!rack.begin(frames, nullptr, {list, count}) || !rack.run())",
         "if (!starterActive && (!rack.begin(frames, nullptr, {list, count}) || !rack.run()))"),
        ("for (auto& part : rack.parts) {",
         "if (starterActive) info += starter::play(mix[0],list,count) << 8;\n    for (auto& part : rack.parts) {"),
    ]
edit("studio/engine.cpp", *changes)
