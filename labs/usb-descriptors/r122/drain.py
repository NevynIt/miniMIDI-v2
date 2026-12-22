"""Between takes only. Read one verified R143 RawMIDI input, never write MIDI."""
import argparse
import ctypes as c
import errno
import os
from pathlib import Path
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "r127"))
from take import STOP, require, resolve

SND_RAWMIDI_NONBLOCK = 0x0002


def guard():
    for path in (STOP, STOP.with_name("SILENT")):
        require(not os.path.lexists(path), path.name)


def verify(data):
    # Allow only the old safety fence, or the remaining suffix if DONE
    # arrived while the preceding client was reading it. Never eat notes.
    cleanup = bytes.fromhex("b0 40 00 b0 7b 00 b0 78 00")
    require(data in (b"", cleanup, cleanup[3:], cleanup[6:]), "unexpected pending MIDI")


def drain(root, role, port):
    guard()
    _, card = resolve(role, port, root=root)
    alsa = c.CDLL("libasound.so.2")
    handle = c.c_void_p()
    name = f"hw:{card},0,0".encode()
    require(alsa.snd_rawmidi_open(c.byref(handle), None, name, SND_RAWMIDI_NONBLOCK) == 0,
            "input busy")
    try:
        require(resolve(role, port, root=root)[1] == card, "changed device")
        data = bytearray()
        buf = c.create_string_buffer(64)
        end = time.monotonic() + 0.050
        while time.monotonic() < end:
            guard()
            n = alsa.snd_rawmidi_read(handle, buf, len(buf))
            require(n >= 0 or n == -errno.EAGAIN, "read error")
            if n > 0:
                data.extend(buf.raw[:n])
                require(len(data) <= 9, "unexpected MIDI burst")
            time.sleep(.001)
        print(role, "prior safety bytes", data.hex() or "none", flush=True)
        verify(bytes(data))
    finally:
        alsa.snd_rawmidi_close(handle)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kit", type=Path)
    parser.add_argument("role", choices=("A", "C"))
    parser.add_argument("port")
    args = parser.parse_args()
    drain(args.kit / "build/r127", args.role, args.port)
