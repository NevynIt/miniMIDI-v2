"""Preserve Studio's native table access in the same TU. No hardware I/O."""
from pathlib import Path
import os, subprocess

b = Path("build-r82/pico")
b.mkdir(exist_ok=True, parents=True)
starter = Path("build-r64")
# Reserve contiguous stack space for the stock Rack loader. Stop the heap
# before the stack, including at the largest measured voice count.
sdk = Path(os.environ["PICO_SDK_PATH"])
ld = (sdk / "src/rp2_common/pico_crt0/rp2040/memmap_no_flash.ld").read_text()
for old, new in [("LENGTH = 256k","LENGTH = 224k"),
                 ("0x20040000, LENGTH = 4k","0x20038000, LENGTH = 4k"),
                 ("0x20041000, LENGTH = 4k","0x20039000, LENGTH = 36k")]:
    assert ld.count(old)==1
    ld=ld.replace(old,new)
(b/"ram.ld").write_text(ld)
(b/"runner.cpp").write_text((starter/"native.cpp").read_text() + '\n#include "board.hpp"\n')
# Always load a real DVR1 package of the requested polyphony.
with (b/"banks.inc").open("w") as out:
    for count in range(1,17):
        src=b/f"bank{count}.rack"
        src.write_text((starter/"quiet.rack").read_text().replace("Keys 8 b3",f"Keys {count} b3"))
        binary=src.with_suffix(".dvr")
        subprocess.run([starter/"packer/cli", "pack", src, binary],check=True)
        data=binary.read_bytes()
        if count==8: assert data==(starter/"quiet.dvr").read_bytes()
        print(f"constexpr unsigned char bank{count}[] = {{"+",".join(map(str,data))+"};",file=out)
    print("constexpr std::span<const uint8_t> banks[] = {"+
          ",".join("bank"+str(n) for n in range(1,17))+"};",file=out)
