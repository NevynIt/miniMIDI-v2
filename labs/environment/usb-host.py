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
ROOT_HUB = re.compile(r"usb[0-9]+")
CHAIN = re.compile(r"[1-9]\d*(?:\.[1-9]\d*)*")
SERIAL = re.compile(r"tty(?:ACM|USB)\d+")
SOUND = re.compile(r"(?:controlC\d+|(?:midi|ump)C\d+D\d+|pcmC\d+D\d+[cp])")
UID = 1000  # agent UID in the rootful Docker image (no userns remapping)

def read(path):
    return path.read_text().strip()

def physical_port(device):
    # The kernel bus number may change on reboot. Identify the controller,
    # its root-hub speed domain and the physical downstream port chain.
    hub = next(p for p in device.parents if ROOT_HUB.fullmatch(p.name))
    return (str(hub.parent), read(hub / "speed"), read(device / "devpath"))

def checked_config(source):
    raw = json.loads(source.read_text())["ports"]
    if not isinstance(raw, list) or not raw:
        raise ValueError("Select at least one dedicated physical USB port")
    ports = []
    for entry in raw:
        if not isinstance(entry, list) or len(entry) != 3 or not all(isinstance(s, str) for s in entry):
            raise ValueError("Run ./labs.sh usb-setup to select physical ports")
        controller, speed, chain = entry
        if (not Path(controller).is_relative_to("/sys/devices") or
                ".." in Path(controller).parts or
                not re.fullmatch(r"\d+(?:\.\d+)?", speed) or not CHAIN.fullmatch(chain)):
            raise ValueError("Invalid physical USB topology")
        ports.append(tuple(entry))
    if len(set(ports)) != len(ports):
        raise ValueError("Duplicate physical USB port")
    return ports

def connected():
    devices = []
    for link in sorted(SYS.glob("*")):
        if not PORT.fullmatch(link.name):
            continue
        try:
            device = link.resolve(strict=True)
            if removed(device) or read(device / "bDeviceClass").lower() == "09":
                continue
            key = physical_port(device)
            devices.append((link.name, device, key))
        except (OSError, StopIteration):
            continue
    return devices

def device_label(device):
    parts = []
    for field in ("manufacturer", "product"):
        try:
            parts.append(read(device / field))
        except OSError:
            pass
    try:
        # Informational only: these IDs never enter the saved selection.
        parts.append(read(device / "idVendor") + ":" + read(device / "idProduct"))
    except OSError:
        pass
    return " ".join(parts) or "USB device"

def parse_selection(text, count):
    fields = text.replace(",", " ").split()
    if not fields or any(not re.fullmatch(r"[0-9]+", field) for field in fields):
        raise ValueError("Enter device numbers separated by spaces or commas")
    numbers = list(dict.fromkeys(int(field) for field in fields))
    if any(n < 1 or n > count for n in numbers):
        raise ValueError("Choose only the numbers shown")
    return [n - 1 for n in numbers]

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
    devices = connected()
    for _, device, key in devices:
        if key not in ports:
            continue
        # Fail closed if a controller exposes ambiguous root-hub identities.
        if sum(other == key for _, _, other in devices) != 1:
            continue
        try:
            bus = f"{int(read(device / 'busnum')):03d}"
            address = f"{int(read(device / 'devnum')):03d}"
        except (OSError, ValueError):
            continue
        number = node_number(device, Path("/dev/bus/usb") / bus / address, {189})
        if number is None:
            continue
        selected[ROOT / "usb" / bus / address] = number
        endpoints(Path("/sys/class/tty"), SERIAL, device, ROOT / "serial", Path("/dev"), {166, 188}, selected)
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

def install(ports):
    if os.geteuid() != 0:
        raise SystemExit("Install on the Linux host using sudo")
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

def list_ports(devices, previous=()):
    for i, (name, device, key) in enumerate(devices, 1):
        marker = " [selected]" if key in previous else ""
        print(f"  {i}. {name}  {device_label(device)}{marker}")
    if not devices:
        print("  No connected USB end devices found.")

def select_ports():
    if os.geteuid() != 0:
        raise SystemExit("Run ./labs.sh usb-setup on the host")
    previous = []
    if CONF.exists():
        try:
            previous = checked_config(CONF)
        except (ValueError, KeyError, TypeError):
            print("Previous configuration uses an older format; select the ports again.")
    devices = connected()
    print("Connected USB devices:")
    list_ports(devices, previous)
    if previous:
        missing = [key for key in previous if all(item[2] != key for item in devices)]
        if missing:
            print(f"  {len(missing)} previously selected port(s) currently disconnected.")
    if not devices and not previous:
        raise SystemExit("Connect the Pico(s) and debug probe, then run this again.")
    while True:
        prompt = "Expose device numbers (e.g. 1 3)"
        if previous:
            prompt += ", Enter to keep existing selection"
        prompt += ", q to cancel: "
        try:
            answer = input(prompt).strip()
        except (EOFError, KeyboardInterrupt):
            print("\nCancelled.")
            return
        if answer.lower() == "q":
            return
        if not answer and previous:
            ports = previous
            break
        try:
            indices = parse_selection(answer, len(devices))
            ports = [devices[i][2] for i in indices]
            if any(sum(item[2] == key for item in devices) != 1 for key in ports):
                raise ValueError("Ambiguous physical USB topology; choose another port")
            break
        except ValueError as exc:
            print(exc)
    if not answer:
        print(f"Keeping {len(ports)} saved physical port(s).")
    else:
        print("Selected ports:", ", ".join(devices[i][0] for i in indices))
    install(ports)
    print("Saved by physical port. VID/PID changes and reconnects need no reconfiguration.")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("list", "select", "sync"))
    args = parser.parse_args()
    if args.action == "list":
        list_ports(connected())
    elif args.action == "select":
        select_ports()
    else:
        sync()

if __name__ == "__main__":
    main()
