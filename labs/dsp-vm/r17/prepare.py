"""Extract the pinned FM math and insert one call into the R22/R16 score."""

import os
import sys
from pathlib import Path

web = "--web" in sys.argv
b = Path("build-r17-web" if web else "build-r17")
src = Path("src/native.cpp").read_text()
math = src[src.index("Sample wave(") : src.index("Sample pole(")]
(b / "fm2.hpp").write_text(
    '#pragma once\n#include "dsp/numeric.hpp"\nnamespace dsp { namespace {\n'
    + math
    + "}}\n"
)
s = Path("spread/spread.hpp").read_text()
i = s.index("        auto fm = dsp::native(7)->group;")
j = s.index("    }\n};\n\nstruct Bank", i)
s = s[:i] + "        r17::render(op, env, v.down(), sum);\n" + s[j:]
s = s.replace('#include "dsp/program.hpp"', '#include "loader.hpp"').replace(
    "dsp::Word", "uint32_t"
)
(b / "score.hpp").write_text(s)
voice = (
    s[s.index("struct Gate {") : s.index("struct Binding :")]
    + s[s.index("struct Voice {") : s.index("struct Bank {")]
)
(b / "part.hpp").write_text(
    '#pragma once\n#include "loader.hpp"\nnamespace r17 {\n' + voice + "}\n"
)

if web:
    import csv
    import hashlib

    pages = Path("r17/results/demo.hex").read_text().splitlines()
    with Path("r17/results/modules.csv").open() as f:
        rows = list(csv.DictReader(f))
    assert len(pages) == 5
    with (b / "card.inc").open("w") as out:
        for encoded, row in zip(pages, rows):
            page = bytes.fromhex(encoded).ljust(2048, b"\0")
            assert hashlib.sha256(page).hexdigest() == row["pageSha256"]
            print("{" + ",".join(map(str, page.rstrip(b"\0"))) + "},", file=out)
    sys.exit(0)

sdk = (
    Path(os.environ.get("PICO_SDK_PATH", "/opt/pico-sdk"))
    / "src/rp2_common/pico_crt0/rp2350"
)
ld = (sdk / "memmap_no_flash.ld").read_text()
assert ld.count("LENGTH = 512k") == 1
(b / "ram.ld").write_text(ld.replace("LENGTH = 512k", "LENGTH = 500k"))
r = Path("r33/recovery.cpp").read_text()
needle = '    if (confirmed && !strcmp(cmd, "TIMING"))'
assert r.count(needle) == 1
r = r.replace(
    "void dump(bool timing);",
    "void dump(bool timing);\nvoid select_trial(const char*);",
)
r = r.replace(
    needle,
    '    if (confirmed && !strncmp(cmd, "CASE ", 5)) return select_trial(cmd+5);\n'
    + needle,
)
(b / "recovery.cpp").write_text(r)
