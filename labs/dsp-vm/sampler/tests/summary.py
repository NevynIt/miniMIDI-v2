"""Tabulate only musical statistics from A, omitting all file and card metadata."""

import statistics
import sys
import collections

for path in sys.argv[1:]:
    table = collections.defaultdict(list)
    for line in open(path):
        fields = line.split()
        if fields[:1] == ["play"]:
            table[tuple(fields[1:7])].append(dict(v.split("=") for v in fields[8:]))
    print(
        "bank key keys blocks flags pages n | firstUs(min med max) medPrep maxRender maxSD starvedBlocks late clips distinctAudio"
    )
    for args, rows in sorted(table.items()):

        def values(name):
            return [int(r[name]) for r in rows]

        first = values("first")
        print(
            *args,
            len(rows),
            "|",
            min(first),
            int(statistics.median(first)),
            max(first),
            int(statistics.median(values("pre"))),
            max(values("max")),
            max(values("longest")),
            sum(values("gaps")),
            sum(values("late")),
            sum(values("clips")),
            len(set(r["pcm"] for r in rows)),
        )
