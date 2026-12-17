"""Generate one FM register layout, stock DSP-VM programs and embedded tables."""
import math
import sys
from pathlib import Path

groups = "--groups" in sys.argv
if groups:
    sys.argv.remove("--groups")
directory = Path(sys.argv[1])
directory.mkdir(parents=True, exist_ok=True)
wave = [round(0.9 * 32768 * math.sin(2 * math.pi * i / 256)) for i in range(256)]
steps = [round(440 * 2 ** ((n - 69) / 12) * 2**32 / 48000) for n in range(128)]
fields = [(f"op{i}_{k}", val) for i in range(1, 7) for k, val in (
    ("phase", 0), ("step", steps[60] * (1, 2, 1, 3, 2, 5)[i - 1]),
    ("level", [4800, 6500, 1500, 4100, 900, 6000][i - 1]))]
fields += [("feedback", 7200), ("last", 0), ("prior", 0)]
pairs = []
for i, v in enumerate(wave):
    d = wave[(i + 1) % len(wave)] - v
    assert -32768 <= d < 32768
    pairs.append((d & 65535) << 16 | (v & 65535))


def array(t, name, values):
    return f"inline constexpr {t} {name}[]={{" + ",".join(map(str, values)) + "};\n"


header = "#pragma once\n#include <stdint.h>\nnamespace fm {\n"
header += "enum Field {" + ",".join(k for k, v in fields) + ", count};\n"
header += array("uint32_t", "initial", [v for k, v in fields])
header += array("uint32_t", "noteSteps", steps)
header += array("uint32_t", "packed", pairs)
header += array("int16_t", "guard", wave + wave[:1])
(directory / "layout.hpp").write_text(header + "}\n")
(directory / "registers.txt").write_text("".join(
    f"+{i:2}  {k}\n" for i, (k, _) in enumerate(fields)))

# Connections follow the DX7 routing numbers. Each key names a modulated operator.
routes = {1: {1: 2, 3: 4, 4: 5, 5: 6}, 5: {1: 2, 3: 4, 5: 6}, 32: {}}
for algorithm, inputs in routes.items():
    if groups:
        # Expand .group bell r8 fm6 to preload the same initial conditions without a setup hook.
        text = [".io 0 1", ".reserve pad r0 8", ".alias bell r8"]
        for i, (name, value) in enumerate(fields):
            is_index = name.endswith(("_phase", "_step"))
            decl = ".index" if is_index else ".state"
            text.append(f"{decl} bell_{name} r{8+i} {value if is_index else value / 32768}")
        text += ["sample:", f"  native fm{algorithm}, x, bell", "  write 0, x", "  ret"]
        (directory / f"fm{algorithm}.dsp").write_text("\n".join(text) + "\n")
        continue
    text = [f"; Six operators, routing {algorithm}, Fixed16 and 32-bit phase", ".io 0 1",
            ".table wave b0 " + " ".join(str(v / 32768) for v in wave)]
    for name, value in fields:
        text.append(f".index {name} auto {value}")
    text += [f".state v{i} auto 0" for i in range(1, 7)]
    text += ["block:", "  sel i0, wave", "  ret", "sample:",
             "  mov y, last", "  add y, prior", "  mul y, feedback"]
    for i in range(6, 0, -1):
        if i == 6 or i in inputs:
            source = "y" if i == 6 else f"v{inputs[i]}"
            text += [f"  lit x, {source}", "  shl x, 16", f"  iadd x, op{i}_phase"]
        else:
            text += [f"  lit x, op{i}_phase"]
        text += ["  interp i0, x", f"  mov v{i}, out", f"  mul v{i}, op{i}_level",
                 f"  adv op{i}_phase, op{i}_step"]
    text += ["  mov prior, last", "  mov last, v6", "  mov x, v1"]
    text += [f"  add x, v{i}" for i in range(2, 7) if i not in inputs.values()]
    text += ["  write 0, x", "  ret"]
    (directory / f"fm{algorithm}.dsp").write_text("\n".join(text) + "\n")

# A Pico image consumes exactly the host assembler's program bytes.
with (directory / "programs.inc").open("w") as out:
    if len(sys.argv) > 2:
        import subprocess

        for algorithm in routes:
            path = directory / f"fm{algorithm}"
            data = path.with_suffix(".dvm")
            subprocess.run([sys.argv[2], "assemble", path.with_suffix(".dsp"), data], check=True)
            out.write(array("uint8_t", path.name, data.read_bytes()))
