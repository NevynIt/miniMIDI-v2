"""One five-second digital R02 pass. No playback and no microphone endpoints."""

import argparse
from contextlib import ExitStack
from pathlib import Path
import json
import re
import subprocess
import time

import compare
import rig


def capture_card():
    a = Path("/sys/bus/usb/devices/5-1")
    info = [(a / f).read_text().strip() for f in ("idVendor", "idProduct", "serial")]
    rig.check(info == ["cafe", "40b2", rig.BOARDS[1][2]], "Expected R02 on A")
    cards = [
        p
        for p in Path("/sys/class/sound").glob("pcmC*D0c")
        if a.resolve() in p.resolve().parents
    ]
    rig.check(
        len(cards) == 1 and (Path("/dev/snd") / cards[0].name).is_char_device(),
        "Check A ALSA route",
    )
    return "hw:" + re.fullmatch(r"pcmC(\d+)D0c", cards[0].name)[1] + ",0"


def take(lead, dest, stress=False):
    d = rig.device()
    dest.mkdir(parents=True, exist_ok=False)
    raw = dest / "capture.s16le"
    reports = {}
    with rig.lock(rig.PROBE), rig.Control(d, 2) as control, ExitStack() as stack:
        rig.pins(control)
        ports = {}
        for i, b in rig.BOARDS.items():
            port = ports[i] = stack.enter_context(rig.bridge(d, control, i))
            rig.identity(d, i, port)
            rig.check(
                rig.ask(port, "info").startswith(
                    f"R02 idle {b[0]} {b[2]} hz=120000000 usb=0"
                ),
                "Fixture already in use",
            )
        args = [
            "arecord",
            "-D",
            capture_card(),
            "-t",
            "raw",
            "-f",
            "S16_LE",
            "-r",
            "48000",
            "-c",
            "4",
            "-d",
            "7",
            str(raw),
        ]
        with subprocess.Popen(args, stderr=subprocess.PIPE, text=True) as recorder:
            try:
                time.sleep(0.55)
                rig.check(recorder.poll() is None, "Capture stopped early")
                for i in (2, 3, 1):
                    action = "lag" if i == 2 and stress else "arm"
                    rig.check(
                        rig.ask(ports[i], f"{action} {lead}") == "ARM", "Failed to arm"
                    )
                _, log = recorder.communicate(timeout=9)
                (dest / "alsa.log").write_text(log)
                print(log)
                for i, p in ports.items():
                    line = rig.ask(p, "stats")
                    rig.check(
                        line.startswith("R02 " + rig.BOARDS[i][0] + " "),
                        "Reply from wrong role",
                    )
                    reports[rig.BOARDS[i][0]] = {
                        k: int(v) for k, v in re.findall(r"(\w+)=(\d+)", line)
                    }
                (dest / "boards.json").write_text(json.dumps(reports, indent=2) + "\n")
            finally:
                for p in ports.values():
                    try:
                        p.write(b"!")
                        rig.check(
                            p.read_until(size=128) == b"IDLE\n", "Check UART stop"
                        )
                    except Exception as e:
                        print("Check stop", e)
                if recorder.poll() is None:
                    recorder.terminate()
    stats = compare.run(dest, lead, raw)
    rig.check(
        recorder.returncode == 0 and "overrun" not in log.lower(),
        "ALSA capture problem",
    )
    if stress and lead == 1:
        # A late DMA target is skipped. Both listeners should detect the stale slot.
        rig.check(
            reports["B"]["tx_late"] == reports["B"]["spikes"] == 62
            and reports["A"]["bad"] == reports["C"]["bad"] == 62
            and all(
                r["end"] == 1
                and r["lost"]
                == r["pio"]
                == r["usb_under"]
                == r["usb_over"]
                == r["usb_bad"]
                == 0
                for r in reports.values()
            )
            and not stats["match"],
            "Unexpected +1 stress result",
        )
        print("EXPECTED DEADLINE MISSES", dest)
        return
    for board, row in reports.items():
        required = dict(
            end=1,
            slots=compare.SLOTS,
            lead=lead,
            on=24,
            off=24,
            spikes=62 if stress and board == "B" else 0,
        )
        required.update(
            {
                k: 0
                for k in (
                    "held",
                    "bad",
                    "lost",
                    "tx_late",
                    "late_off",
                    "missing_off",
                    "pio",
                    "usb_under",
                    "usb_over",
                    "usb_bad",
                )
            }
        )
        for key, value in required.items():
            rig.check(row[key] == value, f"{board} {key} {row[key]}, expected {value}")
    rig.check(stats["match"], "PCM or diagnostic marker differs")
    print("PASS", dest)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--lead", type=int, choices=(1, 2, 3), default=2)
    p.add_argument("--out", type=Path, required=True)
    p.add_argument(
        "--stress",
        action="store_true",
        help="extend every 120th B job to 860 microseconds",
    )
    opt = p.parse_args()
    take(opt.lead, opt.out, opt.stress)
