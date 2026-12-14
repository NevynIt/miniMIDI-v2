"""TSV-model peer -> actual acquire receipt -> independent T005 checker, all offline."""
import csv
import json
import os
from pathlib import Path
import runpy
import select
import socket
import threading
from unittest.mock import patch

s = runpy.run_path("t007-selftest.py")
a = s["a"]
source = Path("/home/jill/minimidi-v2-container/firmware/contracts/slice1_smoke.tsv")
with source.open(newline="") as f:
    oracle = list(csv.DictReader(f, delimiter="\t"))
assert [int(r["step"]) for r in oracle] == list(range(9))
assert [r["kind"] for r in oracle] == ["CDC", "MIDI"] * 4 + ["CDC"]
assert tuple((bytes.fromhex(r["host_to_device"]).hex(), bytes.fromhex(r["device_to_host"]).hex())
             for r in oracle if r["kind"] == "MIDI") == a.STEPS
p = a.new_plan(s["plan"]())
usb = p["generation"]
streams = {r: {"node": "/synthetic/" + n, "parent": usb}
           for r, n in {"midi-tx":"midi","midi-rx":"midi","cdc":"cdc"}.items()}
snapshot = dict(usb=usb, streams=streams, bindings={"midi":"midi","cdc":"cdc"},
                descriptorHex=s["descriptor"]().hex(), bcdDevice=usb["bcdDevice"])
monitor_receipt = s["simulate_monitor"]([
    (s["datagram"]("remove","3-1",1),[],0,(0,1)),
    (s["datagram"]("add","3-1",2),[],0,(0,1))])
control = dict(monitor_receipt, kind="watch")


class MockMonitor(s["Quiet"]):
    def __init__(self):
        super().__init__()
        self.start, self.end, self.errors = a.us(), None, []
    def end_capture(self):
        self.end = a.us()
    def report(self):
        return dict(startUs=self.start,endUs=self.end,errors=self.errors,events=self.events)


midi, dev_midi = socket.socketpair()
cdc, dev_cdc = socket.socketpair()
with midi, dev_midi, cdc, dev_cdc:
    for sock in (midi, cdc):
        sock.setblocking(False)
    error = []
    def peer():
        try:
            cdc_index = 0
            for r in oracle:
                is_cdc = r["kind"] == "CDC"
                if is_cdc:
                    tag = p["nonces"][cdc_index]
                    pattern = f"J{cdc_index}"
                    query = (r["host_to_device"].replace(pattern, tag) + "\n").encode()
                    reply = (r["device_to_host"].replace(pattern, tag).replace(" G ", " 12ABCDEF ") + "\n").encode()
                    assert len(query) == 11 and len(reply) == 67
                    cdc_index += 1
                else:
                    query, reply = map(bytes.fromhex, (r["host_to_device"], r["device_to_host"]))
                dev = dev_cdc if is_cdc else dev_midi
                request = bytearray()
                while len(request) < len(query):
                    assert select.select([dev], [], [], 1.0)[0], "offline peer timeout"
                    raw = os.read(dev.fileno(), len(query) - len(request))
                    assert raw, "offline peer EOF"
                    request.extend(raw)
                assert bytes(request) == query, (r["step"], request.hex(), query.hex())
                assert os.write(dev.fileno(), reply) == len(reply)
        except Exception as e:
            error.append(repr(e))
    peer_thread = threading.Thread(target=peer, daemon=True)
    peer_thread.start()
    with patch.multiple(a, snapshot=lambda plan: snapshot, parent=lambda plan: (None, usb),
                        open_stream=lambda name: os.dup((midi if name == "midi" else cdc).fileno()),
                        raw_acm=lambda fd: None, Monitor=MockMonitor):
        receipt = a.acquire(p, control)
    peer_thread.join(2)
    assert not error and not peer_thread.is_alive(), error
    assert receipt["completeTransport"], receipt
    cap = receipt["evidence"]["capture"]
    assert not (cap["errors"] or cap["residual"] or cap["usbEvents"]), cap
    first, last = receipt["evidence"]["events"][0]["us"], receipt["evidence"]["events"][-1]["us"]
    initial, final = (receipt["quietWindows"][name] for name in ("initial", "final"))
    for window in (initial, final):
        assert window["state"] == "complete" and "error" not in window, window
        assert window["requiredUs"] == p["quietUs"], window
        assert window["endUs"] - window["startUs"] >= window["requiredUs"], window
    assert cap["startUs"] == initial["startUs"] <= initial["endUs"] <= first, initial
    assert last <= final["startUs"] <= final["endUs"] <= cap["endUs"], final
    Path("t007-synthetic-plan.json").write_text(json.dumps({k:p[k] for k in a.CHECK_PLAN}))
    Path("t007-synthetic-evidence.json").write_text(json.dumps(receipt["evidence"]))
    Path("t007-synthetic-capture.jsonl").write_text(
        json.dumps({"kind":"offline-only", "scope":"synthetic sysfs and local sockets; never send these tags"}) + "\n"
        + json.dumps({"kind":"plan", "plan":{k:p[k] for k in a.CHECK_PLAN},
                      "acquisition":{k:v for k,v in p.items() if k not in a.CHECK_PLAN}}) + "\n"
        + json.dumps({"kind":"receipt", **receipt}) + "\n")
    print("TSV frozen model: 9 rows replayed through actual acquisition framing + normalized receipt; 18 matched transfer records; quiet intervals separately timestamped. No USB, tty, ALSA, or netlink opened.")
