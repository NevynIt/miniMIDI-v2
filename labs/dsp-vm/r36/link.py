"""Bind the immutable R35 image to the RAM harness in two deterministic passes."""

import csv
import hashlib
import os
import struct
import sys
from pathlib import Path

sys.path.insert(0, "r35")
from pack import digest, produce, read_elf

pinned = os.environ.get("R36_PINNED") == "1"
out = Path("build-r36-pinned" if pinned else "build-r36")
names = sorted(
    {
        n
        for row in csv.DictReader(
            Path("r35/results/parts.csv").read_text().splitlines()
        )
        for n in row["imports"].split()
    }
)


def once(text, a, b):
    assert text.count(a) == 1, a
    return text.replace(a, b)


def prepare():
    if pinned:
        # A controlled alternative for immutable, build-matched payloads only.
        # Pay all payload checks once at open. Keep preflight and atomic publication.
        h = Path("r35/pool.hpp").read_text()
        h = once(
            h,
            """                auto &p = dir->part[i];
                if (digest(base + p.offset, p.bytes) != p.checksum)
                    return BadImage;
""",
            "",
        )
        h = once(
            h,
            "        base = card;",
            """        for (const auto &p : d->part)
            if (p.offset+p.bytes > 14872 || digest(card+p.offset,p.bytes)!=p.checksum)
                return BadImage;
        base = card;""",
        )
        # Carry one byte per page on the setup stack to visit runs in old address order.
        h = once(
            h,
            """        for (unsigned page = 0; page < Pages; page++)
            for (auto &r : live.run) {
                if (!r.pages || r.start != page)
                    continue;""",
            """        uint8_t at[Pages]{};
        for(unsigned id=0;id<Owners;id++)
            if(live.run[id].pages) at[live.run[id].start]=id+1;
        for(unsigned page=0;page<Pages;page++)
            if(at[page]){
                auto &r=live.run[at[page]-1];""",
        )
        h = once(
            h,
            "                next += r.pages;\n                break;",
            "                next += r.pages;",
        )
        (out / "pool.hpp").write_text(h)
    # Keep R33 startup, recovery, CDC, STOP and watchdog paths byte-for-source.
    s = Path("r33/recovery.cpp").read_text()
    s = once(
        s,
        "void take(unsigned mhz, unsigned width);",
        "void benchmark(const char *cmd);",
    )
    i = s.index("    if (confirmed && strlen(cmd)")
    j = s.index("#else", i)
    s = (
        s[:i]
        + """    if (confirmed && !strncmp(cmd, "CASE ", 5)) return benchmark(cmd+5);
"""
        + s[j:]
    )
    (out / "recovery.cpp").write_text(s)
    src = Path("spread/spread.hpp").read_text()
    src = once(src, "    dsp::Word op[6]{};", "    dsp::Word op[21]{};")
    src = once(
        src,
        "            op[2] = v.velocity * 14;",
        """            op[2] = v.velocity * 14;
            if (six36) {
                for(unsigned n=2; n<6; ++n){
                    op[3*n]=0;
                    op[3*n+1]=step[v.key-48]*(n+1);
                    op[3*n+2]=n==2?op[2]/2:4200+900*n;
                }
                op[18]=9100;
                op[19]=op[20]=0;
            }""",
    )
    src = once(
        src,
        "                unsigned note = w.get(",
        "                if (3 * i + lane >= limit36) continue;\n                unsigned note = w.get(",
    )
    (out / "reference.hpp").write_text(
        once(src, "auto fm = dsp::native(7)", "auto fm = dsp::native(six36?4:7)")
    )
    i = src.index("        auto fm = dsp::native(7)")
    j = src.index("    }\n};\n\nstruct Bank", i)
    (out / "trial.hpp").write_text(
        src[:i] + "        invoke36(op,env,v.down(),sum);\n" + src[j:]
    )


def assemble(card):
    payload, bundle = card[:14872], card[65536:]
    assert len(bundle) == 368 and not any(card[14872:65536])
    source = '.section .rodata.card36,"a"\n.balign 8\n.global payload36, directory36, expected36, exports36\npayload36:\n'

    def binary(data):
        return "".join(
            ".byte " + ",".join(map(str, data[i : i + 32])) + "\n"
            for i in range(0, len(data), 32)
        )

    source += (
        binary(payload)
        + "directory36:\n"
        + binary(bundle)
        + ".zero 396\nexpected36:\n.word "
        + hex(digest(bundle))
        + "\nexports36:\n"
    )
    source += "".join(".word " + n + "\n" for n in names)
    return source


def resolve():
    sec, sym = read_elf(out / "trial.elf")

    def data(name, n):
        addr = sym[name]
        for base, blob in sec.values():
            if base <= addr and addr + n <= base + len(blob):
                return blob[addr - base : addr - base + n]
        raise ValueError(name)

    exports = struct.unpack("<21I", data("exports36", 84))
    assert len(names) == 21 and all(
        0x20000000 <= x < sym["__end__"] and x & 1 for x in exports
    )
    card = produce(dict(zip(names, exports)))
    assert sym["__end__"] < 0x20080000
    if sys.argv[1] == "verify":
        assert assemble(card) == (out / "card.S").read_text()
        assert data("payload36", 14872) == card[:14872]
        assert data("directory36", 368) == card[65536:]
        print("Verified 21 SRAM imports. Pinned card", hashlib.sha256(card).hexdigest())
        print(
            {
                k: hex(sym[k])
                for k in (
                    "payload36",
                    "_ZN3r355arenaE",
                    "__end__",
                    "__StackTop",
                    "__StackBottom",
                )
            }
        )
    return card


if __name__ == "__main__":
    if sys.argv[1] == "prepare":
        prepare()
        card = (Path("build-r35") / "pages.sd").read_bytes()
    else:
        card = resolve()
    if sys.argv[1] != "verify":
        (out / "card.S").write_text(assemble(card))
