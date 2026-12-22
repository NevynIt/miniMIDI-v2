"""Disposable Linux inventory, device loss, controller and storage rehearsal."""
from pathlib import Path
import ctypes as C
import os
import shutil
import sys
import tempfile
from crossing import Engine, Session, inventory, Decoder, PCM, Port, APC


class FakePort:
    def __init__(self, _, addr, role):
        self.role, self.addr, self.decoder = role, addr, Decoder()
        self.buffer = b''
        self.image = b''

    def receive(self):
        data, self.buffer = self.buffer, b''
        return self.decoder.messages(data)

    def lights(self, image):
        self.image = image

    def close(self):
        self.buffer = b''


class Output:
    def __init__(self, _, addr):
        self.addr = addr
        self.data = bytearray()

    def write(self, data):
        self.data.extend(data)

    def close(self):
        self.closed = True


class Partial:
    def __init__(self):
        self.data = bytearray()

    def snd_rawmidi_write(self, handle, buf, size):
        assert len(buf) == size.value
        self.data.extend(buf[:7])
        return min(7, len(buf))


def card(index, vid, serial, names):
    path = proc / f'card{index}'
    path.mkdir()
    (path/'usbid').write_text(vid)
    for name in names:
        (path/name).write_text('Input 0\nOutput 0\n' if name.startswith('midi') else '')
    usb = tmp/'usb'/str(index)
    usb.mkdir(parents=True, exist_ok=True)
    (usb/'serial').write_text(serial)
    syspath = sysfs / path.name
    syspath.mkdir(exist_ok=True)
    (syspath/'device').symlink_to(usb/'interface')
    return path


def start():
    return Session(Engine(sys.argv[1:]), projects, None,
                   lambda: inventory(proc, sysfs, tmp/'no-media'), FakePort, Output)


def ok(*commands):
    for cmd in commands:
        result = s.command(cmd)
        assert result == 'ok', (cmd, result)


def status(*matches):
    text = s.command('status')
    for match in matches:
        assert match in text, (match, text)


def render(n):
    blocks = []
    while n:
        size = min(n, 2048)
        _, good, data = s.e.block(size)
        assert good
        blocks.append(data)
        n -= size
    return b''.join(blocks)


def key(mask):
    for _ in range(2):
        assert s.e.call(f'sample {mask}') == 'ok'
        render(480)


with tempfile.TemporaryDirectory() as root:
    tmp = Path(root)
    proc, sysfs, projects = tmp/'proc', tmp/'sys', tmp/'files'
    for folder in (proc, sysfs, projects):
        folder.mkdir()
    shutil.copy('../reference/Crossing.mmp', projects)
    # ALSA null plugin only. No system config, device enumeration or PCM hardware.
    conf = tmp/'alsa.conf'
    conf.write_text('pcm.digital { type null }\n')
    os.environ['ALSA_CONFIG_PATH'] = str(conf)
    lib = C.CDLL('libasound.so.2')
    lib.snd_pcm_writei.restype = C.c_long
    s = start()
    status('enabled=0', 'slots=1', 'hat=0', 'running=0')
    assert not any(render(480))
    assert s.command('enable').startswith('error')
    audio = card(1, '1234:abcd', 'main', ['pcm0p', 'pcm0c'])
    first = card(2, '2222:bbbb', 'kbd', ['midi0'])
    card(3, '3333:dddd', 'p85', ['midi0'])
    card(4, APC, 'APC-A', ['midi0', 'midi1'])
    card(5, 'cafe:4052', 'other', ['midi0', 'pcm0p'])
    s.refresh()
    assert s.problems['keys'] == 'ambiguous'
    ok('bind keys 2222:bbbb@kbd/in0.0', 'bind piano 3333:dddd@p85/in0.0')
    assert s.active['a'][1] == ('hw:4,0,0', 'hw:4,1,0')
    ok('enable', 'note 1 60 101')
    assert s.cycle()
    out = s.output
    assert any(out.data)
    sink = PCM(lib, 'digital')
    sink.write(bytes(out.data))
    sink.close()
    ok('local 1 128 60 42', 'activate 10')
    msg = s.ports['a'][1].image
    port = object.__new__(Port)
    port.lib, port.pending, port.last, port.tx = Partial(), b'', {}, None
    for _ in range(30):
        port.lights(msg)
    assert port.lib.data == b''.join(msg[i+1:i+4] for i in range(0, 220, 4))
    assert len(port.lib.data) == 165
    card(6, 'abcd:0001', 'more', ['pcm1p'])
    (card(7, APC, 'APC-B', ['midi0'])/'midi0').write_text('Input 0\nInput 1\n')
    s.refresh()
    ok('bind b 09e8:004e@APC-B/apc')
    assert s.active['b'][1] == ('hw:7,0,0', 'hw:7,0,1')
    assert s.output is out and out.addr == 'plughw:1,0'
    assert s.command('bind a 09e8:004e@APC-B/apc').startswith('error')
    print('silent default, local audio to ALSA null, six input roles, partial panel writes, stable playback')
    ok('load Crossing', 'enable', 'activate 2', 'activate 10')
    keybed = s.ports['keys'][0]
    keybed.buffer = bytes([144, 60, 101, 64, 248, 96, 153, 36, 90])
    assert s.cycle()
    status('held=3')
    assert s.command('route 1 2').startswith('error')
    keybed.buffer = bytes([176, 64, 127])
    s.cycle()
    shutil.rmtree(first)
    s.refresh()
    status('held=0', 'missing')
    card(8, '2222:bbbb', 'kbd', ['midi0'])
    s.refresh()
    assert s.ports['keys'][0].addr == 'hw:8,0,0'
    s.ports['piano'][0].buffer = bytes([144, 48, 101, 67, 93, 128, 48, 0, 67, 0])
    assert s.cycle()
    assert any(s.output.data)
    ok('panic')
    assert not s.output and not any(render(1024))
    ok('resume', 'enable')
    s.cycle()
    shutil.rmtree(audio)
    s.refresh()
    assert not s.output and 'main' not in s.active
    assert s.command('enable').startswith('error')
    card(9, '1234:abcd', 'main', ['pcm0p'])
    s.refresh()
    assert 'main' in s.active and not s.cycle()
    print('running status, held route refused, release on loss, serial rebind, panic, silent PCM recovery')
    ok('load -', 'route 1 3', 'program 2 3', 'save Duo', 'boot Duo', 'save Separate')
    assert s.command('save Duo') == 'error exists'
    assert s.command('save ../x').startswith('error')
    (projects/'Bad.mmp').write_bytes(b'bad')
    ok('enable', 'note 1 60 100')
    assert s.command('load Bad').startswith('error')
    assert s.command('boot Bad').startswith('error')
    assert any(render(1024))
    s.close()
    s = start()
    status('enabled=0', 'running=0', 'slots=3', '"boot": "Duo"')
    assert len(s.ports)==4
    ok('boot -', 'load -')
    key(0)
    key(1)
    key(0)
    key(128)
    assert any(render(480))
    key(0)
    key(16)
    key(0)
    key(16)
    key(0)
    key(128)
    status('hits=1', 'rows=1')
    key(0)
    key(2)
    key(0)
    ok('seek 5')
    status('step=5', 'first=5')
    ok('seek 32')
    status('step=32', 'first=29')
    render(6000)
    status('step=1', 'first=1')
    key(4)
    status('enabled=0', 'panic=1')
    assert not any(render(480))
    print('Save As, failed open retained notes, validated boot, restart, HAT key masks, held edit, follow and Panic')
    ok('load -', 'enable', 'print 4800', 'note 1 62 100')
    render(5040)
    ok('note 1 62 0', 'dub')
    status('queued_dub=1')
    render(9360)
    status('queued_dub=0', 'take=2 previous=1')
    ok('unloop', 'save Print', 'load Print', 'enable', 'loop')
    assert any(render(4800))
    ok('unloop', 'undo', 'loop')
    assert any(render(4800))
    s.close()
    print('off-boundary overdub, two-generation save, reload, replay, undo passed')
    from crossing import control, request
    from threading import Event, Thread
    import time
    path = str(tmp / 'control')
    running = Event()
    running.set()
    server = Thread(target=control, args=(start(), path, running.is_set))
    server.start()
    try:
        for i in range(100):
            if Path(path).exists():
                break
            time.sleep(.01)
        assert 'enabled=0' in request('status', path)
        assert request('load Print', path) == 'ok'
        assert request('enable', path) == request('loop', path) == 'ok'
        assert request('panic', path) == 'ok'
        assert 'panic=1' in request('status', path)
    finally:
        running.clear()
        server.join(5)
        assert not server.is_alive()
    print('local control socket, headless startup, load, playback, Panic and shutdown passed')
