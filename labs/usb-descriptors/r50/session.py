"""One isolated RP2350. No wildcard device selection, SWD, flash writes or mounts."""

import datetime, hashlib, json, os, signal, struct, subprocess, sys, time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root.parent / "dsp-vm" / "r33"))
import board as b
from board import check

build = root / "build/r50"
helper = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
installed = b.CDC
trial = ("cafe", "4052", "miniMIDI R50")
pin = "99e1e94f9baa302e8769aa44baf4e4733a2f503c3432c707215e3f36716c0ce2"
claim = "5500defae9bc"
mon = time.monotonic
cleaning = False


def stamp():
    return datetime.datetime.now(datetime.UTC).isoformat(timespec="milliseconds")


def gate():
    if not cleaning and os.path.lexists(b.STOP):
        raise InterruptedError("STOP")


def require():
    gate()
    check(__debug__ and sys.argv[1:2] == [claim], "Assignment")
    status = subprocess.check_output(
        ["python3", helper, "status"], text=True
    ).splitlines()
    check(f"Active R50 by usb-descriptors ({claim})" in status, "Inactive R50")
    check(
        b.UID == "E5948D0BD2389D08"
        and b.USB == Path("/sys/bus/usb/devices/3-3")
        and b.APP_SHA
        == "219967ea5aa53d5e7174efb2542bfbafdee41d3c85a0e0a00aa7eefaf25cb230",
        "R36 baseline",
    )


def local():
    b.BUILD = build
    b.RAM_SHA = {"roles": pin}
    uf = b.verify_ram("roles").read_bytes()
    blob = b"".join(uf[i + 32 : i + 288] for i in range(0, len(uf), 512))
    sp, entry = struct.unpack_from("<II", blob)
    check(
        sp == 0x20082000
        and entry & 1
        and 0x20000000 < entry < 0x20000000 + len(blob) < 0x20080000,
        "Wrong vector",
    )
    print(stamp(), "RAM-only ARM-S", pin, len(blob), "bytes", hex(sp), hex(entry))


def wait(secs):
    until = mon() + secs
    while mon() < until:
        gate()
        time.sleep(max(0, min(0.05, until - mon())))


def wait_usb(old, expected, seconds=15):
    until = mon() + seconds
    while mon() < until:
        gate()
        try:
            if (
                int(b.attr("devnum")) != old
                and (b.USB / "serial").exists()
                and (b.USB / "product").exists()
                and b.attr("power/runtime_status") == "active"
            ):
                check("0000:c8:00.0" in b.USB.resolve().parts, "controller mismatch")
                address = b.route(expected)
                if expected == b.ROM:
                    b.identify()
                print(stamp(), "3-3", expected[-1], address, b.UID)
                return address
        except (OSError, ValueError):
            pass
        time.sleep(0.025)
    raise RuntimeError("No " + expected[-1] + " after address " + str(old))


b.guard = gate
b.wait_usb = wait_usb


def verify_idle():
    b.CDC = installed
    check("0000:c8:00.0" in b.USB.resolve().parts, "controller")
    with b.connect() as p:
        msg = b.info(p, "fm33")
        check("hz=150000000 " in msg and "confirmed=1" in msg, "not R36 idle")
    print(stamp(), "verified R36 handback", b.route(installed))


def enter():
    require()
    with b.connect() as p:
        check("confirmed=1" in b.info(p, "fm33"), "not idle")
        gate()
        b.to_rom(p)


def launch():
    require()
    b.verify_app()
    b.CDC = trial
    gate()
    return b.ram("roles")


def ask(p, cmd):
    gate()
    line = b.request(p, cmd)
    check(line.startswith("R50 "), "CDC identity")
    return line


def values(line):
    return dict(x.split("=", 1) for x in line.split() if "=" in x)


def who(p):
    state = values(ask(p, "INFO"))
    check(
        all(
            state.get(k) == v
            for k, v in dict(
                uid=b.UID,
                image="roles",
                hz="120000000",
                native="device",
                pio="host",
                high="16",
            ).items()
        ),
        "identity or role",
    )
    check(0 < int(state["guard_us"]) <= 10000000, "watchdog")
    return state


def handoff(p):
    b.CDC = trial
    addr = b.route(trial)
    check(ask(p, "BOOTSEL") == "R50 BOOTSEL", "missing acknowledgement")
    p.close()
    wait_usb(addr, b.ROM)


def check_profile():
    gate()
    a = b.route(trial)
    profile = json.loads((build / "profile.json").read_text())
    actual = (b.USB / "descriptors").read_bytes()
    check(actual == bytes(profile["device"] + profile["config"]), "descriptor mismatch")
    print(
        stamp(),
        "device and configuration exact",
        len(actual),
        "bytes",
        hashlib.sha256(actual).hexdigest(),
    )
    for iface in sorted(b.USB.glob("3-3:1.*")):
        print(
            iface.name,
            (iface / "bInterfaceClass").read_text().strip(),
            (iface / "driver").resolve().name,
        )
    check(a == b.route(trial), "changed")


def inspect(p):
    who(p)
    check_profile()
    a = values(ask(p, "PORTS"))
    start = mon()
    wait(0.45)
    z = values(ask(p, "PORTS"))
    print(
        "host tick delta",
        int(z["frames"]) - int(a["frames"]),
        "in",
        round(mon() - start, 4),
        "s",
    )
    check(
        int(z["frames"]) > int(a["frames"])
        and z["devices"] == z["hubs"] == z["apc"] == "0",
        "PIO not idle",
    )
    ask(p, "STATS")


def pilot():
    launch()
    with b.connect() as p:
        inspect(p)
        handoff(p)


def watchdogs():
    for method in ("unopened", "stalled"):
        addr, _ = launch()
        start = mon()
        if method == "stalled":
            with b.connect() as port:
                who(port)
                check(ask(port, "KEEP") == "R50 KEEP", "confirmation")
                wait(0.25)
                state = who(port)
                check(
                    state["keep"] == "1" and int(state["guard_us"]) > 9000000, "reload"
                )
                check(ask(port, "TEST STALL") == "R50 STALL", "fault injection")
                start = mon()
        wait_usb(addr, b.ROM, 15)
        elapsed = mon() - start
        print(
            stamp(),
            method,
            "watchdog returned verified ROM after",
            round(elapsed, 3),
            "s",
        )
        check(7 < elapsed < 14, "watchdog delay")


def sound_card():
    a = b.route(trial)
    cards = list((b.USB / "3-3:1.0/sound").glob("card[0-9]*"))
    check(len(cards) == 1, "ALSA identity")
    card = cards[0]
    n = card.name[4:]
    check(n.isdigit() and b.USB.resolve() in card.resolve().parents, "card not on 3-3")
    for dev in [f"midiC{n}D0", f"pcmC{n}D0c", f"pcmC{n}D0p"]:
        b.node(Path("/dev/snd") / dev, card / dev)
    check(a == b.route(trial), "changed ALSA path")
    print(stamp(), "dedicated digital card", card)
    for direction in "cp":
        sub = Path(f"/proc/asound/card{n}/pcm0{direction}/sub0/status")
        if sub.exists():
            status = sub.read_text().strip().splitlines()[0]
            print(direction, status)
            check(status == "closed", "PCM busy")
    return "hw:" + n + ",0"


def streams(p, address, period):
    # Both PCM endpoints terminate in board RAM. The board sources only zero
    # and discards OUT. Never ask ALSA for a default route.
    import tempfile

    gate()
    hw = sound_card()
    check(ask(p, "ECHO 1") == "R50 ECHO 1", "echo")
    stats = values(ask(p, "STATS"))
    args = [
        "-D",
        hw,
        "-t",
        "raw",
        "-f",
        "S16_LE",
        "-c",
        "2",
        "-r",
        "48000",
        f"--period-size={period}",
        "--buffer-size=3840",
        "-d",
        "2",
    ]
    print("ALSA frames per period", period)
    with tempfile.TemporaryFile() as raw:
        procs = []
        try:
            for cmd, out in [
                (["arecord", *args], raw),
                (["aplay", *args, "/dev/zero"], subprocess.DEVNULL),
                ([root / "build/probe", "midi", hw, "3", "4"], subprocess.PIPE),
            ]:
                gate()
                check(b.route(trial) == address, "device changed during stream start")
                procs.append(
                    subprocess.Popen(
                        cmd,
                        stdout=out,
                        stderr=subprocess.PIPE,
                        stdin=subprocess.DEVNULL,
                    )
                )
                wait(0.12)
            deadline = mon() + 6
            count = 0
            while any(proc.poll() is None for proc in procs):
                gate()
                check(mon() < deadline, "stream timeout")
                if count % 10 == 0:
                    ask(p, "PORTS")
                    ask(p, "STATS")
                count += 1
                wait(0.05)
            passed = True
            for proc in procs:
                out, err = proc.communicate(timeout=1)
                print(stamp(), proc.args[0], proc.returncode, err.decode().strip(), out)
                passed &= (
                    proc.returncode == 0
                    and b"overrun" not in err
                    and b"underrun" not in err
                )
            ask(p, "STATS")
            check(passed, "ALSA fault")
            expected = json.loads(out)["messages_per_cable"] * 4
            raw.seek(0)
            data = raw.read()
            print(
                "Digital stereo", len(data) // 4, "frames", data.count(0), "zero bytes"
            )
            check(len(data) == 48000 * 2 * 4 and not any(data), "silent capture")
        finally:
            for proc in procs:
                if proc.poll() is None:
                    proc.kill()
                proc.wait(timeout=1)
    final = values(ask(p, "STATS"))
    check(ask(p, "ECHO 0") == "R50 ECHO 0", "echo state")
    check(
        int(final["rx"]) - int(stats["rx"])
        == int(final["tx"]) - int(stats["tx"])
        == expected
        and final["drops"] == "0",
        "MIDI result",
    )
    print("MIDI exact across 4 cables", expected, "messages")
    total = [int(final[k]) - int(stats[k]) for k in ("in", "out")]
    print("Device IN/OUT bytes", *total, "expected", 384000)
    for endpoint, amount in zip(["IN", "OUT"], total):
        counters = values(ask(p, endpoint))
        check(
            int(counters["bytes"]) == amount and counters["fifo"] == "0", "stream FIFO"
        )
    return total


def composite(period=480):
    address, _ = launch()
    with b.connect() as port:
        who(port)
        check(ask(port, "KEEP") == "R50 KEEP", "confirmation")
        inspect(port)
        wait(3)  # let kernel class probing settle
        totals = streams(port, address, period)
        check(b.route(trial) == address, "device changed during stream")
        disks = [
            (i.name, (i / "ro").read_text().strip(), (i / "size").read_text().strip())
            for i in b.USB.glob("3-3:1.7/host*/target*/*/block/*")
        ]
        print(stamp(), "kernel disk name, read-only, sectors", disks)
        check(len(disks) == 1 and disks[0][1:] == ("1", "768"), "read-only disk")
        check(ask(port, "XBOOTSEL") == "R50 ERR", "prefix")
        port.write(b"x" * 80 + b"BOOTSEL\n")
        who(port)
    wait(0.5)
    with b.connect() as port:
        who(port)
        inspect(port)
        handoff(port)
    return totals


def restore():
    global cleaning
    cleaning = True
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    signal.signal(signal.SIGTERM, signal.SIG_IGN)
    print(stamp(), "handback")
    # Never reset by a remembered address. If an in-flight transition timed
    # out, let the ROM watchdog complete and verify the same UID again.
    until = mon() + 48
    attempted = False
    while mon() < until:
        try:
            product = b.attr("product")
            if product == trial[2] and not attempted:
                attempted = True
                b.CDC = trial
                with b.connect() as p:
                    who(p)
                    handoff(p)
            elif product == b.ROM[2]:
                b.CDC = installed
                b.resume()
                break
            elif product == installed[2]:
                b.CDC = installed
                verify_idle()
                break
        except (OSError, RuntimeError) as err:
            print(stamp(), "handback pending", str(err)[:110])
            if "mismatch" in str(err) or "unrecognized" in str(err):
                raise
        time.sleep(0.25)
    else:
        raise RuntimeError("Check isolated recovery")
    wait(11)
    verify_idle()


def main():
    os.umask(0o077)
    local()
    if len(sys.argv) == 1:
        return
    require()
    cases = {
        "pilot": pilot,
        "watchdogs": watchdogs,
        "composite": composite,
        "short": lambda: composite(48),
    }
    check(len(sys.argv) == 3 and sys.argv[2] in cases, "invalid operation")
    with b.lock():
        verify_idle()
        try:
            enter()
            totals = cases[sys.argv[2]]()
        finally:
            restore()
    print(stamp(), "3-3 released, confirmed idle, handles closed")
    if totals is not None:
        check(totals == [384000, 384000], "audio transfer count mismatch")


if __name__ == "__main__":

    def interrupt(*args):
        raise InterruptedError("interrupted")

    signal.signal(signal.SIGTERM, interrupt)
    main()
