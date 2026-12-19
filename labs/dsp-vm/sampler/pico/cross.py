"""Compare real sample windows across FAT extent boundaries."""

from perform import *

with run() as port:
    cid = mount(port)
    print(request(port, "speed"))
    packet = BUILD / "cross.mmi"
    stage(port, packet, cid)
    count = int.from_bytes(packet.read_bytes()[14:16], "little")
    assert 0 < count < 16
    for run_no in range(5):
        for i in range(count):
            values = []
            for flags in [0, 1] if run_no % 2 == 0 else [1, 0]:
                result = play(port, i, 60, 1, 400, flags)
                values.append(result["pcm"])
            check(values[0] == values[1], "Different audio at run boundary")
    print(request(port, "stats"))
