"""Reconcile the archived USB results, including the negative checks. Offline only."""

import hashlib
import json
import re
from pathlib import Path

here = Path(__file__).resolve().parent
build = here.parent / "build/r50"
profile = json.loads((build / "profile.json").read_text())
digest = hashlib.sha256(bytes(profile["device"] + profile["config"])).hexdigest()
image = hashlib.sha256((build / "roles.uf2").read_bytes()).hexdigest()
baseline = (here.parents[1] / "dsp-vm/r36/results/handback.txt").read_text()
installed = re.search("verified installed SHA-256 [a-f0-9]{64}", baseline)[0]
uid = re.search("uid=[A-F0-9]{16} image=fm33 hz=150000000", baseline)[0]


def log(name):
    txt = (here / "results" / (name + ".txt")).read_text()
    assert image in txt and txt.count(installed) >= 2
    assert txt.count("verified R36 handback") == 2
    last = [s for s in txt.splitlines() if s.startswith("R33 uid=")][-1]
    assert uid in last and last.endswith("confirmed=1")
    return txt


total = 0
for period in (480, 48):
    take = log("period" + str(period))
    # The first take used a fixed 480-frame period. Only the retry printed the new argument.
    if period == 48:
        assert "ALSA frames per period 48\n" in take
    assert take.count("configuration exact 521 bytes " + digest) == 2
    assert all(
        take.count(f"3-3:1.{i} {driver}") == 2
        for i, driver in enumerate(
            ["01 snd-usb-audio"] * 3
            + ["02 cdc_acm", "0a cdc_acm"]
            + ["01 snd-usb-audio"] * 2
            + ["08 usb-storage"]
        )
    )
    assert "'1', '768')" in take and "R50 BOOTSEL" in take and "R50 ERR" in take
    assert "high=16 native=device pio=host" in take
    assert all(
        "hubs=0 devices=0 apc=0" in s
        for s in take.splitlines()
        if s.startswith("R50 PORTS")
    )
    assert "Digital stereo 96000 frames 384000 zero bytes" in take
    assert "R50 IN bytes=384000 packets=2000" in take
    assert "R50 OUT bytes=383808 packets=1999" in take
    assert take.count("other=0 fifo=0") == 2 and "audio transfer count mismatch" in take
    echoed = 4 * int(re.search(r'"messages_per_cable":(\d+)', take)[1])
    assert f"rx={echoed} tx={echoed} drops=0" in take
    assert f"MIDI exact across 4 cables {echoed} messages" in take
    total += echoed
timeout = log("timeout")
assert "No miniMIDI R50" in timeout and "3-3 BOOTSEL address 80" in timeout
recovery = log("watchdog")
assert "R50 STALL" in recovery and "handles closed" in recovery
assert "unopened watchdog returned verified ROM after 10.007 s" in recovery
assert "stalled watchdog returned verified ROM after 10.646 s" in recovery
page = (here.parent / "web/index.html").read_text()
assert f"{total:,} <small>echoes" in page and "1,999" in page
print(f"R36 identity matches, {total} exact echoes, both watchdog recoveries verified.")
print(
    "Recorded exceptions reproduced in the logs: one USB launch timeout and one missing OUT packet per stereo run."
)
