"""Static checks only. The Pico 2 boot shim precedes the ARM secure image."""
from pathlib import Path
import hashlib, struct

def verify_drive(payload):
    drive = payload[payload.index(b'\xeb\x3c\x90GRIDPICO'):]
    assert drive[43:62] == b'NIGHTTRAIN FAT12   ' and drive[510:512] == bytes([85,170])
    assert drive[512:2048] == drive[2048:3584]
    # The USB lab packer lays out each file in consecutive FAT12 clusters.
    files = {}
    for i, name in enumerate([b'START   HTM', b'PLAY    TXT', b'LICENSE TXT', b'VERSION TXT'],1):
        addr = 7*512 + i*32
        assert drive[addr:addr+11] == name and drive[addr+11] & 1
        cluster, length = struct.unpack_from('<HI',drive,addr+26)
        offset = (9+cluster-2)*512
        content = drive[offset:offset+length]
        assert len(content) == length
        files[name] = content
    page = files[b'START   HTM']
    for data in [page, files[b'PLAY    TXT'], files[b'LICENSE TXT']]:
        assert hashlib.sha256(data).hexdigest().encode() in files[b'VERSION TXT']
    assert files[b'PLAY    TXT'] == Path('pico/PLAY.TXT').read_bytes()
    assert b'miniMIDI Sequencer' in page and b'0x4111' in page and b'score grid ' in page
    assert b'Night Train' in page and b'navigator.serial' in page
    return page

bundles = []
for board, family in [('pico-rp2040', 0xe48bff56), ('pico2-rp2350', 0xe48bff59)]:
    path = Path('artifacts') / ('sequencer-' + board + '.uf2')
    image = path.read_bytes()
    assert len(image) % 512 == 0
    count = 0
    payload = bytearray()
    for start in range(0, len(image), 512):
        a,b,flags,dest,size,index,n,target = struct.unpack_from('<8I', image, start)
        assert (a,b) == (0x0a324655,0x9e5d5157)
        assert image[start+508:start+512] == bytes.fromhex('306fb10a')
        assert flags & 0x2000 and size == 256
        if start == 0 and family == 0xe48bff59 and target == 0xe48bff57:
            assert dest == 0x10ffff00 and flags & 0x8000
            continue
        assert target == family and index == count
        assert dest == 0x10000000 + count*256 and dest < 0x10200000
        assert n == len(image)//512 - (start//512-count)
        payload.extend(image[start+32:start+32+size])
        count += 1
    assert count > 10 and b'miniMIDI Sequencer' in payload
    assert bytes([18,1,0,2,239,2,1,64,254,202,17,65]) in payload
    bundles.append(verify_drive(payload))
    print(board, count, 'pages', hashlib.sha256(image).hexdigest())

assert bundles[0] == bundles[1]
print("Both boards contain the same verified NIGHTTRAIN page,", len(bundles[0]), "bytes")
