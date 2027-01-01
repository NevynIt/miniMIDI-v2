"""Run the linked Waveshare instrument and host callbacks with simulated USB and inter-core queues."""

from collections import deque
from pathlib import Path
import re
import struct
import subprocess
import sys
import zlib
import unicorn as u
from unicorn import arm_const as arm

build = Path(sys.argv[1])
symbols = subprocess.check_output(
    ["arm-none-eabi-nm", build / "mpk_host.elf"], text=True
)
sym = {
    name: int(value, 16)
    for value, name in re.findall(r"^(\w{8}) \w (\S+)$", symbols, re.M)
}
flash, ram, halt = 0x10000000, 0x20000000, 0x101FF000
image = Path(sys.argv[2]).read_bytes()
assert len(image) % 512 == 0
zero = struct.unpack_from("<I", image, 28)[0] == 0xE48BFF56
head = int(not zero)
probe = zero and struct.unpack_from("<I", image, 12)[0] == ram
origin = ram if probe else flash
rom = bytearray()
for n in range(len(image) // 512):
    block = image[n * 512 : (n + 1) * 512]
    a, b, flags, address, length, index, count, chip = struct.unpack_from("<8I", block)
    assert (a, b, flags, length) == (
        0x0A324655,
        0x9E5D5157,
        0xA000 if n < head else 0x2000,
        256,
    )
    assert struct.unpack_from("<I", block, 508)[0] == 0xAB16F30
    if n < head:
        assert (chip, index, count, address) == (0xE48BFF57, 0, 2, 0x10FFFF00)
        continue
    assert (chip, index, count) == (0xE48BFF56 if zero else 0xE48BFF59, n - head, len(image) // 512 - head)
    if address == flash + 0x20000:
        assert len(rom) < 0x20000
        rom.extend(bytes(0x20000-len(rom)))
    assert address == origin + len(rom) and address + length <= origin + (264 * 1024 if probe else 2**21)
    rom += block[32:288]
linked = (build / "mpk_host.bin").read_bytes()
assert len(linked) <= len(rom) and rom[: len(linked)] == linked
assert (b"waveshare_rp2040_pizero" if zero else b"waveshare_rp2350_usb_c") in rom and "tud_cdc_n_write" in sym
print("RP2040" if zero else "RP2350", "Arm UF2 matches linked image, bytes", len(image), len(linked))
cpu = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_MCLASS | u.UC_MODE_THUMB)
cpu.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M0 if zero else arm.UC_CPU_ARM_CORTEX_M33)
cpu.mem_map(flash, 2**21, u.UC_PROT_READ | u.UC_PROT_EXEC)

cpu.mem_map(ram, (264 if zero else 520) * 1024)
cpu.mem_write(origin, bytes(rom))
cpu.mem_map(0x40054000 if zero else 0x400B0000, 4096)  # timer read in the MIDI callback


def read(addr, n):
    return bytes(cpu.mem_read(addr, n))


def word(addr):
    return struct.unpack("<I", read(addr, 4))[0]


if not probe:
    cpu.mem_write(
        sym["__data_start__"],
        read(sym["__etext"], sym["__data_end__"] - sym["__data_start__"]),
    )


def reg(i):
    return cpu.reg_read(arm.UC_ARM_REG_R0 + i)


def run(start, end):
    try:
        cpu.emu_start(start | 1, end, count=30000000)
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


if zero:
    # RP2040 uses boot ROM memory functions and a hardware divider.
    stub("__wrap___ctzsi2", lambda v, *_: (v & -v).bit_length() - 1)
    stub("__wrap_memcpy", lambda d, s, n, _: cpu.mem_write(d, read(s, n)) or d)
    stub("__wrap_memset", lambda d, c, n, _: cpu.mem_write(d, bytes([c & 255]) * n) or d)
    def exchange(p, v, *_):
        old = word(p)
        cpu.mem_write(p, struct.pack("<I", v))
        return old
    stub("__atomic_exchange_4", exchange)
    def divide(a, b, *_):
        cpu.reg_write(arm.UC_ARM_REG_R1, a % b)
        return a // b
    stub("__wrap___aeabi_uidiv", divide)
    def signed(a, b, *_):
        a, b = struct.unpack("<ii", struct.pack("<II",a,b))
        q = int(a / b)
        cpu.reg_write(arm.UC_ARM_REG_R1, (a - q*b) & 0xffffffff)
        return q & 0xffffffff
    stub("__wrap___aeabi_idiv", signed)
    if "__wrap___aeabi_uldivmod" in sym:
        def div64(lo,hi,dlo,dhi):
            q,r=divmod(lo+(hi<<32),dlo+(dhi<<32))
            cpu.reg_write(arm.UC_ARM_REG_R1,q>>32)
            cpu.reg_write(arm.UC_ARM_REG_R2,r&0xffffffff)
            cpu.reg_write(arm.UC_ARM_REG_R3,r>>32)
            return q & 0xffffffff
        stub("__wrap___aeabi_uldivmod",div64)

scratch = sym["__bss_end__"] + 64
assert scratch + 2048 < sym["__StackBottom"]
events, incoming, pending = deque(), deque(), deque()
midi, audio, opened = [], bytearray(), []


def pop(q, ptr):
    if not q:
        return 0
    data = q.popleft()
    cpu.mem_write(ptr, data)
    return len(data)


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


stub("tuh_bus_info_get", lambda addr, p, *_: cpu.mem_write(p,bytes([1,8,addr,0])) or 1)
stub("tuh_vid_pid_get", lambda addr, v, p, _: cpu.mem_write(v,bytes([addr,1])) or cpu.mem_write(p,bytes([addr,2])) or 1)
stub("tuh_midi_packet_read_n", lambda a, b, *_: pop(incoming, b))
cdc = deque()
if "pio_usb_device_task" in sym:
    stub("pio_usb_device_task",lambda *_:0)
else:
    assert "pio_usb_host_frame" in sym and "dcd_init" in sym
stub("tud_task_ext",lambda *_:0)
stub("tud_cdc_n_connected",lambda *_:serial)
stub("tud_cdc_n_available",lambda *_:len(cdc))
stub("tud_cdc_n_read",lambda port,dst,*_:pop(cdc,dst))

def controller(idx=0, cables=1):
    cpu.mem_write(scratch, bytes([idx+1, 1, cables, cables]))
    call("tuh_midi_mount_cb", idx, scratch)


def send(data):
    for cable, status, note, vel in struct.iter_unpack("4B", bytes(data)):
        incoming.append(bytes([cable * 16 + (status >> 4), status, note, vel]))
    if incoming:
        call("tuh_midi_rx_cb", 0, len(data))


def inspect_board():
    replies = bytearray()
    stub("tud_cdc_n_write", lambda _, b, n, x: replies.extend(read(b, n)) or n)
    stub("tud_cdc_n_write_available", lambda *_: 2048)
    stub("tud_cdc_n_write_flush", lambda *_: 1)
    stub("tuh_mounted", lambda addr, *_: addr in (1, 8))
    names = []
    def get_name(addr, lang, dst, size):
        assert addr == 1 and lang == 0x409 and size >= 22
        cb, tag = struct.unpack('<II',read(cpu.reg_read(arm.UC_ARM_REG_SP),8))
        data = "MPK mini 3".encode("utf-16le")
        cpu.mem_write(dst,bytes([len(data)+2,3])+data)
        names.append((cb,tag,len(data)+2))
        return 1
    stub("tuh_descriptor_get_product_string", get_name)
    stub("mount_sd", lambda *_: 0)
    stub("sd_ready", lambda *_: present)
    stub("read_sd", lambda sector, *_: int(sector == 0 and valid))
    stub("close_sd", lambda *_: 0)

    def query(command):
        replies.clear()
        for data in [command[:1], command[1:] + b"\n"]:
            cdc.extend(bytes([x]) for x in data)
            call("servicePC")
        return replies.decode().strip()

    assert query(b"id") == ("MMHW1 rp2040-pizero ram" if probe else "MMHW2 rp2040-pizero rack")
    for present, valid in ((0, 0), (1, 0), (1, 1)):
        line = query(b"scan")
        assert line.startswith(f"CHECK1 {present + valid}101080208|MIDI "), line
        assert line.endswith("|END"), line
    assert re.fullmatch(r"CHECK1 2101080208\|MIDI 0..01010102010101[0-9a-f]{12} \|END",query(b"check"))
    cb, tag, count = names[0]
    cpu.mem_write(scratch,struct.pack("<4B5I",1,0,0,0,count,0,0,cb,tag))
    call(cb,scratch)
    assert query(b"check").endswith(" MPK mini 3|END")
    print("PiZero CDC reports hub and keyboard, absent, bad CRC and readable SD")
    if probe:
        send([0,144,60,101])
        assert query(b"check").endswith("000000013c01 MPK mini 3|END")
        call("tuh_midi_umount_cb",0)
        assert query(b"check").endswith("01080208|END")
        print("RAM check USB name, key, channel and removal passed")


if probe:
    serial = True
    assert read(call("tud_descriptor_configuration_cb",0)+4,1) == b"\x02"
    controller()
    inspect_board()
    sys.exit(0)

stub("tuh_speed_get", lambda *_: 0)
stub("tuh_interface_set", select)
stub("tuh_control_xfer", request)
stub("tuh_edpt_xfer", request)
stub("tuh_edpt_open", lambda a, b, *_: opened.append(read(b, 7)) or 1)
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


context = None


def packet():
    global context
    if context is None:
        cpu.reg_write(arm.UC_ARM_REG_SP, sym["_ZZ4mainE10musicStack"] + 16384)
        start = next(addr for name, addr in sym.items() if name.endswith("7runRackEv"))
    else:
        cpu.context_restore(context)
        start = cpu.reg_read(arm.UC_ARM_REG_LR)
    run(start, sym["queue_add_blocking"])
    result = reg(1)
    context = cpu.context_save()
    return result


# Test the installed parser before entering the real-time loop. Recompute the
# outer CRC for invalid internal fields to exercise the loader's own checks.
record = flash + 0x20000
length = word(record + 8)
original = read(record, 32 + length + word(record + 12) + word(record + 16) + 128)
meta = 32 + length - 56
assert original[meta + 32:meta + 36] == b"MM2S"
module_bytes, unit, budget, other, state, rings = struct.unpack_from("<6I", original, meta)
print("modules, unit, buffer pool, other, state, rings", module_bytes, unit, budget, other, state, rings)
assert 0 < rings <= budget
if "M68" in Path(sys.argv[2]).stem:
    assert rings == 43008 and unit == 1024
    assert word(record + 24) == 0x20010000 + 67 * 1024
site = 32 + word(record + meta + 52)
assert site + 8 < meta
for pos, value in [(28, 0), (meta, 1024), (meta + 8, 1024),
                   (meta + 16, 0xfffffff8), (meta + 24, 2),
                   (site, 0xfffffffc), (site + 4, word(record + site)),
                   (24, 0x20010000 + module_bytes - unit)]:
    bad = bytearray(original)
    struct.pack_into("<I", bad, pos, value)
    if pos != 28:
        struct.pack_into("<I", bad, 28, zlib.crc32(bad[:28] + bad[32:]))
    cpu.mem_write(record, bytes(bad))
    assert call("openRack") == 0, pos
# Enumerate the descriptor compiled into the UF2. Enabling MIDI is a property
# of the linked output, independent of the Board Live CDC session.
binding = 32 + length
sample = bool(word(record + 16))
if sample:
    # Feed the production FAT parser through sector I/O, including a file
    # crossing the end of the on-board streaming ring.
    wave = (build / "Clip.wav").read_bytes()
    volume = bytearray(8192*512)
    volume[:3] = bytes.fromhex("eb3c90")
    struct.pack_into("<HBHBHHBH",volume,11,512,1,1,1,64,8192,248,32)
    volume[54:62] = b"FAT16   "
    volume[510:516] = bytes.fromhex("55aaf8ffffff")
    clusters=(len(wave)+511)//512
    for i in range(clusters):
        struct.pack_into("<H",volume,516+i*2,65535 if i+1==clusters else 3+i)
    volume[33*512:33*512+11]=b"CLIP    WAV"
    struct.pack_into("<HI",volume,33*512+26,2,len(wave))
    volume[37*512:37*512+len(wave)] = wave
    stub("sd_ready", lambda *_: 1)
    stub("read_sd_yield",lambda sector,dst,*_:cpu.mem_write(dst,bytes(volume[sector*512:(sector+1)*512])) or 1)
mode = original[binding + 10] >> 4
for choice in (0, 1, 2, 3, mode):
    test = bytearray(original)
    test[binding + 10] = (test[binding + 10] & 15) | (choice << 4)
    struct.pack_into("<I", test, 28, zlib.crc32(test[:28] + test[32:]))
    cpu.mem_write(record, bytes(test))
    assert call("openRack") == (choice < 3)
    if choice >= 3:
        continue
    config = call("tud_descriptor_configuration_cb", 0)
    size = int.from_bytes(read(config + 2, 2), "little")
    assert read(config + 4, 1)[0] == (4 if choice or zero else 2) + 2 * zero
    endpoints = []
    offset = 0
    while offset < size:
        count, kind = read(config + offset, 2)
        assert count >= 2
        if kind == 5:
            endpoints.append(read(config + offset + 2, 1)[0])
        offset += count
    assert offset == size
    assert endpoints == ([0x84] if zero else []) + [0x81, 2, 0x82] + ([3, 0x83] if choice or zero else [])
print("CDC and composite USB descriptors passed, MIDI mode", mode)
if zero:
    running = sym["_ZN12_GLOBAL__N_17runningE"]
    cpu.mem_write(running,struct.pack("<I",1))
controller()
attach(2, 0)
complete()
complete()
assert opened == [bytes([7, 5, 3, 9, 128, 1, 1])]
pc = bytearray()
if zero:
    capture = bytearray()
    fifo = scratch + 1024
    cpu.mem_write(fifo, struct.pack("<IHHHH", 0, 768, 0, 0, 0))
    stub("tud_audio_n_mounted", lambda *_: 1)
    stub("tud_audio_n_get_ep_in_ff", lambda *_: fifo)
    stub("tud_audio_n_write", lambda i, p, n, _: capture.extend(read(p,n)) or n)
    cpu.mem_write(scratch, bytes([1, 11, 1, 0, 1, 0, 0, 0]))
    assert call("tud_audio_set_itf_cb", 0, scratch)
def play(ms):
    start=len(audio)
    for i in range(ms):
        if sample: call("serviceSamples")
        pkt=packet()
        assert call("dispatchPacket",pkt,len(audio)//192*1000)==0
        complete()
        msg=read(pkt+196,128)
        assert msg[:4]==b'MMR1'
        pc.extend(msg)
        if zero:
            call("capturePC", pkt+4)
            assert capture[-192:] == audio[-192:]
        samples=struct.unpack('<96h',audio[-192:])
        assert samples[::2]==samples[1::2]==struct.unpack('<48h',msg[32:])
    return max(map(abs,struct.unpack('<%dh'%(ms*96),audio[start:])))

# Only the SDK I/O calls are mocked. Run the board's CDC parser, frame
# boundary detection, heartbeat gate, routing and packet generation.
pc_in = deque()
pc_out, hub_out, flushes, direct_out = [], [], [], []
ready = True
blocked = False
serial = False
stub("tud_midi_n_mounted", lambda *_: ready)
stub("tud_suspended", lambda *_: 0)
stub("tud_midi_n_packet_read", lambda port, b, *_: bool(pop(pc_in, b)))
stub("tud_midi_n_packet_write", lambda port, b, *_: 0 if blocked else (direct_out if read(b,1)[0] >> 4 else pc_out).append(read(b,4)) or 1)
stub("tuh_midi_packet_write_n", lambda a,b,n,*_: 0 if blocked else hub_out.append((a,read(b,n))) or n)
stub("tuh_midi_write_flush", lambda a,*_: flushes.append(a) or 4)
if mode:
    # PC -> hub works before the first heartbeat. No local or reflected event.
    back = bytes([9, 0x93, 73, 92])
    pc_in.extend([bytes([0x79, 0x93, 73, 90]), back])
    blocked = True
    call("servicePC")
    assert not hub_out and not pc_out and not events
    blocked = False
    call("servicePC")
    assert hub_out == [(0, back)] and flushes == [0] and not pc_out and not events
    # A disappearing sink cannot leak a retried packet into a new instrument.
    blocked = True
    pc_in.append(back)
    call("servicePC")
    call("tuh_midi_umount_cb",0)
    blocked = False
    controller()
    call("servicePC")
    assert hub_out == [(0,back)]
if mode == 1:
    # Short tap outside the musical filter, channel split, bend, clock and
    # program select. The MPK split must not duplicate system messages.
    messages = [bytes(m) for m in [
        [9,144,31,91],[8,128,31,0],[9,153,36,118],[8,137,36,0],
        [11,176,70,0],[14,224,1,65],[10,160,50,45],[13,208,92,0],
        [12,192,0,0],[3,242,5,0],[15,248,0,0],[15,250,0,0],[15,252,0,0]]]
    incoming.extend(messages + [bytes([9,145,44,100])])
    call("tuh_midi_rx_cb",0,len(incoming)*4)
    play(2)
    blocked = True
    call("servicePC")
    assert not pc_out
    blocked = False
    call("servicePC")
    assert pc_out == messages, pc_out
    print("Bridge without CDC, direct events, channel split, no echo, retry passed")
    pc_in.append(back)
    call("servicePC")
    ready = False
    send([0,144,46,99,0,128,46,0])
    play(2)
    call("servicePC")
    call("servicePC")
    assert hub_out[1:] == [(0,back),(0,bytes([11,179,64,0])),(0,bytes([11,179,123,0]))]
    del hub_out[1:]
    ready = True
    call("servicePC")
    assert pc_out[len(messages):] == [bytes([11,ch,cc,0]) for ch in (176,185) for cc in (64,123)]
    pc_out.clear()
    call("tuh_midi_umount_cb",0)
    controller()
serial = True
if zero and not sample:
    inspect_board()
if sample:
    replies=bytearray()
    stub("tud_cdc_n_write", lambda _, b, n, x: replies.extend(read(b,n)) or n)
    stub("tud_cdc_n_write_flush", lambda *_: 1)
    def ask(text):
        replies.clear()
        cdc.extend(bytes([v]) for v in (text+"\n").encode())
        while cdc:
            call("servicePC")
        return replies.decode().strip()
    assert ask("dir 2f").lower()=="f "+b"CLIP.WAV".hex()
    assert ask("next")=="END"
    assert ask("rack %x"%len(original))=="OK"
    assert ask("ready")=="WAIT"
    # Run the music core until the packet boundary acknowledges Stop.
    cpu.reg_write(arm.UC_ARM_REG_SP,sym["_ZZ4mainE10musicStack"]+16384)
    start=next(addr for name,addr in sym.items() if name.endswith("7runRackEv"))
    cpu.emu_start(start|1,halt,count=200)
    assert not word(running)
    assert ask("ready")=="OK"
    assert ask("data 1 11")=="ERR offset"
    for i in range(0,len(original),256):
        assert ask("data %x %s"%(i,original[i:i+256].hex()))=="OK"
    assert ask("commit 1")=="ERR checksum"
    assert ask("commit %x"%zlib.crc32(original))=="OK"
    assert ask("id")=="MMHW2 rp2040-pizero rack"
    assert ask("media")=="MEDIA 0"
    print("SD directory, serial replacement, offset and CRC checks passed")
    send([0,144,60,127])
    assert play(220)>0
    assert any(audio[-1920:])
    whole = bytes(audio)
    loop=Path(sys.argv[2]).stem=="loop"
    play(55)
    assert any(audio[-1920:])==loop
    send([0,128,60,0])
    play(12)
    send([0,144,60,127])
    mark=len(audio)
    assert play(220)>0
    again=bytes(audio[mark:])
    assert whole[:30000] in again
    pcm=bytes(x for j,x in enumerate(whole) if j%4<2)
    print("WAV first samples",struct.unpack("<12h",pcm[:24]))
    if (build/"Clip.pcm").exists():
        assert pcm==(build/"Clip.pcm").read_bytes()[:len(pcm)]
    print("ARM playback past 16 KiB, note end and retrigger passed")
    sys.exit(0)
def virtual(bus,status,n,v):
    for chunk in ([245,bus],[status,n,v]):
        cdc.extend(bytes([x]) for x in chunk)
        call("servicePC")
        assert not cdc
queued=len(events)
virtual(0,144,61,100)
assert len(events)==queued
virtual(13,254,0,0)
assert play(48)==0
print("idle, flags",pc[5])
send([0,144,60,101])
a=play(120)
call("servicePC")
if mode:
    assert pc_out == [bytes([9,144,60,101])], pc_out
send([0,128,60,0,0,153,36,117])
b=play(95)
send([0,137,36,0])
print("MPK keys / Kit",a,b)
assert a>0 and b>0
virtual(15,176,123,0)
assert play(48)==0
virtual(0,144,60,104)
c=play(130)
print("APC1 to rack",c)
assert c
virtual(0,128,60,0)
virtual(15,176,123,0)
assert play(48)==0
virtual(3,144,63,92)
d=play(130)
print('Tracks to rack',d)
assert d
virtual(3,128,63,0)
virtual(15,176,123,0)
assert play(48)==0
virtual(2,144,64,100)
assert play(110)>0
virtual(2,128,64,0)
virtual(1,144,25,127)
virtual(1,128,25,0)
play(60)
assert b'FM bell' in pc and b'Room' in pc
# Verify actual program and insert state returned by the rack over CDC.
def lamp(n):
    for i in reversed(range(0,len(pc),128)):
        if (pc[i+4]&15)==n//8:
            return pc[i+8+n%8]
assert lamp(25)&128 and not lamp(24)&128
if "--live-steps" in sys.argv:
    # The current APC program is FM bell. Monitor the USB card and PC past
    # a full 32-step cycle at 108 BPM, without issuing Panic or reinitializing.
    send([0,144,60,110])
    assert play(60)>0
    send([0,128,60,0])
    assert play(120)>0
    assert play(4500)==0
    print("FM bell on ARM · attack, release and silence past step 32")
base = original[binding + 9]
if base != 255 or "--mapped" in sys.argv:
    if base == 255:
        base = 1
        virtual(3,176,base,0)
        play(48)
        assert lamp(25)&128
    send([0,176,base,0,0,176,base+1,112,0,176,base+2,100])
    play(48)
    assert lamp(24)&128 and lamp(0)&128
    virtual(2,176,base+2,0)
    play(48)
    assert not lamp(0)&128
virtual(15,176,123,0)
assert play(48)==0
send([0,144,65,112])
virtual(2,144,65,100)
virtual(3,144,67,103)
virtual(0,144,63,92)
assert play(80)>0
call("servicePC")
release_at = len(pc_out)
virtual(14,176,123,0)
assert play(25)>0
call("servicePC")
if mode:
    assert any(m[1]==144 and m[2]==63 and m[3] for m in pc_out), pc_out
    assert any(m[1]==(153 if mode==1 else 144) and m[2]==36 for m in pc_out)
    assert len(hub_out)==1
    if mode == 1:
        released = pc_out[release_at:]
        assert bytes([8,128,67,0]) in released
        assert not any(m[2] in (65,123) for m in released), released
        send([0,128,65,0])
        play(2)
        call("servicePC")
        assert pc_out[-1] == bytes([8,128,65,0])
    print("USB MIDI with concurrent CDC, controller, audio and kit passed")
else:
    assert not hub_out and not pc_out
    print("CDC-only build passed")
print("card and PC match",len(audio)//4,"frames")
if mode == 1 and "describeUSB" in sym:
    # Same musical core, no external card. Exercise the seven hub ports
    # supported by the host driver's change bitmap and both directions of
    # their independent MIDI jacks. Simulate only the USB and SDK boundaries.
    call("tuh_umount_cb",2)
    for i in range(1,7):
        controller(i, 2 if i==6 else 1)
    virtual(15,176,123,0)
    report = {}
    def local(ms):
        peak = 0
        for _ in range(ms):
            pkt = packet()
            assert call("dispatchPacket",pkt,10000000) == 3
            if zero:
                call("capturePC",pkt+4)
                assert capture[-192:] == read(pkt+4,192)
            call("describeUSB",pkt+196)
            frame = read(pkt+196,128)
            pc.extend(frame)
            if frame[7]==127:
                assert frame[16]==72
                report[(frame[17],frame[26])]=frame[16:32]
            peak = max(peak,*map(abs,struct.unpack("<48h",frame[32:])))
        return peak
    assert not local(140)
    assert len(report)==8 and report[6,1][2]==7
    if report[6,1][12] & 32:
        # Assign cable 2 of the last device to the linked MicroFreak port.
        virtual(12,128|report[6,1][14],97,5)
        local(138)
        assert report[6,1][11] == 5
    virtual(11,128|report[6,1][14],97,0)
    pc_out.clear()
    direct_out.clear()
    hub_out.clear()
    for i in range(7):
        incoming.append(bytes([25 if i==6 else 9,144,50+i,102]))
        call("tuh_midi_rx_cb",i,4)
        pc_in.append(bytes([((i+1)<<4)|9,145,70+i,75]))
    assert local(32)>0
    call("servicePC")
    assert [p[0]>>4 for p in direct_out] == list(range(1,8)),direct_out
    assert {p[2] for p in pc_out if p[1]==144} == set(range(50,57)),pc_out
    assert hub_out == [(i,bytes([25 if i==6 else 9,145,70+i,75])) for i in range(7)],hub_out
    # Two keyboards hold the same note. Losing one leaves the other live.
    for i in (1,2):
        incoming.append(bytes([9,144,64,100]))
        call("tuh_midi_rx_cb",i,4)
    local(2)
    call("tuh_midi_umount_cb",1)
    assert local(2)>0
    call("servicePC")
    assert bytes([8,128,64,0]) not in pc_out
    call("tuh_midi_umount_cb",2)
    local(2)
    call("servicePC")
    assert pc_out.count(bytes([8,128,64,0]))==1
    print("Seven independent MIDI jacks, second cable, hot removal and audio without DAC passed")
Path(sys.argv[3]).write_bytes(pc)
