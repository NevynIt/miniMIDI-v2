#!/usr/bin/env python3
"""T131 Boot1 load/boot adapter: offline prep, no T131 challenge mode.

Native modes are intentionally split and require an independently released run:
  --load-only     guarded T019 ROM entry + stock T022 verify-load only
  --boot-only ... separate guarded SWD reset-run and exact Boot1 identity
"""
import hashlib, json, os, sys
from pathlib import Path

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
BUILDER=H.parent/"builder"
SELF=Path(__file__).resolve()
SRC=H/"t109-boot1.py"
SRC_SHA="d4186b1ac61d88cae565b39cf95cdfc8ea2d3020f3d98cc95bf3e4e60cb6bf88"
ANCHOR=H/"T131-preinstall-anchor.json"
ANCHOR_SHA="178f0ee10efba54bd0121ce6c7ad63fe89aadadd15aec63480a89d3f1fcd155f"
LOAD_DIR=H/"T131-load-native"
BOOT_DIR=H/"T131-boot-native"
UF2="2a4996f3c997af57d5485986202a66bffb09870ae4cfc55bb17e6a1a40d106f8"
PKG="979caed6a462c7d119ed30a758687b9c663aee307ae94a680b6301bcee10e2f0"
DESC="0e7544d42699d953c2e530637647f43946457f7086b7a7675e9efa8ab52e2e98"
ELF="b5349a658e532de966fff9d4936d9d35e5f4b35c0caea23922f906d8d94259a5"
YD_DESC="a703d5f8114e1409ce6e74e5fcf0f1ab8087942402bdc19f8bbc6b477f74019c"
ZERO_DESC="f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"
PROFILE=dict(path="3-1",vid="cafe",pid="4009",serial="5044187858B16B0C",
             product="MiniMIDI V2 Boot1 YD b1v1",bcdDevice="0501",config=1,
             manufacturer="miniMIDI")
FOOT=dict(start=0x10000000,verifyEnd=0x10006800,verifyBytes=26624,
          writeEnd=0x10007000,sectors=7,unverifiedZeroTailBytes=2048)
PROBE="5044466888A8CC1C"
T131_SOURCE=BUILDER/"T131-reconnect-witness.py"
T131_SOURCE_SHA="29a7fd6abd6cf351e23448858757fe3eabb431c3ef9ad25e324f382fd7fd434d"
T131_PLAN=H/"T131-plan-T108-b1v1.json"
T131_PLAN_SHA="2397de27a0df0135757d714e414b0b00a5d216bac2c7cd3e9e85fffb3053a4dd"

def need(ok,why):
    if not ok: raise ValueError(why)
def sha(b): return hashlib.sha256(b).hexdigest()
def pin(path,want):
    b=Path(path).read_bytes()
    need(sha(b)==want,f"SHA-256 mismatch: {path}")
    return b
def emit(kind,**x):
    print(json.dumps(dict(kind=kind,**x),separators=(",",":")),flush=True)

def load_anchor():
    raw=pin(ANCHOR,ANCHOR_SHA)
    a=json.loads(raw)
    need(a["schema"]=="T131-preinstall-anchor-v1" and a["evidenceLevel"].startswith("read-only observed"),
         "wrong preinstall anchor receipt")
    y,z=a["yd"],a["zero"]
    need(y["path"].endswith("/usb3/3-1") and y["fields"]["busnum"]=="3" and
         y["fields"]["devnum"]=="78" and y["fields"]["dev"]=="189:327" and
         y["fields"]["idVendor"]=="cafe" and y["fields"]["idProduct"]=="4009" and
         y["fields"]["serial"]=="5044187858B16B0C" and
         y["fields"]["product"]=="MiniMIDI V2 PCM IN YD p1g1" and
         y["fields"]["manufacturer"]=="MiniMIDI" and y["fields"]["bConfigurationValue"]=="1" and
         y["usbfsPath"]=="/dev/bus/usb/003/078" and y["rdev"]=="189:333" and
         sha(bytes.fromhex(y["descriptorHex"]))==YD_DESC==a["ydDescriptorSha256"],
         "preinstall YD anchor is not the observed 003:078 p1g1 identity")
    need(z["path"].endswith("/usb3/3-2") and z["fields"]["busnum"]=="3" and
         z["fields"]["devnum"]=="42" and z["fields"]["dev"]=="189:297" and
         z["fields"]["idVendor"]=="2e8a" and z["fields"]["idProduct"]=="000c" and
         z["fields"]["serial"]==PROBE and z["fields"]["product"]=="Debugprobe on Pico (CMSIS-DAP)" and
         z["fields"]["manufacturer"]=="Raspberry Pi" and z["fields"]["bConfigurationValue"]=="1" and
         z["usbfsPath"]=="/dev/bus/usb/003/042" and z["rdev"]=="189:297" and
         sha(bytes.fromhex(z["descriptorHex"]))==ZERO_DESC==a["zeroDescriptorSha256"],
         "preinstall Zero anchor mismatch")
    return a

def prepare():
    # The pinned T109 audit validates the immutable T108 package/UF2/descriptor and
    # supplies the already reviewed T019/T022 functions. It is not invoked in audit mode.
    raw=pin(SRC,SRC_SHA)
    g=dict(__name__="t109_pinned_module",__file__=str(SRC))
    exec(compile(raw,str(SRC),"exec"),g)
    ops,m,_oldprior,uf2,desc=g["audit"]()
    anchor=load_anchor()
    witness=pin(T131_SOURCE,T131_SOURCE_SHA)
    challenge=json.loads(pin(T131_PLAN,T131_PLAN_SHA))
    need(sha(uf2)==UF2 and sha(desc)==DESC and len(desc)==185,
         "T108 candidate artifact/descriptor differs")
    need(challenge["port"]=="3-1" and challenge["bus"]==3 and
         tuple(challenge[k] for k in ("vid","pid","serial","manufacturer","product","bcdDevice","config","descriptorSha256"))==
         ("cafe","4009","5044187858B16B0C","miniMIDI","MiniMIDI V2 Boot1 YD b1v1","0501",1,DESC) and
         challenge["candidate"]["uf2Sha256"]==UF2 and challenge["candidate"]["elfSha256"]==ELF and
         challenge["candidate"]["manifestSha256"]==PKG and sha(witness)==T131_SOURCE_SHA,
         "T131 challenge source/plan not bound to exact T108 candidate")
    need(g["CAND"]["uf2SHA256"]==UF2 and g["CAND"]["packageSHA256"]==PKG and
         g["CAND"]["elfSHA256"]==ELF and g["CAND"]["descriptorSHA256"]==DESC and
         g["FOOT"]==FOOT and g["PROFILE"]=={k:PROFILE[k] for k in ("path","vid","pid","serial","product","bcdDevice","config")},
         "T109 pins do not match exact T108 Boot1 candidate")
    # Identity snapshots deliberately compare exact nested dicts, not just VID/PID.
    prior={"yd":anchor["yd"],"zero":anchor["zero"]}
    def exact_current_old(module,expected):
        now=ops["snap_stable"](module["identity_snapshot"],"3-1")
        need(now==expected["yd"],"current YD is not exact observed 003:078 p1g1 anchor")
        return now
    ops.update(old=exact_current_old,OLD_ADDR="78",A=LOAD_DIR,D=BOOT_DIR)
    g.update(LD=LOAD_DIR,BT=BOOT_DIR,TR=H/"T131-traffic-native")
    return g,ops,m,prior,desc,uf2,anchor

def checked_app(g,ops,prior,expected,desc):
    y=ops["snap_stable"](g["identity_snapshot"],"3-1")
    z=ops["zero"](g,prior)
    need(y==expected and y["descriptorHex"]==desc.hex() and
         y["fields"]["manufacturer"]=="miniMIDI",
         "fresh exact Boot1 identity/descriptor/manufacturer mismatch")
    strings={}
    for i,value in ((0,"Diagnostics"),(2,"Music")):
        par=Path(y["path"]); q=par/f"3-1:1.{i}"
        need(q.resolve(strict=True)==q,"wrong string-interface ancestry")
        b=(q/"interface").read_bytes()
        need(b.rstrip(b"\n")==value.encode(),"wrong actual cached CDC/Music string")
        strings[str(i)]=dict(source=str(q/"interface"),rawHex=b.hex(),value=value)
    need(y==ops["snap_stable"](g["identity_snapshot"],"3-1") and
         z==ops["zero"](g,prior),"Boot1/probe changed across actual string reads")
    return dict(yd=y,zero=z),strings

def offline():
    g,ops,m,prior,desc,uf2,anchor=prepare()
    # Check all changed dispatch constants without invoking target operations.
    need(ops["OLD_ADDR"]=="78" and ops["A"]==LOAD_DIR and ops["D"]==BOOT_DIR and
         prior["yd"]==anchor["yd"] and prior["zero"]==anchor["zero"],
         "strict current anchor did not bind into T019/T022 wrapper")
    # Re-run the exact plan projection as file-only evidence.
    expected=prior["yd"]
    p=g["plan"](expected)
    need(p["profile"]==g["PROFILE"] and PROFILE["manufacturer"]=="miniMIDI" and
         p["profile"]["bcdDevice"]=="0501" and p["generation"]["address"]==78 and
         p["candidate"]["uf2Sha256"]==UF2 and DESC==sha(desc),
         "T108 identity/plan projection mismatch")
    emit("offline-audit",result="PASS",nativeInvoked=False,
         candidate=g["CAND"],footprint=FOOT,descriptorSHA256=sha(desc),
         anchorSHA256=ANCHOR_SHA,anchorAddress="78",zeroAddress="42",
         correctedOldAddress=ops["OLD_ADDR"],challengeInvoked=False)
    return 0

def main(argv):
    if argv==["--offline-audit"]:
        return offline()
    g,ops,m,prior,desc,uf2,anchor=prepare()
    need(argv in (["--load-only"],) or len(argv)==3 and argv[0]=="--boot-only",
         "allowed modes: --offline-audit, --load-only, or --boot-only <writer-pass-sha> <outer-primary-sha>")
    os.environ["LC_ALL"]="C"
    if argv==["--load-only"]:
        LOAD_DIR.mkdir(mode=0o700)
        ops["load"](m,dict(candidate=g["CAND"]),uf2,prior,LOAD_DIR)
        return 0
    gate,primary_sha=argv[1:]
    BOOT_DIR.mkdir(mode=0o700)
    # T109 boot verifies the original load primary/writer receipts, does exactly
    # one separate serial-bound SWD reset-run, then waits for fresh configured app.
    g["app"]=lambda module,op,pr,expected,d: checked_app(g,op,pr,expected,d)
    g["boot"](m,ops,prior,desc,gate,primary_sha)
    return 0

if __name__=="__main__":
    try: sys.exit(main(sys.argv[1:]))
    except (OSError,ValueError,TypeError,KeyError) as e:
        emit("stop",error=f"{type(e).__name__}: {e}",retry=False)
        sys.exit(1)
