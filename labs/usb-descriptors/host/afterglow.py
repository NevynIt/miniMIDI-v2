"""Rebuild the bundled Afterglow .mms with the physical Studio and its own assembler."""

import json
import struct
import zlib
from pathlib import Path

from perform import Studio
from playwright.sync_api import sync_playwright


def compose():
    script = Path("studio/afterglow.lua").read_text()
    with sync_playwright() as pw:
        browser = pw.chromium.launch()
        page = browser.new_page()
        page.context.set_offline(True)
        page.goto(Path("build/studio/START.HTM").resolve().as_uri() + "#synth")
        page.wait_for_function('Ensemble.active==="synth"')
        sounds = []
        for i, k in enumerate([0, 2, 1, 2]):
            page.locator("#svSlots button").nth(i).click()
            page.select_option("#svBank", index=k)
            page.click("#svLoad")
            text = page.locator("#svCode").input_value()
            if i == 0:
                text = text.replace("bell.op1.level, 0.28", "bell.op1.level, 0.22").replace(
                    "bell.op3.level, 0.14", "bell.op3.level, 0.08"
                )
            data = bytes(page.evaluate("async s=>Array.from(await Ensemble.compile(s))", text))
            sounds.append((data, {"text": text, "choice": k, "dirty": False}))
        browser.close()
    with Studio() as c:
        c.ready()
        try:
            c.ask("show 0")
            for i, (data, _) in enumerate(sounds):
                c.install(i + 1, data)
            for cmd in [
                "song 5",
                "tempo 109",
                "wire 1 96",
                "wire 10 2",
                "wire 6 1",
                "wire 7 1",
                "audio 2 4",
                "audio 3 11",
                "audio 5 11",
                "audio 6 3",
                "master 84",
                "strip 2 97 36 0",
                "strip 3 76 90 0",
                "strip 5 112 40 0",
                "bus 0 4 120",
                "bus 1 1 42",
                "cc 2 74 28",
                "cc 2 71 82",
                "start",
            ]:
                c.ask(cmd)
            c.install(5, script.encode())
            s = c.ask("status")
            assert all(s["images"]) and s["script"] and s["seq"][1], s
            length = c.ask("snapshot")["length"]
            data = "".join(c.ask("fetch " + str(i))["data"] for i in range(0, length, 384))
            assert len(data) == length * 2
            c.ask("cancel")
            # MMS1 stores desk, 11 routes, bank and then preset. Tag the
            # score as the sixth set, then reseal it for standalone import.
            snapshot = bytearray.fromhex(data)
            assert snapshot[:4] == b"MMS1" and struct.unpack_from("<I", snapshot, 164)[0] == 0
            struct.pack_into("<I", snapshot, 164, 5)
            struct.pack_into("<I", snapshot, 4, zlib.crc32(snapshot[8:]))
            data = snapshot.hex()
            project = {
                "format": "miniMIDI Studio 1",
                "bytes": data,
                "editors": {
                    "perform": {"octave": 3, "cable": 2},
                    "lua": {"source": script},
                    "synth": {"drafts": [d for _, d in sounds], "slot": 3, "octave": 3},
                    "sequencer": {"track": 6, "base": 0, "port": 2},
                },
            }
            Path("studio/AFTER.MMS").write_text(json.dumps(project, indent=2) + "\n")
            print("Afterglow", length, s["images"])
        finally:
            c.ask("quiet")


if __name__ == "__main__":
    compose()
