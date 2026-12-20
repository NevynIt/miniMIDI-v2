"""R17 on top of the pinned R08 + R18 Studio, inside the throwaway copy only."""

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path.cwd()
build = "build-r17-web" if "--web" in sys.argv else "build-r17"
b = root / build
u = b / "full/labs/usb-descriptors"
# Run the pinned R18 tools unmodified against the archived Studio. Their normal
# output path points to our private build, leaving the R18 lab results alone.
with tempfile.TemporaryDirectory() as work:
    lab = Path(work) / "dsp-vm"
    shutil.copytree(root / "r18", lab / "r18")
    (lab / "build-r18").symlink_to(b, target_is_directory=True)
    (lab / "studio").symlink_to(root / "studio", target_is_directory=True)
    (lab.parent / "usb-descriptors").symlink_to(u, target_is_directory=True)
    for name in ("prepare", "integrate"):
        subprocess.run([sys.executable, lab / "r18" / (name + ".py")], check=True)
s = u / "studio"
target = s / "r17"
target.mkdir(exist_ok=True)
for path in [
    root / "r17" / n
    for n in (
        "port.inc",
        "abi.hpp",
        "instrument.hpp",
        "loader.hpp",
        "voice.cpp",
        "twins.cpp",
    )
] + [b / n for n in ("card.inc", "fm2.hpp", "fm.inc", "part.hpp")]:
    shutil.copyfile(path, target / path.name)


def change(file, *edits):
    text = file.read_text()
    for old, new in edits:
        assert text.count(old) == 1, old
        text = text.replace(old, new)
    file.write_text(text)


change(
    s / "engine.cpp",
    ("    int mix[2][frames]", "    int32_t mix[2][frames]"),
    ('#include "r18/port.inc"', '#include "r18/port.inc"\n#include "r17/port.inc"'),
    ("    rehearsal.reset();", "    rehearsal.reset();\n    forgetNative();"),
    ("    using E = dsp::Event;", "    nativeBoundary();\n    using E = dsp::Event;"),
    (
        "            kit = {};",
        "            kit = {};\n            if(nativeA.enabled()) nativeA = {};",
    ),
    (
        "        int ch = (m.status & 15) + 1;",
        """        if(!p && nativeA.enabled()) {
            nativeA.midi(m.cin,m.data1,m.data2);
            if(m.cin!=11 || m.data1!=7) continue;
        }
        int ch = (m.status & 15) + 1;""",
    ),
    (
        "    for (unsigned i = 0; i < 2; i++)\n        studio::put(knobs",
        """    if(nativeA.enabled()) {
        nativeA.block(mix[0]);
        nativeA.block(mix[0]+32);
    }
    for (unsigned i = 0; i < 2; i++)
        studio::put(knobs""",
    ),
)
change(
    s / "sessions.cpp",
    (
        "bool editCommand(const char*",
        "bool nativeCommand(const char*,char*,unsigned);\nbool editCommand(const char*",
    ),
    (
        "    if(editCommand(s,reply,limit,t))",
        "    if(nativeCommand(s,reply,limit)) return true;\n    if(editCommand(s,reply,limit,t))",
    ),
)
change(u / "engine/duet/engine.cmake", ("LENGTH = 504k", "LENGTH = 500k"))
with (s / "engine.cmake").open("a") as f:
    f.write("\ntarget_compile_definitions(mm_usb PRIVATE R17_ARM_SLOTS=1)\n")
with (s / "sim/CMakeLists.txt").open("a") as f:
    f.write('\ntarget_sources(pico PRIVATE "${studio}/r17/twins.cpp")\n')
    f.write(
        "target_compile_definitions(pico PRIVATE DSP_FM_WEIGHT_BITS=15 DSP_FM_ROUND=1)\n"
    )
change(
    u / "Makefile",
    (
        "tests/integrated.cpp studio/r18/live.cpp",
        "-DDSP_FM_WEIGHT_BITS=15 -DDSP_FM_ROUND=1 tests/integrated.cpp studio/r17/twins.cpp studio/r18/live.cpp",
    ),
)
