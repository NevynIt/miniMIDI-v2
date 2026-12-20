"""Generate isolated test seams. All inputs are in the pinned DSP checkout."""

import os
from pathlib import Path

out = Path("build-r16")


def once(src, before, after):
    if src.count(before) != 1:
        raise ValueError(f"source changed near {before}")
    return src.replace(before, after)


# Same instruction dispatch, including all faults and scheduling, at two addresses.
# Use the same non-owning span for both fetches. Leave the VM's owned code intact.
head = Path("include/dsp/vm.hpp").read_text()
(out / "dsp/vm.hpp").write_text(
    once(
        head,
        "  friend class Rack;",
        """
  friend class Rack;
  friend struct Trial;
  std::span<const Instruction> fetch;
  bool executeFlash(bool);
  bool runFlash(int breakpoint = -1);""",
    )
)
src = Path("src/vm.cpp").read_text()
a = src.index("bool VM::execute(bool single)")
b = src.index("bool VM::run(int breakpoint)", a)
c = src.index("void VM::fallback()", b)
dispatch = src[a:b].replace("p.code", "fetch")
attr = '__attribute__((noinline,noclone,aligned(64),section(".r16_%s")))\n'
flash = dispatch.replace("VM::execute(", "VM::executeFlash(")
driver = (
    src[b:c].replace("VM::run(", "VM::runFlash(").replace("execute(", "executeFlash(")
)
(out / "vm.cpp").write_text(
    src[:a] + attr % "ram" + dispatch + attr % "xip" + flash + driver + src[b:]
)

# Reuse the production Rack's exact per-voice resolved loop.
rack = Path("src/rack.cpp").read_text()
i = rack.index(
    "    const auto &chain = vm.chain;", rack.index("bool Rack::runChains()")
)
(out / "chain.inc").write_text(rack[i : rack.index("    steps += instructions;", i)])

# Pin the allocator, score, transport, mixer, cost counters and original reference.
spread = Path("spread/spread.hpp").read_text()
# For integer boundaries between triplets render a prefix of the same
# ordered voices, leaving the packet, note allocation and chord cues intact.
spread = once(
    spread,
    "                unsigned note = w.get(",
    "                if (3 * i + lane >= r16::limit) continue;\n                unsigned note = w.get(",
)
i = spread.index("        auto fm = dsp::native(7)->group;")
j = spread.index("    }\n};\n\nstruct Bank", i)
(out / "trial.hpp").write_text(
    '#include "engine.hpp"\n'
    + spread[:i]
    + "        r16::render(op, env, v.down(), sum);\n"
    + spread[j:]
)
reference = Path("r33/reference.cpp").read_text().replace("width", "limit")
reference = reference.replace(
    "limit < 6 || limit > PerLane", "limit < 1 || limit > Voices"
)
reference = once(
    reference, "score.routes.limit = limit;", "score.routes.width = (limit+2)/3;"
)
reference = once(reference, "i < limit * 3", "i < limit")
(out / "reference.cpp").write_text(reference)

# Keep R33 startup, device-only USB, delayed ROM reboot, KEEP, STOP and BOOTSEL.
# Add only a bounded case selector and permit testing below 18 voices.
usb = Path("r33/recovery.cpp").read_text()
usb = once(
    usb,
    "void take(unsigned mhz, unsigned width);",
    "void take(unsigned mhz, unsigned width);\nvoid select_trial(const char *cmd);",
)
usb = once(
    usb,
    '    if (confirmed && !strcmp(cmd, "TIMING"))',
    '    if (confirmed && !strncmp(cmd, "CASE ", 5)) return select_trial(cmd+5);\n'
    '    if (confirmed && !strcmp(cmd, "TIMING"))',
)
usb = once(usb, "voices % 3 == 0", "voices >= 1 && voices <= 48")
usb = once(usb, "voices / 3);", "voices);")
(out / "recovery.cpp").write_text(usb)

if "PICO_SDK_PATH" in os.environ:
    sdk = Path(os.environ["PICO_SDK_PATH"])
    ld = (sdk / "src/rp2_common/pico_crt0/rp2350/memmap_no_flash.ld").read_text()
    ld = once(
        ld,
        "    RAM(rwx)",
        "    TEST(rx) : ORIGIN = 0x10100000, LENGTH = 8k\n    RAM(rwx)",
    )
    ld = once(
        ld,
        "        *(.time_critical*)",
        "        *(.time_critical*)\n        *(.r16_ram)",
    )
    ld = once(
        ld,
        "    .text : {",
        """    .r16 : {
        KEEP(*(.r16_data))
        . = ALIGN(64);
        *(.r16_xip)
    } > TEST
    .text : {""",
    )
    (out / "r16.ld").write_text(ld)
