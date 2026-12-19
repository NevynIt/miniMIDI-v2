"""Local and attended only. Stop with Ctrl+C or build/r20/stop."""

from contextlib import contextmanager, ExitStack
from datetime import datetime
import json
import os
import select
import signal
import subprocess
import re
import sys
import time
from zoneinfo import ZoneInfo
import numpy as np
from export import decode

from fixture import (
    gate,
    start_ram,
    verify,
    target,
    request,
    lights,
    log,
    idle,
    adapter,
    check,
    bridge,
    Control,
    BOARDS,
    PROBE,
    STOP,
    LAB,
    lock,
    discover,
    choose,
    fields,
    UID,
)

CLOSURE = datetime(2026, 12, 20, tzinfo=ZoneInfo("Europe/Rome")).timestamp()
STOPS = [
    STOP,
    STOP.parent / "audio-closed",
    "/tmp/minimidi-r01-74bcbada63f7.stop",
    "/tmp/minimidi-r30-80f4c69a61bb.stop",
]
PRIVATE = LAB / ".private"


def window():
    check(
        CLOSURE - 86400 < time.time() < CLOSURE - 60
        and not any(os.path.lexists(p) for p in STOPS),
        "Acoustic window closed",
    )


def halt(*unused):
    STOP.touch(exist_ok=True)
    raise KeyboardInterrupt


def mute(ports):
    for i, p in ports.items():
        if i != 3:
            try:
                p.write(b"\xff")
            except Exception:
                pass  # Each board independently stops after 50 ms without a heartbeat.


def identify(ports):
    for i, p in ports.items():
        p.timeout = 0.6
        p.write_timeout = 0.3
        p.reset_input_buffer()
        who = request(p, "who")
        log(who)
        if i == 3:
            check(who.startswith(f"R20 C {UID} 09e8:004e "), "C or APC unavailable")
        else:
            check(
                who == f"R20 idle {BOARDS[i][0]} {BOARDS[i][2]} 120000000",
                "Wrong audio board",
            )


@contextmanager
def boards(live):
    window()
    gate()
    check(
        os.environ.get("R20_AUDIO") == "attended",
        "Requires an attended audio assignment",
    )
    target.ocd_args = adapter
    signal.signal(signal.SIGTERM, halt)
    signal.signal(signal.SIGINT, halt)
    d = choose(discover(), PROBE)
    names = json.loads((target.STATE / (PROBE + ".slots.json")).read_text())
    check(names == {str(i): b[2] for i, b in BOARDS.items()}, "Unexpected registry")
    slots = (2, 1, 3) if live else (2, 1)
    started = []
    with lock(PROBE) as fd:
        for i in slots:
            verify(d, fd, i)
        try:
            for i in slots:
                window()
                started.append(i)
                start_ram(d, fd, i)
            time.sleep(3.65 if live else 0.28)
            with Control(d, 2) as c, ExitStack() as stack:
                idle(c)
                ports = {i: stack.enter_context(bridge(d, c, i)) for i in slots}
                try:
                    identify(ports)
                    stats = {i: fields(c.ask(f"DIAG {i}")) for i in slots}
                    if live:
                        log("APC off", request(ports[3], "off"))
                    yield ports
                    for i in slots:
                        after = fields(c.ask(f"DIAG {i}"))
                        check(
                            all(
                                after[k] == stats[i][k] for k in ("overflow", "errors")
                            ),
                            "UART error",
                        )
                finally:
                    mute(ports)
                    time.sleep(0.16)
                    for i, p in reversed(list(ports.items())):
                        try:
                            p.timeout = 0.45
                            p.reset_input_buffer()
                            if i == 3:
                                log("APC clear", request(p, "off"), request(p, "who"))
                            if request(p, "return") == "BYE":
                                started.remove(i)
                        except Exception as e:
                            log("recovery required", i, e)
        finally:
            for i in started:
                with target.Route(d, fd, 15, i).owned() as r:
                    r.call("halt; " + target.WATCHDOG)
            time.sleep(0.4)
            for i in slots:
                verify(d, fd, i)


def checksum(buf):
    a = b = 0
    for v in buf:
        a += v
        b += a
    return bytes([a % 255, b % 255])


def quiet(k):
    return bytes([k % 255, 0]) + bytes([127]) * 64


def db(v):
    return round(20 * np.log10(max(v, 1e-4) / 8388608), 2)


def report(samples, cmd):
    for i, s in samples.items():
        data = decode(s)

        def rms(x):
            return db(np.sqrt(np.mean(x.astype(float) ** 2)))

        body = data[1440:2720]
        log(
            "mic",
            i,
            len(data),
            "8k samples, RMS dBFS pre, on, post, peak",
            rms(data[960:1440]),
            rms(body),
            rms(data[-400:]),
            db(abs(data).max()),
        )
        if cmd.startswith("tone"):
            x = body[240:1040]
            w = np.hanning(800)
            a = abs(np.fft.rfft((x - x.mean()) * w)) * 2 / w.sum()
            harmonics = [100, 200, 300]
            h = [db(a[k]) for k in harmonics]
            signal = [
                round(
                    h[j] - db(np.median(np.r_[a[k - 15 : k - 3], a[k + 4 : k + 16]])), 2
                )
                for j, k in enumerate(harmonics)
            ]
            log("H1-H3 dBFS", h, "margins", signal)
            if signal[0] >= 15 and max(signal[1:]) >= 12 and max(h[1:]) - h[0] > -30:
                raise RuntimeError("Harmonic warning")


def run(ports, cmd, render=quiet, mode="", save=None):
    window()
    audio = {i: p for i, p in ports.items() if i != 3}
    stream = cmd.startswith("play")
    count = 125 * int(cmd.split("-")[1]) if stream else 54
    log("arm", cmd, mode)
    for i, p in audio.items():
        p.timeout = 0.16
        p.write_timeout = 0.03
        p.reset_input_buffer()
        p.write(b"\xff" + (cmd + "\n").encode())
        response = p.readline()
        check(response == b"READY\n", f"Board {i} failed to arm {response!r}")
        p.timeout = 0
    samples = {i: bytearray() for i in audio}
    rx = {i: bytearray() for i in audio}
    blocks = {i: 0 for i in audio}
    ready = time.monotonic()
    epoch = round(time.time() * 1000000)
    seen = {i: ready for i in audio}
    ping = ready + 0.005
    stopping = False
    log("go", cmd, epoch)
    audio[min(audio)].write(b"G")
    while min(blocks.values()) < count:
        window()
        now = time.monotonic()
        if mode and now - ready > 0.215:
            if not stopping and mode == "cut":
                mute(audio)
            stopping = True
        if not stopping and now >= ping:
            for i, p in audio.items():
                if i == 2 or not stream:
                    p.write(b".")
            ping = now + 0.008
        select.select(list(audio.values()), [], [], 0.001)
        for i, p in audio.items():
            if blocks[i] >= count:
                continue
            b = p.read(p.in_waiting)
            if b:
                seen[i] = now
                rx[i] += b
            if now - seen[i] > 0.08 or now - ready > count * 0.008 + 0.3:
                raise RuntimeError(
                    f"Lost audio heartbeat {i}, block {blocks[i]}, {bytes(rx[i][-45:])!r}"
                )
            while len(rx[i]) >= 70 and blocks[i] < count:
                frame = rx[i][:70]
                del rx[i][:70]
                k = blocks[i]
                if (
                    int.from_bytes(frame[:2], "little") != k
                    or checksum(frame[:68]) != frame[68:]
                ):
                    raise RuntimeError(
                        f"Mic stream {i} damaged at {k}, tail {bytes(frame[-44:])!r}"
                    )
                samples[i] += frame[4:68]
                if save:
                    save[i].write(frame[4:68])
                if stream and i == 1 and k < count - 3:
                    out = render(k)
                    check(len(out) == 66 and 255 not in out, "Bad render data")
                    p.write(out + checksum(out))
                blocks[i] += 1
    for i, p in audio.items():
        p.timeout = 0.15
        line = (rx[i] + p.readline()).decode("ascii").strip()
        log(line)
        check(
            line.startswith(f"END 0 {BOARDS[i][0]} {count * 384} "),
            "Board reported a fault",
        )
    check(not mode, "Stop test failed to stop")
    report(samples, cmd)
    return samples, epoch


def zeros(ports):
    for i in (2, 1):
        run({i: ports[i]}, "meter")
    run(ports, "zero")
    for mode in ("cut", "timeout"):
        try:
            run(ports, "zero", mode=mode)
        except RuntimeError as err:
            mute(ports)
            check(
                any(
                    f"END {code} " in str(err)
                    for code in ((3, 4) if mode == "cut" else (2, 3))
                ),
                "Unverified mute",
            )
            log("mute test", mode, str(err))
            time.sleep(0.15)
            identify(ports)
    run(ports, "play-2-2")
    run(ports, "zero")


def drain(uart, inbox, saved):
    # The audio thread stops requesting PCM shortly before the mic tail.
    # Preserve all incoming events up to a finite counter snapshot, even
    # when the mix has finished. Do not feed late arrivals to a new take.
    status = request(uart, "who")
    log("C take end", status)
    match = re.search(r"fail=0 rx=(\d+) over=0 err=0 in=1$", status)
    check(match is not None, "C reported USB loss")
    pending = int(match[1]) - saved
    check(pending >= len(inbox), "Bad USB count")
    result = list(inbox)
    for _ in range(pending - len(result)):
        us, port, msg = request(uart, "read").split()
        result.append([int(us), int(port), *bytes.fromhex(msg)])
    return result


def live(ports):
    import base64
    from collections import deque
    import threading

    run(ports, "zero")
    run(ports, "play-2-2")
    home = PRIVATE / str(round(time.time() * 1000))
    home.mkdir(mode=0o700, parents=True)
    inbox, leds = deque(), deque()
    done = threading.Event()
    errors = []
    saved = 0
    uart = ports[3]
    uart.timeout = 0.32

    def panel():
        try:
            while not done.is_set():
                window()
                changed = {}
                while leds:
                    for m in leds.popleft():
                        changed[m[1]] = m
                if changed:
                    lights(uart, list(changed.values()))
                for _ in range(16):
                    line = request(uart, "read")
                    if line == "-":
                        break
                    us, port, msg = line.split()
                    event = [int(us), int(port), *bytes.fromhex(msg)]
                    inbox.append(event)
                done.wait(0.0015)
        except Exception as e:
            errors.append(e)

    with (
        subprocess.Popen(
            ["node", LAB / "hardware/mix.cjs", home / "mix.raw"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
        ) as app,
        (home / "timeline.jsonl").open("x") as timeline,
    ):
        check(app.stdout.readline() == "READY\n", "Mixer not ready")

        def step(k):
            nonlocal saved
            if errors:
                raise errors[0]
            batch = [inbox.popleft() for i in range(len(inbox))]
            print(json.dumps([e[1:] for e in batch]), file=app.stdin, flush=True)
            if not select.select([app.stdout], [], [], 0.023)[0]:
                raise TimeoutError("Mixer stalled")
            v = json.loads(app.stdout.readline())
            check(not v["dropped"], "Event lost")
            pcm = base64.b64decode(v.pop("pcm"))
            if batch or v["feedback"] or v["attack"]:
                print(
                    json.dumps(
                        dict(k=k, time=round(time.time() * 1e6), received=batch, **v)
                    ),
                    file=timeline,
                    flush=True,
                )
            if v["feedback"]:
                leds.append(v["feedback"])
            saved += len(batch)
            if batch:
                log(
                    "input",
                    len(batch),
                    v["page"],
                    "K8",
                    v["master"],
                    "playing",
                    v["playing"],
                )
            return (
                bytes([k % 255, min(126, v["master"]) + 127 * int(v["attack"])]) + pcm
            )

        log("C listening", request(uart, "listen"), request(uart, "who"))
        worker = threading.Thread(target=panel, daemon=True)
        worker.start()
        try:
            log("TAKE", home.name, "45 seconds, K8 Main")
            with ExitStack() as capture:
                save = {
                    i: capture.enter_context((home / f"mic{i}.raw").open("xb"))
                    for i in [1, 2]
                }
                samples, epoch = run(ports, "play-45-45", step, save=save)
        finally:
            done.set()
            worker.join(timeout=1)
            app.stdin.close()
        if errors:
            raise errors[0]
        check(not worker.is_alive(), "Input worker failed to stop")
        tail = drain(uart, inbox, saved)
        print(
            json.dumps(dict(startUs=epoch, tail=tail, time=round(time.time() * 1e6))),
            file=timeline,
            flush=True,
        )
        log(
            "recorded MIDI",
            saved + len(tail),
            "including",
            len(tail),
            "after the last render block",
        )
    for i, buf in samples.items():
        check((home / f"mic{i}.raw").read_bytes() == buf, "Capture write mismatch")
    run(ports, "zero")
    log("recorded", home.name)


def main():
    cmd = sys.argv[1]
    os.umask(0o077)
    with boards(cmd == "live") as ports:
        if cmd == "checks":
            zeros(ports)
        elif cmd in ("72", "68", "64", "60"):
            run(ports, "zero")
            time.sleep(0.22)
            run(ports, "tone-" + cmd + "-" + cmd)
            time.sleep(0.22)
            run(ports, "zero")
        elif cmd == "live":
            live(ports)
        else:
            raise ValueError("Unknown take")


if __name__ == "__main__":
    main()
