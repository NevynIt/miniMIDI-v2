"""Pin R47 command inputs. No expected deliveries are compiled into the YD."""
from pathlib import Path
import math
import hashlib
import json
import os
import subprocess

out = Path("build/r83")
out.mkdir(exist_ok=True, parents=True)
git = lambda *args: subprocess.check_output(["git", *args])
r82 = "7ce0ac1a04eec6af647d3fa963d965cea8645b68"
r47 = "3027d79abf0322d52e730e8f8c423a10e26e7323"
# The standalone web page can change without altering a pinned replay.
subprocess.run(["git","diff","--exit-code",r47,"--","r47","r04/project.hpp","studio/project.hpp",
                ":(exclude)r47/index.html",":(exclude)r47/page.py",":(exclude)r47/workbench.js"],check=True)
raw = Path("r47/fixtures/replay.json").read_bytes()
assert hashlib.sha256(raw).hexdigest()=="5b07c2d101705c0d0dd7daa9b98443f0c0b67b50e2785d5ecb1c126446a51d54"
fixture = json.loads(raw)
end = fixture["endExclusive"]

# R82 shared Fixed16 bank. The two accessors mirror DSP-VM r64/prepare.py.
vm = Path("../usb-descriptors/ensemble/dsp-vm")
pin = r82+":labs/usb-descriptors/ensemble/dsp-vm"
assert git("rev-parse",pin)==git("rev-parse","HEAD:labs/usb-descriptors/ensemble/dsp-vm")
subprocess.run(["git","diff","--exit-code",r82,"--",vm],check=True)
(out/"starter.hpp").write_bytes(git("show",r82+":labs/dsp-vm/r64/starter.hpp"))
for src, fn in [
    ("native","dsp::Sample fm(dsp::Phase p) { return dsp::wave(p); }"),
    ("vm","dsp::Phase pitch(unsigned key) { return dsp::usbPitch[key]; }")]:
    (out/(src+".cpp")).write_text((vm/"src"/(src+".cpp")).read_text()+"\nnamespace starter { "+fn+" }\n")
(out/"compact.inc").write_text(",".join(str(round(.9*32768*math.sin(math.tau*i/256))) for i in range(256)))

# Preserve scratch X. Give the RAM replay a contiguous 16 KiB stack and guard.
sdk=Path(os.environ["PICO_SDK_PATH"])
ld=(sdk/"src/rp2_common/pico_crt0/rp2040/memmap_no_flash.ld").read_text()
for old,new in [("LENGTH = 256k","LENGTH = 240k"),
                ("0x20040000, LENGTH = 4k","0x2003c000, LENGTH = 4k"),
                ("0x20041000, LENGTH = 4k","0x2003d000, LENGTH = 20k")]:
    assert ld.count(old)==1
    ld=ld.replace(old,new)
(out/"ram.ld").write_text(ld)

runs = {"band":["boot 1","play",f"advance {end}","keep"]}
for key in [*fixture["runs"],"clock"]:
    runs[key]=subprocess.check_output(["node","r47/replay.mjs",key],text=True).splitlines()
runs["send"]=["boot 0","settings 0 -1 -1 5 7 7","advance 20000","play",f"advance {end}","stop","advance 2000"]
(out/"lines.json").write_text(json.dumps(runs))
# Compile only raw gestures, including the individual clock inputs.
with (out/"actions.inc").open("w") as f:
    for name,lines in runs.items():
        print(f"constexpr Action {name}Actions[] = {{",file=f)
        frame=0
        for line in lines:
            op,*args=line.split()
            if op=="advance":
                frame+=int(args[0])
                continue
            assert op in "boot settings midi record read play stop scene one keep move revert".split()
            values=list(map(int,args))
            if op=="move":
                assert values==[4,12000]
                values=[4,12000%256,12000//256]
            assert all(-1<=v<=255 for v in values)
            print("  {%d, Op::%s, {%s}},"%(frame,op,",".join(str(v%256) for v in values)), file=f)
        print("};",file=f)
    print("constexpr Case cases[] = {",file=f)
    for name,lines in runs.items():
        at=sum(int(line.split()[1]) for line in lines if line.startswith("advance "))
        print("  {%sActions, %du},"%(name,at),file=f)
    print("};",file=f)
print("Pinned R47",list(runs),"and R82 Soft Keys")
m33 = (sdk/"src/rp2_common/pico_crt0/rp2350/memmap_no_flash.ld").read_text()
for old,new in [("LENGTH = 512k","LENGTH = 496k"),
                ("0x20080000, LENGTH = 4k","0x2007c000, LENGTH = 4k"),
                ("0x20081000, LENGTH = 4k","0x2007d000, LENGTH = 20k")]:
    assert m33.count(old)==1
    m33=m33.replace(old,new)
(out/"m33.ld").write_text(m33)
