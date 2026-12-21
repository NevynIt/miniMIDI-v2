"""R120 independent framing check against all four pioasm products. CPU cycles only."""
import re
import struct
from pathlib import Path

root = Path(__file__).resolve().parents[1]


def read(file):
    header = file.read_text()
    programs = {}
    for key in ("lead", "follow", "listen"):
        part = header.split(f"r9_{key}_program_instructions[] = {{")[1].split("};")[0]
        ops = [int(x, 16) for x in re.findall(r"^\s*0x([\da-fA-F]{4}),", part, re.M)]
        start, end = [int(re.search(rf"#define r9_{key}_{n} (\d+)", header)[1])
                      for n in ("wrap_target", "wrap")]
        assert end + 1 == len(ops)
        programs[key] = (ops, start, end)
    return programs


def check_wire(wire, k, role):
    words = struct.unpack(">768H", wire)
    assert words[1::16] == tuple(range(48*k, 48*(k+1)))
    assert not any(words[15::16])
    system = words[::16]
    assert system[1] == (256 | role)
    assert system[8:12] == (0, k, 0, 100)
    a, b = 1, 0
    for i, v in enumerate(words):
        a = (a + (0 if i in (736, 752) else v)) % 65521
        b = (b+a) % 65521
    assert (b, a) == system[-2:]
    offset = 4 if role == 0 else 2
    assert (words[offset], words[offset+1], words[offset-16], words[offset-15]) == (
        0x8000, 0x7fff, 1234, 65536-5678)


def bits(wire):
    return [(v >> n) & 1 for v in wire for n in reversed(range(8))]


def drive(program, source):
    ops, start, end = program
    pc = x = frac = count = 0
    clk, fs, lane = [], [], []
    while True:
        op = ops[pc]
        side = op >> 11 & 3
        pc = start if pc == end else pc+1
        instruction = op & ~0x1800
        if instruction == 0x6001:
            if count == len(source):
                break
            value = source[count]
            count += 1
        elif instruction == 0xa022:
            x = 254
        elif instruction >> 5 == 2:
            if x:
                pc = op & 31
            x -= 1
        else:
            raise AssertionError(hex(op))
        ticks, frac = divmod(frac+4*256+226, 256)
        clk.extend([side & 1]*ticks)
        fs.extend([side >> 1]*ticks)
        lane.extend([value]*ticks)
    rises = [i for i in range(1, len(clk)) if clk[i] and not clk[i-1]]
    assert len(rises) == len(source)
    assert [i for i,t in enumerate(rises) if fs[t]] == list(range(0, len(source), 256))
    assert len(clk) == len(source)//256 * 2500
    return clk, fs, lane


def worker(program, clk, fs, data, producing, skew=0):
    # Both inputs have two cycles of synchronization. Skew adds integral
    # cycles to DATA relative to clock for a sensitivity test. Ideal FIFOs.
    ops, start, end = program
    pc = delay = sent = value = 0
    direction = False
    line = []
    for t in range(-8, len(clk)+6):
        if delay:
            delay -= 1
        else:
            ins = ops[pc]
            op = ins >> 13
            arg = ins & 255
            nxt = start if pc == end else pc+1
            if op == 1:
                assert arg & 127 in (8, 9)
                pin = clk if arg & 1 == 0 else fs
                observed = pin[t-2] if 2 <= t < len(pin)+2 else 0
                if observed != arg >> 7:
                    nxt = pc
                else:
                    delay = (ins >> 8) & 31
            elif op == 7 and arg == 129:
                assert producing and not direction
                direction = True
            elif op == 3 and arg == 1:
                assert producing and direction
                value = data[sent] if sent < len(data) else 0
                sent += 1
            elif op == 2 and arg == 1:
                assert not producing
                index = t-2-skew
                line.append(data[index] if 0 <= index < len(data) else 0)
            else:
                raise AssertionError(hex(ins))
            pc = nxt
        if producing and 0 <= t < len(clk):
            line.append(value)
    return line


def check():
    images = sorted((root / "build/r120/arm").glob("*/*_pio/r9.pio.h"))
    assert len(images) == 4
    pio = read(images[0])
    assert all(read(file) == pio for file in images)
    assert [len(pio[n][0]) for n in pio] == [4, 6, 5]
    vectors = (root / "r120/results/signed.bin").read_bytes()
    check_wire(vectors[:1536], 100, 0)
    check_wire(vectors[1536:], 103, 2)
    # The independent test drives dense alternating bits too. It is not a
    # recording and these raw stress patterns are not application packets.
    source = bits(vectors[:1536] + bytes([0x55, 0xaa])*768)
    clk, fs, leader = drive(pio["lead"], source)
    assert worker(pio["listen"], clk, fs, leader, False) == source
    for payload in (bits(vectors[1536:]) + source[12288:],
                    [1-v for v in source]):
        follower = worker(pio["follow"], clk, fs, payload, True)
        got = worker(pio["listen"], clk, fs, follower, False)
        assert got == payload
        assert worker(pio["listen"], clk, fs, follower, False, 6) != payload
    print("PIO model 4 images, 96 frames, 240000 cycles, 3 x 24576 bits, "
          "FS every 256, +6-cycle follower delay detected")


if __name__ == "__main__":
    check()
