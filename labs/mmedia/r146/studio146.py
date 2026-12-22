#!/usr/bin/env python3
"""Linux destination helper for Studio146. No settings or media writes."""
import argparse
import array
import ctypes as ct
import errno
import os
from pathlib import Path
import select
import signal
import subprocess
import termios
import time
import tty
from contextlib import ExitStack


def check(ok, text):
    if not ok:
        raise RuntimeError(text)


def identify(card, expected):
    root = Path(f"/sys/class/sound/card{card}/device").resolve(strict=True)
    for dev in [root, *root.parents]:
        if (dev / "idVendor").is_file():
            ids = tuple((dev / name).read_text().strip().lower()
                        for name in ("idVendor", "idProduct"))
            check(ids == expected, f"Wrong USB card {card}")
            return dev
    raise RuntimeError(f"No USB device for card {card}")


def console(stack, card):
    dev = identify(card, ("cafe", "4052"))
    ports = list(dev.glob("*:1.3/tty/ttyACM*"))
    check(len(ports) == 1, "Expected one Studio serial port")
    path = Path("/dev") / ports[0].name
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    stack.callback(os.close, fd)
    check(os.fstat(fd).st_rdev == os.makedev(*map(int, (ports[0] / "dev").read_text().split(":"))),
          "Serial node changed")
    old = termios.tcgetattr(fd)
    stack.callback(termios.tcsetattr, fd, termios.TCSANOW, old)
    tty.setraw(fd)
    time.sleep(.15)
    termios.tcflush(fd, termios.TCIFLUSH)

    def send(line):
        data = (line + "\n").encode()
        check(os.write(fd, data) == len(data), "Serial write interrupted")
        deadline = time.monotonic() + (45 if line == "open" else 3)
        result = bytearray()
        while time.monotonic() < deadline:
            if select.select([fd], [], [], .1)[0]:
                part = os.read(fd, 512)
                check(part, "Studio disconnected")
                result.extend(part)
                if b"\n" in result:
                    text = result.split(b"\n")[0].decode("ascii").strip()
                    check(not text.startswith("ERR"), text)
                    return text
        raise RuntimeError("No serial reply. Close other Studio clients.")

    check(send("id").endswith("build=Studio146"), "Expected Studio146")
    return send


class Raw:
    def __init__(self, stack, card, port, read, write):
        self.lib = ct.CDLL("libasound.so.2")
        self.lib.snd_rawmidi_read.restype = ct.c_ssize_t
        self.lib.snd_rawmidi_write.restype = ct.c_ssize_t
        self.rx, self.tx = ct.c_void_p(), ct.c_void_p()
        address = f"hw:{card},0,{port}".encode()
        ret = self.lib.snd_rawmidi_open(ct.byref(self.rx) if read else None,
                                       ct.byref(self.tx) if write else None,
                                       address, 1)
        check(ret >= 0, f"Cannot open MIDI {address.decode()}. Close other apps.")
        for handle in (self.rx, self.tx):
            if handle.value:
                stack.callback(self.lib.snd_rawmidi_close, handle)
        self.pending = b""

    def forward(self, dest):
        buf = ct.create_string_buffer(256)
        n = self.lib.snd_rawmidi_read(self.rx, buf, ct.c_size_t(len(buf)))
        if n > 0:
            self.pending += buf.raw[:n]
        else:
            check(n in (0, -errno.EAGAIN), "MIDI input disconnected")
        check(len(self.pending) <= 4096, "MIDI output stalled")
        if self.pending:
            n = self.lib.snd_rawmidi_write(dest.tx, self.pending, ct.c_size_t(len(self.pending)))
            check(n > 0 or n == -errno.EAGAIN, "MIDI output disconnected")
            if n > 0:
                self.pending = self.pending[n:]


def bridge(stack, send, studio, apc):
    identify(apc, ("09e8", "004e"))
    keys = Raw(stack, apc, 0, True, False)
    panel = Raw(stack, apc, 1, True, True)
    a = Raw(stack, studio, 0, False, True)
    b = Raw(stack, studio, 1, True, True)
    check(send("apc bridge") == "OK", "Cannot start bridge")
    print("Keys → A, panel ↔ B. Shift + Stop for Panic. Ctrl+C to close.", flush=True)
    while True:
        keys.forward(a)
        panel.forward(b)
        b.forward(panel)
        time.sleep(.001)


def digital_test(stack, card, send, cable):
    device = f"hw:{card},0"
    rec = stack.enter_context(subprocess.Popen(
        ["arecord", "-q", "-D", device, "-r48000", "-fS16_LE", "-c2", "-traw", "-d2"],
        stdout=subprocess.PIPE))
    stack.callback(rec.kill)
    # Drain continuously so the pipe cannot stall the two-second capture.
    import threading
    pcm = bytearray()
    thread = threading.Thread(target=lambda: pcm.extend(rec.stdout.read()), daemon=True)
    thread.start()
    time.sleep(.25)
    for msg in ("903c37", "803c00"):
        subprocess.run(["amidi", "-p", f"{device},{cable}", "-S", msg], check=True, timeout=2)
        time.sleep(.45)
    send("quiet")
    check(rec.wait(timeout=4) == 0, "USB audio capture failed")
    thread.join(2)
    check(len(pcm) == 384000, "Incomplete USB capture")
    data = array.array("h", pcm)
    peak = max(map(abs, data))
    check(peak > 0 and not any(data[-19200:]), "Check MIDI and capture routing")
    print(f"Stereo USB peak {peak}, silent tail. No playback device opened.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("card", type=int, help="Waveshare Studio ALSA card number")
    parser.add_argument("mode", choices=("status", "test", "play", "stop"))
    parser.add_argument("--patch", type=int, choices=range(6))
    parser.add_argument("--apc", type=int, help="APC Key 25 mk2 ALSA card number")
    parser.add_argument("--out", type=int, help="external USB sound card number")
    opt = parser.parse_args()
    check(opt.card >= 0 and (opt.out is None or
          (opt.out >= 0 and opt.out not in (opt.card, opt.apc))), "Check ALSA card numbers")
    with ExitStack() as stack:
        send = console(stack, opt.card)
        if opt.mode == "status":
            for line in ("health", "apc", "ports", "bus"):
                print(send(line))
            return
        send("quiet")
        send("apc off")
        send("off")
        if opt.mode == "stop":
            return
        try:
            if opt.patch is not None:
                print(send("open"))
                print(send(f"play {opt.patch} 10 4"))
            if opt.mode == "test":
                digital_test(stack, opt.card, send, int(opt.patch is not None))
                return
            loop = None
            if opt.out is not None:
                loop = stack.enter_context(subprocess.Popen([
                    "alsaloop", "-C", f"hw:{opt.card},0", "-P", f"plughw:{opt.out},0",
                    "-r", "48000", "-c", "2", "-f", "S16_LE", "-t", "50000", "-S", "5"]))
                stack.callback(loop.terminate)
                time.sleep(.4)
                check(loop.poll() is None, "Audio route failed")
            if opt.apc is not None:
                bridge(stack, send, opt.card, opt.apc)
            else:
                print("Send MIDI to", "B" if opt.patch is not None else "A", "· Ctrl+C to stop.")
                while loop is None or loop.poll() is None:
                    time.sleep(.2)
        finally:
            for cmd in ("quiet", "apc off", "off"):
                try:
                    send(cmd)
                except (RuntimeError, OSError):
                    break


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    try:
        main()
    except KeyboardInterrupt:
        pass
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        raise SystemExit(str(error))
