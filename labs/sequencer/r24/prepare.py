"""Pin the two local inputs. An exported source bundle can use its embedded CSV subset."""
import csv
import hashlib
from pathlib import Path
import subprocess

root = Path("build/r24")
root.mkdir(parents=True, exist_ok=True)
score = Path("r04/fixtures/switch.sqc").read_bytes()
assert hashlib.sha256(score).hexdigest() == "d85319ad24f09ffabf5d291c7fedb38985c222d1a5afa11e48da40f0f7a5ddca"
sweep = Path("r24/fixtures/sweep.csv").read_bytes()
assert hashlib.sha256(sweep).hexdigest() == "c13ffcb861e344f359ad220c65d0723035f9e897cfe434ad02a02692e9bd723f"
commit = "b7aeb688baa3cc7933401da0cc6e08b8965b9cce"
if subprocess.run(["git", "cat-file", "-e", commit], stderr=subprocess.DEVNULL).returncode == 0:
    raw = subprocess.check_output(["git", "show", commit + ":labs/dsp-vm/r05/results/trace.csv"])
    assert hashlib.sha256(raw).hexdigest() == "57b7c15c4a05478fa71c18a7cc6e9edf93b877b9897be1f1d4241d255ccafafa"
    assert sweep == b"".join(row for row in raw.splitlines(True) if row.startswith((b"run,",b"takeover,A,")))
    print("Pinned sweep-1 selection matched")
else:
    print("Using exported sweep-1 subset")
knob, = [r for r in csv.DictReader(sweep.decode().splitlines()) if r["input"]=="Knob"]
assert (knob["frame"],knob["raw"]) == ("308417","112")
(root / "inputs.hpp").write_text(
    "constexpr unsigned char glasshouse[] = {\n"
    + "\n".join(",".join(map(str,score[i:i+32]))+"," for i in range(0,len(score),32))
    + "\n};\nconstexpr int knobFrame = " + knob["frame"] + ", knobValue = " + knob["raw"] + ";\n"
)
