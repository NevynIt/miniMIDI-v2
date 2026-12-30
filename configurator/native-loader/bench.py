"""Local Wired R9 replay only. Never serve a serial port over the network."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import time
import serial

PRIMARY = Path('/workspace/miniMIDI-v2')
SYS = Path('/sys/bus/usb/devices')
DEVICES = {'A': ('5-1', 'A1257247063E2178', '000f', 'rp2350', 'r9_weact'),
           'C': ('3-1', '50447350C057631C', '0003', 'rp2040', 'pico')}


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def guard(run, claim):
    ledger = PRIMARY / 'labs/orchestration/rounds/rounds.py'
    snap = json.loads(subprocess.check_output([sys.executable, ledger, 'status', '--json'], cwd=PRIMARY))
    require(snap['active'].get(run, {}).get('claim') == claim and
            set(snap['rounds'][run]['resources']) == {'bench', 'rp2350'}, 'Missing active Wired R9 claim')


def wait(test):
    for _ in range(100):
        if test():
            return
        time.sleep(.12)
    raise RuntimeError('Timed out waiting for the assigned target')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('role', choices=DEVICES)
    parser.add_argument('action', choices=['install-ram', 'stdio', 'identify', 'designer-flash', 'preview', 'panel'])
    parser.add_argument('run')
    parser.add_argument('claim')
    parser.add_argument('--fixture', choices=['Tracks','Rhythm','Patch','Compact','rack','APC'])
    parser.add_argument('--build', type=Path, default=Path('/tmp/minimidi-native-cycle'))
    args = parser.parse_args()
    role = args.role
    path, uid, rom, target, board = DEVICES[role]
    guard(args.run, args.claim)

    def attr(name):
        try:
            return (SYS / path / name).read_text().strip()
        except OSError:
            return ''

    def tty():
        entries = list(SYS.glob(path + ':*/tty/ttyACM*'))
        if len(entries) != 1:
            return None
        return next((d / entries[0].name for d in [Path('/dev/lab-serial'), Path('/dev')]
                     if (d / entries[0].name).is_char_device()), None)

    def connect():
        require(attr('serial').upper() == uid and attr('idVendor') == '2e8a', 'Wrong USB identity')
        device = tty()
        require(device, 'No serial device on the declared port')
        return serial.Serial(str(device), 115200, timeout=4, write_timeout=2, exclusive=True)

    def send(port, line):
        port.write(line.encode('ascii') + b'\n')
        data = port.read_until(b'\n', 1024)
        require(data.endswith(b'\n'), 'Console timed out or truncated a reply')
        return data.strip().decode('ascii')

    def check(port):
        time.sleep(.16)
        port.reset_input_buffer()
        name = send(port, 'id')
        if name.startswith('{'):
            require(json.loads(name) == dict(ok=True, cmd='id', board=role, uid=uid, build='H28'), 'Not H28')
        else:
            require(name.startswith('MM2 '+target+' '+uid+' 4d4d0201 '), 'Not MM2')
        return name

    with connect() as port:
        name = check(port)
        print(path, name, file=sys.stderr)
        if args.action == 'identify':
            return
        if args.action == 'panel':
            require(name.endswith(' 1 0'), 'Expected an idle installed APC image')
            require(send(port, 'panel') == 'APC1 48000 512', 'Install the APC instrument first')
            try:
                # Read only trusted local event traces. Each event is cable, status, key, value.
                for raw in sys.stdin:
                    data = bytes.fromhex(raw)
                    require(len(data) <= 240 and len(data) % 4 == 0, 'Invalid packet size')
                    require(all(data[i] <= 8 and data[i+1] & 240 in (128,144,176)
                                and data[i+2] <= 127 and data[i+3] <= 127
                                for i in range(0,len(data),4)), 'Invalid MIDI event')
                    port.write(b'tick ' + data.hex().encode() + b'\n')
                    packet = port.read(1416)
                    require(len(packet)==1416 and packet[:4]==b'APC1', 'Incomplete stream packet '+repr(packet[:30]))
                    print(packet.hex(),flush=True)
            finally:
                require(send(port, 'quiet')=='OK', 'Panel stop failed')
            require(send(port, 'id').endswith(' 1 0'), 'Receiver still running')
            return
        if args.action == 'preview':
            require(name.endswith(' 1 0'), 'Need a stopped Designer image')
            port.timeout = 45
            print(send(port,'preview'))
            return
        if args.action == 'stdio':
            require(name.startswith('MM2 '), 'Install the receiver first')
            for line in sys.stdin:
                line = line.rstrip('\n')
                require(line.split(' ')[0] in ('id', 'load', 'group', 'position', 'input', 'cancel', 'data', 'file',
                                                'commit', 'blocks', 'call'), 'Unsupported console command')
                require(len(line) <= 575 and line.isprintable(), 'Bad line')
                print(send(port, line), flush=True)
            return
        if args.action == 'designer-flash':
            from designer_image import validated
            require(name.startswith('MM2 ') and name.endswith(' 0'), 'Expected an idle MM2 board')
            image = validated(args.build, board, args.fixture)
        else:
            image = args.build / 'ram' / board / 'receiver.elf'
            sections = subprocess.check_output(['arm-none-eabi-readelf', '-lW', image], text=True)
            segments = [s.split() for s in sections.splitlines() if s.strip().startswith('LOAD ')]
            require(len(segments) == 1 and int(segments[0][2], 16) == int(segments[0][3], 16) == 0x20000000
                    and 0 < int(segments[0][4], 16) <= int(segments[0][5], 16) < 0x10000,
                    'Require an SRAM-only receiver below the image pool')
            print(image, hashlib.sha256(image.read_bytes()).hexdigest(), segments)
        old = attr('devnum')
        port.write(b'bootsel\n')
        port.flush()
        try:
            print(port.readline())
        except serial.SerialException:
            pass
    wait(lambda: attr('idProduct') == rom and attr('idVendor') == '2e8a' and attr('devnum') not in ['', old])
    guard(args.run, args.claim)
    bus, address = attr('busnum'), attr('devnum')
    wait(lambda: Path('/dev/bus/usb/%03d/%03d' % (int(bus), int(address))).exists())
    time.sleep(.4)
    require(bus == path.split('-')[0] and address == attr('devnum') and attr('idProduct') == rom,
            'Boot target moved')
    subprocess.run(['picotool','load','-v','-x',image,'--bus',bus,'--address',address], check=True, timeout=90 if args.action == 'designer-flash' else 15)
    wait(lambda: attr('devnum') not in ['',address] and attr('serial').upper() == uid and tty())
    time.sleep(.75)
    with connect() as port:
        name = check(port)
        require(name.startswith('MM2 '), 'Unexpected receiver')
        print(name)


if __name__ == '__main__':
    main()
