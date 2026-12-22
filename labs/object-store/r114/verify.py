"""Check both offline WeAct links. Adapted from APC Live performance/check.py."""
import hashlib
from pathlib import Path
import struct
import subprocess

root = Path(__file__).parent
for mode in ('absent', 'simulated'):
    base = Path(mode) / 'apc_live'
    image = base.with_suffix('.bin').read_bytes()
    firmware = Path('R114-' + mode + '.uf2').read_bytes()
    assert len(firmware) % 512 == 0
    payload = bytearray()
    for pos in range(0, len(firmware), 512):
        a,b,flags,address,length,index,count,chip = struct.unpack_from('<8I', firmware, pos)
        assert (a,b) == (0x0A324655,0x9E5D5157)
        assert struct.unpack_from('<I', firmware, pos+508)[0] == 0x0AB16F30
        assert length == 256 and flags & 0x2000
        if chip == 0xE48BFF57:
            assert pos == 0 and address == 0x10ffff00
            continue
        assert chip == 0xE48BFF59 and index * 256 == len(payload)
        assert address == 0x10000000 + len(payload)
        assert count == (len(image)+255)//256
        payload += firmware[pos+32:pos+288]
    assert payload[:len(image)] == image
    names = subprocess.check_output(['arm-none-eabi-nm',base.with_suffix('.elf')],text=True)
    symbols = {parts[2]: int(parts[0],16) for parts in map(str.split,names.splitlines()) if len(parts)==3}
    assert symbols['__flash_binary_end']-0x10000000 == len(image)
    assert 'flash_range_erase' not in symbols and 'flash_range_program' not in symbols
    assert 'r114_msc_reset' in symbols and 'tud_msc_get_maxlun_cb' in symbols
    assert not any('SdReader' in s or 'spi_write_read_blocking' in s for s in symbols)
    assert b'LINE ON' not in image
    for marker in (b'BOOTSEL', b'REBOOT', b'PANIC', b'miniMIDI APC'):
        assert marker in image
    for name in ('START.HTM','RECOVER.TXT'):
        assert (root/'media'/name).read_bytes() == (Path('flash')/name).read_bytes()
        assert (root/'media'/name).read_bytes() in image
    assert ((root/'media/TEST.HTM').read_bytes() in image)==(mode=='simulated')
    assert (root/'media/TEST.HTM').read_bytes()==Path('card/START.HTM').read_bytes()
    static=symbols['__end__']-0x20000000
    free=symbols['__HeapLimit']-symbols['__end__']
    assert static+free==512*1024
    print(f'{mode} flash {len(image)} B static SRAM {static} B heap gap {free} B UF2 {len(firmware)} B')
    print(f'  RP2350 ARM-S payload verified, SHA256 {hashlib.sha256(firmware).hexdigest()}')
for name in ('flash-read.img','sd-read.img'):
    print(name,hashlib.sha256(Path(name).read_bytes()).hexdigest())
