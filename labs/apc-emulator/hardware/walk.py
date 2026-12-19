"""Steady light recheck. Same fresh-frame procedure, no microphone or speaker."""

import json
import subprocess
import time
import sys
import numpy as np
from camera import pair, measure
from fixture import session, request, lights, log, BUILD, LAB
from observe import record, check_stop


def spot(im, baseline, red):
    # Find the median of the bright central patch. Work with differences
    # because saturation at the centre of an isolated lamp can look white.
    diff = im - baseline
    g = diff[:, :, 0 if red else 1]
    g = g.reshape(240, 2, 320, 2).mean(axis=(1, 3))
    hot = g > max(42, float(g.max()) * 0.70)
    y, x = np.where(hot)
    if len(x) < 6:
        return []
    x, y = int(np.median(x)) * 2 + 1, int(np.median(y)) * 2 + 1
    return [x, y, int(g.max()), len(np.where(hot)[0])]


def main():
    clear = "--clear" in sys.argv
    subprocess.run(
        ["node", LAB / "hardware/walk.cjs"] + (["--clear"] if clear else []), check=True
    )
    trace = json.loads(
        (LAB / ("fixtures/clear.json" if clear else "fixtures/walk.json")).read_text()
    )
    stem = str(round(time.time() * 1000))
    log("walk", stem)
    baseline = None
    with session() as uart, (BUILD / (stem + "-walk.jsonl")).open("x") as f:
        for step in trace["frames"]:
            check_stop()
            t = lights(uart, step["messages"])
            status = request(uart, "who")
            shots = pair(t)
            if baseline is None:
                baseline = sum(im for _, _, im in shots) / 2
            name = step["name"]
            row = dict(name=name, ack=round(t * 1000), status=status, samples=[])
            for tm, age, im in shots:
                reading = dict(time=round(tm * 1000), age=age)
                if name.startswith("single"):
                    n = step["expected"][0]
                    reading["spot"] = spot(
                        im, baseline, n not in (82, 83, 84, 85, 86, 91)
                    )
                else:
                    core = measure(im, baseline)["core"]
                    reading["red"] = [v[0] for v in core[17:20]]
                    if clear:
                        reading["spot"] = spot(im, baseline, True)
                        reading["rgb"] = core[17:20]
                    reading["max"] = max(map(max, core))
                row["samples"].append(reading)
            log(name, step["expected"], row["samples"][-1])
            record(f, **row)


if __name__ == "__main__":
    main()
