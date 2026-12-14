#!/usr/bin/env python3
"""O001 M5 native receipt. Does not program, reset, or enter BOOTSEL."""
import argparse
import errno
import fcntl
import json
import os
from pathlib import Path
import re
import secrets
import select
import socket
import stat
import struct
import sys
import termios
import time

PORT, SERIAL = "3-1", "5044187858B16B0C"
SYS, DEV = Path("/sys"), Path("/dev")
POLL_BAD = select.POLLERR | select.POLLHUP | select.POLLNVAL
PROFILE = ("path", "vid", "pid", "serial", "product", "bcdDevice", "config")
CHECK_PLAN = ("candidate", "profile", "maxGapUs", "quietUs", "nonces")
REFS = ("buildLoad", "descriptors", "bindings", "rawIO", "lifecycle")
STEPS = (("903c51", "904851"), ("803c29", "804829"),
         ("924037", "924c37"), ("824013", "824c13"))
STATUS = re.compile(rb"S ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8}) "
                    rb"([0-9A-F]{8}) ([01]) ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8})\n")


def us():
    return time.monotonic_ns() // 1000


def emit(kind, **fields):
    print(json.dumps({"kind": kind, "us": us(), **fields}, separators=(",", ":")), flush=True)


def require(ok, why):
    if not ok:
        raise ValueError(why)


def value(p, name):
    return (p / name).read_text().rstrip("\n")


def midi_interfaces(raw, config):
    """Return MIDIStreaming (interface, alt) pairs with both bulk directions."""
    current, stream, found, i = -1, None, {}, 0
    while i < len(raw):
        require(i + 2 <= len(raw), "short descriptor header")
        length, typ = raw[i:i + 2]
        require(length >= 2 and i + length <= len(raw), "invalid descriptor length")
        d = raw[i:i + length]
        if typ == 2:
            require(length >= 9, "short configuration descriptor")
            current, stream = d[5], None
        elif typ == 4:
            require(length >= 9, "short interface descriptor")
            stream = (d[2], d[3]) if current == config and d[5:7] == b"\x01\x03" else None
        elif typ == 5 and stream is not None:
            require(length >= 7, "short endpoint descriptor")
            if d[3] & 3 == 2:
                found.setdefault(stream, set()).add(d[2] >> 7)
        i += length
    return sorted(k for k, dirs in found.items() if dirs == {0, 1})


def parent(plan):
    p = (SYS / "bus/usb/devices" / PORT).resolve(strict=True)
    usb = dict(path=PORT, vid=value(p, "idVendor"), pid=value(p, "idProduct"),
               serial=value(p, "serial"), product=value(p, "product"),
               config=int(value(p, "bConfigurationValue")), bus=int(value(p, "busnum")),
               address=int(value(p, "devnum")))
    require(all(v == plan["generation"][k] for k, v in usb.items()), f"unexpected USB generation: {usb!r}")
    return p, usb


def snapshot(plan):
    p, usb = parent(plan)
    raw = (p / "descriptors").read_bytes()
    require(len(raw) >= 18 and raw[:2] == b"\x12\x01", "missing USB device descriptor")
    bcd = f"{int.from_bytes(raw[12:14], 'little'):04x}"
    require(bcd == plan["profile"]["bcdDevice"], f"unexpected bcdDevice: {bcd}")
    usb["bcdDevice"] = bcd
    midi_if = midi_interfaces(raw, usb["config"])
    require(len(midi_if) == 1, f"need one bidirectional MIDIStreaming interface/alt: {midi_if}")
    usbnode = DEV / f"bus/usb/{usb['bus']:03}/{usb['address']:03}"
    require(stat.S_ISCHR(usbnode.stat().st_mode), f"USB device node unavailable: {usbnode}")
    bindings = {}
    for role, cls, pattern, devdir, classes in [
        ("midi", "sound", r"midiC\d+D\d+", "snd", (("01", "01"), ("01", "03"))),
        ("cdc", "tty", r"ttyACM\d+", "bench-serial", (("02", "02"),)),
    ]:
        matches = []
        for n in (SYS / "class" / cls).glob("*"):
            if not re.fullmatch(pattern, n.name):
                continue
            resolved = n.resolve(strict=True)
            if p not in resolved.parents:
                continue
            iface = next((q for q in resolved.parents if q.parent == p), None)
            require(iface is not None and iface.name.startswith(f"{PORT}:{usb['config']}."),
                    f"{n}: not bound to active configuration")
            cl = (value(iface, "bInterfaceClass"), value(iface, "bInterfaceSubClass"))
            require(cl in classes, f"{n}: unexpected class {cl}")
            node = DEV / devdir / n.name
            fs = node.stat()
            mm = tuple(map(int, value(resolved, "dev").split(":")))
            require(stat.S_ISCHR(fs.st_mode) and mm == (os.major(fs.st_rdev), os.minor(fs.st_rdev)),
                    f"{node}: projected character device disagrees with sysfs")
            driver = (iface / "driver").resolve(strict=True).name
            require(driver == ("snd-usb-audio" if role == "midi" else "cdc_acm"),
                    f"{n}: unexpected driver {driver}")
            matches.append(dict(node=str(node), mm=mm, ancestor=str(resolved),
                                iface=iface.name, driver=driver))
        require(len(matches) == 1, f"{role}: expected exactly one native endpoint, got {matches!r}")
        bindings[role] = matches[0]
    # The kernel normally attaches the USB MIDI card to the IAD's AudioControl
    # interface. Verify the associated Streaming endpoint pair's driver as well.
    interface, alt = midi_if[0]
    stream_iface = p / f"{PORT}:{usb['config']}.{interface}"
    require(int(value(stream_iface, "bAlternateSetting")) == alt and
            (stream_iface / "driver").resolve(strict=True).name == "snd-usb-audio",
            "MIDIStreaming alternate setting/driver not live")
    return dict(usb=usb, streams={r: dict(node=bindings[k]["node"], parent=usb)
                                 for r, k in [("midi-tx", "midi"), ("midi-rx", "midi"), ("cdc", "cdc")]},
                bindings=bindings, descriptorHex=raw.hex(), bcdDevice=bcd, midiStreaming=[interface, alt])


def event_props(raw):
    header, *fields = raw.rstrip(b"\0").split(b"\0")
    props = dict(x.decode("ascii", "backslashreplace").split("=", 1) for x in fields if b"=" in x)
    return header, props


def on_target(path):
    return any(s == PORT or s.startswith(PORT + ":") for s in path.split("/"))


class Monitor:
    def __init__(self):
        self.events, self.errors, self.seen = [], [], 0
        self.sock, self.seq, self.start, self.end = None, None, us(), None
        try:
            self.sock = socket.socket(socket.AF_NETLINK, socket.SOCK_DGRAM, 15)
            self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024 * 1024)
            self.sock.bind((0, 1))
            self.sock.setblocking(False)
            self.start = us()
        except OSError as e:
            self.fail(f"bind/open: {e}")

    def fail(self, reason):
        self.errors.append(dict(us=us(), reason=reason))
        if self.sock:
            self.sock.close()
        self.sock = None

    def drain(self):
        if self.sock is None:
            return
        for _ in range(4096):
            try:
                raw, _, flags, (source, group) = self.sock.recvmsg(65536)
            except BlockingIOError:
                return
            except OSError as e:
                self.fail(f"recvmsg (ENOBUFS means dropped events): {e}")
                return
            t = us()
            # Preserve the exact offending datagram before dropping the monitor.
            if flags & socket.MSG_TRUNC:
                self.events.append(dict(us=t, rawHex=raw.hex(), truncated=True))
                self.fail("MSG_TRUNC—event capture incomplete")
                return
            self.seen += 1
            header, props = event_props(raw)
            path = props.get("DEVPATH", "")
            action = props.get("ACTION", "")
            if on_target(path) or on_target(header.decode("ascii", "backslashreplace")):
                self.events.append(dict(us=t, rawHex=raw.hex(), source=source, group=group, props=props))
                if source != 0 or header != (action + "@" + path).encode("ascii", "backslashreplace"):
                    self.errors.append(dict(us=t, reason="malformed or non-kernel selected uevent"))
            seq = props.get("SEQNUM", "")
            if source == 0 and seq.isdecimal():
                n = int(seq)
                if self.seq is not None and self.seq + 1 != n:
                    self.errors.append(dict(us=t, reason=f"kernel SEQNUM discontinuity {self.seq}->{n}; may be namespace filtering or loss"))
                self.seq = n
        self.fail("uevent drain limit exceeded")

    def end_capture(self):
        self.drain()
        self.end = us()
        if self.sock:
            self.sock.close()
            self.sock = None

    def report(self):
        return dict(startUs=self.start, endUs=self.end, seen=self.seen, events=self.events, errors=self.errors)


def control_check(control, usb, current_start):
    if not control:
        return "missing USB uevent delivery control"
    if control.get("kind") != "watch" or control.get("errors") or not isinstance(control.get("endUs"), int):
        return "missing or incomplete USB uevent delivery control"
    if not 0 <= current_start - control["endUs"] <= 900_000_000:
        return "control not from the immediately preceding load window"
    previous_remove = False
    last_device_event = None
    for row in control["events"]:
        p = row.get("props", {})
        if row.get("source") != 0 or p.get("SUBSYSTEM") != "usb" or p.get("DEVTYPE") != "usb_device" \
                or p.get("DEVPATH", "").rsplit("/", 1)[-1] != PORT:
            continue
        if p.get("ACTION") == "remove":
            previous_remove = True
        if p.get("ACTION") in ("add", "remove"):
            last_device_event = p
    if not previous_remove or last_device_event is None or last_device_event.get("ACTION") != "add":
        return "control did not capture YD REMOVE followed by a final ADD"
    p = last_device_event
    vidpid = tuple(x.lstrip("0") or "0" for x in p.get("PRODUCT", "").lower().split("/")[:2])
    if vidpid != tuple(usb[k].lstrip("0") or "0" for k in ("vid", "pid")) or not all(
            p.get(k, "").isdecimal() and int(p[k]) == usb[name]
            for k, name in (("BUSNUM", "bus"), ("DEVNUM", "address"))):
        return "control's final ADD is not the selected candidate generation"
    return None


def open_stream(binding):
    fd = os.open(binding["node"], os.O_RDWR | os.O_NONBLOCK | os.O_NOCTTY | os.O_NOFOLLOW)
    s = os.fstat(fd)
    if not stat.S_ISCHR(s.st_mode) or (os.major(s.st_rdev), os.minor(s.st_rdev)) != binding["mm"]:
        os.close(fd)
        raise ValueError(f"{binding['node']} changed while opening")
    return fd


def raw_acm(fd):
    # No TCIFLUSH; the initial quiet/read window must see unexpected data.
    t = termios.tcgetattr(fd)
    t[0] = t[1] = t[3] = 0
    t[2] = (t[2] & ~(termios.CSIZE | termios.PARENB | termios.CSTOPB | getattr(termios, "CRTSCTS", 0))) \
        | termios.CS8 | termios.CLOCAL | termios.CREAD
    t[4] = t[5] = termios.B115200
    t[6][termios.VMIN], t[6][termios.VTIME] = 1, 0
    termios.tcsetattr(fd, termios.TCSANOW, t)
    fcntl.ioctl(fd, termios.TIOCMBIS, struct.pack("i", termios.TIOCM_DTR))


class Transport:
    def __init__(self, midi, acm, monitor, raw, rows, residual, guard=lambda: None):
        self.out = {"midi-tx": midi, "cdc-tx": acm}
        self.inputs = {midi: "midi-rx", acm: "cdc-rx"}
        self.monitor, self.raw, self.rows, self.residual = monitor, raw, rows, residual
        self.guard = guard
        self.links = []

    def frame(self, role, t, data, n, raw_segments):
        self.links.append(dict(eventIndex=len(self.rows), segments=raw_segments))
        self.rows.append(dict(kind=role, us=t, hex=data.hex(), transferred=n))

    def send(self, role, data):
        self.monitor.drain()
        require(not self.monitor.events, "unexpected target lifecycle event; no further writes")
        self.guard()
        fd, start = self.out[role], us()
        entry = dict(role=role, op="write", startUs=start, requested=len(data), hex=data.hex())
        try:
            n = os.write(fd, data)
        except OSError as e:
            self.raw.append(dict(entry, us=us(), count=None, errno=e.errno, error=str(e)))
            raise
        t = us()
        self.raw.append(dict(entry, us=t, count=n, actualHex=data[:n].hex()))
        self.frame(role, t, data, n, [dict(ioIndex=len(self.raw) - 1, bytes=n)])
        require(n == len(data), f"short {role} write ({n}/{len(data)}); no retry")

    def wait(self, role, deadline):
        """One frame or quiet interval; log all reads, including other-channel bytes."""
        buf = bytearray()
        chunks = []
        try:
            while True:
                left = deadline - us()
                if left <= 0:
                    if role is None:
                        return None
                    self.raw.append(dict(op="timeout", role=role, us=us(), partialHex=buf.hex()))
                    raise TimeoutError(f"{role} deadline; {len(buf)} partial bytes")
                poller = select.poll()
                for fd in self.inputs:
                    poller.register(fd, select.POLLIN)
                sock = self.monitor.sock
                monitor_fd = sock.fileno() if sock else -1
                if sock:
                    poller.register(monitor_fd, select.POLLIN)
                ready = poller.poll((left + 999) // 1000)
                bad = []
                for fd, bits in ready:
                    if fd == monitor_fd:
                        self.monitor.drain()
                        if bits & POLL_BAD and self.monitor.sock:
                            self.monitor.fail(f"uevent poll flags {bits:#x}")
                        continue
                    src = self.inputs[fd]
                    if bits & select.POLLIN:
                        start = us()
                        try:
                            data = os.read(fd, 256)
                        except OSError as e:
                            self.raw.append(dict(op="read", role=src, startUs=start, us=us(),
                                                 requested=256, count=None, errno=e.errno, error=str(e)))
                            # A nonblocking ready/read race is retained, not an RX frame.
                            if e.errno not in (errno.EAGAIN, errno.EWOULDBLOCK):
                                bad.append(f"{src} read: {e}")
                        else:
                            self.raw.append(dict(op="read", role=src, startUs=start, us=us(),
                                                 requested=256, count=len(data), hex=data.hex()))
                            if not data:
                                bad.append(f"{src} EOF")
                            elif src != role:
                                self.residual.append(dict(role=src, hex=data.hex(), phase=role or "quiet"))
                                bad.append(f"unexpected {src} during {role or 'quiet'}")
                            else:
                                buf.extend(data)
                                chunks.append((len(self.raw) - 1, len(data)))
                    if bits & POLL_BAD:
                        self.raw.append(dict(op="poll-error", role=src, us=us(), flags=bits))
                        bad.append(f"{src} poll flags {bits:#x}")
                require(not bad, "; ".join(bad))
                require(not self.monitor.events, "unexpected target lifecycle event")
                if role is None:
                    continue
                count = (3 if len(buf) >= 3 else 0) if role == "midi-rx" else buf.find(b"\n") + 1
                require(len(buf) <= (3 if role == "midi-rx" else 67) or count > 0, f"{role} overlong")
                if count:
                    t = us()
                    require(t <= deadline, f"{role} complete but observed after deadline")
                    data = bytes(buf[:count])
                    left = count
                    parts = []
                    for index, n in chunks:
                        if not left:
                            break
                        used = min(left, n)
                        parts.append(dict(ioIndex=index, bytes=used))
                        left -= used
                    self.frame(role, t, data, count, parts)
                    del buf[:count]
                    require(not buf, f"trailing {role} bytes after frame")
                    return data
        finally:
            if buf:
                self.residual.append(dict(role=role, hex=buf.hex(), phase="partial/trailing"))


def new_plan(plan_args):
    keys = ("candidate", "profile", "generation", "refs", "timeoutUs", "quietUs", "maxGapUs")
    require(set(plan_args) == set(keys), f"plan input must have {keys}")
    p, g, c = (plan_args[k] for k in ("profile", "generation", "candidate"))
    require(set(p) == set(PROFILE) and set(g) == set(PROFILE) | {"bus", "address"}
            and all(g[k] == p[k] for k in PROFILE), "profile and generation disagree")
    require(p["path"] == PORT and p["serial"] == SERIAL and p["config"] == 1, "wrong target/config")
    require(all(re.fullmatch(r"[0-9a-f]{4}", p[k]) for k in ("vid", "pid")), "invalid VID/PID")
    require((p["vid"], p["pid"]) not in (("2e8a", "0003"), ("2e8a", "000c"))
            and p["product"].strip() and not p["product"].startswith("miniMIDI two-run diagnostic")
            and (p["vid"], p["pid"]) != ("cafe", "4019"), "incumbent, BOOTSEL or probe not allowed")
    require(g["bus"] == 3 and type(g["address"]) is int and 1 <= g["address"] <= 127, "wrong generation")
    require(set(c) == {"build", "uf2Sha256"} and c["build"].strip()
            and re.fullmatch(r"[0-9a-f]{64}", c["uf2Sha256"]), "missing candidate provenance")
    require(re.fullmatch(r"[0-9a-f]{4}", p["bcdDevice"]), "missing candidate bcdDevice")
    require(set(plan_args["refs"]) == set(REFS) and
            all(isinstance(v, str) and v.strip() for v in plan_args["refs"].values()),
            "missing load or raw receipt references")
    for k in ("timeoutUs", "quietUs", "maxGapUs"):
        require(type(plan_args[k]) is int and 1000 <= plan_args[k] <= 5_000_000, f"invalid {k}")
    nonces = []
    while len(nonces) < 5:
        n = secrets.token_hex(4).upper()
        if n not in nonces:
            nonces.append(n)
    return dict(plan_args, nonces=nonces, steps=STEPS, protocol="T006-QS")


def exchange(t, plan, n, generation):
    timeout = plan["timeoutUs"]
    nonce = plan["nonces"][n]
    t.send("cdc-tx", f"Q {nonce}\n".encode("ascii"))
    data = t.wait("cdc-rx", us() + timeout)
    match = STATUS.fullmatch(data)
    require(match is not None, f"Q{n}: malformed status")
    h, g, i, r, e, x, tx, f = match.groups()
    parsed = [int(y, 16) for y in (g, i, r, e, x, tx, f)]
    gen = parsed[0]
    require(h == nonce.encode() and gen and (generation is None or gen == generation) and
            parsed[1:] == [1, 1, 1, n, n, 0], f"Q{n}: unexpected nonce, generation or status fields")
    return gen



def quiet_poll(transport, phase, start, duration, windows):
    row = windows[phase] = dict(startUs=start, endUs=None, requiredUs=duration, state="incomplete")
    try:
        transport.wait(None, start + duration)
    except Exception as e:
        row["error"] = f"{type(e).__name__}: {e}"
        raise
    else:
        row["state"] = "complete"
    finally:
        row["endUs"] = us()


def acquire(plan, control):
    raw, rows, errors, residual = [], [], [], []
    windows = {phase: dict(state="not_started") for phase in ("initial", "final")}
    mon = Monitor()
    before = after = transport = None
    complete = False
    start = us()
    midi = acm = None
    try:
        before = snapshot(plan)
        qualification = control_check(control, before["usb"], mon.start)
        if qualification:
            errors.append(qualification)
        mon.drain()
        require(not mon.events, "unexpected lifecycle event before opening candidate endpoints")
        midi = open_stream(before["bindings"]["midi"])
        acm = open_stream(before["bindings"]["cdc"])
        raw_acm(acm)
        require(snapshot(plan) == before, "identity or endpoint bindings changed while opening")
        t = transport = Transport(midi, acm, mon, raw, rows, residual, lambda: parent(plan))
        start = us()
        quiet_poll(t, "initial", start, plan["quietUs"], windows)
        gen = exchange(t, plan, 0, None)
        for n, (out, want) in enumerate(STEPS, 1):
            t.send("midi-tx", bytes.fromhex(out))
            got = t.wait("midi-rx", us() + plan["timeoutUs"])
            require(got == bytes.fromhex(want), f"MIDI phase {n}: expected {want}, got {got.hex()}")
            exchange(t, plan, n, gen)
        quiet_poll(t, "final", us(), plan["quietUs"], windows)
        complete = True
    except (OSError, ValueError, KeyError) as e:
        errors.append(str(e))
    finally:
        try:
            if before is not None:
                after = snapshot(plan)
                require(after == before, "post-capture parent or endpoints changed")
        except (OSError, ValueError) as e:
            errors.append(f"post snapshot: {e}")
        mon.end_capture()
        end = mon.end
        for fd in (midi, acm):
            if fd is not None:
                os.close(fd)
    def norm(s):
        return {k: s[k] for k in ("usb", "streams")} if s is not None else None
    evidence = dict(candidate=plan["candidate"], before=norm(before), after=norm(after), refs=plan["refs"],
                    capture=dict(startUs=start, endUs=end, errors=errors + mon.errors,
                                 residual=residual, usbEvents=mon.events), events=rows)
    return dict(evidence=evidence, io=raw, frameLinks=transport.links if transport else [], quietWindows=windows,
                bindingsBefore=before, bindingsAfter=after,
                lifecycle=mon.report(), ueventControl=control, completeTransport=complete and len(rows) == 18)


def watch(seconds):
    m = Monitor()
    emit("watch-ready", bound=m.sock is not None, port=PORT)
    end = us() + int(seconds * 1_000_000)
    try:
        while m.sock and us() < end:
            poller = select.poll()
            poller.register(m.sock, select.POLLIN)
            events = poller.poll(max(0, (end - us() + 999) // 1000))
            if events:
                m.drain()
                if m.sock and events[0][1] & POLL_BAD:
                    m.fail(f"watch poll flags {events[0][1]:#x}")
    finally:
        m.end_capture()
    emit("watch", **m.report())
    return bool(m.errors)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)
    w = sub.add_parser("watch", help="host-only timed event capture for authorized load positive control")
    w.add_argument("--seconds", type=int, default=45, choices=range(1, 121), metavar="1..120")
    c = sub.add_parser("acquire", help="candidate only; stop instead of probing mismatched endpoints")
    c.add_argument("plan", help="expected candidate/load/USB JSON file (or - for stdin)")
    c.add_argument("--control", help="positive-control watcher JSONL file")
    args = parser.parse_args()
    if args.cmd == "watch":
        return watch(args.seconds)
    try:
        obj = json.load(sys.stdin) if args.plan == "-" else json.loads(Path(args.plan).read_text())
        plan = new_plan(obj)
        control = None
        if args.control:
            controls = [json.loads(x) for x in Path(args.control).read_text().splitlines() if x.strip()]
            control = next(x for x in reversed(controls) if x.get("kind") == "watch")
        emit("plan", plan={k: plan[k] for k in CHECK_PLAN},
             acquisition={k: v for k, v in plan.items() if k not in CHECK_PLAN})
        receipt = acquire(plan, control)
        emit("receipt", **receipt)
        cap = receipt["evidence"]["capture"]
        return not receipt["completeTransport"] or bool(cap["errors"] or cap["residual"] or cap["usbEvents"])
    except (OSError, ValueError, TypeError, KeyError, AttributeError, StopIteration) as e:
        emit("error", error=f"{type(e).__name__}: {e}")
        return 2


if __name__ == "__main__":
    sys.exit(main())
