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
        size = 480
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
    for song in Path("pack").glob("*.mmp"): shutil.copy(song,projects)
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
    ok('note 1 60 0', 'activate 10')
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
    assert not s.output and not any(render(960))
    ok('resume', 'enable')
    s.cycle()
    shutil.rmtree(audio)
    s.refresh()
    assert not s.output and 'main' not in s.active
    assert s.command('enable').startswith('error')
    card(9, '1234:abcd', 'main', ['pcm0p'])
    s.refresh()
    assert 'main' in s.active and not s.cycle()
    from crossing import SONGS
    def tap(note):
        for st,v in [(144,127),(128,0)]:
            reply=s.incoming(103,st,note,v)
            assert reply=='ok',reply
    def peak(n):
        return any(render(480*n))
    ok('load Crossing')
    for _ in range(2):
        for st,v in [(144,127),(128,0)]:
            for n in ([98,93] if v else [93,98]):
                assert s.incoming(103,st,n,v)=='ok'
        s.cycle()
        assert bool(s.output)==(_==0)
    print('APC Shift Record monitor toggle passed')
    key(0)
    key(1)
    key(0)
    key(128)
    assert peak(2)
    key(0)
    for k in [16,0,16,0,128,0,2,0]:key(k)
    ok('seek 5')
    status('first=5')
    ok('seek 32')
    render(6240)
    status('first=1')
    key(4)
    status('panic=1')
    print('HAT enable, note, edit, play, follow, wrap and panic')
    for i,name in enumerate(SONGS):
        ok('page 0 7')
        tap(33+i)
        tap(33+i)
        assert s.state()[4]==14
        ok('enable','play')
        assert peak(150)
        ok('stop')
    ok('load Crossing','page 0 9','mix 2 80')
    tap(24)
    ok('mix 2 50')
    tap(32)
    assert s.state()[322]==80
    ok('page 0 4','copy')
    tap(32)
    ok('paste')
    tap(24)
    tap(24)
    assert s.state()[342:344]==(0,1),s.state()[342:344]
    print("macro recalled volume 80, Steps copy and double-confirmed paste")
    ok('page 0 7')
    tap(27)
    assert s.state()[256]==2
    ok('enable','backing','mute')
    assert not peak(50) and s.state()[6]
    ok('stop','load Crossing','enable')
    for i in range(136):
        ok(f'program 1 {16+i}',f'note 1 {60 if i<128 else 36} 110')
        assert peak(45),i
        ok('panic','resume','enable')
    print('APC A Files four arrangements, Brass pick, backing, 128 GM programs + eight kits sounded')
    ok('load Crossing','enable')
    for i in range(1,17):
        ok(f'activate {i}')
        for k in range(60,64):ok(f'note {i} {k} 97')
    assert peak(4)
    status('voices=64')
    ok('panic','resume','enable','trim 0 0','note 10 36 110')
    assert not peak(5)
    ok('note 10 36 0','trim 0 100','note 10 36 110')
    assert peak(5)
    print('16 parts, 64 concurrent voices and isolated drum trim')
    ok('load Crossing','enable','print 10','note 1 62 90')
    assert peak(20)
    ok('note 1 62 0')
    peak(990)
    ok('dub')
    peak(1990)
    ok('unloop','save Print','load Print','enable','loop')
    assert peak(20)
    ok('unloop','undo','loop')
    assert peak(20)
    print('ten-second print, queued overdub, portable save, reload, undo')
    ok('song Red-Line')
    for scene in range(5):
        for n in range(1,33):
            ok(f'steps {scene} {n}')
            assert s.state()[346+scene]==n
    assert s.command('steps 0 33').startswith('error')
    assert s.command('chain 0 9').startswith('error')
    order=sum(v<<(3*i) for i,v in enumerate([0,1,2,3,4,0,2,3]))
    ok(f'chain {order} 8','save Eight','load Eight')
    assert s.state()[345]==order
    ok('steps 0 8','steps 4 16','chain 32 3','save AEA','load AEA','enable','play','mute')
    assert s.incoming(101,144,61,97)=='ok'
    ok('mix 2 85')
    assert not peak(145) and s.state()[351]==4
    assert s.incoming(101,128,61,0)=='ok'
    ok('enable','stop','chain 2304 5','program 1 56','save Violin')
    shutil.copy(projects/'Violin.mmp','AAEEA.mmp')
    (projects/'Bad.mmp').write_bytes(b'bad')
    assert s.command('load Bad').startswith('error')
    s.close()
    s=start()
    assert s.state()[344:346]==(5,2304) and s.state()[322]==85
    status('program=56','running=0','enabled=0')
    print('A-E lengths, eight-entry order, mute during AEA, AAEEA Violin mix restored stopped')
    s.close()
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
