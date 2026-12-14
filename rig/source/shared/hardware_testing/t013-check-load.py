# Stock picotool 2.2.0 load -v receipt gate. Does not open a device.
from pathlib import Path
import re
import sys
doc = Path(sys.argv[1]).read_bytes().decode("utf-8", "strict")
clean = re.sub(r"\x1b\[[0-?]*[ -/]*[@-~]", "", doc).replace("\r", "\n")
assert not re.search(r"^\s*(?:error|failed|warning|no accessible|abort(?:ed)?|timed?\s*out)\b", clean, re.I | re.M), "error or warning in raw picotool receipt"
load = re.search(r"Loading into Flash", clean)
verify = re.search(r"Verifying Flash", clean)
ok = re.search(r"^\s*OK\s*$", clean, re.M)
assert load and verify and ok and load.start() < verify.start() < ok.start(), "incomplete Loading/Verifying/final OK receipt"
h = r"(?<!\d)100\s*%"
assert re.search(h, clean[load.start():verify.start()]), "missing 100% loading evidence"
assert re.search(h, clean[verify.start():ok.start()]), "missing 100% verification evidence"
assert not clean[ok.end():].strip(), "unexpected output after final OK"
print("raw picotool gate passed: Loading 100%, Verifying 100%, final OK")
