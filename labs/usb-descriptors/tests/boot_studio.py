"""Write/read/clear one boot performance, only on the idle lab RP2040 with empty boot slot."""

import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from perform import Studio

if sys.argv[1:] != ["--bench"]:
    raise SystemExit("use --bench on the authorized lab Pico")


def reboot():
    subprocess.run([sys.executable, "host/deploy.py", "--reset"], check=True)
    time.sleep(1.0)


with Studio() as c:
    c.ready()
    assert not c.ask("status")["boot"], "Retaining existing boot project"
    c.ask("show 5")
    c.ask("strip 4 76 81 0")
    c.ask("master 66")
    saved = c.ask("status")
    assert saved["show"][4] and not saved["script"] and saved["automation"][0] and all(saved["images"])
    c.ask("boot save")
    assert c.ask("status")["boot"] == 1
reboot()
with Studio() as c:
    try:
        a = c.ask("status")
        time.sleep(0.8)
        b = c.ask("status")
        print("boot", a["show"], b["show"], b["images"], b["script"], b["peaks"], b["duet"])
        for k in ["strips", "routes", "master", "images", "audio", "rack"]:
            assert saved[k] == b[k], k
        assert b["boot"] and not b["script"] and b["automation"][0] and b["show"][0] == 5 and b["seq"][3] > a["seq"][3]
        assert b["peaks"][7] and b["peaks"][8] and not b["engine"][3]
    finally:
        c.ask("quiet")
        c.ask("boot clear")
reboot()
with Studio() as c:
    c.ready()
    assert not c.ask("status")["boot"]
    print("silent factory boot restored")
