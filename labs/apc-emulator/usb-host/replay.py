"""Run the linked Waveshare instrument and host callbacks with simulated USB and inter-core queues."""

from collections import deque
from pathlib import Path
import json
import re
import struct
import subprocess
import sys
import unicorn as u
from unicorn import arm_const as arm

build = Path(sys.argv[1])
symbols = subprocess.check_output(
    ["arm-none-eabi-nm", build / "apc_host.elf"], text=True
)
sym = {
    name: int(value, 16)
    for value, name in re.findall(r"^(\w{8}) \w (\S+)$", symbols, re.M)
}
flash, ram, halt = 0x10000000, 0x20000000, 0x101FF000
image = (build / "apc_host.uf2").read_bytes()
assert len(image) % 512 == 0
rom = bytearray()
for n in range(len(image) // 512):
    block = image[n * 512 : (n + 1) * 512]
    a, b, flags, address, length, index, count, chip = struct.unpack_from("<8I", block)
    assert (a, b, flags, length) == (
        0x0A324655,
        0x9E5D5157,
        0xA000 if not n else 0x2000,
        256,
    )
    assert struct.unpack_from("<I", block, 508)[0] == 0xAB16F30
    if n == 0:
        assert (chip, index, count, address) == (0xE48BFF57, 0, 2, 0x10FFFF00)
        continue
    assert (chip, index, count) == (0xE48BFF59, n - 1, len(image) // 512 - 1)
    assert address == flash + len(rom) and address + length <= flash + 2**21
    rom += block[32:288]
linked = (build / "apc_host.bin").read_bytes()
assert len(linked) <= len(rom) < len(linked) + 256 and rom[: len(linked)] == linked
assert b"waveshare_rp2350_usb_c" in rom and "tud_task_ext" not in sym
print("RP2350 Arm UF2 matches linked image, bytes", len(image), len(linked))
cpu = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_MCLASS | u.UC_MODE_THUMB)
cpu.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M33)
cpu.mem_map(flash, 2**21, u.UC_PROT_READ | u.UC_PROT_EXEC)
cpu.mem_write(flash, bytes(rom))
cpu.mem_map(ram, 520 * 1024)
cpu.mem_map(0x400B0000, 4096)  # timer read in the MIDI callback


def read(addr, n):
    return bytes(cpu.mem_read(addr, n))


def word(addr):
    return struct.unpack("<I", read(addr, 4))[0]


cpu.mem_write(
    sym["__data_start__"],
    read(sym["__etext"], sym["__data_end__"] - sym["__data_start__"]),
)


def reg(i):
    return cpu.reg_read(arm.UC_ARM_REG_R0 + i)


def run(start, end):
    try:
        cpu.emu_start(start | 1, end, count=8_000_000)
        assert cpu.reg_read(arm.UC_ARM_REG_PC) == end
    except Exception:
        print(hex(start), "stopped at", hex(cpu.reg_read(arm.UC_ARM_REG_PC)))
        raise


def call(name, *args):
    cpu.reg_write(arm.UC_ARM_REG_SP, sym["__StackTop"])
    cpu.reg_write(arm.UC_ARM_REG_LR, halt | 1)
    for i, arg in enumerate(args):
        cpu.reg_write(arm.UC_ARM_REG_R0 + i, arg)
    run(sym[name] if isinstance(name, str) else name, halt)
    return reg(0)


def stub(name, fn):
    addr = sym[name]

    def invoke(cpu, addr, size, ctx):
        result = fn(reg(0), reg(1), reg(2), reg(3))
        cpu.reg_write(arm.UC_ARM_REG_R0, result or 0)
        cpu.reg_write(arm.UC_ARM_REG_PC, cpu.reg_read(arm.UC_ARM_REG_LR))

    cpu.hook_add(u.UC_HOOK_CODE, invoke, begin=addr, end=addr)


scratch = ram + 0x44000
assert sym["__bss_end__"] < scratch
events, incoming, pending = deque(), deque(), deque()
midi, audio, opened = [], bytearray(), []


def pop(q, ptr):
    if not q:
        return 0
    data = q.popleft()
    cpu.mem_write(ptr, data)
    return len(data)


def identify(addr, vid, pid, _):
    cpu.mem_write(vid, struct.pack("<H", 0x09E8 if addr == 1 else 0xF00D))
    cpu.mem_write(pid, struct.pack("<H", 0x004E if addr == 1 else 0x1001))
    return 1


def select(addr, itf, alt, cb):
    assert (addr, itf, alt) == (2, 1, 1)
    pending.append((cb, word(cpu.reg_read(arm.UC_ARM_REG_SP)), 0))
    return 1


def request(ptr, *_):
    dev, ep, _, _, _, n, data, cb, tag = struct.unpack("<4B5I", read(ptr, 24))
    assert dev == 2
    if ep == 0:
        assert read(n, 8) == bytes([0x22, 1, 0, 1, 3, 0, 3, 0])
        assert read(data, 3) == bytes([128, 187, 0])
        n = 3
    else:
        assert ep == 3 and n == 192
        audio.extend(read(data, n))
    pending.append((cb, tag, n))
    return 1


def complete(result=0):
    cb, tag, count = pending.popleft()
    cpu.mem_write(
        scratch,
        struct.pack(
            "<4B5I", 2, 3 if count == 192 else 0, 0, result, count, 0, 0, cb, tag
        ),
    )
    call(cb, scratch)


stub("tuh_vid_pid_get", identify)
stub("tuh_speed_get", lambda *_: 0)
stub("tuh_interface_set", select)
stub("tuh_control_xfer", request)
stub("tuh_edpt_xfer", request)
stub("tuh_edpt_open", lambda a, b, *_: opened.append(read(b, 7)) or 1)
stub("tuh_midi_packet_read_n", lambda a, b, *_: pop(incoming, b))
stub("tuh_midi_packet_write_n", lambda a, b, *_: midi.append((a, read(b, 4))) or 4)
stub("tuh_midi_write_flush", lambda *_: 1)
stub("queue_try_add", lambda a, b, *_: events.append(read(b, 8)) or 1)
stub("queue_try_remove", lambda a, b, *_: int(bool(pop(events, b))))
for name in sym:
    if name.startswith("_GLOBAL__sub_I_"):
        call(name)
captures = (Path(__file__).parent / "../../stack-boot/r163/captures.inc").read_text()


def attach(addr, index):
    s = re.search(r"cfg%d\[\] = \{([^}]+)\}" % index, captures).group(1)
    cpu.mem_write(scratch, bytes(map(int, s.split(","))))
    assert call("tuh_enum_descriptor_configuration_cb", addr, 0, scratch)
    call("tuh_mount_cb", addr)


def controller():
    cpu.mem_write(scratch, bytes([1, 1, 2, 2]))
    call("tuh_midi_mount_cb", 0, scratch)


def send(data):
    for cable, status, note, vel in struct.iter_unpack("4B", bytes(data)):
        incoming.append(bytes([cable * 16 + (status >> 4), status, note, vel]))
    if incoming:
        call("tuh_midi_rx_cb", 0, len(data))


context = None


def packet():
    global context
    if context is None:
        cpu.reg_write(arm.UC_ARM_REG_SP, ram + 0x70000)
        start = next(addr for name, addr in sym.items() if "runInstrument" in name)
    else:
        cpu.context_restore(context)
        start = cpu.reg_read(arm.UC_ARM_REG_LR)
    run(start, sym["queue_add_blocking"])
    result = reg(1)
    context = cpu.context_save()
    return result


attach(1, 2)
assert not pending
controller()
attach(2, 0)
complete()
complete()
assert opened == [bytes([7, 5, 3, 9, 128, 1, 1])]
trace = json.loads(Path(sys.argv[2]).read_text())
produced = 0
for i, (label, input_data, expected) in enumerate(trace):
    send(input_data)
    while (produced + 63) // 64 * 64 < 512 * (i + 1):
        pkt = packet()
        assert call("dispatchPacket", pkt, produced * 1000 // 48) == 0
        complete()
        produced += 48
while produced < 512 * len(trace):
    call("dispatchPacket", packet(), produced * 1000 // 48)
    complete()
    produced += 48
for i, (label, _, expected) in enumerate(trace):
    samples = struct.unpack_from("<1024h", audio, i * 2048)
    assert (
        samples[::2]
        == samples[1::2]
        == struct.unpack("<512h", bytes.fromhex(expected)[384:])
    ), (i, label)
assert midi and all(idx == 0 and b[0] == 0x19 for idx, b in midi)
print(
    "Waveshare stereo matches WASM",
    len(trace) * 512,
    "frames,",
    len(audio) // 192,
    "USB transfers,",
    len(midi),
    "APC writes",
)

# Drop an in-flight packet on unplug. A delayed completion must not release
# the first transfer to the next device at the same address.
end_us = produced * 1000 // 48
assert call("dispatchPacket", packet(), end_us) == 0
call("tuh_umount_cb", 2)
assert call("dispatchPacket", packet(), end_us + 1000) == 3
before = len(midi)
send([1, 144, 85, 127, 1, 128, 85, 0])
for i in range(4):
    assert call("dispatchPacket", packet(), end_us + 2000 + i * 1000) == 3
assert len(midi) > before
stale = pending.popleft()
attach(2, 0)
complete()
complete()
assert call("dispatchPacket", packet(), end_us + 6000) == 0
pending.appendleft(stale)
complete()
assert call("dispatchPacket", packet(), end_us + 7000) == 4 and len(pending) == 1
complete()
# A controller disconnect silences even a queued packet from a held key.
send([0, 144, 52, 96])
queued = packet()
call("tuh_midi_umount_cb", 0)
assert call("dispatchPacket", queued, end_us + 3000000) == 2
complete()
assert not any(audio[-192:])
controller()
for i in range(4):
    assert call("dispatchPacket", packet(), end_us + 3010000 + 1000 * i) == 0
    complete()
    assert not any(audio[-192:])
print(
    "Card removal, APC-only lamps, busy endpoint, stale completion and held-key disconnect passed"
)
