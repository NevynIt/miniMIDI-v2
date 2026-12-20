"""Install the optional rehearsal in a private copy of the complete Studio tree."""

import shutil
from pathlib import Path

here = Path(__file__).resolve().parent
b = here.parent / "build-r18"
full = b / "full/labs/usb-descriptors"
vm = full / "ensemble/dsp-vm"
studio = full / "studio"


def edit(file, *changes):
    text = file.read_text()
    for before, after in changes:
        if text.count(before) != 1:
            raise ValueError(f"{file} changed near {before}")
        text = text.replace(before, after)
    file.write_text(text)


for name in ("rack", "vm"):
    shutil.copyfile(b / f"dsp/{name}.hpp", vm / f"include/dsp/{name}.hpp")
shutil.copyfile(b / "rack.cpp", vm / "src/rack.cpp")
shutil.copyfile(b / "fx.hpp", studio / "parts/fx.hpp")
target = studio / "r18"
target.mkdir(exist_ok=True)
for path in [
    here / n
    for n in ("live.cpp", "live.hpp", "host.hpp", "port.inc", "rig.inc", "commands.inc")
] + [b / "sources.inc", b / "score.inc"]:
    shutil.copyfile(path, target / path.name)
edit(
    studio / "engine.cpp",
    ('#include "loader.hpp"', '#include "loader.hpp"\n#include "r18/live.hpp"'),
    (
        "namespace studio {\nvoid publish()",
        '#include "r18/port.inc"\nnamespace studio {\nvoid publish()',
    ),
    (
        "bool factory(unsigned bank) {",
        "bool factory(unsigned bank) {\n    rehearsal.reset();",
    ),
    (
        "if (!rack.begin(frames, nullptr, {list, count}) || !rack.run())",
        """if (rehearsal) {
        if (!rehearsal->process(editFrame,{list,count},liveBus)) return false;
        studio::put(editFrame,editFrame+64);
        studio::put(band::ids[0],rehearsal->ids[0]);
        studio::put(band::ids[3],rehearsal->ids[1]);
    } else if (!rack.begin(frames, nullptr, {list, count}) || !rack.run())""",
    ),
    (
        "lanes[2][i] = dsp::saturate",
        "lanes[2][i] = rehearsal ? liveBus.dry[i] : dsp::saturate",
    ),
    (
        "peak, processBus, meter);",
        """peak, [](unsigned bus, int16_t* data) {
        if (rehearsal && !bus) std::copy_n(liveBus.wet,64,data);
        else processBus(bus,data);
    }, meter);""",
    ),
)
edit(
    full / "tests/integrated.cpp",
    ("int main() {", '#include "r18/rig.inc"\nint main() {'),
    ("band::replaceChord(nullptr);", "verifyLive();\n    band::replaceChord(nullptr);"),
)
edit(
    full / "Makefile",
    (
        "tests/integrated.cpp studio/engine.cpp",
        "tests/integrated.cpp studio/r18/live.cpp studio/engine.cpp",
    ),
    ("test-studio: studio-pack", "test-studio:"),
)
with (studio / "engine.cmake").open("a") as f:
    f.write("""
target_sources(mm_usb PRIVATE "${studio}/r18/live.cpp")
target_compile_definitions(mm_usb PRIVATE MM_R18_SESSION=1)
""")

edit(
    studio / "sessions.cpp",
    (
        "void cancel() {",
        "void resetEditTransfer();\nvoid cancel() {\n    resetEditTransfer();",
    ),
    (
        "bool manage(const char* s,",
        "bool editCommand(const char*,char*,unsigned,band::Transfer&);\nbool manage(const char* s,",
    ),
    (
        '    using namespace projects;\n    if (!strcmp(s, "cancel")',
        '    using namespace projects;\n    if(editCommand(s,reply,limit,t)) return true;\n    if (!strcmp(s, "cancel")',
    ),
)

# Only the allocation probe is specific to the simulator.
with (studio / "sim/pico.cpp").open("a") as f:
    f.write("""
namespace footprint { extern size_t used, peak, calls, releases; }
extern "C" EMSCRIPTEN_KEEPALIVE unsigned payload(unsigned key) {
    using namespace footprint;
    if(key==0) peak=used;
    if(key==1) return peak;
    if(key==2) return calls+releases;
    return used;
}
""")
shutil.copyfile(here / "count.cpp", target / "count.cpp")
with (studio / "sim/CMakeLists.txt").open("a") as f:
    f.write(
        '\ntarget_sources(pico PRIVATE "${studio}/r18/live.cpp" "${studio}/r18/count.cpp")\n'
    )
