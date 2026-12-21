"""Publish into the existing static simulator asset. Does not contact a server."""

from pathlib import Path
from urllib.parse import quote
import csv
import sys

lab = Path(__file__).resolve().parents[1]
src = lab / "r74/page"
target = lab / "web/simulator.html"
text = target.read_text()
begin, end = "<!-- R74 begin -->", "<!-- R74 end -->"
assert text.count(begin) == text.count(end) == 1
before, after = text.split(begin)[0], text.split(end)[1]
cable = (lab / "r74/connectors.csv").read_text()
matrix = ""
for row in list(csv.reader(cable.splitlines()))[1:]:
    cells = ["P" + row[0]] + ["GP" + p for p in row[1:5]] + [row[5]]
    matrix += "<tr>" + "".join("<td>" + cell + "</td>" for cell in cells) + "</tr>\n"
layout = (src / "layout.html").read_text().replace('id="matrix">', 'id="matrix">' + matrix)
layout = layout.replace(
    'id="csv"', 'id="csv" href="data:text/csv;charset=utf-8,' + quote(cable) + '"'
)
css = (src / "style.css").read_text()
wasm = (lab / "build/r74/rig.js").read_text()
view = (src / "view.js").read_text()
assert "</script" not in (wasm + view).lower()
block = f"""
<template id="four-template"><style>
{css}</style>
{layout}</template><div id="r74"></div>
<script>
{wasm}
{view}</script>
"""
built = before + begin + "\n".join(line.rstrip() for line in block.split("\n")) + end + after
if "--check" in sys.argv:
    if built != text:
        raise ValueError("Rebuild simulator.html with r74/page.py")
else:
    target.write_text(built)
