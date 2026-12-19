"""Local-only runner for the assigned bench. See experiments/README.md."""

from contextlib import contextmanager, ExitStack
from pathlib import Path
import json, hashlib, sys, time
from bench import BOARDS, PROBE, PROFILE, bridge
from link import Control, choose, discover, fields, lock, check
import target

original = target.ocd_args


def slow(sn, debug=False):
    args = original(sn, debug)
    args[-1] = args[-1].replace("speed 3000", "speed 1000")
    return args


def status(c):
    check(
        c.device.path == "3-1"
        and c.device.serial == PROBE
        and fields(c.ask("VERSION"))["build"] == PROFILE,
        "Wrong bench",
    )
    st = fields(c.ask("STATUS"))
    check(
        all(st[k] == "0" for k in ("slot", "active", "queued", "pending")), "SWD busy"
    )
    check(
        all(fields(c.ask(f"DIAG {i}"))["enabled"] == "0" for i in BOARDS), "UART busy"
    )


def identity(d, i, p):
    role, code, uid, _ = BOARDS[i]
    p.write(b"?")
    got = target.parse_role(d, i, p.read_until(size=80))
    check(got == f"slot={i} role={role} id={code} uid={uid}", "Wrong identity")
    print(got)


def ask(p, s, t=3, show=True):
    p.timeout = t
    p.write((s + "\n").encode())
    line = p.read_until(size=768)
    if show:
        print(
            time.strftime("%T", time.gmtime()), s, line.decode(errors="replace").strip()
        )
    check(
        line.endswith(b"\n") and not line.startswith((b"UNKNOWN", b"REJECT")),
        "Command failed",
    )
    return line.decode().strip()


def install(indices, build):
    check(build in ("restore", "workbench", "dual", "native"), "Unknown firmware")
    check(
        indices
        and len(set(indices)) == len(indices)
        and all(i in BOARDS for i in indices),
        "Invalid slots",
    )
    check(
        (build != "dual" or 3 not in indices) and (build != "native" or indices == [3]),
        "Invalid role",
    )
    target.ocd_args = slow
    d = choose(discover(), PROBE)
    with lock(PROBE) as fd:
        for i in indices:
            uid = BOARDS[i][2]
            if build in ("workbench", "restore"):
                image = (
                    "workbench"
                    if build == "workbench"
                    else ("panel" if i == 2 else "yd")
                )
                path = Path(f"artifacts/probe-hub-{image}.uf2")
                check(
                    hashlib.sha256(path.read_bytes()).hexdigest()
                    == Path(str(path) + ".sha256").read_text().strip(),
                    "Bad fixture",
                )
            else:
                path = Path("build") / build / "learn.uf2"
            check(path.is_file() and path.name.endswith(".uf2"), "Missing image")
            print(path, hashlib.sha256(path.read_bytes()).hexdigest())
            with Control(d, 2) as c:
                status(c)
                with bridge(d, c, i) as p:
                    identity(d, i, p)
            state = target.STATE / (d.serial + ".slots.json")
            check(
                state.exists() and json.loads(state.read_text()).get(str(i)) == uid,
                "Commission slot first",
            )
            with target.Route(d, fd, 45, i).owned() as r:
                print(r.flash(path))
            time.sleep(0.35)
            with Control(d, 2) as c:
                status(c)
                with bridge(d, c, i) as p:
                    identity(d, i, p)
                    if build in ("dual", "native"):
                        check(
                            ask(p, "info").startswith("learn "), "Unexpected firmware"
                        )


@contextmanager
def session(indices=(1, 2, 3)):
    d = choose(discover(), PROBE)
    with lock(PROBE), Control(d, 2) as c, ExitStack() as stack:
        status(c)
        ports = {}
        for i in indices:
            p = ports[i] = stack.enter_context(bridge(d, c, i))
            identity(d, i, p)
            check(ask(p, "info").startswith("learn "), "Wrong firmware")
        yield ports


def sample(ps, rate, lanes, seconds):
    try:
        for i in (2, 3, 1):
            ask(ps[i], f"arm {rate} {lanes}")
        time.sleep(seconds)
        for i in (1, 2, 3):
            ask(ps[i], "stats")
    finally:
        for p in ps.values():
            try:
                ask(p, "stop")
            except Exception as e:
                print("STOP FAILED", e)


if __name__ == "__main__":
    op, *args = sys.argv[1:]
    if op in ("install", "restore"):
        install([int(i) for i in args[0]], args[1] if op == "install" else "restore")
    elif op == "cmd":
        i = int(args[0])
        with session([i]) as ps:
            for s in args[1:]:
                ask(ps[i], s, 30)
    elif op == "sweep":
        with session() as ps:
            for item in args:
                r, l, t = item.split(",")
                sample(ps, int(r), int(l), float(t))
    elif op == "bus":
        with session() as ps:
            for hz in (50000, 100000):
                ask(ps[1], f"scan {hz} 100")
            ps[1].timeout = 10
            ps[1].write(b"scan 50000 300\n")
            time.sleep(0.28)
            ask(ps[2], "restart")
            print(ps[1].read_until(size=500))
            ask(ps[2], "info")
            ask(ps[3], "info")
            ask(ps[1], "sense")
