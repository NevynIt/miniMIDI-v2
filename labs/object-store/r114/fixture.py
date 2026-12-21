"""Generate a disposable, partitioned card. Known sectors outside the FAT count too."""
from pathlib import Path
import struct
import sys
out = Path(sys.argv[1])
part = (out / 'part.img').read_bytes()
assert len(part) == 768 * 512
disk = bytearray(832 * 512)
disk[446:462] = struct.pack('<B3sB3sII', 0, bytes(3), 1, bytes(3), 32, 768)
disk[510:512] = b'\x55\xaa'
disk[512:1024] = bytes(range(256)) * 2
disk[32*512:800*512] = part
struct.pack_into('<I',disk,32*512+28,32)
tail = bytes((7+13*i)%256 for i in range(512))
disk[-512:] = tail
(out / 'simcard.img').write_bytes(disk)
def array(name, data):
    return 'static constexpr uint8_t '+name+'[]={\n'+',\n'.join(
        ','.join(map(str,data[i:i+32])) for i in range(0,len(data),32))+'};\n'
(out / 'simcard.h').write_text(array('prefix', disk[:-512].rstrip(b'\0')) + array('tail',tail))
