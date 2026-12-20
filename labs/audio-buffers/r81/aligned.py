"""One comparison phase for both RX and TX. The earlier listener is passive."""

import sys
import dense
from dense import t, bench, need, ABC, ROUND, CLAIM, QUALIFY, wait_stream

SESSION = "R81A"
IMAGE = "d9133a30b11d9c136a55c8d9dc015d3642afe71a49a55558bb70d9dbc684e005"
OUT = t.OUT / "aligned"
INITIAL = dense.SPLIT + ["SP1048", "SP1058"]
SPLIT = dense.MARKERS + ["SP1018", "SP1029", "SP1039"]
SHARED = [
    "GP1107",
    "GP1118",
    "GP1128",
    "GP1138",
    "GP1158",
    "GP1166",
    "GP1179",
    "GP1189",
    "GP1199",
    "GP1209",
]


def phase_result(case, phase, stats, blobs):
    if case.startswith("I") and case[2] == "P":
        # The APB pad read has no clock channel. The separate rate pilot
        # on this exact binary measured 2.8414 samples per wire bit.
        result = t.judge.phase_result(case, phase, stats, blobs, pad_rates=(2.80, 2.88))
        groups = result["boards"][case[1]]["groups"]
        for (start, end, n), first in zip(groups, [64, 384, 704]):
            # Also check absolute positions against the calibration, without
            # deriving either position from this shot's pulse spacing.
            need(
                abs(start / 2.84 - 8 - first) < 5
                and abs(end / 2.84 - 8 - first - 32) < 5,
                f"{case} absolute pad window {start}..{end}",
            )
        return result
    return dense.phase_result(case, phase, stats, blobs)


def check_stats(case, phase, stats):
    dense.check_stats(case, phase, stats)
    if phase == 3 and dense.sweep.duration(case):
        for b in ABC:
            v = stats[b]["load"]
            need(
                v["sampled"] == (0 if b == "A" else v["frames"]),
                "missing early observations",
            )
            need(v["early"] <= v["sampled"], "early count")
            if v["early"]:
                need(
                    v["at"] < v["sampled"] and v["old"] != v["expect"], "earlier sample"
                )
                first = next(t.fields(case, v["at"], True))
                need(v["expect"] == first[3], "early expected number")


if __name__ == "__main__":
    spec = sys.modules[__name__]
    if (
        len(sys.argv) == 4
        and sys.argv[1:3] == ["--assigned", CLAIM]
        and sys.argv[3] in ("split", "isolated", "bounded")
    ):
        bench.main(sys.argv[3], spec)
    else:
        print("Offline", bench.image(spec)[2], SPLIT, QUALIFY, SHARED)
