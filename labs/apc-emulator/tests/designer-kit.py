"""Replay all 480 packaging variants with the SRAM entrypoint and boot inputs."""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import hashlib
import json
import os
import runpy

root=Path(__file__).resolve().parents[1]
kit=Path(os.environ["FW_RESULTS"])/"kit"
run=runpy.run_path(str(root/"tests/designer-replay.py"))["run"]

def check(args):
    name, cpu, crc = args
    actual=run(str(name),cpu)
    if actual!=int(crc,16):
        raise AssertionError((str(name),hex(actual),crc))
    return f"{hashlib.sha256(name.read_bytes()).hexdigest()}  {name.relative_to(kit)}"

if __name__=="__main__":
    jobs=[]
    for group,source in (("module","measurements"),("rack","linked")):
        report=json.loads((root/f"web/standard/designer/{source}.json").read_text())
        for id,entry in report.items():
            for cpu,target in enumerate(("rp2040","rp2350"),1):
                jobs.append((kit/id/f"{group}-{target}.uf2",cpu,entry["crc"]))
    assert len(jobs)==480 and len(list(kit.glob("*/*.uf2")))==480
    with ProcessPoolExecutor(max_workers=6) as pool:
        rows=list(pool.map(check,jobs))
    (kit/"SHA256SUMS").write_text("\n".join(sorted(rows))+"\n")
    print(f"{len(rows)} UF2 files passed boot record, relocation and 750-block replay checks")


    # Include only the known stock builds. The results directory also contains
    # the operator's private media and captures. Never archive it recursively.
    from zipfile import ZipFile, ZIP_DEFLATED
    import csv
    import io
    web=root/"web/standard"
    metadata=json.loads((web/"report/catalogue.json").read_text())["items"]
    index=io.StringIO()
    table=csv.writer(index)
    table.writerow(["ID","Category","Name","Implementation","Scope","Module CRC","Rack CRC"])
    measured=json.loads((web/"designer/measurements.json").read_text())
    linked=json.loads((web/"designer/linked.json").read_text())
    destination=web/"designer/miniMIDI-120.zip"
    with ZipFile(destination.with_suffix(".part"),"w",ZIP_DEFLATED,compresslevel=7) as z:
        def add(src,name):
            z.write(src,"miniMIDI-120/"+name)
        add(kit/"SHA256SUMS","SHA256SUMS")
        add(root/"tests/designer-kit.md","README.md")
        add(root.parents[1]/"LICENSE","LICENSE")
        sdk=Path(os.environ.get("PICO_SDK_PATH","/opt/pico-sdk"))
        add(sdk/"LICENSE.TXT","licenses/Pico-SDK.txt")
        add(sdk/"lib/tinyusb/LICENSE","licenses/TinyUSB.txt")
        for f in ("abi.hpp","module.hpp"):
            add(web/"native"/f,"include/"+f)
        for f in ("boards.csv","linked.csv"):
            add(web/"report"/f,f)
        for f in ("circuit.cpp","circuit-project.js"):
            add(web/"designer"/f,"Circuit/"+f)
        for row in metadata:
            id=row["id"]
            assert id in measured and id in linked
            table.writerow([id,row["group"],row["name"],row["status"],row["detail"],measured[id]["crc"],linked[id]["crc"]])
            for name in ("module.json","rack.json","rack.yaml","module-rp2040.uf2","module-rp2350.uf2","rack-rp2040.uf2","rack-rp2350.uf2"):
                add(kit/id/name,id+"/"+name)
            for name in ("module","rack"):
                project=json.loads((kit/id/(name+".json")).read_text())
                for filename,text in project["files"].items():
                    assert Path(filename).name==filename
                    z.writestr("miniMIDI-120/"+id+"/"+name+"/"+filename,text)
        z.writestr("miniMIDI-120/index.csv",index.getvalue())
    destination.with_suffix(".part").replace(destination)
    print(destination,destination.stat().st_size)
