"""Decode the compiled PIO image from the offline WeAct build, one tick at a time."""
from pathlib import Path
import re

build = Path(__file__).resolve().parents[1] / "build/r97/base/labs/apc-emulator/build/live/weact_r80"
header = (build / "mono.pio.h").read_text()
program = [int(x, 16) for x in re.findall(r"^\s*0x([\da-fA-F]{4}),", header, re.M)]


def symbol(name):
    return int(re.search(rf"#define r97_mono_{name} (\d+)", header)[1])


def simulate(samples):
    # STATUS is all ones when TX < 1. X, Y, ISR and OSR start at zero.
    pc, wrap, start = map(symbol, ("offset_prime", "wrap", "wrap_target"))
    registers = [0] * 8
    word = iter(samples)
    tx = next(word, 0)
    pin = 0
    ticks, flags = [], []
    while len(ticks) < 4 + len(samples) * 256:
        ins = program[pc]
        op, args, side, delay = ins >> 13, ins & 255, (ins >> 11) & 3, (ins >> 8) & 7
        dest, src = args >> 5, args & 7
        pc = start if pc == wrap else pc + 1
        if op == 3 and args == 1:  # OUT PINS, 1
            pin = registers[7] >> 31
            registers[7] = (registers[7] << 1) & 0xFFFFFFFF
        elif op == 7 and dest == 2:  # SET Y
            registers[2] = args & 31
        elif op == 5:  # MOV, including NOP
            assert not (args & 24) and src in (2, 3, 5, 6, 7) and dest in (2, 6, 7)
            registers[5] = 0xFFFFFFFF if tx is None else 0
            registers[dest] = registers[src]
        elif op == 0:
            take = {0: True, 3: registers[2] == 0, 4: registers[2] != 0}[dest]
            if dest == 4:
                registers[2] = (registers[2] - 1) & 0xFFFFFFFF
            if take:
                pc = args & 31
        elif op == 4 and args == 0x80:  # PULL NOBLOCK
            registers[7] = tx if tx is not None else registers[1]
            tx = next(word, 0)
        elif op == 6 and args == 4:
            assert tx is None
            flags.append((len(ticks) - 4) // 256 + 1)
            tx = next(word, 0)  # a late refill after STATUS belongs to the next frame
        else:
            raise AssertionError(hex(ins))
        ticks.extend([(side & 1, side >> 1, pin)] * (1 + delay))
    return ticks, flags


def check():
    samples = [0, 0x80000000, 0x7fff0000, 0xffff0000, None, 0x80010000]
    samples += [None] * 48 + [1 << i for i in range(16, 32)]
    samples += [None if i % 3 == 2 else ((i * 4079) & 65535) << 16 for i in range(186)]
    ticks, flags = simulate(samples)
    assert flags == [i for i, w in enumerate(samples) if w is None]
    assert len(ticks) == len(samples) * 256 + 4
    assert ticks[:4] == [(0, 0, 0)] * 2 + [(1, 0, 0)] * 2
    for frame, expected in enumerate(samples):
        decoded = 0
        for bit in range(64):
            i = 4 + frame * 256 + bit * 4
            data = ticks[i + 2][2]
            assert ticks[i:i + 4] == [(clock, int(31 <= bit < 63), data) for clock in (0, 0, 1, 1)]
            decoded = (decoded << 1) | data
        assert decoded >> 32 == (decoded & 0xffffffff) == (expected or 0), frame
    print(f"PIO model passed {len(samples)} frames, {len(flags)} FIFO holes, "
          "256 cycles/frame, paired samples and one-bit WS lead")


if __name__ == "__main__":
    check()
