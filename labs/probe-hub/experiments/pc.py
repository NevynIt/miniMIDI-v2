"""Send a bounded, silent USB MIDI phrase only to lab A's disposable echo image."""

from pathlib import Path
import os, select, time, sys, serial
from bench import BOARDS
from link import check


def devices():
    root = Path("/sys/bus/usb/devices/5-1").resolve(strict=True)
    check(
        [
            (root / key).read_text().strip()
            for key in ["idVendor", "idProduct", "serial"]
        ]
        == ["cafe", "40b1", BOARDS[1][2]],
        "Not A's echo image",
    )

    def find(kind, mask, where):
        matches = [
            Path(where) / p.name
            for p in (Path("/sys/class") / kind).glob(mask)
            if root in (p / "device").resolve().parents
        ]
        check(len(matches) == 1, "Ambiguous endpoint")
        return matches[0]

    return find("tty", "ttyACM*", "/dev/lab-serial"), find(
        "sound", "midiC*D*", "/dev/snd"
    )


def test(n):
    tty, midi = devices()
    with serial.Serial(
        str(tty), 115200, exclusive=True, timeout=1, write_timeout=0.5
    ) as p:
        p.write(b"?")
        check(
            p.readline().strip() == b"YD role=A id=0 uid=" + BOARDS[1][2].encode(),
            "Status mismatch",
        )
        times = []
        fd = os.open(midi, os.O_NONBLOCK | os.O_RDWR)
        try:
            check((tty, midi) == devices(), "USB identity changed")
            for i in range(n):
                note = 45 + i % 36
                phrase = bytes([0x90, note, 85, 0xB0, 1, i % 128, 0x80, note, 0])
                t = time.perf_counter()
                check(os.write(fd, phrase) == len(phrase), "Short write")
                buf = bytearray()
                while len(buf) < len(phrase) and time.perf_counter() - t < 0.5:
                    if select.select([fd], [], [], 0.2)[0]:
                        buf += os.read(fd, 256)
                check(buf == phrase, f"Bad MIDI echo {i} {buf.hex()}")
                times.append((time.perf_counter() - t) * 1000)
        finally:
            os.close(fd)
    times.sort()
    print(
        f"USB A {tty.name} {midi.name} CDC verified. {n} phrases, {3*n} events. ms p50={times[n//2]:.3f} p99={times[(99*n+99)//100-1]:.3f} worst={times[-1]:.3f}"
    )


if __name__ == "__main__":
    test(int(sys.argv[1]))
