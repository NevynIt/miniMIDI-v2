"""Physical, assigned bench only. Restart slot C and check the mounted USB set."""

import argparse
from pathlib import Path
import re
import subprocess
import time

import target
from bench import PROBE, WORKBENCH, bridge, sample
from link import Control, choose, discover, check, lock
from run import ask, identity, slow, status

EXPECTED = dict(hubs=2, studio=1, audio=1, apc=1)


def counter_addresses():
    elf = Path("artifacts/probe-hub-workbench.elf")
    image = target.target_image(elf)
    check(
        image == target.target_image(elf.with_suffix(".uf2"))
        and WORKBENCH.encode() in image,
        "Expected the matching workbench artifacts",
    )
    symbols = subprocess.check_output(["arm-none-eabi-nm", "-SC", elf], text=True)
    addresses = {}
    for name in ("enum_retry_count", "enum_retry_stages", "idle_status_reclaims"):
        hits = re.findall(rf"^(\w+) 00000004 b {name}(?:\.\d+)?$", symbols, re.M)
        check(len(hits) == 1, f"Missing or ambiguous counter {name}")
        address = int(hits[0], 16)
        check(0x20000000 <= address <= 0x20041FFC and address % 4 == 0, "Outside SRAM")
        addresses[name] = address
    return addresses


def read_counters(d, fd, addresses):
    commands = ";".join(
        f"echo {name}=[read_memory {address:#x} 32 1]"
        for name, address in addresses.items()
    )
    with target.Route(d, fd, 7, 3).owned() as route:
        output = route.call(commands)
    for name in addresses:
        match = re.search(rf"^{name}=(0x[0-9a-fA-F]+)$", output, re.M)
        check(match, f"No reading for {name}")
        print(f"{name}={match[1]}")


def trial(d, c, n):
    status(c)
    with bridge(d, c, 3) as port:
        identity(d, 3, port)
        check(ask(port, "apc") == "APC " + WORKBENCH, "Wrong USB firmware")
        check(ask(port, "reboot") == "OK reboot", "No reboot acknowledgement")
    t0 = time.monotonic()
    early = False
    for wait in (3.6, 8.0):
        time.sleep(max(0, t0 + wait - time.monotonic()))
        row = sample(d, c, 3, "devices")
        print(f"trial={n} seconds={time.monotonic()-t0:.3f} devices={row['devices']}")
        if row["devices"] == EXPECTED:
            check(sample(d, c, 3, "padOff")["output"] == "padOff", "APC not ready")
            early = wait == 3.6
            break
    status(c)
    return early, row["devices"] == EXPECTED


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("count", type=int)
    parser.add_argument("--stop-on-miss", action="store_true")
    parser.add_argument(
        "--counters",
        action="store_true",
        help="Read boot counters over SWD without halting C",
    )
    args = parser.parse_args()
    check(1 <= args.count <= 100, "Use 1 to 100 restarts")
    addresses = counter_addresses() if args.counters else {}
    target.ocd_args = slow
    d = choose(discover(), PROBE)
    timely = present = 0
    with lock(PROBE) as fd:
        for i in range(1, args.count + 1):
            with Control(d, 2) as c:
                early, ready = trial(d, c, i)
            if addresses:
                read_counters(d, fd, addresses)
            timely += early
            present += ready
            if args.stop_on_miss and not ready:
                break
    print(f"trials={i} first_poll_ready={timely} either_poll_ready={present}")
    raise SystemExit(0 if timely == args.count else 1)


if __name__ == "__main__":
    main()
