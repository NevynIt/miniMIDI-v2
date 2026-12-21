"""One R9 link at a time. No peripheral, SD, microphone or speaker commands."""

from contextlib import ExitStack
from pathlib import Path
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "bringup"))
from check import Control, check, fields, idle, lock, node, probe

SN = "50444668805F701C"
UIDS = {
    1: "50447350B0AA9A1C",
    2: "A1257247063E2178",
    3: "5044466888A8CC1C",
    4: "50447350C057631C",
}
SENDERS = {2: 2, 3: 2, 4: 2, 5: 4, 6: 1, 8: 2, 9: 2}


def guard():
    for path in (
        "/tmp/minimidi-watch-20261219/STOP",
        "/tmp/minimidi-r9-night-20261221/STOP",
    ):
        check(not Path(path).exists(), "STOP")


def nets(ports):
    def query(slot, cmd):
        p = ports[slot]
        p.write((cmd + "\n").encode())
        return p.read_until(size=160).decode("ascii").strip()

    for n, p in ports.items():
        p.write(b"\n")
        time.sleep(0.045)
        p.reset_input_buffer()
        identity = fields(query(n, "id"))
        check(
            identity["uid"] == UIDS[n]
            and identity["via"] == "uart"
            and identity.get("build") == ("R95g" if n == 2 else "R95net"),
            "Not the observer",
        )
        if n == 2:
            check(identity["audio_oe"] == "0", "Audio pins active")
        p.timeout = 0.08

    def snapshot(driver=0, bit=0):
        levels = []
        for n in ports:
            q = query(n, "net read")
            check(q.startswith("NET "), str((n, q)))
            r = fields("OK " + q)
            check(
                r["armed"] == "1"
                and int(r["oe"], 16) == ((1 << bit) if n == driver else 0),
                "Unexpected drive or timeout",
            )
            levels.append(int(r["bits"], 16))
        return levels

    for pin, sender in SENDERS.items():
        guard()
        for n in ports:
            check(query(n, "net arm").startswith("NET armed=1"), "Arm")
        time.sleep(0.01)
        baseline = snapshot()
        print("GP%d P%d" % (pin, sender), "idle", [hex(v) for v in baseline], end=" ")
        if baseline != [12] * 4:
            print("skip while idle differs")
            for n in ports:
                query(n, "net off")
            continue
        guard()
        try:
            ack = query(sender, "net " + str(pin))
            check(ack.startswith("NET "), ack)
            sample = snapshot(sender, pin)
        finally:
            query(sender, "net float")
        time.sleep(0.02)
        released = snapshot()
        ok = sample == [12 ^ (1 << pin)] * 4 and released == baseline
        print(
            "sample",
            [hex(v) for v in sample],
            "released",
            [hex(v) for v in released],
            "PASS" if ok else "FAIL",
            flush=True,
        )
        for n in ports:
            check(fields(query(n, "net off"))["oe"] == "000", "Release failed")


def run():
    guard()
    dev = probe(SN)
    with lock(SN), lock(SN, 2), node(dev, 0) as port:
        c = Control(dev, 2)
        c.port = port
        time.sleep(0.1)
        port.reset_input_buffer()

        def ask(cmd):
            return fields(c.ask(cmd))

        info = ask("INFO")
        check(
            info["profile"] == "four" and info["serial"] == SN and info["proto"] == "2",
            "Wrong probe",
        )
        idle(ask)
        try:
            with ExitStack() as stack:
                ports = {}
                for n, uid in UIDS.items():
                    ports[n] = stack.enter_context(node(dev, n))
                    check(probe(SN) == dev, "Probe changed")
                    attach = ask(f"ATTACH {n} UART {uid}")
                    stack.callback(ask, f"DETACH {n}")
                    check(
                        attach["uid"] == uid and int(attach["slot"]) == n,
                        "Wrong attachment",
                    )
                    check(
                        ask(f"UART {n} ON {attach['generation']}")["enabled"] == "1",
                        "Bridge off",
                    )
                time.sleep(0.1)
                try:
                    nets(ports)
                finally:
                    for p in ports.values():
                        p.write(b"\nnet off\n")
                    time.sleep(0.03)
        finally:
            idle(ask)


if __name__ == "__main__":
    run()
