"""Re-link one path at a time for size only. No device, UF2 or load command."""

import csv
import json
import re
import shlex
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
b = here.parent / "build-r16"
names = ["script", "pair", "chain", "direct", "fused"]
work = b / "footprints"
work.mkdir(exist_ok=True)


def call(*args):
    return subprocess.check_output(args, cwd=b, text=True)


def sizes(path, name):
    symbols = call("arm-none-eabi-nm", "-C", path)

    def sym(key):
        return int(
            re.search("^([0-9a-f]{8}) . " + key + "$", symbols, re.MULTILINE)[1], 16
        )

    raw = path.with_suffix(".bin")
    call("arm-none-eabi-objcopy", "-O", "binary", "-R", ".r16", path, raw)
    xip = re.search(r"\.r16\s+([0-9]+)\s+", call("arm-none-eabi-size", "-A", path))
    return {
        "build": name,
        "loadBytes": raw.stat().st_size,
        "xipBytes": int(xip[1]) if xip else 0,
        "staticSpan": sym("__bss_end__") - 0x20000000,
        "reservedStack": sym("__StackTop") - sym("__StackBottom"),
        "interpreter": int("VM::execute(bool)" in symbols),
        "chainResolver": int("VM::resolveChain()" in symbols),
    }


def one(index):
    source = (here / "engine.cpp").read_text()
    source = source.replace("unsigned mode;", f"constexpr unsigned mode = {index};")
    source = source.replace(
        "mode = engine;",
        "if (engine != mode || flashText || flashProgram) return false;",
    )
    source = source.replace("Trial::run(*vm, flash)", "Trial::run(*vm, false)")
    stem = work / names[index]
    cpp = stem.with_suffix(".cpp")
    cpp.write_text(source)
    obj = stem.with_suffix(".o")
    elf = stem.with_suffix(".elf")
    cmd = next(
        x
        for x in json.loads((b / "compile_commands.json").read_text())
        if Path(x["file"]).name == "engine.cpp"
    )
    args = shlex.split(cmd["command"])
    call(*args[: args.index("-o")], "-c", cpp, "-o", obj)
    ld = work / "size.ld"
    ld.write_text(
        (b / "r16.ld").read_text().replace("KEEP(*(.r16_data))", "*(.r16_data)")
    )
    link = shlex.split(call("ninja", "-t", "commands", "trial.elf").splitlines()[-1])
    assert link[:2] == [":", "&&"] and link[-2:] == ["&&", ":"]
    args = link[2:-2]
    args[args.index("CMakeFiles/trial.dir/engine.cpp.o")] = obj
    args[args.index("-Wl,--script=" + str(b / "r16.ld"))] = "-Wl,--script=" + str(ld)
    args[args.index("-Wl,-Map=trial.elf.map")] = "-Wl,-Map=" + str(stem) + ".map"
    args[args.index("trial.elf")] = elf
    call(*args)
    result = sizes(elf, names[index])
    assert result["interpreter"] == (index < 2) and result["xipBytes"] == 0
    return result


if __name__ == "__main__":
    rows = [sizes(b / "trial.elf", "measured")] + [one(i) for i in range(5)]
    out = csv.DictWriter(sys.stdout, fieldnames=rows[0].keys(), lineterminator="\n")
    out.writeheader()
    out.writerows(rows)
