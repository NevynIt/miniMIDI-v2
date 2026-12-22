"""Offline R111 evidence checks. No devices, firmware commands or private logs."""
import hashlib
import json
from pathlib import Path
import subprocess

here = Path(__file__).resolve().parent
data = json.loads((here / "results.json").read_text())
pin = "0bf26225b8b2"


def pinned(name):
    return subprocess.check_output(
        ["git", "show", f"{pin}:labs/apc-emulator/{name}"], cwd=here
    )


ref = json.loads(pinned("r110/results.json"))
digest = hashlib.sha256(pinned("artifacts/APC-Live-R110-weact_r80.uf2")).hexdigest()
assert digest == data["alpha"] == ref["uf2_sha256"]
assert data["producer"] == pin
assert len(data["restarts"]) == 5
for mode, (test, expected) in enumerate(zip(data["restarts"], ref["restart"])):
    assert test["mode"] == mode and test["drops"] == 0
    assert test["host"] == expected["tree"]["host"]
    assert test["band"] == expected["band"]
    assert test["bars"] == expected["bars"]
    for field in ("asked", "accepted", "keys", "ons", "offs", "faults"):
        assert test["delta"][field] == expected["delta"][field]
    assert not any(test["iso"].values())
    assert test["pcm"]["nz"] == expected["pcm"]["nz"]
    assert test["pcm"]["clipped"] == 0
assert [r["pcm"]["late"] for r in data["restarts"]] == [3, 3, 3, 3, 0]
print("Pinned image, four closed-client eight-bar runs and one normal reset matched")

c = data["controls"]
assert c["kick"] == ref["kick_peaks"] == [722, 1449, 2175, 2877]
assert [s["master"] for s in c["master_slot"][:2]] == [86, 83]
assert c["master_slot"][2]["slot"] == 1
assert c["native_show"]["crc"] == ref["restart"][3]["band"]["crc"]
assert c["chord"]["notes"] == 3 and c["chord"]["nz"]
assert any(b["held"] == 3 and not b["playing"] for b in c["band_checks"])
assert c["panic"][-3:] == [1, 0, 1] and c["locked"]["nz"] == 0 < c["fresh"]["nz"]
assert data["missing_once"]["retained"] == dict(phase=7, id=53, error=3)
assert data["missing_once"]["note"]["nz"] > 0
assert [a["id"] for a in data["loads"]] == [53, 77, 53, 4, 5, 4]
for a in data["loads"]:
    assert a["phase"] == 5 and not a["faults"]
assert len(data["oled"]["ages_ms"]) == 18 and max(data["oled"]["ages_ms"]) < 1500
for ab, bc, ac in data["oled"]["changes"]:
    assert min(ab, bc) > max(80, 2 * ac)
print("Panel controls, missing-file fallback and two OLED returns passed")

bad = []
for src in (53, 77, 4, 5):
    clean = set()
    for trial in data["presets"]:
        if trial["id"] != src:
            continue
        pcm = trial["pcm"]
        assert pcm["nz"] and int(pcm["regions"], 16)
        assert not any(pcm[k] for k in ("active", "held", "pedal", "clipped", "dropped", "steals"))
        if pcm["failed"] or pcm["missing"]:
            assert src == 77 and pcm["fail"] and pcm["starved"]
            bad.append(pcm["missing"])
            continue
        assert not pcm["starved"] and not pcm["late"]
        if src in (4, 53):
            assert pcm["read"] == 0
        if src == 77:
            assert pcm["read"] > 1_300_000 and pcm["stereo"]
        clean.add((trial["velocity"], trial["hold_ms"]))
    assert clean == {(v, ms) for v in (46, 101) for ms in (140, 2100)}
assert len(data["presets"]) == 18 and bad == [340234, 581352]
assert [m["held"] for m in data["swaps"]] == [1, 2, 0, 1, 2, 0, 3, 0, 3, 0]
assert [m["tail"] for m in data["swaps"][:6]] == [0, 1, 0, 0, 1, 0]
assert all(not m["missing"] and not m["failed"] for m in data["swaps"])
print("16 clean sampler takes plus two documented Decent Sampler dropouts")

b = data["bravo"]
assert b["events"]["tx"] == b["events"]["completed"] == b["notes"]["sim"] == 24
assert b["notes"]["pc"] == 0 and b["notes"]["hits"] == 6 and not b["notes"]["active"]
for i, x in enumerate(b["pictures"], 1):
    assert x == dict(bad=0, pictures=i, lamps=55*i)
out = data["card"]
assert out["hash"] == ref["local"]["iso"]["hash"] and out["music"] == 16000
assert out["band"]["crc"] == ref["restart"][1]["band"]["crc"]
assert out["pcm"]["late"] == 26 and out["pcm"]["max"] == 1176 and out["low"] == 12
for iso in (out, data["cut"]):
    assert all(iso[k] == 0 for k in ("mode", "alt", "misses", "under", "dma", "rx", "closefail"))
    assert iso["mute"] and iso["l"] and iso["r"]
assert 0 < data["cut"]["music"] < 600 and not data["cut"]["locked"]["nz"]
end = data["release"]
assert end["idle"] and end["ui"]["panic"] and end["iso"]["mute"]
for section, keys in [("iso", "mode alt rx tx closefail"), ("bravo", "tx running audio_oe"),
                      ("oe", "sd_oe audio_oe"), ("band", "held active playing show usb"),
                      ("pcm", "held active pedal tail peak read nz")]:
    assert all(end[section][k] == 0 for k in keys.split())
print("Bravo USB, empty-jack card, Panic cut and silent release passed")
