"""Produce public measurements from a complete, paired hardware replay. Never copy user assets."""
import csv
import json
from pathlib import Path
import os

out = Path(__file__).resolve().parents[1] / "web/standard"
inputs = Path(os.environ["FW_RESULTS"])
refresh = os.environ.get("REPLAY_MODULES_ONLY") == "1"
items = json.loads((out/"report/catalogue.json").read_text())["items"]
ids = {t["id"] for t in items}
targets = {"rp2040": ("C", "pico"), "rp2350": ("A", "r9_weact")}

def read(name):
    return json.loads((inputs / (name + ".json")).read_text())

def save(name, value):
    (out / name).write_text(json.dumps(value, separators=(",", ":"))+"\n")

def capture(name, role):
    words = (inputs/f"{role}-{name}.out").read_text().strip().split()
    assert len(words)==6 and words[0]=="B"
    return dict(block=int(words[1]),crc=words[2],total=int(words[3]),peak=int(words[4]),late=int(words[5]))

save("designer/scope.json",{t["id"]:[t["status"],t["detail"]] for t in items})
if not refresh:
    shots = {}
    for name in ("Tracks", "Rhythm", "Compact", "Patch", "rack"):
        expected = read(name+"-ref")
        shots[name] = dict(block=expected["block"],crc=expected["crc"],peak=expected["peak"],nonzero=expected["nonzero"])
        for chip,(role,device) in targets.items():
            check = capture(name, role)
            assert check["crc"]==expected["crc"] and check["block"]==expected["block"]
            shots[name][chip] = {**check, **expected[device]}
    shots["unoptimized"] = {chip:capture("before", role) for chip,(role,_) in targets.items()}
    assert all(r["crc"]==shots["rack"]["crc"] for r in shots["unoptimized"].values())
    save("designer/images.json",dict(images=shots,packing=read("packs")))

def measurements(source, key, file):
    entries = [json.loads(row) for row in (inputs/(source+".jsonl")).read_text().splitlines()]
    assert len(entries)==len(ids)==120 and {r["id"] for r in entries}==ids
    rows = []
    for r in entries:
        assert r["blocks"]==750
        for chip in targets:
            v = r[chip]
            assert v["bytes"] and v["total"] and v["peak"]
            rows.append([r["id"],chip,r["blocks"],v["bytes"],(v["bytes"]+2047)//2048,v["load"],
                         round(v["total"]/r["blocks"],3),v["peak"],v["late"],r["crc"],v["group"]])
    save("designer/"+key+".json",{r["id"]:r for r in entries})
    with (out / "report" / file).open("w",newline="") as f:
        data=csv.writer(f,lineterminator="\n")
        data.writerow("id target blocks group_bytes slots2KiB load_us mean_us peak_us late output_crc group_crc".split())
        data.writerows(rows)
    for chip in targets:
        largest = max(entries,key=lambda r:r[chip]["peak"])
        print(source,chip,len(entries),largest["id"],largest[chip]["peak"],"late",sum(r[chip]["late"] for r in entries))
    return {r["id"]:r for r in entries}

solo = measurements("checked","measurements","boards.csv")
linked = measurements("linked","linked","linked.csv")
for id,r in linked.items():
    assert r["peak"] or r["midi"], id+" has no signal"
assert linked["channelMux"]["crc"]!=linked["channelDemux"]["crc"]
