"""Line-based CDC protocol and discovery of the composite board."""

import fcntl
import json
import os
import select
import sys
import termios
import time
import tty
from pathlib import Path


def discover():
    for path in Path("/sys/bus/usb/devices").glob("*"):
        try:
            if (path / "idVendor").read_text().strip() != "cafe" or (
                path / "idProduct"
            ).read_text().strip() not in ("4054", "4052"):
                continue
            port = path.name
            acm = next((path.parent / (port + ":1.3") / "tty").glob("ttyACM*")).name
            card = next((path.parent / (port + ":1.0") / "sound").glob("card*")).name[4:]
            ttyfile = next(
                str(p / acm) for p in (Path("/dev/lab-serial"), Path("/dev")) if (p / acm).exists()
            )
            return {
                "port": port,
                "pcm": "hw:" + card + ",0",
                "tty": ttyfile,
                "product": (path / "product").read_text().strip(),
                "serial": (path / "serial").read_text().strip(),
            }
        except (OSError, StopIteration):
            continue
    raise OSError("No miniMIDI lab board with ALSA and CDC on the selected USB ports")


class Console:
    def __init__(self):
        self.board = discover()
        self.fd = os.open(self.board["tty"], os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            fcntl.flock(self.fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            tty.setraw(self.fd)
            termios.tcflush(self.fd, termios.TCIOFLUSH)
        except termios.error as exc:
            os.close(self.fd)
            raise OSError("CDC disconnected, reconnect after USB enumeration") from exc
        except Exception:
            os.close(self.fd)
            raise

    def __enter__(self):
        return self

    def __exit__(self, *args):
        os.close(self.fd)

    def send(self, cmd):
        os.write(self.fd, (cmd + "\n").encode())
        end = time.monotonic() + 2
        data = b""
        while b"\n" not in data:
            left = end - time.monotonic()
            if left <= 0 or not select.select([self.fd], [], [], left)[0]:
                raise TimeoutError("No CDC reply to " + cmd)
            chunk = os.read(self.fd, 2048)
            if not chunk:
                raise OSError("CDC disconnected")
            data += chunk
        result = data.strip().decode()
        if result == "ERR":
            raise ValueError("Refused command: " + cmd)
        return json.loads(result) if cmd == "status" else result


if __name__ == "__main__":
    with Console() as c:
        print(c.board)
        for cmd in sys.argv[1:] or ["status"]:
            print(c.send(cmd))
