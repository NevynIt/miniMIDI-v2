"""Hold a real sender CPU during the flight, reset it after a clock stop, rejoin.

Use the same guarded SRAM launcher and single image as the regular matrix.
"""

import argparse
import contextlib
from pathlib import Path
import struct
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "r71"))
import run
from decode import ABC, SIZE, assignment


class Interruption:
    def __init__(self, cmd, reset):
        _, x, y, test = assignment(cmd)
        # A starts clocks. Halt only a non-clock sender before FS. After
        # a deliberate stop we can reset Y even when it also supplies BCLK.
        self.board = y if reset or y != "A" else x
        self.slot = ABC.index(self.board) + 1
        self.reset = reset
        run.require(
            (reset or self.slot in (2, 3)) and reset == (test in ("low", "high")), cmd
        )
        self.record = dict(board=self.board, kind="reset" if reset else "halt")
        self.pad = 0x40014000 + 8 * (3 + self.slot)

    def read(self, folder, keys):
        for key in keys:
            (self.record[key],) = struct.unpack("<I", (folder / key).read_bytes())
        print(self.record)

    @contextlib.contextmanager
    def during(self, g, d, fd, folder):
        if self.reset:
            yield
            return
        # DHCSR.S_HALT, DMA trigger remaining, capture remaining, actual pad OE.
        regs = dict(core=0xE000EDF0, trigger=0x50000048, left=0x50000008, pad=self.pad)

        def sample(tag):
            return "; ".join(
                f"dump_image {folder / (tag+k)} {a:#x} 4" for k, a in regs.items()
            )

        with g.target.Route(d, fd, 8, self.slot).owned() as r:
            r.call("halt; wait_halt 400; " + sample("pre"))
            try:
                yield
            finally:
                r.call("wait_halt 400; " + sample("post") + "; resume")
        self.read(folder, [tag + k for tag in ("pre", "post") for k in regs])
        v = self.record
        run.require(all(v[t + "core"] & 0x20000 for t in ("pre", "post")), v)
        run.require(
            v["pretrigger"] == 1 and not v["posttrigger"] and not v["postleft"], v
        )
        run.require(not (v["prepad"] | v["postpad"]) & 0x2000, v)
        time.sleep(0.01)

    def after(self, g, d, fd, folder, addr, ports):
        if not self.reset:
            return

        def sample(tag):
            return f"dump_image {folder / tag} {self.pad:#x} 4"

        run.gate()
        with g.target.Route(d, fd, 8, self.slot).owned() as r:
            r.call(
                sample("before")
                + "; halt; wait_halt 400; "
                + f"dump_image {folder / self.board} {addr:#x} {SIZE}; "
                + "sleep 20; "
                + sample("held")
            )
            run.gate()
            ports.pop(self.slot)  # Do not send a command to the workbench after reset.
            r.call(g.target.WATCHDOG)
            time.sleep(0.18)
            r.call(sample("after"))
        self.read(folder, ("before", "held", "after"))
        run.require(
            not any(self.record[k] & 0x2000 for k in ("before", "held", "after")),
            self.record,
        )

    def restore(self, g, d, fd, binary, uid):
        if self.reset:
            time.sleep(4.5 if self.slot == 3 else 0.6)
            run.gate()
            with g.Control(d, 2) as c:
                g.identity(d, c, self.slot)
            with tempfile.TemporaryDirectory() as name:
                g.verify(d, fd, self.slot, Path(name))
            run.gate()
            g.launch(d, fd, self.slot, binary, uid)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--r72", metavar="CLAIM")
    p.add_argument("--reverse", action="store_true")
    args = p.parse_args()
    modes = ["aligned", "missing", "high" if args.reverse else "low", "aligned"]
    cmds = run.plan("CBA", modes, args.reverse)
    faults = {}
    for i, cmd in enumerate(cmds):
        if i % 4 != 3:
            faults[cmd] = Interruption(cmd, i % 4 == 2)
        print(cmd, faults[cmd].record if cmd in faults else "fresh arm after reset")
    if args.r72:
        run.physical(args.r72, cmds, run.image(), faults=faults)
