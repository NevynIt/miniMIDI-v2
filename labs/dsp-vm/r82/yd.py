"""Supervised slot A only. Uses the commissioned R02 and Probe Hub checks."""
import datetime
import hashlib
import json
import os
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "audio-buffers/host"))
import rig as r

BUILD = ROOT / "build-r82"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
CLAIM = "0eaf47931b3d"
UID = "5044187888936B1C"
check = r.check


def now():
    return datetime.datetime.now(datetime.UTC).strftime("%Y-%m-%dT%H:%M:%SZ")


def live():
    if os.path.lexists(STOP):
        raise InterruptedError("STOP")


def guard():
    live()
    status = subprocess.check_output(["python3", LEDGER, "status"], text=True).splitlines()
    check(f"Active R82 by dsp-vm ({CLAIM})" in status, "assignment changed")
    check(r.BOARDS[1] == ("A", 0, UID, (26, 27, 28, 29)), "slot A wiring")
    check(r.PROBE == "E6625887D3712437", "probe identity")
    check(json.loads(r.REGISTRY.read_text()) == {str(i): b[2] for i,b in r.BOARDS.items()}, "slot registry")
    # Same static-service exception as R22. Fail closed on any open probe handle.
    listeners = {f"socket:[{line.split()[9]}]" for path in ("/proc/net/tcp", "/proc/net/tcp6")
                 for line in Path(path).read_text().splitlines()[1:]
                 if line.split()[1].endswith(":1FB1") and line.split()[3] == "0A"}
    for proc in Path("/proc").glob("[0-9]*"):
        try:
            args = (proc / "cmdline").read_bytes().split(bytes(1))
            check(b"--operator" not in args and not any(os.path.basename(x) in
                  (b"openocd", b"picotool", b"tinyrig") for x in args[:2]), "Other operator")
            for fd in (proc/"fd").glob("*"):
                try:
                    path = os.readlink(fd)
                except OSError:
                    continue
                if path in listeners:
                    check([v for v in args if v not in (b"-B", b"-u", b"-Bu")] ==
                          [b"python3", b"tools/serve.py", b""] and
                          (proc/"cwd/tools/serve.py").read_bytes() == (r.HUB/"tools/serve.py").read_bytes(),
                          "Operator on 8113")
                    listeners.remove(path)
                check(not path.startswith(("/dev/lab-serial/ttyACM", "/dev/ttyACM", "/dev/bus/usb/003/")),
                      "USB client busy")
        except (FileNotFoundError, ProcessLookupError, PermissionError):
            continue
    check(not listeners, "Unknown operator")
    live()
    d = r.choose(r.discover(), r.PROBE)
    check(d.path == "3-1" and d.bus == "3" and len(d.ports) == 4, "probe changed")
    print(now(), "Operator absent, registry matched", d, flush=True)
    return d


def idle(d):
    check(r.choose(r.discover(), r.PROBE) == d, "probe changed")
    with r.Control(d, 2) as c:
        r.pins(c)
        for q in ["STATUS", "INFO", "VERSION", "PINS 1", "DIAG 1"]:
            print(now(), c.ask(q))
        diag = r.fields(c.ask("DIAG"))
        check(diag["oe"] == diag["pulls"] == "00000000", "probe active")
        print(now(), "SWD deselected, bridges off, OE and pulls 0", flush=True)


def verify(d, fd):
    r.verify(d, fd, 1, r.SILENT)
    with tempfile.TemporaryDirectory() as tmp, r.target.Route(d, fd, 10, 1).owned() as route:
        route.call(f"dump_image {tmp}/io 0x40014010 168")
        pads = struct.unpack("<42I", Path(tmp,"io").read_bytes())[::2]
        check(not any(x & 8192 for x in pads), "GP2-22 driven")
    print(now(), "web-A-01604f693d9d GP2-22 released")
    idle(d)


REVIEWED = "c5e6ba75fe363527a688b4f34581fee9c09cdf8e296219b7727011b10f652e3c"


def image():
    elf=BUILD/"pico/keys.elf"
    blob=elf.with_suffix(".bin").read_bytes()
    check(hashlib.sha256(blob).hexdigest()==REVIEWED, "Review image first")
    with tempfile.TemporaryDirectory() as tmp:
        binary=Path(tmp)/"expected.bin"
        subprocess.run(["arm-none-eabi-objcopy","-O","binary",elf,binary],check=True)
        check(binary.read_bytes()==blob,"ELF mismatch")
    nm=subprocess.check_output(["arm-none-eabi-nm","-n",elf],text=True)
    symbols={s[2]:int(s[0],16) for s in map(str.split,nm.splitlines()) if len(s)==3}
    uid=symbols["r82_uid"]
    check(symbols["_entry_point"]==0x20000000 and 0x20000000+len(blob)<=uid and
          uid+17<=symbols["__bss_start__"] and symbols["__end__"]+60000<symbols["__HeapLimit"]==
          0x20038000<symbols["__StackBottom"]==0x2003a000 and symbols["__StackTop"]==0x20042000, "RAM layout")
    check(not any(x in nm for x in ("flash_range_", "tud_", "pio_sm_", "spi_init", "i2s_")), "Peripheral found")
    print(now(), "Slot A SRAM",REVIEWED,len(blob),"bytes")
    return blob,uid,symbols["proof"]


def launch(d,fd,blob,uid,proof):
    # Reuse R22's empty ROM UID read, SRAM and MPU handover. Slot 1 only.
    with tempfile.TemporaryDirectory() as name,r.target.Route(d,fd,20,1).owned() as route:
        check(r.target.job(route)==UID, "SWD UID mismatch")
        print(now(),"SWD flash UID",UID)
        tmp=Path(name)
        (tmp/"ram").write_bytes(blob)
        (tmp/"uid").write_bytes(UID.encode()+b"\0")
        live()
        route.call(f"load_image {tmp}/ram 0x20000000 bin; dump_image {tmp}/read 0x20000000 {len(blob)}; "
                   f"dump_image {tmp}/mpu 0xe000ed94 4")
        check((tmp/"read").read_bytes()==blob,"SRAM mismatch")
        check(int.from_bytes((tmp/"mpu").read_bytes(),"little") in (0,5), "Unexpected MPU")
        live()
        route.call(f"load_image {tmp}/uid {uid:#x} bin; mww 0xe000e010 0; mww 0xe000e180 0xffffffff; "
                   "mww 0xe000e280 0xffffffff; mww 0xe000ed94 0; reg control 0; reg xpsr 0x01000000; "
                   "reg primask 0; resume 0x20000000")
        time.sleep(0.18)
        route.call(f"dump_image {tmp}/after 0xe000ed94 4; dump_image {tmp}/io 0x40014010 168; "
                   f"dump_image {tmp}/pio0 0x50200000 4; dump_image {tmp}/pio1 0x50300000 4")
        route.call(f"dump_image {tmp}/proof {proof:#x} 32; dump_image {tmp}/state 0x20040000 88")
        mark=struct.unpack("<8I",(tmp/"proof").read_bytes())
        print(now(),"Startup",hex(mark[0]),mark[1:],"witness",(tmp/"state").read_bytes()[40:60].hex())
        check(mark[:2]==(0x52383203,125000000) and mark[3]==0 and 624650<=mark[4]<=625350, "Startup or clock")
        check(int.from_bytes((tmp/"after").read_bytes(),"little")==5, "MPU guard disabled")
        check(not any(x&8192 for x in struct.unpack("<42I",(tmp/"io").read_bytes())[::2]), "GP2-22 driven")
        for p in (0,1):
            check(not int.from_bytes((tmp/f"pio{p}").read_bytes(),"little")&15,"PIO active")
        print(now(),"SRAM verified, MPU on, GP2-22 and PIO idle")


def read(port,n):
    start=time.monotonic()
    data=bytearray()
    while len(data)<n:
        live()
        check(time.monotonic()-start<40, f"UART timeout after {len(data)} bytes")
        data.extend(port.read(n-len(data)))
    return bytes(data)


def collect(d,ref,commands,output):
    from records import verify as accept, PATHS,SCENES
    with r.Control(d,2) as c:
        r.pins(c)
        with r.bridge(d,c,1) as p:
            p.write(b"?")
            message=p.read_until(size=80).strip()
            check(message==b"R82 A 5044187888936B1C 125000000 RAM",f"Unexpected test {message}")
            print(now(), message)
            p.timeout=.12
            for i,key in enumerate(commands,1):
                live()
                path,scene,w,n=key
                p.write(bytes([33,*key,path^scene^w^n^0x82]))
                data=read(p,128)
                row=accept(data,ref[key],i)
                output.write(data)
                output.flush()
                if not n or n%4==0 or i==len(commands):
                    print(now(),i,PATHS[path],SCENES[scene],w,n,"peak",row["worst"],"miss",row["misses"],
                          "voices",row["voices"],"live",row["live"],"load",row["loadPeak"],
                          "stack",row["stackLoad"],row["stackRender"],flush=True)


def run(d,fd,ref,commands,output,blob,uid,proof):
    live()
    try:
        launch(d,fd,blob,uid,proof)
        collect(d,ref,commands,output)
    finally:
        signal.signal(signal.SIGTERM,signal.SIG_IGN)
        signal.signal(signal.SIGINT,signal.SIG_IGN)
        check(r.choose(r.discover(),r.PROBE)==d,"Probe changed")
        with r.target.Route(d,fd,12,1).owned() as route:
            route.call("halt; "+r.target.WATCHDOG)
        time.sleep(.8)
        verify(d,fd)


def main():
    from records import reference
    check(len(sys.argv)==3 and sys.argv[1]==CLAIM and sys.argv[2] in ("check","pilot","all","confirm"),
          "R82 assigned slot A only")
    action=sys.argv[2]
    ref=reference()
    if action!="check":
        blob,uid,proof=image()
        # Run the two window sizes next to each other. Check the first
        # overloaded counts densely and include larger reference chords.
        commands=sorted((p,s,w,n) for p,s,w,n in ref if not n or
                        (p==9 and n in (1,2,3,4,8,16)) or
                        (p>=10 and (n<=24 or n in (32,48))))
        commands.sort(key=lambda t:(t[0],t[1],t[3],t[2]))
        if action=="pilot":
            commands=[(8,3,32,0),(0,1,64,0),(5,2,32,0),(7,4,64,0),(9,7,32,1),(9,7,64,16),
                      (10,7,64,16),(11,7,32,16),(11,7,64,48)]
        if action=="confirm":
            commands=[tuple(v) for v in json.loads((BUILD/"boundaries.json").read_text())]
            check(0<len(commands)<=180 and all(c in ref for c in commands),"Unrecognized commands")
    try:
        with r.lock(r.PROBE) as fd:
            d=guard()
            idle(d)
            live()
            verify(d,fd)
            if action!="check":
                check(guard()==d, "Probe changed")
                with (BUILD/(action+".bin")).open("xb") as output:
                    run(d,fd,ref,commands,output,blob,uid,proof)
    finally:
        print(now(), "Lock released")


if __name__=="__main__":
    def interrupt(*args):
        raise InterruptedError("R82 interrupted")
    signal.signal(signal.SIGTERM,interrupt)
    main()
