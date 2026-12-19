"""Replay a portable browser trace on the assigned mk2. Store text only."""

import argparse
import json
import select
import subprocess
import time

from camera import fresh, measure, pair, peaks
from fixture import BUILD, LAB, STOP, lights, log, request, session

BROWSER = LAB / "hardware/browser.cjs"
TRACE = LAB / "fixtures/hardware.json"


def record(file, **data):
    print(json.dumps(data, separators=(",", ":")), file=file, flush=True)


def check_stop():
    if STOP.exists():
        raise InterruptedError("R20 stop requested")


def observe(uart, file, frames):
    baseline = None
    for frame in frames:
        check_stop()
        name = frame["name"]
        ack = lights(uart, frame["messages"])
        state = request(uart, "who")
        log(name, len(frame["messages"]), state)
        shots = pair(ack)
        if baseline is None:
            baseline = sum(im for _, _, im in shots) / 2
        readings = []
        for stamp, age, im in shots:
            result = measure(im, baseline)
            if name.startswith("lamps-"):
                result["peaks"] = peaks(im, baseline)
            readings.append(dict(time=round(stamp * 1000), age=age, **result))
        record(
            file, name=name, ack=round(ack * 1000), status=state, observations=readings
        )


def process(app, **data):
    print(json.dumps(data), file=app.stdin, flush=True)
    if not select.select([app.stdout], [], [], 3)[0]:
        raise TimeoutError("Browser timeout")
    result = json.loads(app.stdout.readline())
    if result["dropped"]:
        raise RuntimeError("Surface dropped events")
    return result


def perform(uart, file, seconds):
    # There is no input injector in this loop. Each event comes from EP 81.
    with subprocess.Popen(
        ["node", BROWSER, "--live"],
        text=True,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
    ) as app:
        try:
            v = process(app, redraw=True)
            lights(uart, v["feedback"])
            log("listen", request(uart, "listen"), request(uart, "who"))
            start = previous = time.monotonic()
            log("READY", v["page"], seconds, "s")
            record(file, start=round(time.time() * 1000), seconds=seconds, **v)
            while time.monotonic() - start < seconds:
                check_stop()
                received = []
                for _ in range(24):
                    line = request(uart, "read")
                    if line == "-":
                        break
                    us, port, data = line.split()
                    received.append([int(us), int(port), *bytes.fromhex(data)])
                now = time.monotonic()
                if not received and now - previous < 0.025:
                    time.sleep(0.005)
                    continue
                blocks = max(1, min(100, round((now - previous) * 750)))
                previous = now
                v = process(app, inputs=[r[1:] for r in received], blocks=blocks)
                if v["feedback"]:
                    lights(uart, v["feedback"])
                if received or v["feedback"]:
                    record(file, time=round(time.time() * 1000), received=received, **v)
                if received:
                    log("physical", received, v["page"], v["actions"])
            log("end listen", request(uart, "who"))
        finally:
            app.stdin.close()
    # Check that the display is clear before handing C back.
    log("off", request(uart, "off"))
    ack = time.time()
    for stamp, age, im in pair(ack):
        log("end frame", round(stamp * 1000), age, "ms old")
        record(file, end=round(stamp * 1000), age=age)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--listen", type=int, default=0, choices=range(301), metavar="0..300"
    )
    parser.add_argument("--live-only", action="store_true")
    args = parser.parse_args()
    if args.live_only and not args.listen:
        parser.error("Choose a bounded --listen window")
    subprocess.run(["node", BROWSER], check=True)
    trace = json.loads(TRACE.read_text())
    if trace["portId"] != 1 or trace["model"] != "APC Key 25 mk2":
        raise RuntimeError("Unexpected device")
    first = fresh(time.time())
    fresh(first[0])
    stem = str(round(time.time() * 1000))
    log("run", stem)
    with session() as uart:
        if not args.live_only:
            with (BUILD / (stem + "-feedback.jsonl")).open("x") as f:
                observe(uart, f, trace["frames"])
        if args.listen:
            with (BUILD / (stem + "-input.jsonl")).open("x") as f:
                perform(uart, f, args.listen)


if __name__ == "__main__":
    main()
