"""Refresh the isolated Ensemble snapshot from the three labs' worktrees."""

import argparse
import base64
import gzip
import shutil
from pathlib import Path

here = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("worktrees", type=Path, help="directory containing the lab checkouts")
args = parser.parse_args()
dirs = {name: args.worktrees / name / "labs" / name for name in ("dsp-vm", "sequencer", "patchbay")}
vm, seq, patch = dirs.values()


def take(lab, patterns):
    for pattern in patterns.split():
        paths = list(dirs[lab].glob(pattern))
        if not paths:
            raise FileNotFoundError(pattern)
        for p in paths:
            target = here / lab / p.relative_to(dirs[lab])
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(p, target)


take(
    "dsp-vm",
    """CMakeLists.txt NOTICE.md include/dsp/* tools/table.py tools/fm_table.py
    src/cli.cpp src/program.cpp src/native.cpp src/vm.cpp src/rack.cpp src/package.cpp
    src/inspect.cpp src/recording.cpp examples/harmony.rack""",
)
take(
    "sequencer",
    """CMakeLists.txt include/mini/*.hpp include/mini/detail/*.hpp src/editor.cpp
    src/player.cpp src/record.cpp src/transport.cpp src/internal.hpp examples/grooves.* examples/delta.hpp""",
)
take("patchbay", "include/patchbay/engine.hpp src/engine.cpp")


def edit(path, old, new):
    p = here / path
    s = p.read_text()
    if s.count(old) != 1:
        raise ValueError(f"Check integration at {p}, expected {old} once")
    p.write_text(s.replace(old, new))


cmake = here / "dsp-vm/CMakeLists.txt"
cmake.write_text(
    cmake.read_text().split("if(EMSCRIPTEN)")[0]
    + "add_executable(cli src/cli.cpp)\ntarget_link_libraries(cli PRIVATE dsp)\n"
)

# Device budgets. The corresponding browser builds keep the full lab capacities.
edit(
    "sequencer/include/mini/sequencer.hpp",
    """slots = 8, maxRows = 1536, maxPasses = 128,
              historySize = 768, queueSize = 256, maxVoices = 128, maxRequests = 48""",
    """slots = 3, maxRows = 256, maxPasses = 16,
              historySize = 64, queueSize = 48, maxVoices = 32, maxRequests = 8""",
)
edit(
    "patchbay/include/patchbay/engine.hpp",
    """maxNodes = 28, maxPorts = 44, maxRoutes = 96, maxInserts = 4, maxFrames = 64,
                   maxEvents = 32, maxDelays = 12""",
    """maxNodes = 4, maxPorts = 15, maxRoutes = 50, maxInserts = 1, maxFrames = 1,
                   maxEvents = 24, maxDelays = 1""",
)
edit("dsp-vm/include/dsp/vm.hpp", "  void reset();", "public:\n  void reset();\nprivate:")
edit("dsp-vm/include/dsp/vm.hpp", "const Native *, 256", "const Native *, 16")
edit(
    "dsp-vm/src/vm.cpp",
    "if (i.op == Op::native)\n      kernels[i.a] = native(i.a);",
    """if (i.op == Op::native) {
      if (i.a >= kernels.size()) { fail(Fault::Layout); valid = false; return; }
      kernels[i.a] = native(i.a);
    }""",
)
edit("dsp-vm/include/dsp/program.hpp", "Frames = 256", "Frames = 64")
edit("dsp-vm/src/package.cpp", "i.held.reserve(128)", "i.held.reserve(48)")
edit("dsp-vm/src/rack.cpp", "held.size() < 128", "held.size() < 48")
edit("dsp-vm/include/dsp/rack.hpp", "MaxEvents = 128", "MaxEvents = 64")

# Pico-only storage limits and short reset path. All slots share a validated program.
edit(
    "dsp-vm/include/dsp/program.hpp",
    "MaxSamples = 65536, MaxCode = 4096",
    "MaxSamples = 512, MaxCode = 256",
)
edit(
    "dsp-vm/src/program.cpp", "p.labels.resize(r.count(MaxCode));", "p.labels.resize(r.count(24));"
)
edit(
    "dsp-vm/include/dsp/vm.hpp",
    "  void reset();",
    """  void reset();
  void connect(unsigned bus, Sample* notes, unsigned cell) { external[bus] = notes; slot = cell; }
  bool accelerated() const { return chain.count != 0; }""",
)
edit(
    "dsp-vm/include/dsp/vm.hpp",
    "  State s;",
    """  State s, initial;
  bool cached = false;""",
)
edit(
    "dsp-vm/src/vm.cpp",
    "  t = {};\n  for (int i = 0; i < RegCount; i++) {",
    """  t = {};
  if (cached) s = initial;
  else for (int i = 0; i < RegCount; i++) {""",
)
edit(
    "dsp-vm/src/vm.cpp",
    "  s.indirect.fill(255);",
    """  s.indirect.fill(255);
  if (!cached) { initial = s; cached = true; }""",
)
# Only the compiler runs in the browser. The browser never steps or renders a VM.
source = (
    (vm / "web/engine.js")
    .read_text()
    .split("const modules =")[0]
    .replace("export class Engine", "class Assembler")
)
wasm = base64.b64encode(gzip.compress((vm / "dist/FIXED16.wasm").read_bytes(), mtime=0)).decode()
(here / "pages/BUILD.JS").write_text(source + "\nconst fixedCompiler='" + wasm + "';\n")
