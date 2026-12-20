"""Add two R35 bindings to the R17 desk in our archived Studio only."""

import csv

from pack import OUT

s = OUT / "full/labs/usb-descriptors/studio"


def change(file, old, new):
    p = s / file
    src = p.read_text()
    assert src.count(old) == 1
    p.write_text(src.replace(old, new))


change(
    "r17/part.hpp",
    "namespace r17 {",
    """extern "C" bool ready35();
extern "C" void mixer35(uint32_t*, unsigned&, bool, int32_t*);
namespace r17 {""",
)
change(
    "r17/part.hpp",
    "        r17::render(op, env, v.down(), sum);",
    """        if(ready35()) mixer35(op, env, v.down(), sum);
        else r17::render(op, env, v.down(), sum);""",
)
change(
    "r17/instrument.hpp",
    "return bank.active < 2;",
    "return ready35() || bank.active < 2;",
)
with (s / "engine.cpp").open("a") as f:
    f.write("""
extern "C" unsigned desk35(unsigned midi, int32_t *sum){
    if (!ready35()) return 0;
    if(midi) nativeA.midi(midi>>16,(midi>>8)&127,midi&127);
    nativeA.block(sum);
    return nativeA.voice[0].env;
}
""")
symbols = sorted(
    {
        n
        for row in csv.DictReader((OUT / "results/parts.csv").read_text().splitlines())
        for n in row["imports"].split()
    }
)
(OUT / "imports.S").write_text(
    '.section .rodata.exports35,"a"\n.balign 4\n.global exports35\nexports35:\n'
    + "".join(".word " + n + "\n" for n in symbols)
)
with (s / "engine.cmake").open("a") as f:
    f.write(
        f'\ntarget_sources(mm_usb PRIVATE "{OUT.resolve()}/combined.o" "{OUT.resolve()}/imports.o")\n'
    )
    f.write(
        'target_link_options(mm_usb PRIVATE "LINKER:--undefined=install35,--undefined=setup35,--undefined=desk35,--undefined=exports35")\n'
    )
