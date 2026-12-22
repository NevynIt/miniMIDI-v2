"""Check the actual UF2, ELF, project and USB descriptor. Reads files only."""
from pathlib import Path
import hashlib
import struct
import subprocess
import sys

work = Path(sys.argv[1])
target = work/'arm'/'crossing'
image = target.with_suffix('.uf2').read_bytes()
raw = target.with_suffix('.bin').read_bytes()
count, rest = divmod(len(image), 512)
assert not rest and 0 <= count*256-len(raw) < 256 and count*256 <= 0x1f0000
xip, ram = 0x10000000, 0x20000000
for j in range(count):
    block = image[j*512:j*512+512]
    assert struct.unpack_from('<8I',block) == (0xa324655,0x9e5d5157,0x2000,xip+256*j,256,j,count,0xe48bff56)
    assert struct.unpack_from('<I',block,508)[0] == 0xab16f30
    page = raw[256*j:256*j+256]
    assert block[32:32+len(page)] == page
sym, size = {}, {}
for row in subprocess.check_output(['arm-none-eabi-nm','-S',target.with_suffix('.elf')],text=True).splitlines():
    fields = row.split()
    if len(fields) >= 3:
        sym[fields[-1]] = int(fields[0],16)
        if len(fields) == 4:
            size[fields[-1]] = int(fields[1],16)
for name in ['hub_set_config','pio_usb_host_frame','tuh_midi_packet_read_n','tuh_msc_read10',
             'tud_descriptor_configuration_cb','tud_msc_read10_cb','tud_audio_set_itf_cb','read_sd',
             'flash_range_erase','flash_range_program','watchdog_enable','rom_reset_usb_boot','f_read']:
    assert name in sym, name
assert sym['__flash_binary_end']-xip == len(raw)
assert sym['__StackTop'] == ram + 264*1024
assert sym['__StackTop']-sym['__StackBottom'] == 32768
gap = sym['__StackBottom']-sym['__end__']
assert gap >= 32768
largest = max(int(line.split('\t')[1]) for file in (work/'arm').rglob('*.su')
              for line in file.read_text().splitlines() if '\t' in line)
assert largest < 16384
scratch = sym['scratch']-xip
reserved = 409600+2*524288+8192
assert not scratch%4096 and raw[scratch:scratch+reserved] == b'\xff'*reserved
assert raw[sym['crossing_mmp']-xip:sym['crossing_end']-xip] == (work/'inputs/R164/reference/Crossing.mmp').read_bytes()
start = sym['snapshot']-xip
assert raw[start:start+131072] == (work/'inputs/snapshot.img').read_bytes()
config = sym['_ZL6config']-xip
desc = raw[config:config+size['_ZL6config']]
assert desc[:2] == bytes([9,2]) and desc[4] == 8 and int.from_bytes(desc[2:4],'little') == len(desc) == 424
(work/'config').write_bytes(desc)
print('UF2',len(image),'bytes',count,'verified RP2040 pages',hashlib.sha256(image).hexdigest())
print('Flash image',len(raw),'includes factory FAT12 131072 and writable reserve',reserved,
      'unused after final UF2 page',16*1024**2-count*256)
print('RAM static',sym['__end__']-ram,'player',size['_ZL6player'],'rig',size['_ZL3rig'],
      'LCD',size['_ZL3lcd'],'stack 32768 gap',gap,'largest compiled frame',largest)
print('Embedded Crossing.mmp, aligned erased ranges, recovery symbols and 424-byte native USB descriptor verified.')
