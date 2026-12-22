"""Read the linked images only. No target access."""
from pathlib import Path
import sys
import struct
import subprocess

root=Path(__file__).resolve().parents[1] / "build/r127"
if len(sys.argv) > 1:
    root = Path(sys.argv[1])
for role in "AC":
    prefix=root / role / f"r127_{role}"
    symbols={}
    for line in subprocess.check_output(["arm-none-eabi-nm","-S",prefix.with_suffix(".elf")],text=True).splitlines():
        bits=line.split()
        if len(bits)>=3:
            symbols[bits[-1]]=(int(bits[0],16),int(bits[1],16) if len(bits)==4 else None)
    def value(key):
        return symbols[key][0]
    if len(sys.argv) > 1:
        assert all(0x20000000 <= value(fn) < 0x20080000 for fn in
                   ("main", "tud_audio_rx_done_isr", "tud_audio_tx_done_isr"))
    flash=value("__flash_binary_end")-0x10000000
    static=value("__end__")-0x20000000
    stack=value("__StackTop")-value("__StackBottom")
    gap=value("__HeapLimit")-value("__end__")
    def size(name):
        return next(v[1] for k,v in symbols.items() if k.endswith(name))
    bus,port=size("L3busE"),size("L4portE")
    assert flash==prefix.with_suffix(".bin").stat().st_size
    assert bus==40960 and gap>=32768 and stack==4096
    assert all(not name.startswith(("tuh_","tud_msc_", "i2c_")) for name in symbols)
    uf2=prefix.with_suffix(".uf2").read_bytes()
    chunks={}
    for pos in range(0,len(uf2),512):
        block=uf2[pos:pos+512]
        magic,second,flags,addr,n,i,count,family=struct.unpack_from("<8I",block)
        assert magic==0x0a324655 and second==0x9e5d5157 and struct.unpack_from("<I",block,508)[0]==0xab16f30
        assert flags&0x2000 and n<=476
        if family==0xe48bff57 and role=="A":  # RP2350 compatibility block
            continue
        assert family==({"A":0xe48bff59,"C":0xe48bff56}[role])
        assert 0x10000000<=addr<0x10200000 and addr not in chunks
        chunks[addr]=block[32:32+n]
    image=b"".join(chunks[k] for k in sorted(chunks))
    assert image[:flash]==prefix.with_suffix(".bin").read_bytes()
    desc=prefix.with_name("descriptors.bin").read_bytes()
    assert desc[:18] in image and desc[18:] in image
    su=next((prefix.parent/"CMakeFiles").glob("*/main.cpp.su")).read_text().splitlines()
    largest=max(int(row.split("\t")[1]) for row in su)
    print(f"{role} verified UF2 payload + descriptors. Flash {flash} B, static span {static} B, bus {bus} B, port {port} B, stack reserve {stack} B, largest app frame {largest} B, heap gap {gap} B.")
