"""Local supervisor. Only --serve enumerates real ALSA devices."""
import ctypes as C
import errno
import struct
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import socket
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent
SOCKET = '/run/minimidi-crossing15/control'
APC = '09e8:004e'
CAP = 32 * 1024 * 1024
ROLES = ('keys', 'a', 'piano', 'b', 'main')


def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ''


def inventory(proc=Path('/proc/asound'), sysfs=Path('/sys/class/sound'), media=Path('/media')):
    """Persistent IDs use USB serial when available, otherwise physical USB path."""
    found = {}
    for card in sorted(proc.glob('card[0-9]*')):
        index = card.name[4:]
        vid = read(card / 'usbid').lower()
        path = (sysfs / card.name / 'device').resolve()
        serial = read(path.parent / 'serial') if vid else ''
        identity = serial or path.name.split(':')[0]
        if identity == 'device':
            identity = read(card / 'id')
        prefix = (vid or 'local') + '@' + re.sub(r'[^a-zA-Z0-9_.-]', '_', identity)

        def add(kind, key, addr):
            found.setdefault(prefix + '/' + key, []).append((kind, addr, vid))

        for pcm in sorted(card.glob('pcm[0-9]*[pc]')):
            kind = 'main' if pcm.name.endswith('p') else 'capture'
            add(kind, pcm.name, f'plughw:{index},{pcm.name[3:-1]}')
        ports = []
        for midi in sorted(card.glob('midi[0-9]*')):
            dev = midi.name[4:]
            text = read(midi)
            subs = re.findall(r'^Input (\d+)', text, re.M)
            if not subs and not re.search(r'^Output ', text, re.M):
                subs = ['0']
            for sub in subs:
                ports.append(f'hw:{index},{dev},{sub}')
            for sub in re.findall(r'^Output (\d+)', text, re.M):
                add('out', f'out{dev}.{sub}', f'hw:{index},{dev},{sub}')
        if vid == APC:
            if not ports and (card/'midi0').exists():
                ports.append(f'hw:{index},0,0')
            if len(ports) == 1:  # Older procfs exposes only the first subdevice.
                ports.append(ports[0].rsplit(',', 1)[0] + ',1')
            if len(ports) == 2:
                add('apc', 'apc', tuple(ports))
        else:
            for addr in ports:
                add('keys', 'in' + addr.split(',', 1)[1].replace(',', '.'), addr)
    try:
        for path in media.iterdir():
            if path.is_dir() and os.path.ismount(path):
                found[str(path)] = [('storage', str(path), '')]
    except OSError:
        pass  # Local project storage does not depend on removable media.
    return found


def atomic(path, data, replace=True):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        try:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
            if replace:
                os.replace(f.name, path)
            else:
                os.link(f.name, path)  # Save As cannot clobber an existing project.
        finally:
            Path(f.name).unlink(missing_ok=True)
    fd = os.open(path.parent, os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


class Engine:
    def __init__(self, argv):
        self.proc = subprocess.Popen(argv, stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def call(self, cmd, data=b''):
        self.proc.stdin.write(cmd.encode() + b'\n' + data)
        self.proc.stdin.flush()
        reply = self.proc.stdout.readline()
        if not reply:
            raise RuntimeError('engine exited')
        return reply.decode().strip()

    def binary(self, cmd):
        reply = self.call(cmd)
        if not reply.startswith('ok '):
            raise ValueError(reply)
        return self.proc.stdout.read(int(reply.split()[1]))

    def block(self, frames=480):
        enabled, panic, ok = map(int, self.call(f'render {frames}').split())
        pcm = self.proc.stdout.read(frames * 4)
        if len(pcm) != frames * 4:
            raise RuntimeError('engine stopped')
        return enabled and not panic, ok, pcm

    def close(self):
        self.proc.stdin.close()
        self.proc.stdout.close()
        if self.proc.wait(timeout=3):
            raise RuntimeError('engine failed')


class Decoder:
    def __init__(self):
        self.status = 0
        self.data = []

    def messages(self, data):
        for byte in data:
            if byte >= 248:
                yield byte, 0, 0
            elif byte >= 128:
                self.status = byte if byte <= 243 and byte != 240 else 0
                self.data.clear()
                if byte == 246:
                    yield byte, 0, 0
            elif self.status:
                self.data.append(byte)
                if len(self.data) == (1 if self.status >> 4 in (12, 13) or self.status in (241, 243) else 2):
                    yield self.status, self.data[0], self.data[1] if len(self.data) == 2 else 0
                    self.data.clear()
                    if self.status >= 240:
                        self.status = 0


def check(result):
    if result < 0:
        raise OSError(-result, os.strerror(-result))
    return result


class PCM:
    def __init__(self, lib, addr):
        self.lib, self.handle = lib, C.c_void_p()
        check(lib.snd_pcm_open(C.byref(self.handle), addr.encode(), 0, 0))
        try:
            # S16_LE, interleaved stereo, one applied clock, 40 ms requested ALSA buffer.
            check(lib.snd_pcm_set_params(self.handle, 2, 3, 2, 48000, 1, 40000))
        except OSError:
            self.close()
            raise

    def write(self, data):
        while data:
            n = self.lib.snd_pcm_writei(self.handle, data, C.c_ulong(len(data) // 4))
            if n == -errno.EPIPE:
                check(self.lib.snd_pcm_prepare(self.handle))
                n = self.lib.snd_pcm_writei(self.handle, data, C.c_ulong(len(data) // 4))
            if not check(n):
                raise OSError('stalled PCM')
            data = data[n * 4:]

    def close(self):
        self.lib.snd_pcm_drop(self.handle)
        self.lib.snd_pcm_close(self.handle)


class Port:
    def __init__(self, lib, addr, role):
        self.lib = lib
        self.rx, self.tx = C.c_void_p(), C.c_void_p()
        self.decoder, self.pending, self.last = Decoder(), b'', {}
        self.role = role
        out = C.byref(self.tx) if role in (103, 106) else None
        check(lib.snd_rawmidi_open(C.byref(self.rx), out, addr.encode(), 2))

    def receive(self):
        buf = C.create_string_buffer(96)
        n = self.lib.snd_rawmidi_read(self.rx, buf, C.c_size_t(len(buf)))
        return self.decoder.messages(buf.raw[:check(n)] if n != -errno.EAGAIN else b'')

    def lights(self, image):
        if not self.pending:
            # Round-robin, eight packets per burst, even during heavy edits.
            for _ in range(55):
                i = getattr(self, 'cursor', 0)
                self.cursor = (i+4)%220
                msg = image[i+1:i+4]
                if self.last.get(i) != msg:
                    self.pending += msg
                    self.last[i] = msg
                    if len(self.pending)>=24:
                        break
        if self.pending:
            n = self.lib.snd_rawmidi_write(self.tx, self.pending, C.c_size_t(len(self.pending)))
            if n != -errno.EAGAIN:
                self.pending = self.pending[check(n):]

    def close(self):
        for h in (self.rx, self.tx):
            if h:
                self.lib.snd_rawmidi_close(h)


SONGS = ('Glass-Harbour', 'Moon-Kite', 'Red-Line', 'Drum-Room')
PICKS = {9 + i//7*8 + i%7: i for i in range(16) if i != 7}
OPS = dict(play=(3,1), stop=(3,0), backing=(3,2), resume=(2,), streams=(4,),
           loop=(5,1), unloop=(5,0), print=(7,), dub=(8,), undo=(9,),
           program=(10,), voices=(11,), note=(12,), profile=(17,), page=(19,),
           route=(21,), gain=(24,), arm=(25,), mix=(28,), copy=(29,0), paste=(29,1),
           kit=(30,), mixed=(31,), trim=(32,), focus=(33,), chain=(34,), steps=(35,))


class Session:
    def __init__(self, engine, folder, lib, scan=inventory, port=Port, pcm=PCM):
        self.e, self.folder, self.lib = engine, folder, lib
        self.scan, self.port, self.pcm = scan, port, pcm
        self.bind = json.loads(read(folder / 'ports.json') or '{}')
        self.active, self.ports, self.problems = {}, {}, {}
        self.output = None
        self.error = ''
        self.tick = 0
        self.refresh()
        self.confirm = None
        self.slot = 1
        self.shift = set()
        self.touch_start = True
        self.dirty = False
        for pad, value in json.loads(read(folder/'trim.json') or '{}').items():
            self.e.call(f'op 32 {pad} {value} 0')
        boot = read(folder / 'boot') or ('Current' if (folder/'Current.mmp').exists() else '')
        if boot:
            self.error = self.command('load ' + boot)
            if self.error == 'ok':
                self.error = ''

    def snapshot(self):
        if not self.dirty:
            return
        try:
            data = self.e.binary('save')
            if self.e.call(f'verify {len(data)}', data) != 'ok':
                raise ValueError('recovery refused')
            atomic(self.folder/'Current.mmp', data)
            self.dirty = False
        except (ValueError, OSError) as exc:
            self.error = str(exc)

    def state(self):
        return struct.unpack('<352i', self.e.binary('view 0'))

    def incoming(self, role, status, key, vel):
        on = status == 144 and vel
        if self.touch_start and 'main' in self.active and vel and (
                (status & 240 == 144 and role not in (103,106)) or
                (on and role in (103,106) and key==91)):
            self.command('enable')
        if role in (103,106) and status in (128,144):
            if key == 98:
                (self.shift.add if on else self.shift.discard)(role)
            if on and key == 93 and role in self.shift:
                self.command('mute' if self.output else 'enable')
            if role == 103 and key < 40 and self.state()[10] == 7:
                i = (4-key//8)*8 + key%8
                if i in PICKS:
                    return self.command(f'program {self.slot} {PICKS[i]}') if on else 'ok'
                if 1 <= i <= 4:
                    if not on:
                        return 'ok'
                    if self.confirm != i:
                        self.confirm = i
                        return 'ok'
                    self.confirm = None
                    return self.command('song ' + SONGS[i-1])
        self.dirty = True
        return self.e.call(f'midi {role} {status} {key} {vel}')

    def drop(self):
        if self.output:
            self.output.close()
            self.output = None

    def disconnect(self, role):
        if role == 'main':
            self.e.call('mute')
            self.drop()
        for port in self.ports.pop(role, []):
            self.shift.discard(port.role)
            self.e.call(f'detach {port.role}')
            port.close()
        self.active.pop(role, None)

    def refresh(self):
        self.found = self.scan()
        self.problems.clear()
        for role in ROLES:
            key = self.bind.get(role)
            kind = {'a': 'apc', 'b': 'apc', 'piano': 'keys'}.get(role, role)
            if key is None and role not in ('b', 'piano'):
                choices = [k for k, entries in self.found.items() if k not in self.bind.values()
                           and entries[0][0] == kind and entries[0][2] not in ('', 'cafe:4052')]
                if len(choices) == 1 and len(self.found[choices[0]]) == 1:
                    key = self.bind[role] = choices[0]
                    self.persist()
                elif choices:
                    self.problems[role] = 'ambiguous'
            if key in (None, '-'):
                continue
            matches = self.found.get(key, [])
            item = matches[0] if len(matches) == 1 and matches[0][0] == kind else None
            if role in self.active and self.active[role] != item:
                self.disconnect(role)
            if not item:
                self.problems[role] = 'missing' if not matches else 'ambiguous or incompatible'
            elif role not in self.active:
                if role != 'main':
                    first = {'keys': 101, 'a': 102, 'piano': 104, 'b': 105}[role]
                    self.ports[role] = []
                    try:
                        for i, addr in enumerate(item[1] if kind == 'apc' else [item[1]]):
                            port = self.port(self.lib, addr, first + i)
                            self.ports[role].append(port)
                            if self.e.call(f'attach {port.role}') != 'ok':
                                raise OSError('player refused attachment')
                    except OSError as exc:
                        self.disconnect(role)
                        self.problems[role] = str(exc)
                        continue
                self.active[role] = item

    def persist(self):
        atomic(self.folder / 'ports.json', json.dumps(self.bind).encode())

    def command(self, line):
        try:
            result = self.execute(line.split())
            if line in ('enable','mute','panic'):
                self.touch_start = False
            if result == 'ok':
                self.dirty = True
            return result
        except (OSError, ValueError) as exc:
            return 'error ' + str(exc)

    def execute(self, args):
        if not args:
            return 'error empty'
        op, *rest = args
        if op == 'status':
            return self.e.call('status') + ' ' + json.dumps(dict(
                ports=self.found, bindings=self.bind, active=self.active, issues=self.problems,
                last_error=self.error, storage=str(self.folder), boot=read(self.folder/'boot'),
                projects=sorted(p.stem for p in self.folder.glob('*.mmp'))))
        if op == 'bind' and len(rest) == 2 and rest[0] in ROLES:
            role, key = rest
            if key != '-' and (key not in self.found or key in
                               [v for k, v in self.bind.items() if k != role]):
                return 'error unavailable or assigned'
            kind = {'a': 'apc', 'b': 'apc', 'piano': 'keys'}.get(role, role)
            if key != '-' and (len(self.found[key]) != 1 or self.found[key][0][0] != kind):
                return 'error ambiguous or incompatible'
            self.disconnect(role)
            self.bind[role] = key
            self.persist()
            self.refresh()
            return 'ok'
        if op == 'target' and len(rest)==1 and 1 <= int(rest[0]) <= 16:
            self.slot = int(rest[0])
            return 'ok'
        if op == 'song' and len(rest)==1 and rest[0] in SONGS:
            result = self.execute(['load', rest[0]])
            return self.execute(['mixed']) if result == 'ok' else result
        if op in ('save', 'boot', 'load') and len(rest) == 1:
            name = rest[0]
            if not re.fullmatch('[A-Za-z0-9_-]{1,48}', name):
                return 'error invalid name'
            path = self.folder / (name + '.mmp')
            if op == 'save':
                if name in ('-', 'Current') or path.exists():
                    return 'error exists'
                data = self.e.binary('save')
                reply = self.e.call(f'verify {len(data)}', data)
                if reply != 'ok':
                    return reply
                atomic(path, data, replace=False)
                return 'ok'
            if name != '-' and not path.is_file():
                return 'error missing ' + name
            data = b''
            if name != '-':
                with path.open('rb') as f:
                    data = f.read(CAP + 1)
                if not 0 < len(data) <= CAP:
                    return 'error project size'
            if op == 'boot':
                reply = self.e.call(f'verify {len(data)}', data)
                if reply == 'ok':
                    atomic(self.folder / 'boot', b'' if name == '-' else name.encode())
                return reply
            reply = self.e.call(f'load {len(data)}', data)
            if reply == 'ok':
                self.drop()
                self.touch_start = True
                self.shift.clear()
                self.confirm = None
                for ports in self.ports.values():
                    for port in ports:
                        port.decoder = Decoder()
                        port.pending, port.last = b'', {}
            return reply
        if op in ('mute', 'panic'):
            self.drop()
        if op == 'panic':
            for ports in self.ports.values():
                for port in ports:
                    port.decoder = Decoder()
        if op == 'enable' and 'main' not in self.active:
            return 'error missing playback'
        if op == 'lights' and rest in (['0'], ['1']):
            return self.e.binary('lights ' + rest[0]).hex()
        if not rest and op in ('enable','mute','panic','end'):
            return self.e.call(op)
        if not all(re.fullmatch('[0-9]{1,8}', x) for x in rest):
            return 'error arguments'
        vals = list(map(int,rest))
        if op == 'lane' and len(vals)==1:
            return self.e.call('lane '+rest[0])
        if op in ('activate','disable') and len(vals)==1:
            return self.e.call(f'op 10 {vals[0]} {-1 if op=="activate" else -2} 0')
        if op == 'seek' and len(vals)==1:
            return self.e.call(f'op 6 {vals[0]-1} 0 0')
        if op in OPS:
            arity = {'program':(2,3),'voices':(3,), 'note':(3,), 'profile':(3,), 'page':(2,),
                     'route':(2,), 'gain':(2,), 'arm':(1,), 'mix':(2,3), 'kit':(1,),
                     'trim':(2,), 'focus':(2,), 'chain':(2,), 'steps':(2,),
                     'streams':(1,), 'print':(1,)}
            if len(vals) not in arity.get(op,(0,)):
                return 'error arguments'
            words = [*OPS[op], *vals]
            if len(words)>4:
                return 'error arguments'
            reply = self.e.call('op '+' '.join(map(str,words+[0]*(4-len(words)))))
            if op == 'trim' and reply=='ok' and len(vals)==2:
                levels = json.loads(read(self.folder/'trim.json') or '{}')
                levels[str(vals[0])] = vals[1]
                atomic(self.folder/'trim.json', json.dumps(levels).encode())
            return reply
        return 'error unknown command'

    def cycle(self):
        for role, ports in list(self.ports.items()):
            try:
                for port in ports:
                    for s, n, v in port.receive():
                        reply = self.incoming(port.role,s,n,v)
                        if reply != 'ok':
                            self.error = reply
                    if port.role in (103, 106) and self.tick % 4 == 0:
                        lamps = bytearray(self.e.binary('lights ' + str(int(port.role == 106))))
                        if port.role==103 and self.state()[10]==7:
                            for i in [1,2,3,4,*PICKS]:
                                lamps[4*i+3] = 3 if self.confirm==i else 21 if i<=4 else 41
                        port.lights(bytes(lamps))
            except (OSError, ValueError) as exc:
                self.disconnect(role)
                self.error = str(exc)
        self.tick += 1
        if self.tick % 500 == 0 and self.dirty:
            state = self.state()
            if not state[6] and not state[15] and not state[5]:
                self.snapshot()
        enabled, ok, pcm = self.e.block()
        if enabled:
            self.touch_start = False
        self.dirty |= bool(ok & 2)
        if not (ok & 1):
            self.error = 'render rejected, check slots and resources'
        if not enabled:
            self.drop()
            return False
        try:
            if 'main' not in self.active:
                raise OSError('missing playback')
            if not self.output:
                self.output = self.pcm(self.lib, self.active['main'][1])
            self.output.write(pcm)
            return True
        except OSError as exc:
            self.error = str(exc)
            self.command('mute')
            return False

    def close(self):
        self.drop()
        self.snapshot()
        for role in list(self.active):
            self.disconnect(role)
        self.e.close()


def serve():
    folder = Path('/var/lib/minimidi-crossing15')
    os.chdir(ROOT)
    for row in (ROOT/'banks.sha256').read_text().splitlines():
        digest, path = row.split()
        if hashlib.sha256(Path(path).read_bytes()).hexdigest() != digest:
            raise RuntimeError('invalid asset '+path)
    for song in (ROOT/'pack').glob('*.mmp'):
        if not (folder/song.name).exists():
            atomic(folder/song.name, song.read_bytes(), replace=False)
    lib = C.CDLL('libasound.so.2')
    for func in (lib.snd_pcm_writei, lib.snd_rawmidi_read, lib.snd_rawmidi_write):
        func.restype = C.c_long
    hat = '--hat' in sys.argv and not Path('/boot/firmware/NOHAT.TXT').exists()
    engine = Engine([ROOT / 'crossing'] + (['--hat'] if hat else []))
    session = Session(engine, folder, lib)
    stopping = []
    signal.signal(signal.SIGTERM, lambda *_: stopping.append(True))
    control(session, SOCKET, lambda: not stopping)


def control(session, path, running=lambda: True):
    with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as server:
        Path(path).unlink(missing_ok=True)
        server.bind(path)
        server.listen(4)
        server.setblocking(False)
        refresh_at = 0
        try:
            while running():
                start = time.monotonic()
                if start >= refresh_at:
                    session.refresh()
                    refresh_at = start + 1
                try:
                    client, _ = server.accept()
                    with client:
                        client.settimeout(.05)
                        client.sendall(session.command(client.recv(200).decode('ascii')).encode())
                except (OSError, UnicodeError):
                    pass
                # ALSA is the clock while active. Bound wake-up jitter while muted.
                if not session.cycle():
                    time.sleep(max(0, start + .010 - time.monotonic()))
        finally:
            session.close()


def request(line, path=SOCKET):
    with socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET) as client:
        client.settimeout(5)
        client.connect(path)
        client.sendall(line.encode())
        return client.recv(65536).decode()


if __name__ == '__main__':
    if sys.argv[1:] in (['--serve'], ['--serve', '--hat']):
        serve()
    else:
        result = request(' '.join(sys.argv[1:]) or 'status')
        print(result)
        sys.exit(int(result.startswith('error')))
