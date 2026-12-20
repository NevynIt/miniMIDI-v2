"""Sixteen-bit data sync and separate, actively driven timing diagnostics."""

import sys
import long as sweep
from long import t, bench, need, ABC, ROUND, CLAIM, QUALIFY, check_stats, wait_stream

sys.path.insert(0, str(t.ROOT / "r71"))
import decode as scope

SESSION = "R81D"
IMAGE = "8be8bb2541ffd4765ccfa23942ea7781a66231c83a3833b654320a9319b20700"
OUT = t.OUT / "dense"
t.LAYOUTS.update({7: (4, (6, 4, 4), 4), 8: (4, (2, 6, 6), 4), 9: (0, (5, 5, 5), 0)})
MARKERS = ["SP0854", "SP0855", "SP0856"]
PILOT = MARKERS + ["SP0907", "SP0918", "SP0929"]
SPLIT = MARKERS + ["SP1006", "SP1007", "SP1018", "SP1029", "SP1039"]
REPRO = ["SP1118", "SP1138", "SP1158"]
SHARED = ["GP1107", "GP1118", "GP1126", "GP1139", "GP1149", "GP1159", "GP1169"]


def markers(case, stats, blobs):
    findings = {}
    scheduled = {b: [] for b in ABC}
    for i in range(12):
        for off, width, b, v in t.fields(case, i):
            scheduled[b].extend(range(256 * i + off, 256 * i + off + width))
    for board in ABC:
        local, _ = t.judge.validate(board, blobs[board], stats[board], 3072)
        pins = scope.unpack(local[:25600])
        # FS and BCLK reach the input synchronizers independently. On A
        # the very first FS can be visible one tick before BCLK falls.
        lead = int(pins[0] & 55 == 48 and pins[1] & 55 == 32)
        pins = pins[lead:]
        low, rate = scope.clock(pins, "g0", True)
        spans = []
        for j, b in enumerate(ABC):
            start = scope.edges(pins, 1 << j, True)
            end = scope.edges(pins, 1 << j, False)
            need(
                len(start) == len(end) == len(scheduled[b]),
                f"{board} marker count on {b} {len(start)} {len(end)}",
            )
            for pos, on, off in zip(scheduled[b], start, end):
                need(
                    0 <= on - low[pos] <= 10 and 2 <= off - on <= 8,
                    f"{board} {b} pulse at {pos} offset {on-low[pos]}, width {off-on}",
                )
                spans.append((pos, b, on, off))
        spans.sort()
        handoffs = []
        pulses = []
        for a, b in zip(spans, spans[1:]):
            if a[1] != b[1]:
                handoffs.append((a[1] + b[1], b[0], b[2] - a[3]))
                pulses.append([a[2] + lead, a[3] + lead, b[2] + lead, b[3] + lead])
        need(
            len(handoffs) == 35 and len({d for d, _, _ in handoffs}) == 6,
            "marker handoff count",
        )
        # A pair of independently sampled edges can move by two ticks.
        need(min(v for _, _, v in handoffs) > 2, f"{board} unresolved command spacing")
        findings[board] = dict(
            lead=lead,
            enabled=len(spans),
            rate=rate,
            handoffs=handoffs,
            pulses=pulses,
            minimum=min(v for _, _, v in handoffs),
        )
    return dict(bits=3072, boards=findings)


def phase_result(case, phase, stats, blobs):
    if case.startswith("SP085") and phase == 3:
        return markers(case, stats, blobs)
    return sweep.phase_result(case, phase, stats, blobs)


if __name__ == "__main__":
    spec = sys.modules[__name__]
    if (
        len(sys.argv) == 4
        and sys.argv[1:3] == ["--assigned", CLAIM]
        and sys.argv[3] in ("split", "isolated", "bounded", "repro")
    ):
        if sys.argv[3] == "repro":
            spec.SPLIT = REPRO
            bench.main("split", spec)
        else:
            bench.main(sys.argv[3], spec)
    else:
        print("Offline", bench.image(spec)[2], SPLIT, QUALIFY, SHARED)
