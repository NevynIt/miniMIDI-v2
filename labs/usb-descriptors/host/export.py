"""Produce the firmware header via the same generator as the browser."""

import argparse
import json
import subprocess
from pathlib import Path


def profile_args(profile):
    ports = profile.get("midiPorts", 4)
    labels = profile["strings"]
    if (
        type(ports) is not int
        or ports not in range(1, 7)
        or not isinstance(labels, list)
        or len(labels) != 10 + ports
        or not all(isinstance(s, str) and "\0" not in s for s in labels)
    ):
        raise ValueError("Expected 1 to 6 MIDI ports with matching labels")
    return ["--midi", str(ports), str(profile["channels"]), labels[2], *labels[9:-1]]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("profile", nargs="?", type=Path, help="JSON exported by the workbench")
    args = parser.parse_args()
    params = []
    if args.profile:
        try:
            params = profile_args(json.loads(args.profile.read_text()))
        except (ValueError, KeyError, TypeError, AttributeError) as err:
            parser.error(str(err))
    process = subprocess.run(
        ["build/profile", *params], check=False, capture_output=True, text=True
    )
    if not process.stdout:
        parser.error(process.stderr)
    data = json.loads(process.stdout)
    if process.returncode or data["errors"]:
        parser.error(" ".join(data["errors"]))
    for file, content in [("profile.h", data["header"]), ("profile.json", process.stdout)]:
        path = Path("build") / file
        if not path.exists() or path.read_text() != content:
            path.write_text(content)
    print(
        data["strings"][2],
        data["channels"],
        "channels per direction,",
        data["midiPorts"],
        "MIDI ports",
    )


if __name__ == "__main__":
    main()
