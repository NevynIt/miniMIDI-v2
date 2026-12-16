#!/usr/bin/env python3
"""Host-only Linux USB hotplug selector; no TinyRig runtime dependency.

Idea: publish selected physical-port character nodes in root-owned directories,
rather than grant the development container the entire host USB bus.
"""
import argparse
import fcntl
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile

ROOT = Path("/dev/minimidi-labs")
CONF = Path("/etc/minimidi-labs-usb.json")
HELPER = Path("/usr/local/libexec/minimidi-labs-usb")
RULES = Path("/etc/udev/rules.d/99-minimidi-labs-usb.rules")
TMPFILES = Path("/etc/tmpfiles.d/minimidi-labs-usb.conf")
SYS = Path("/sys/bus/usb/devices")
DIRS = ("usb", "serial", "sound")
PORT = re.compile(r"[1-9]\d*-[1-9]\d*(?:\.[1-9]\d*)*")
ID = re.compile(r"[0-9a-f]{4}:[0-9a-f]{4}")
SERIAL = re.compile(r"tty(?:ACM|USB)\d+")
SOUND = re.compile(r"(?:controlC\d+|(?:midi|ump)C\d+D\d+|pcmC\d+D\d+[cp])")
UID = 1000  # agent UID in the rootful Docker image (no userns remapping)

def read(path):
    return path.read_text().strip()

def checked_config(source):
    data = json.loads(source.read_text())
    ports = data["ports"]
    if not isinstance(ports, list) or not ports:
        raise ValueError("Select at least one dedicated physical USB port")
    names, paths = set(), set()
    for p in ports:
        name, path, ids = p["name"], p["path"], p["ids"]
        if not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9-]*", name):
            raise ValueError("Invalid port name")
        if not isinstance(path, str) or not PORT.fullmatch(path):
            raise ValueError(f"{name}: use an actual Linux physical USB path (e.g. 3-1.2)")
        if name in names or path in paths:
            raise ValueError("Duplicate port name/path")
        names.add(name)
        paths.add(path)
        if not isinstance(ids, list) or not ids or (ids != ["*"] and
                any(not isinstance(i, str) or not ID.fullmatch(i) for i in ids)):
            raise ValueError(f"{name}: use lowercase VID:PID values, or ['*'] on a dedicated port")
        for key in ("serial", "sound"):
            if type(p.get(key, False)) is not bool:
                raise ValueError(f"{name}: {key} must be boolean")
    return ports

def directory(path):
    path.mkdir(mode=0o755, parents=True, exist_ok=True)
    s = path.lstat()
    if not stat.S_ISDIR(s.st_mode) or s.st_uid != 0 or s.st_mode & 0o022:
        raise ValueError(f"Not a protected root-owned directory: {path}")

def replace_file(path, data, mode):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        out.write(data)
        os.fchmod(out.fileno(), mode)
        tmp = Path(out.name)
    tmp.replace(path)

def node_number(sys_path, host_node, majors):
    try:
        # Match the real node and current sysfs identity, not just a filename.
        major, minor = map(int, read(sys_path / "dev").split(":"))
        info = host_node.stat()
        if major in majors and stat.S_ISCHR(info.st_mode) and info.st_rdev == os.makedev(major, minor):
            return info.st_rdev
    except (FileNotFoundError, OSError):
        pass
    return None

def endpoints(kind, pattern, device, destination, host_root, majors, selected):
    for entry in kind.glob("*"):
        if not pattern.fullmatch(entry.name):
            continue
        try:
            if not entry.resolve(strict=True).is_relative_to(device):
                continue
            if removed(entry.resolve(strict=True)):
                continue
        except FileNotFoundError:
            continue
        number = node_number(entry, host_root / entry.name, majors)
        if number is not None:
            selected[destination / entry.name] = number

def removed(path):
    # During remove events, sysfs and /dev may still contain the departing node.
    event = os.environ.get("DEVPATH", "")
    return (os.environ.get("ACTION") == "remove" and event.startswith("/devices/") and
            path.is_relative_to(Path("/sys" + event)))

def desired(ports):
    selected = {}
    for p in ports:
        link = SYS / p["path"]
        try:
            device = link.resolve(strict=True)
            if removed(device):
                continue
            identity = read(device / "idVendor") + ":" + read(device / "idProduct")
            if p["ids"] != ["*"] and identity not in p["ids"]:
                continue
            # Do not expose a hub itself.
            if read(device / "bDeviceClass").lower() == "09":
                continue
            bus = f"{int(read(device / 'busnum')):03d}"
            address = f"{int(read(device / 'devnum')):03d}"
        except (FileNotFoundError, OSError):
            continue
        number = node_number(device, Path("/dev/bus/usb") / bus / address, {189})
        if number is None:
            continue
        selected[ROOT / "usb" / bus / address] = number
        if p.get("serial", False):
            endpoints(Path("/sys/class/tty"), SERIAL, device, ROOT / "serial", Path("/dev"), {166, 188}, selected)
        if p.get("sound", False):
            endpoints(Path("/sys/class/sound"), SOUND, device, ROOT / "sound", Path("/dev/snd"), {116}, selected)
    return selected

def sync():
    if os.geteuid() != 0:
        raise SystemExit("Run host USB configuration/sync as root")
    directory(ROOT)
    for name in DIRS:
        directory(ROOT / name)
    lockdir = Path("/run/minimidi-labs-usb")
    directory(lockdir)
    with (lockdir / "sync.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        selected = desired(checked_config(CONF))
        # Remove stale nodes before publishing replacements. Do not remove
        # directory inodes: the container keeps those directories bind-mounted.
        for name in DIRS:
            for path in (ROOT / name).rglob("*"):
                info = path.lstat()
                if stat.S_ISDIR(info.st_mode):
                    directory(path)
                elif (path not in selected or not stat.S_ISCHR(info.st_mode)
                      or info.st_rdev != selected[path]):
                    path.unlink()
        for path, number in selected.items():
            directory(path.parent)
            if path.exists():
                info = path.lstat()
                if (stat.S_ISCHR(info.st_mode) and info.st_rdev == number and
                        info.st_uid == UID and stat.S_IMODE(info.st_mode) == 0o600):
                    continue
            pending = path.with_name("." + path.name + ".new")
            pending.unlink(missing_ok=True)
            os.mknod(pending, stat.S_IFCHR | 0o600, number)
            os.chown(pending, UID, -1)
            pending.replace(path)

def install(source):
    if os.geteuid() != 0:
        raise SystemExit("Install on the Linux host using sudo")
    ports = checked_config(source)
    replace_file(HELPER, Path(__file__).read_bytes(), 0o755)
    replace_file(CONF, (json.dumps({"ports": ports}, indent=2) + "\n").encode(), 0o644)
    # Reevaluate on device events; discovery itself filters to the exact ports.
    # This also handles a Pico changing VID/PID/device number during flashing.
    rules = "\n".join(f'ACTION=="add|change|remove", SUBSYSTEM=="{subsystem}", RUN+="{HELPER} sync"'
                      for subsystem in ("usb", "tty", "sound")) + "\n"
    replace_file(RULES, rules.encode(), 0o644)
    tmpfiles = "\n".join(f"d {path} 0755 root root -" for path in [ROOT, *(ROOT / n for n in DIRS)]) + "\n"
    replace_file(TMPFILES, tmpfiles.encode(), 0o644)
    subprocess.run(["udevadm", "control", "--reload-rules"], check=True)
    sync()
    print("Selected USB nodes prepared; start the standard container with ./labs.sh up.")

def list_ports():
    for path in sorted(SYS.glob("*")):
        if not PORT.fullmatch(path.name):
            continue
        try:
            print(path.name, read(path / "idVendor") + ":" + read(path / "idProduct"),
                  read(path / "product") if (path / "product").exists() else "")
        except FileNotFoundError:
            continue

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("list")
    sub.add_parser("sync")
    sub.add_parser("check").add_argument("config", type=Path)
    sub.add_parser("install").add_argument("config", type=Path)
    args = parser.parse_args()
    if args.action == "list":
        list_ports()
    elif args.action == "check":
        print(json.dumps(checked_config(args.config), indent=2))
    elif args.action == "install":
        install(args.config)
    else:
        sync()

if __name__ == "__main__":
    main()
