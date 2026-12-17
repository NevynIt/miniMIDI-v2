"""Rebuild and verify every port count on the dedicated RP2040 bench."""

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

from console import Console
from run import ROOT


def sweep():
    results = []
    for n in range(1, 7):
        with Console() as c:
            if c.send("status")["streams"]:
                raise RuntimeError("Close active audio streams before testing")
        profile = Path("build/ports.json")
        profile.write_bytes(subprocess.check_output(["build/profile", "--midi", str(n)]))
        subprocess.run(["make", "firmware", f"PROFILE={profile}"], check=True)
        subprocess.run([sys.executable, "host/deploy.py", "build/pico/mm_usb.uf2"], check=True)
        time.sleep(1)
        subprocess.run([sys.executable, "host/verify.py"], check=True)
        check = json.loads(Path("build/reconnect.json").read_text())
        trial = check["roundtrip"]
        results.append(
            {
                "ports": n,
                "labels": check["before"]["board"]["ports"],
                "bytes": len(check["before"]["board"]["bytes"]),
                "messages": trial["host"]["received"],
                "receivedByPort": trial["afterStop"]["midi"],
                "frames": trial["host"]["checked"],
                "errors": {
                    k: trial["pico"][k] for k in ("late", "under", "over", "miss", "bad", "drops")
                },
                "passed": trial["passed"],
                "firmware": trial["local_uf2_sha256"],
            }
        )
        Path("build/ports-results.json").write_text(json.dumps(results, indent=2) + "\n")
        print(results[-1], flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--flash",
        action="store_true",
        required=True,
        help="Flash the dedicated target six times and leave six ports installed",
    )
    parser.parse_args()
    if Path.cwd() != ROOT:
        parser.error("Run from the lab root")
    subprocess.run(["make", "native"], check=True)
    sweep()
