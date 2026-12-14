"""Offline stock noinit and file/model negative checks. No target access."""
import argparse, contextlib, copy, io, json, os, runpy, subprocess, tempfile
from pathlib import Path
p=Path(__file__).with_name("t064-t066-parent.py")
m=runpy.run_path(str(p))
share=Path(os.environ["TINYRIG_SHARED"])
src=share/"hardware_testing/t064-collect-t066-v2.py"
root=share/"builder/T066-fcd01f6b"
a=m["module"](src)
plan=a.bind_exact_T066(root)
need=m["need"]
def rejects(fn,message):
    try: fn()
    except ValueError as e:
        need(message in str(e),str(e))
    else: raise AssertionError("not rejected: "+message)

# Recorded 3-2 metadata for admission model only. Invented new YD bind;
# no USB reads, loads, resets or sigils from a live receipt.
def b(r):
    return dict(path=r["path"],sysDev=r["fsDev"],sysInode=r["inode"],usbfsPath=r["node"],
                usbfsDev=r["nodeDev"],usbfsInode=r["nodeInode"],rdev=r["nodeRdev"],
                descriptorHex=r["descriptorHex"],fields=dict(r["fields"],manufacturer=None))
old=json.loads((share/"hardware_testing/T061-native/inventory-before-raw.log").read_text())
y,z=(b(old[k]) for k in ("yd","zero"))
y.update(sysInode=2000001,usbfsPath="/dev/bus/usb/003/070",usbfsInode=3001,rdev="189:325",
         descriptorHex=plan["linkedDescriptorHex"])
y["fields"].update(devnum="70",dev="189:325",idProduct="40f9",product=plan["profile"]["product"])
with tempfile.TemporaryDirectory(dir=os.environ["TMPDIR"]) as td:
    d=Path(td)
    writer=d/"writer.log"; reset=d/"reset.log"; boot=d/"boot.json"
    writer.write_text("MODEL NOT A REAL WRITER\n"); reset.write_text("MODEL NOT A REAL BOOT\n")
    q=dict(schema=m["BOOT_SCHEMA"],candidate=plan["candidate"],footprint=m["PINS"],
           binding=dict(yd=y,zero=z),rom=dict(devnum=69,sysInode=2000000),
           writer=dict(clean=True,rawSHA256=a.sha(writer.read_bytes())),
           reset=dict(clean=True,rawSHA256=a.sha(reset.read_bytes())))
    def check(v):
        raw=json.dumps(v).encode()
        boot.write_bytes(raw)
        return m["admit_boot"](a,plan,argparse.Namespace(boot=boot,boot_sha256=a.sha(raw),writer_log=writer,reset_log=reset))
    need(check(q)==q,"clean structural model")
    for section,key,bad,reason in (
        ("footprint","unverifiedZeroTailBytes",0,"wrong exact"),
        ("writer","clean",False,"not accepted"),
        ("reset","rawSHA256","0"*64,"not accepted"),
        ("rom","devnum",70,"not a fresh app"),
    ):
        v=copy.deepcopy(q); v[section][key]=bad
        rejects(lambda:check(v),reason)
    for phase in ("pre","post"):
        cfg=m["with_scope"](a.program(phase,plan["layout"]),q["binding"])
        lines=cfg.splitlines()
        need(lines.count("init")==lines.count("noinit")==1 and lines.count("shutdown")==1,"child control")
        need([l.split()[-3:] for l in lines if "rp2040.sram read_memory" in l]==
             [["0x200014b8","32","2]"],["0x200014c0","32","12]"]]*2,"literal reads")
        need(sum(l.startswith("t064_scope ") for l in lines)==7 and "[read $f 32]" in cfg and
             "target/rp2040.cfg" not in cfg,"passive guards")
    # Actual noinit on matched local executable; commands are only transient
    # config declarations and shutdown. Never run either live child.
    for path,sha in a.STOCK.items(): need(a.sha(Path(path).read_bytes())==sha,"stock hash")
    cf=d/"noinit.cfg"
    cf.write_text(a.TARGET_TCL+"\nshutdown\n")
    r=subprocess.run([a.OPENOCD,"-f",str(cf)],cwd=d,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=6)
    need(r.returncode==0,"local config-only rc")
    m["console_check"](r.stdout,True)
    for tail,err in ((b"Error: failed\n","unexpected OpenOCD diagnostic"),
                     (b"Info : Interface Initialised\n","unexpected access")):
        rejects(lambda:m["console_check"](r.stdout+tail,True),err)
    print(r.stdout.decode(),end="")
print("PASS: file admission/freshness/bounds, two fixed guarded child shapes, matched stock config-only, and intended negatives.")
print("No libusb init/open, SWD init/attach/read, target I/O, or real load/boot receipt.")
