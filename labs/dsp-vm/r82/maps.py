"""One stock and one combined Studio ELF per board and flag profile. Sizes in bytes."""
from pathlib import Path
import csv
b=Path("build-r82")
out=b/"results"
out.mkdir(exist_ok=True)
with (out/"links.csv").open("w") as f:
    writer=csv.writer(f,lineterminator="\n")
    writer.writerow("board variant flash deltaFlash staticSRAM deltaSRAM heapCeiling".split())
    for board in ("pico","pico2"):
        for mode in ("stock","combined","stock-os","combined-os"):
            base=b/(board+"-"+mode)
            syms={}
            for line in base.with_suffix(".nm").read_text().splitlines():
                p=line.split()
                if len(p)>=3:
                    syms[p[-1]]=int(p[0],16),int(p[1],16) if len(p)==4 else 0
            end=syms["__flash_binary_end"][0]
            assert f"0x{end:08x}" in base.with_suffix(".map").read_text()
            flash=end-0x10000000
            ram=syms["__end__"][0]-0x20000000
            if mode.startswith("stock"):
                prior=flash,ram
            else:
                for pattern,size in [("starterL7storageE",524),("6points",512),("8usbPitch",512),
                                      ("4waveE",1024),("dsp4sineE",2048)]:
                    a,=[loc for sym,(loc,n) in syms.items() if pattern in sym and n==size]
                    assert 0x20000000<=a<0x20000000+ram
                assert len([a for sym,(a,n) in syms.items() if "studio7factory" in sym
                            and n==752 and 0x10000000<=a<end])==2
            writer.writerow([board,mode,flash,flash-prior[0],ram,ram-prior[1],syms["__StackLimit"][0]-syms["__end__"][0]])
checks=(b/"integrated.log").read_text()
assert "Studio passed" in checks
stock=[s.split("stereo ")[1] for s in Path("r64/results/studio.txt").read_text().splitlines()]
lines=[s for s in checks.splitlines() if s.startswith("R82 Studio")]
assert [s.split("stereo ")[1] for s in lines]==[stock[i] for i in [3,2,1,1,0]]
(out/"studio.txt").write_text("\n".join(lines)+"\n")
print((out/"links.csv").read_text())
