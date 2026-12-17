#!/usr/bin/env python3
"""Read back configuration, verify silent capture, loop back, and check restart behavior."""

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

from capture import capture
from console import Console
from export import profile_args
from run import ROOT, run
from server import board_info
from studio import CHORD, midi


def check(condition, message):
    if not condition:
        raise RuntimeError(message)


def inspect():
    with Console() as c:
        physical = board_info(c)
        sysfs = Path("/sys/bus/usb/devices") / physical["port"]
        descriptor = sysfs / "descriptors"
        expected = json.loads((ROOT / "build/profile.json").read_text())
        profile = profile_args(expected)
        subprocess.run([ROOT / "build/profile", "--compare", descriptor, *profile], check=True)
        number = (sysfs / "devnum").read_text().strip()
        paths = [sysfs.parent / f"{physical['port']}:1.{i}" / "driver" for i in range(8)]
        drivers = [p.resolve().name if p.is_symlink() else None for p in paths]
        check(physical["product"] == expected["strings"][2], "Product name differs")
        check(len(physical["ports"]) == expected["midiPorts"], "MIDI port count differs")
        for port, label in zip(physical["ports"], expected["strings"][9:-1]):
            check(port.endswith(label), f"Missing MIDI label {label} on {port}")
        info = c.send("status")
        check(len(info["midi"]) == expected["midiPorts"], "Telemetry port count differs")
        check(info["channels"] == expected["channels"], "Channel count differs")
        check(not info["streams"], "Close other audio streams before testing")
        check(not (info["loop"] or info["tones"] or info["echo"]), "Expected silent state")
        if "engine" in info:
            check(info["engine"][:2] == [0, 1], "Expected an initialized, idle engine")
        if "studio" in info:
            check(info["studio"][0] == info["studio"][2] == 0, "Expected inactive instrument")
        # Compare with device time while both streams are stopped, including at a timer wrap.
        time.sleep(0.25)
        stopped = c.send("status")
        elapsed = (stopped["us"] - info["us"]) % (1 << 32)
        blocks = stopped["blocks"] - info["blocks"]
        check(not stopped["streams"], "Unexpected stream while idle")
        check(blocks > 0 and abs(blocks - elapsed * 0.00075) < 3, "Idle clock did not keep time")
        quiet = capture(c, ROOT / "build/quiet.wav", 1)
        check(
            quiet["frames"] == 48000 and all(row["peak"] == 0 for row in quiet["channels"]),
            "Incomplete or non-silent recording in quiet mode",
        )
        check(c.send("status")["blocks"] > stopped["blocks"], "Stopped audio clock")
        return {
            "board": physical,
            "device": number,
            "drivers": drivers,
            "mscReads": info["disk"],
            "silentFrames": quiet["frames"],
            "idleClock": {"elapsedUs": elapsed, "blocks": blocks},
            "mode": info["streams"],
        }


def reset_in_capture():
    with Console() as c:
        c.send("tones 1")
        c.send("echo 1")
        state = c.send("status")
        if "studio" in state and state["channels"] == 4:
            c.send("patch 7 1")
            midi(c.board, 1, CHORD, True)
        proc = subprocess.Popen(
            [
                "arecord",
                "-D",
                c.board["pcm"],
                "-q",
                "-t",
                "raw",
                "-c",
                str(c.send("status")["channels"]),
                "-f",
                "S16_LE",
                "-r48000",
                "-d",
                "8",
            ],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
            text=True,
        )
        try:
            time.sleep(0.5)
            check(c.send("status")["streams"] == 1, "Did not start recording")
            if "studio" in state and state["channels"] == 4:
                check(c.send("status")["studio"][2] == len(CHORD), "Expected six active voices")
            subprocess.run([sys.executable, ROOT / "host/deploy.py", "--reset"], check=True)
            proc.communicate(timeout=6)
            check(proc.returncode != 0, "Capture did not terminate on reset")
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    time.sleep(2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--reset", action="store_true", help="Use the authorized bench probe to interrupt a capture"
    )
    args = parser.parse_args()
    before = inspect()
    print("Silent startup and descriptor check passed")
    if args.reset:
        reset_in_capture()
        print("Reset during capture completed")
    after = inspect()
    # Linux may keep a disconnected tty or sound card allocated until its last user closes it.
    for key in ("serial", "port", "product", "bytes"):
        check(before["board"][key] == after["board"][key], f"Board {key} changed")
    if args.reset:
        check(before["device"] != after["device"], "Expected USB re-enumeration")
    result = run(4, 3, 48, 32)
    check(result["passed"], "Check after re-opening streams failed " + str(result))
    quiet = inspect()
    print("New session and return to silence passed")
    (ROOT / "build/reconnect.json").write_text(
        json.dumps({"before": before, "after": after, "roundtrip": result, "post": quiet}, indent=2)
        + "\n"
    )
