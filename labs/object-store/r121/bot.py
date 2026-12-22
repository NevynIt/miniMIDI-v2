"""Directed Linux USB Bulk-Only Transport. Never opens a host disk."""
from contextlib import contextmanager
import ctypes
import fcntl
import os
from pathlib import Path
import struct
import errno

class Bulk:
    def __init__(self, fd, guard):
        self.fd = fd
        self.guard = guard
        self.tag = 0

    def ioctl(self, code, payload):
        self.guard()
        return fcntl.ioctl(self.fd, code, bytearray(payload))

    def luns(self):
        value = ctypes.create_string_buffer(1)
        n = self.ioctl(0xc0185500, struct.pack('@BBHHHIP',0xa1,0xfe,0,2,1,1000,ctypes.addressof(value)))
        assert n==1 and value.raw==b'\1'

    def bulk(self, ep, data):
        read = ep&128
        buf = ctypes.create_string_buffer(data) if read else ctypes.create_string_buffer(data,len(data))
        count = self.ioctl(0xc0185502, struct.pack('@IIIP',ep,len(buf),2400,ctypes.addressof(buf)))
        assert count==len(buf),(ep,count,len(buf))
        return buf.raw

    def command(self, lun, cdb, size=0, fail=False):
        self.tag += 1
        write = cdb[0]==0x2a
        assert lun in (0,1) and cdb[0] in (0,3,0x12,0x1a,0x1b,0x25,0x28,0x2a)
        if write:
            assert fail and lun==1 and size==512 and self.synthetic
        self.bulk(3,struct.pack('<4sIIBBB16s',b'USBC',self.tag,size,0 if write else 128,lun,len(cdb),cdb))
        data = b''
        if size:
            ep = 3 if write else 131
            try:
                data = self.bulk(ep,bytes(512) if write else size)
            except OSError as e:
                if not fail or e.errno != errno.EPIPE:
                    raise
                self.ioctl(0x80045515,struct.pack('I',ep))
        csw = struct.unpack('<4sIIB',self.bulk(131,13))
        assert csw==(b'USBS',self.tag,size if fail else 0,int(fail)),(cdb,csw)
        return data

    def blocks(self, lun, lba, count, fail=False):
        return self.command(lun,struct.pack('>BBIBHB',40,0,lba,0,count,0),512*count,fail)

    def ready(self, lun, ready):
        self.command(lun,bytes(6),fail=not ready)
        if not ready:
            self.sense(lun,2,58)

    def sense(self, lun, key, asc):
        d = self.command(lun,bytes([3,0,0,0,18,0]),18)
        assert (d[2]&15,d[12])==(key,asc),d

    def eject(self, lun, eject=True):
        self.command(lun,bytes([27,0,0,0,2 if eject else 3,0]))
        self.ready(lun,not eject)

    def describe(self, lun, count):
        self.ready(lun,True)
        info = self.command(lun,bytes([18,0,0,0,36,0]),36)
        print('Unit',lun,info[8:32],flush=True)
        assert info[8:16]==b'miniMIDI'
        if lun: self.synthetic=info[16:32]==b'TEST IMAGE ONLY '
        assert self.command(lun,bytes([26,0,63,0,4,0]),4)[2]&128
        assert self.command(lun,bytes([37])+bytes(9),8)==struct.pack('>II',count-1,512)

@contextmanager
def attached(guard, ident):
    # Exclusive to the temporary R121 interface, prior to enabling unit 1.
    guard()
    ident('R121')
    root=Path('/sys/bus/usb/devices')
    it=root/'5-1:1.2'
    assert [(it/k).read_text().strip() for k in ('bInterfaceClass','bInterfaceSubClass','bInterfaceProtocol')]==['08','06','50']
    assert (it/'ep_03').exists() and (it/'ep_83').exists()
    dev=root/'5-1'
    assert (dev/'busnum').read_text().strip()=='5'
    num=int((dev/'devnum').read_text())
    with open(f'/dev/bus/usb/005/{num:03d}','r+b',buffering=0) as f:
        ident('R121')
        assert os.fstat(f.fileno()).st_rdev==os.makedev(189,512+num-1)
        assert int((dev/'devnum').read_text())==num
        b=Bulk(f.fileno(),guard)
        if (it/'driver').exists():
            assert (it/'driver').resolve().name=='usb-storage'
            mounts={s.split()[2] for s in Path('/proc/self/mountinfo').read_text().splitlines()}
            assert not any(d.read_text().strip() in mounts for d in it.glob('host*/**/block/*/dev'))
            b.ioctl(0x8108551b,struct.pack('II256s',2,1,b'usb-storage'))
        else:
            b.ioctl(0x8004550f,struct.pack('I',2))
        try:
            b.luns()
            yield b
        finally:
            fcntl.ioctl(f.fileno(),0x80045510,struct.pack('I',2))
