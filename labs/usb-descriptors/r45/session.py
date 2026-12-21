"""One bounded R45 pass. USB is internal to C. Never use a PC audio or MIDI device."""

import hashlib
import json
import signal
import time
from datetime import datetime
import math
import os
from pathlib import Path
import re
import subprocess
import sys
from rig import (
    assigned,
    bridge,
    build,
    check,
    claim,
    Control,
    descriptors,
    g,
    gate,
    inspect,
    session,
    utc,
)

expected = "9335dc7a7cdf6a5023a51cf3d484adfe232eedd49306e916b0a6ec67bd0c6275"
monotonic = time.monotonic


def live():
    gate()
    if not g.cleaning and os.path.lexists(build / "ABORT"):
        raise InterruptedError("operator abort")


def pause(seconds):
    until = monotonic() + seconds
    while monotonic() < until:
        live()
        time.sleep(0.025)


def image():
    file = build / "fw/hub_program.bin"
    blob = file.read_bytes()
    check(hashlib.sha256(blob).hexdigest() == expected, "Review image")
    syms = {
        w[-1]: int(w[0], 16)
        for row in subprocess.check_output(
            ["arm-none-eabi-nm", file.with_suffix(".elf")], text=True
        ).splitlines()
        if len(w := row.split()) == 3
    }
    ptr = syms["r45_uid"]
    check(
        0x20000000 + len(blob)
        <= ptr
        < ptr + 17
        <= syms["__bss_start__"]
        < syms["__bss_end__"]
        <= syms["__StackBottom"]
        == 0x20040000
        and syms["__StackTop"] == 0x20042000,
        "SRAM bounds",
    )
    print(
        utc(),
        "C SRAM",
        expected,
        "bytes",
        len(blob),
        "uid",
        hex(ptr),
        "BSS end",
        hex(syms["__bss_end__"]),
    )
    return blob, ptr


def frame(label, after):
    # The camera file is read-only. Derive colour levels in RAM, discard pixels.
    camera = Path("/reference/.webcam/latest.jpg")
    until = monotonic() + 1.6
    try:
        while monotonic() < until:
            live()
            with camera.open("rb") as f:
                st = os.fstat(f.fileno())
                age = time.time() - st.st_mtime
                if st.st_mtime_ns > after and 0 <= age < 4 and st.st_size > 0:
                    current = st.st_mtime_ns
                    jpeg = f.read()
                    break
            pause(0.05)
        else:
            raise ValueError("stale")
        raw = subprocess.check_output(
            [
                "ffmpeg",
                "-v",
                "error",
                "-threads",
                "1",
                "-i",
                "pipe:0",
                "-threads",
                "1",
                "-pix_fmt",
                "rgb24",
                "-f",
                "rawvideo",
                "pipe:1",
            ],
            input=jpeg,
            timeout=1.5,
        )
        if len(raw) != 640 * 480 * 3:
            raise ValueError("size")

        def level(x, y):
            return round(
                sum(
                    2 * raw[i] + raw[i + 1]
                    for j in range(y - 10, y + 10)
                    for i in range(1920 * j + 3 * (x - 10), 1920 * j + 3 * (x + 10), 3)
                )
                / 1200,
                1,
            )

        result = {
            "label": label,
            "stamp": current,
            "age": round(age, 3),
            "levels": [
                level(x, y) for x, y in [(80, 420), (130, 350), (250, 210), (340, 120)]
            ],
        }
        print(utc(), "camera", result)
        return result
    except InterruptedError:
        raise
    except Exception as e:
        print(utc(), "camera inconclusive", e)
        return {"label": label, "error": str(e)}


def pair(label):
    a = frame(label, time.time_ns())
    b = frame(label, max(a.get("stamp", 0), time.time_ns()))
    return [a, b]


def read(u, timeout=2):
    end = monotonic() + timeout
    data = b""
    while len(data) < 2048 and monotonic() < end:
        live()
        data += u.read_until(size=2048 - len(data))
        if data.endswith(b"\n"):
            return data.strip().decode("ascii")
    raise TimeoutError("UART incomplete " + repr(data[:100]))


def ask(u, cmd):
    live()
    u.write(cmd.encode())
    answer = read(u)
    print(utc(), cmd, answer[:148], flush=True)
    return answer


def status(u):
    state = json.loads(ask(u, "S"))
    check(
        state["channels"] == 2
        and state["routes"][0] == 33
        and state["audio"][2] == 7
        and state["streams"]
        == state["tones"]
        == state["echo"]
        == state["script"]
        == state["show"][4]
        == state["seq"][1]
        == state["boot"]
        == 0
        and state["engine"][:2] == [0, 1],
        "Studio state different",
    )
    return state


def trial(u, kind, folder, until_utc):
    before = status(u)
    live()
    window = math.ceil(until_utc - time.time()) if kind == "L" else 0
    check(kind != "L" or 1 <= window <= 400, "Outside recording time")
    response = ask(u, kind + (f"{window:03d}" if kind == "L" else ""))
    check(
        response == {"A": "START IDLE", "B": "START BUSY", "L": "START LIVE"}[kind],
        "Start failed",
    )
    start = monotonic()
    visuals = []
    if kind == "B":
        pause(2.1)
        visuals += pair("busy")
    until = start + (window + 5 if kind == "L" else 12)
    taken = False
    while monotonic() < until:
        row = read(u, max(0, until - monotonic()))
        print(utc(), row, flush=True)
        if row.startswith("END "):
            break
        check(row.startswith("P "), "Malformed progress")
        if row.startswith("P 1 ") and not taken:
            taken = True
            visuals += pair("live-busy")
    else:
        raise TimeoutError("Stream")
    end = row.split()
    check(end[:2] == ["END", kind] and end[3] == "1", "Failed shutdown")
    after = status(u)
    u.write(b"T")
    rows = []
    for _ in range(260):
        row = read(u)
        if row == "DONE":
            break
        check(row.startswith(("M ", "E ")), "Unexpected record")
        rows.append(row)
        if len(rows) <= 4:
            print(row)
    check(len(rows) == 2 + int(end[5]) and row == "DONE", "Short event dump")
    if kind in "BL":
        pause(1.7)
        visuals += pair("cleared")
    result = dict(
        kind=kind,
        before=before,
        after=after,
        utc=utc(),
        end=end,
        rows=rows,
        visual=visuals,
    )
    (folder / (kind + ".json")).write_text(json.dumps(result, indent=2))
    print(
        "counts",
        after["midi"][0] - before["midi"][0],
        after["engine"][2] - before["engine"][2],
        flush=True,
    )
    check(end[2] == "0", "Take stopped early")


def stop(*args):
    raise InterruptedError("STOP")


def main():
    check(
        len(sys.argv) in (3, 4)
        and sys.argv[1] == claim
        and sys.argv[2] in ("replay", "live", "check"),
        "Explicit assignment and pass required",
    )
    until_utc = 0
    if sys.argv[2] == "live":
        check(
            len(sys.argv) == 4 and sys.argv[3].endswith("Z"), "Supply UTC end timestamp"
        )
        until_utc = datetime.fromisoformat(sys.argv[3][:-1] + "+00:00").timestamp()
        check(15 < until_utc - time.time() <= 400, "Outside recording time")
    else:
        check(len(sys.argv) == 3, "Unexpected arguments")
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    live()
    blob, ptr = image()
    name = sys.argv[2]
    folder = build / (name + "-" + utc().replace(":", ""))
    folder.mkdir()
    with session() as (d, fd):
        descriptors(d, fd)
        live()
        assigned()
        touched = False
        returned = False
        try:
            touched = True
            g.launch(d, fd, 3, blob, ptr)
            pause(4.5)
            with Control(d, 2) as c:
                g.idle(c)
                with bridge(d, c, 3) as u:
                    u.timeout = 0.04
                    try:
                        who = ask(u, "?")
                        if (
                            who.startswith("NO MATCH")
                            and "change=0" in who
                            and ("studio=0" in who or "apc=0" in who)
                        ):
                            pause(4)
                            who = ask(u, "?")
                        check(
                            re.fullmatch(
                                r"R45 C 5044187858B16B0C 125000000Hz miniMIDI Studio 5044466888A8CC1C 8\.4/[1-6] Prism Reed 48000Hz APC 7\.4/[1-6]",
                                who,
                            ),
                            "Verify identity/topology",
                        )
                        state = status(u)
                        before = pair("baseline")
                        (folder / "meta.json").write_text(
                            json.dumps(
                                dict(
                                    digest=expected, who=who, state=state, visual=before
                                ),
                                indent=2,
                            )
                        )
                        for k in {"check": "", "replay": "AB", "live": "L"}[name]:
                            live()
                            assigned()
                            trial(u, k, folder, until_utc)
                    finally:
                        g.cleaning = True
                        signal.signal(signal.SIGINT, signal.SIG_IGN)
                        signal.signal(signal.SIGTERM, signal.SIG_IGN)
                        u.write(b"!")
                        until = monotonic() + 2
                        while monotonic() < until:
                            line = read(u, 2)
                            if line == "IDLE":
                                break
                        check(line == "IDLE", "No stop acknowledgement")
                        print(utc(), "C IDLE")
                        u.write(b"X")
                        u.flush()
                        time.sleep(0.15)
                        returned = True
        finally:
            g.cleaning = True
            if touched:
                signal.signal(signal.SIGINT, signal.SIG_IGN)
                signal.signal(signal.SIGTERM, signal.SIG_IGN)
                if not returned:
                    print(utc(), "Watchdog restore on verified C")
                    with g.target.Route(d, fd, 10, 3).owned() as r:
                        r.call("halt; " + g.target.WATCHDOG)
                time.sleep(5)
                print(utc(), "Restoring and verifying")
                inspect(d, fd)
                descriptors(d, fd)
                print(utc(), "Silent release checked", folder.name)


if __name__ == "__main__":
    main()
