"""Static checks only. The Pico 2 boot shim precedes the ARM secure image."""
from pathlib import Path
import hashlib, struct

for board, family in [('pico-rp2040', 0xe48bff56), ('pico2-rp2350', 0xe48bff59)]:
    path = Path('artifacts') / ('sequencer-' + board + '.uf2')
    image = path.read_bytes()
    assert len(image) % 512 == 0
    count = 0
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
        count += 1
    assert count > 10 and b'miniMIDI Sequencer' in image
    print(board, count, 'pages', hashlib.sha256(image).hexdigest())
