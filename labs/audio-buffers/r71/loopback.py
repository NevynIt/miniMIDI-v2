"""Simulated UART and SRAM for the planned runner. No probe imports."""

from contextlib import nullcontext
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import decode
import run
import synthetic


def test_shot(folder, cmd, broken=False):
    meta, raw = synthetic.generate(cmd)
    armed = []
    idle = []

    class Port:
        def __init__(self, b):
            self.b = b

        def write(self, line):
            if line == b"info\n":
                self.response = f"R71 idle {self.b} {self.b}-test hz=120000000"
            elif line == cmd.encode() + b"\n":
                armed.append(self.b)
                self.response = "ARM"
            elif line == b"stats\n":
                self.response = f"R71 {self.b} {cmd} " + " ".join(
                    f"{k}={v}" for k, v in meta["boards"][self.b].items()
                )
                if broken and self.b == "B":
                    self.response = "REJECT"
            else:
                assert line == b"!"
                idle.append(self.b)
                self.response = "IDLE"

        def read_until(self, size):
            data = self.response.encode() + b"\n"
            assert len(data) <= size
            return data

    class Dump:
        def __init__(self, d, fd, timeout, i):
            self.b = decode.ABC[i - 1]

        def owned(self):
            return nullcontext(self)

        def call(self, line):
            assert idle == list("ABC")
            op, name, address, count = line.split()
            assert (op, address, int(count)) == (
                "dump_image",
                "0x20000000",
                decode.SIZE,
            )
            Path(name).write_bytes(raw[self.b])

    fake = SimpleNamespace(
        BOARDS={i + 1: (b, 0, b + "-test") for i, b in enumerate(decode.ABC)},
        identity=lambda *args: None,
        bridge=lambda d, c, i: nullcontext(Port(decode.ABC[i - 1])),
        target=SimpleNamespace(Route=Dump),
    )
    try:
        r = run.snapshot(fake, None, None, folder, 0x20000000, cmd, source="synthetic")
        assert (
            not broken
            and r == decode.read(folder)
            and r["source"] == "synthetic"
            and r["status"] == "decoded"
        )
    except RuntimeError as err:
        assert broken and str(err) == "REJECT"
    assert armed == list("CBA") and idle == list("ABC")


if __name__ == "__main__":
    with TemporaryDirectory(dir=synthetic.OUT) as tmp:
        for cmd in run.plan("CBA", ["missed", "exact", "aligned", "g32"], False):
            test_shot(Path(tmp) / cmd, cmd)
        test_shot(Path(tmp) / "interrupted", "71AB01exact", True)
    print("12 simulated captures + interrupted report released in order")
