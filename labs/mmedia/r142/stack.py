"""Sum GCC direct-call frames in the linked offline test configurations."""
import pathlib
import re
import sys
from collections import defaultdict


def report(path):
    sizes = {}
    calls = defaultdict(set)
    for graph in path.rglob("*.ci"):
        for line in graph.read_text().splitlines():
            node = re.match(r'node: \{ title: "([^"]+)" .*?\\n(\d+) bytes \(([^)]+)\)', line)
            if node:
                name, size, kind = node.groups()
                assert kind == "static" or "bounded" in kind, line
                sizes[name] = int(size)
            edge = re.match(r'edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"', line)
            if edge:
                calls[edge[1]].add(edge[2])

    def peak(fn, chain=()):
        if fn in chain:
            raise RuntimeError("recursive frame " + fn)
        return sizes.get(fn, 0) + max((peak(next_fn, chain+(fn,)) for next_fn in calls[fn]), default=0)

    assert "main" in sizes
    # GCC may inline the selected command into main. Include main once.
    extra = max((peak(f) for f in calls["main"] if "4r142" in f), default=0)
    print(path.parents[1].name, path.stem, "main", sizes["main"],
          "prepare path", sizes["main"] + extra if extra else "-")


for board in ["pico", "r9_weact"]:
    for variant in ["player", "writer", "enabled", "selected"]:
        report(pathlib.Path(sys.argv[1]) / board / "CMakeFiles" / (variant + ".dir"))
