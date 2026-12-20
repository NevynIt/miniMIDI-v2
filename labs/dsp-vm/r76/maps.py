"""Verify the cold originals are XIP and compare whole Studio links."""
import csv
from pathlib import Path
import subprocess

b=Path("build-r76")
out=b/"results"

def symbols(text):
    result={}
    for line in text.splitlines():
        p=line.split()
        if len(p)>=3:
            result[p[-1]]=int(p[0],16),int(p[1],16) if len(p)==4 else 0
    return result

with (out/"arm.csv").open("w") as f, (out/"objects.csv").open("w") as g:
    arm=csv.writer(f,lineterminator="\n")
    obj=csv.writer(g,lineterminator="\n")
    arm.writerow("board variant flash deltaFlash staticSRAM deltaSRAM heapCeiling".split())
    for board,flags in [("pico2",["-mcpu=cortex-m33","-march=armv8-m.main+fp+dsp","-mfloat-abi=softfp","-mcmse"]),
                        ("pico",["-mcpu=cortex-m0plus"])]:
        path=b/(board+"-sizes.o")
        subprocess.run(["bash","-ec",'source r64/flags.sh; arm-none-eabi-g++ -mthumb -Os -c "${flags[@]}" -Ibuild-r76 "$@"',
                        "sizes",*flags,"r76/sizes.cpp","-o",path],check=True)
        layout=symbols(subprocess.check_output(["arm-none-eabi-nm","-S",path],text=True))
        items={k[:-6]:n for k,(_,n) in layout.items() if k.endswith("_bytes")}
        assert items["pcm"]==32768 and items["keys"]==524
        if board=="pico2": obj.writerow(["board",*items])
        obj.writerow([board,*items.values()])
        for mode in ("stock","night"):
            p=b/f"{board}-{mode}"
            syms=symbols(p.with_suffix(".nm").read_text())
            end=syms["__flash_binary_end"][0]
            assert f"0x{end:08x}" in p.with_suffix(".map").read_text()
            flash=end-0x10000000
            ram=syms["__end__"][0]-0x20000000
            if mode=="stock":
                base=flash,ram
            else:
                for name,n in [("originalsE",183414),("3mmiE",922),("15nightE",items["deck"])]:
                    a,=[a for k,(a,size) in syms.items() if k.endswith(name) and n==size]
                    assert (0x20000000<=a<0x20000000+ram if name=="15nightE" else 0x10000000<=a<end)
                assert flash<2*1024*1024-65536
            arm.writerow([board,mode,flash,flash-base[0],ram,ram-base[1],syms["__StackLimit"][0]-syms["__end__"][0]])
log=(b/"integrated.log").read_text()
assert "Studio passed" in log
(out/"studio.txt").write_text("".join(s+"\n" for s in log.splitlines() if s.startswith("R76 Studio")))
print((out/"arm.csv").read_text(),(out/"objects.csv").read_text())
