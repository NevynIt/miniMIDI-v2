"""Report linked spans, not just the size of one object."""
import csv
import json
from pathlib import Path

b = Path("build-r70")
log = (b / "integrated.log").read_text()
assert "Studio passed" in log
reply = json.loads(log.split("R70 integrated ")[1].splitlines()[0])
assert reply["owners"] == [1,2,8,4,5,0,0,0]
out = b / "results"
(out / "studio.json").write_text(json.dumps(reply, indent=2) + "\n")
with (out / "arm.csv").open("w") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow("board variant flash deltaFlash staticSRAM deltaSRAM planBytes heapCeiling".split())
    for board in ("pico2","pico"):
        for variant in ("stock","capacity"):
            path = b / f"{board}-{variant}"
            symbols = {}
            for line in path.with_suffix(".nm").read_text().splitlines():
                parts = line.split()
                if len(parts) >= 3:
                    symbols[parts[-1]] = int(parts[0],16), int(parts[1],16) if len(parts) == 4 else 0
            end = symbols["__flash_binary_end"][0]
            assert f"0x{end:08x}" in path.with_suffix(".map").read_text()
            flash = end - 0x10000000
            ram = symbols["__end__"][0] - 0x20000000
            plan = [size for k,(_,size) in symbols.items() if "scoreEdit" in k and k.endswith("4plan")]
            assert plan == ([] if variant == "stock" else [40])
            if variant == "stock":
                base = flash, ram
            rows.writerow([board,variant,flash,flash-base[0],ram,ram-base[1],sum(plan),
                           symbols["__StackLimit"][0]-symbols["__end__"][0]])
print((out / "arm.csv").read_text())
