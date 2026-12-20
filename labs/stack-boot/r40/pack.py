"""Generate the two slot binaries, target allowlist and replay index."""
import hashlib
import json
from pathlib import Path
import subprocess

out = Path("build")
out.mkdir(exist_ok=True)
uid = "50447350C057631C"
manifest = dict(family="RP2040", role="B", strap=2, uid=uid, jedec="684018",
                abi=1, page_bytes=256, sector_bytes=4096, slots=[])
header = []
for v in (1, 2):
    # MIDI pitch table in tenths of Hz, 14 fine steps, octave down on v2.
    def pitch(k, fine):
        return round(4400 * 2 ** ((k-69+(fine-7)/100)/12 - v))
    table = ["{" + ",".join(str(pitch(k,j)) for j in range(14)) + "}," for k in range(128)]
    (out/"pitch.inc").write_text("\n".join(table))
    offset = 0x8000 + (v-1)*4096
    name = f"voice{v}"
    subprocess.run(["arm-none-eabi-gcc","-mcpu=cortex-m0plus","-mthumb","-Os","-nostdlib",
                    "-Ibuild",f"-DVERSION={v}",f"-DTEST={pitch(60,7)}",
                    f"-Wl,--defsym,ORIGIN_SLOT={0x10000000+offset}", "-Timage.ld",
                    "voice.c","-o",f"build/{name}.elf"],check=True)
    subprocess.run(["arm-none-eabi-objcopy","-O","binary",f"build/{name}.elf",f"build/{name}.bin"],check=True)
    raw = (out/f"{name}.bin").read_bytes()
    blob = raw.ljust(4096,b'\xff')
    assert len(blob)==4096
    (out/f"{name}.bin").write_bytes(blob)
    digest = hashlib.sha256(blob).hexdigest()
    header.append(f'#define HASH{v} "{digest}"')
    header.append(f'#define TEST{v} {pitch(60,7)}')
    manifest["slots"].append(dict(version=v,offset=offset,entry=0x10000001+offset,
        bytes=len(raw),sha256=digest,probe_note60_dHz=pitch(60,7),
        pages=[hashlib.sha256(blob[i:i+256]).hexdigest() for i in range(0,4096,256)]))
(out/'pins.h').write_text('\n'.join(header)+'\n')
(out/'index.json').write_text(json.dumps(manifest,indent=2)+'\n')
