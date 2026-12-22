"""Private host helpers. No probing outside the assigned physical USB path."""
import os
import subprocess
from pathlib import Path
import serial

ROOT = Path('/sys/bus/usb/devices/3-3')
UID = os.environ['PIZERO_UID'].upper()
if len(UID) != 16 or not all(c in '0123456789ABCDEF' for c in UID):
    raise ValueError('Expected full flash UID')


def gate():
    if os.path.lexists('/tmp/minimidi-watch-20261219/STOP'):
        raise SystemExit('STOP')


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def live():
    gate()
    status = subprocess.check_output([
        'python3', '/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py', 'status'
    ], text=True).splitlines()
    require(os.environ['PIZERO_ASSIGNMENT'] in [s for s in status if s.startswith(
        ('Active R137 by stack-boot (','Active R138 by object-store (','Active R139 by mmedia ('))],
        'Check current PiZero reservation')


def device(pattern, directory):
    gate()
    require((ROOT/'busnum').read_text().strip() == '3' and
            (ROOT/'serial').read_text().strip() == UID, 'Wrong device')
    node, = ROOT.parent.glob(pattern)
    path = Path(directory)/node.name
    require(path.stat().st_rdev == os.makedev(*map(int,(node/'dev').read_text().split(':'))),
            'Hotplug node mismatch')
    return str(path)


def console():
    live()
    path = device('3-3:1.0/tty/ttyACM*','/dev/lab-serial')
    return serial.Serial(path,115200,timeout=2,exclusive=True)


def cmd(port, text):
    gate()
    port.write(text.encode('ascii')+b'\n')
    line = port.readline()
    require(line.endswith(b'\n'), 'Incomplete reply')
    return line.decode('ascii').strip()


def verify(port):
    identity = cmd(port,'id')
    require('chip=RP2040 uid='+UID+' via=usb' in identity, 'Identity mismatch')
    for i in range(20):
        require(cmd(port,f'ping {i}') == f'pong {i} {UID} usb','Ping mismatch')
    print('Identity and 20 pings OK')
    return identity


if __name__ == '__main__':
    with console() as p:
        print(verify(p))
