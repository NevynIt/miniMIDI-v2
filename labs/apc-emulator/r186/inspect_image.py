import ctypes as C,struct,hashlib,subprocess,sys
from pathlib import Path as P

image=P('extracted.img')
guest=P('root')
with image.open('rb') as f:
    header=f.read(512)
assert header[510:]==b'\x55\xaa'
disk=header[440:444][::-1].hex()
assert struct.unpack_from('<II',header,454)==(16384,1048576)
assert struct.unpack_from('<II',header,470)==(1064960,4440064)
assert image.stat().st_size==5505024*512
def boot(name):
    return subprocess.check_output(['mtype','-i','extracted.img@@8388608','::'+name])
cmd=boot('cmdline.txt').decode()
fstab=(guest/'etc/fstab').read_text()
assert disk+'-02' in cmd and all(disk+x in fstab for x in ('-01','-02'))
assert ' resize ' in cmd and 'regdom=IT' in cmd
assert all(x in boot('config.txt') for x in (b'dtparam=spi=on',b'auto_initramfs=1'))
print('MBR FAT/root and fstab agree',disk,'IT SPI initramfs resize')
for name in ['start.elf','fixup.dat','bootcode.bin','kernel.img','kernel7.img','kernel8.img',
             'bcm2708-rpi-zero.dtb','bcm2708-rpi-zero-w.dtb','bcm2710-rpi-zero-2-w.dtb']:
    data=boot(name)
    assert len(data)>5000
    if name.endswith('.dtb'): assert data[:4]==bytes.fromhex('d00dfeed')
    print(name,len(data),hashlib.sha256(data).hexdigest())
lib=C.CDLL('libzstd.so.1')
lib.ZSTD_decompress.restype=C.c_size_t
for suffix,arch in [('','v6'),('7','v7'),('8','v8')]:
    raw=boot('initramfs'+suffix)
    data=raw[raw.index(bytes.fromhex('28b52ffd')):]
    buf=C.create_string_buffer(96<<20)
    n=lib.ZSTD_decompress(buf,len(buf),data,len(data))
    assert n<len(buf),n
    data=buf.raw[:n]
    for hook in [b'resize_early',b'set_partuuid',b'resizepart',b'parted']:
        assert hook in data,hook
    mod=next((guest/'usr/lib/modules').glob('*rpi-'+arch))
    assert mod.name.encode() in data
    for drv in ['brcmfmac','spidev','snd-usb-audio']:
        assert list(mod.rglob(drv+'.ko*')) or drv in (mod/'modules.builtin').read_text(),drv
    print(mod.name,'initramfs resize + disk ID update, modules OK')
brcm=guest/'usr/lib/firmware/brcm'
for radio,board in [('43430','zero-w'),('43430b0','zero-2-w'),('43436','zero-2-w'),('43436s','zero-2-w')]:
    for ext in ['bin','txt','clm_blob']:
        if radio=='43436s' and ext=='clm_blob':
            assert b'CLM DATA' in (brcm/'brcmfmac43436s-sdio.bin').read_bytes()
            print('43436s has CLM DATA marker, no separate blob')
            continue
        assert (brcm/f'brcmfmac{radio}-sdio.raspberrypi,model-{board}.{ext}').is_file(),(radio,ext)
assert (guest/'usr/lib/firmware/regulatory.db-debian').is_file() and (guest/'etc/alternatives/regulatory.db').is_symlink()
assert 'WirelessEnabled=true' in (guest/'var/lib/NetworkManager/NetworkManager.state').read_text()
assert not (guest/'etc/modprobe.d/rfkill_default.conf').exists()
assert not list((guest/'etc/NetworkManager/system-connections').iterdir())
assert not list((guest/'etc/ssh').glob('ssh_host*'))
assert not list((guest/'etc/ssl/private').iterdir())
assert all(line.split(':')[1].startswith(('*','!')) for line in (guest/'etc/shadow').read_text().splitlines())
assert (guest/'etc/machine-id').read_text().strip()=='uninitialized'
for name in ['mini-lcd','mini-web','mini-progress','mini-radio','minimidi-crossing15']:
    assert (guest/'etc/systemd/system'/f'{name}.service').read_bytes()==(P(sys.argv[1])/f'{name}.service').read_bytes()
print('Firmware targets present. No saved station, preinstalled host key, machine ID or unlocked password.')
