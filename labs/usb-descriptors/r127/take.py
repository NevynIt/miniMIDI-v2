"""R122 only with --panel. With no panel flag, run only the offline R120 model."""
import argparse
import json
import os
from pathlib import Path
import re
import stat
import sys

ROOT = Path(__file__).resolve().parents[1] / "build/r127"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def resolve(role, port, sysfs=Path("/sys"), dev=Path("/dev"), root=ROOT):
    """No USB control request. Restrict all character nodes to one verified device."""
    require(re.fullmatch(r"[1-9]\d*-\d+(?:\.\d+)*", port), "give a physical USB path")
    base = (sysfs / "bus/usb/devices" / port).resolve(strict=True)
    require(base.name == port, "unexpected USB path")
    for item, expected in (("idVendor", "cafe"), ("idProduct", f"71{ord(role):02x}"),
                           ("serial", json.loads((root / "expected.json").read_text())[role])):
        require((base / item).read_text().strip().lower() == expected.lower(), f"{role} {item} mismatch")
    require((base / "descriptors").read_bytes() == (root / role / "descriptors.bin").read_bytes(),
            "descriptor mismatch")
    def unique(folder, pattern):
        matches = [p for p in (sysfs / "class" / folder).glob(pattern)
                   if base in p.resolve().parents]
        require(len(matches) == 1, f"need one {pattern} on the selected USB path")
        return matches[0]
    def check(p, node):
        s = node.stat()
        require(stat.S_ISCHR(s.st_mode), "expected character device")
        actual = f"{os.major(s.st_rdev)}:{os.minor(s.st_rdev)}"
        require(actual == (p / "dev").read_text().strip(), "device number changed")
    tty = unique("tty", "ttyACM*")
    serial_node = dev / "lab-serial" / tty.name
    if not serial_node.exists():
        serial_node = dev / tty.name
    check(tty, serial_node)
    card = unique("sound", "card[0-9]*").name[4:]
    require(card.isdecimal(), "invalid ALSA card")
    for name in (f"midiC{card}D0", f"pcmC{card}D0p", f"pcmC{card}D0c", f"controlC{card}"):
        check(unique("sound", name), dev / "snd" / name)
    return serial_node, card


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("role", choices=("A", "C"))
    parser.add_argument("run", help="positive increasing take ID or stats")
    parser.add_argument("matrix", choices=("straight", "swap", "left", "right", "mix","onset"), nargs="?", default="straight")
    parser.add_argument("sources", choices=("midi", "A", "C", "both"), nargs="?", default="midi")
    parser.add_argument("--cut", action="store_true", help="close C during held D4 in MIDI-only trial")
    parser.add_argument("--long", action="store_true", help="40-second sustained stereo and MIDI")
    parser.add_argument("--panel", metavar="PORT", help="separately assigned R122 only, rediscover by UID")
    parser.add_argument("--dir", type=Path, default=ROOT / "takes")
    args = parser.parse_intermixed_args()
    require(not os.path.lexists(STOP), "STOP")
    require(args.run == "stats" or (args.run.isdecimal() and 0 < int(args.run) <= 10**9), "invalid run")
    require(args.matrix!="onset" or args.sources=="both","onset needs both desks")
    require(not args.cut or args.sources == "midi", "use cut with MIDI only")
    require(not args.long or args.sources != "midi", "long needs an audio source")
    if args.panel:
        tty, card = resolve(args.role, args.panel)
        cmd = [ROOT / f"client-{args.role}", "--verified-native", tty, card]
    else:
        require(args.run != "stats", "stats reads a separately assigned panel")
        cmd = [ROOT / "fixture", args.role]
    prefix = args.dir / f"{args.run}-{args.role}"
    if args.run != "stats":
        args.dir.mkdir(mode=0o700, parents=True, exist_ok=True)
        require(not list(args.dir.glob(prefix.name + ".*")), "existing trace, use a fresh run or directory")
    os.umask(0o077)
    require(not os.path.lexists(STOP), "STOP")
    cmd += [args.run, args.matrix, args.sources, "cut" if args.cut else "long" if args.long else "full", prefix]
    os.execv(cmd[0], cmd)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError) as err:
        sys.exit(f"Hold — {err}")
