"""Import handoffs without making sibling worktrees build dependencies."""

import argparse
import shutil
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("worktrees", type=Path)
args = parser.parse_args()
here = Path(__file__).resolve().parent
for lab, tab in [
    ("dsp-vm", "synth"),
    ("sequencer", "sequencer"),
    ("patchbay", "patchbay"),
    ("lua-runtime", "lua"),
]:
    folder = args.worktrees / lab / "labs" / lab / "ensemble"
    shutil.copyfile(folder / "page.html", here / "pages" / (tab + ".html"))
    print(tab, (folder / "page.html").stat().st_size)
    if lab == "sequencer":
        shutil.copyfile(folder / "editor.hpp", here / "editor.hpp")
    if lab == "lua-runtime":
        shutil.copyfile(folder / "show.lua", here / "pages/SHOW.LUA")
