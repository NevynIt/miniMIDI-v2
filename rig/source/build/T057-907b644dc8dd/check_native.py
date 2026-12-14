import struct
import sys
from pathlib import Path

root = Path(sys.argv[1])
base = 0x10000000
binary = (root / 'yd/mm2_reentry_restore.bin').read_bytes()
assert binary == (root / 'objcopy.bin').read_bytes()
uf2 = (root / 'yd/mm2_reentry_restore.uf2').read_bytes()
count = (len(binary) + 255) // 256
assert len(uf2) == 512 * count and len(binary) <= 4 * 1024 * 1024
for n in range(count):
    block = uf2[n * 512:(n + 1) * 512]
    assert struct.unpack_from('<8I', block) == (
        0x0A324655, 0x9E5D5157, 0x2000, base + n * 256, 256, n, count, 0xE48BFF56)
    assert struct.unpack_from('<I', block, 508) == (0x0AB16F30,)
    assert block[32:288] == binary[n * 256:(n + 1) * 256].ljust(256, b'\0')
print(f'ELF objcopy == SDK BIN == UF2 payload: {len(binary)} bytes; {count} RP2040 blocks; {count*256-len(binary)} zero pad bytes')

symbols = {}
for line in (root / 'native-symbols.log').read_text().splitlines():
    parts = line.split()
    if len(parts) == 4:
        address, size, _, name = parts
        symbols[name] = (int(address, 16), int(size, 16))

def linked(name):
    addr, size = symbols[name]
    offset = addr - base
    assert 0 <= offset < offset + size <= len(binary)
    return binary[offset:offset + size]

assert linked('device_descriptor') == bytes.fromhex('12 01 00 02 EF 02 01 40 FE CA 09 40 02 02 01 02 03 01')
cfg = linked('configuration')
assert len(cfg) == 167 and cfg[:9] == bytes.fromhex('09 02 A7 00 04 01 00 80 32')
interfaces, endpoints, midi_ep, midi_jacks = [], [], [], []
last_interface = last_ep = None
i = 0
while i < len(cfg):
    length, typ = cfg[i:i + 2]
    assert length >= 2 and i + length <= len(cfg)
    d = cfg[i:i + length]
    print(f'{i:3} {d.hex(" ")}')
    if typ == 4:
        last_interface = d[2]
        interfaces.append(tuple(d[2:9]))
    elif typ == 5:
        last_ep = d[2]
        endpoints.append((last_interface, last_ep, d[3], int.from_bytes(d[4:6], 'little'), d[6]))
    elif typ == 0x25:
        assert last_interface == 3 and length == 5
        midi_ep.append((last_ep, *d[2:5]))
    elif typ == 0x24 and last_interface == 3 and d[2] in (2, 3):
        midi_jacks.append(tuple(d[2:5]))
    i += length
assert bytes.fromhex('08 0B 00 02 02 02 00 00') == cfg[9:17]
assert interfaces == [(0,0,1,2,2,0,4),(1,0,2,10,0,0,0),(2,0,0,1,1,0,5),(3,0,2,1,3,0,0)]
assert endpoints == [(0,0x81,3,8,16),(1,2,2,64,0),(1,0x82,2,64,0),(3,3,2,64,0),(3,0x83,2,64,0)]
assert midi_ep == [(3,1,1,1),(0x83,1,1,3)]
assert midi_jacks == [(2,1,1),(2,2,2),(3,1,3),(3,2,4)]
for name in (b'miniMIDI', b'MiniMIDI V2 Reentry YD r2v2', b'Diagnostics', b'Music'):
    assert name+b'\x00' in binary
print('PASS linked descriptor bytes: cafe:4009 bcdUSB 0200 bcdDevice 0202, 4 interfaces, CDC ACM + one MIDI cable, no AudioStreaming')
