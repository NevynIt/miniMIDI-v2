#!/usr/bin/env python3
"""Read only exact T088/T089 files and emit the T090 proposed read/host budget.
No libasound, address probes, target program, boot, staging or live dispatch.
"""
import hashlib,json,os,struct
from pathlib import Path
BOOT="b7aa538c24ba710db7b692c814048a6a1d6bbf2a1692a15ae26750d893e81aa4"
ACTIVE="9feba2c9422242bab2a66205bb13489669b26d006000da44c52076a3a7a7fc5b"
PDW="9b16913d17c452cab0a42df424fe1ac5b77e9b661c52d2234b1522264f81419e"
T087="2d923fb2ddf66d6fd41b45f127ab1748f11c1402e7745a2be022b9ac2f370d34"
PKG="0fa63a91d2e13714937777dca57c463e9a1276b8b3b5de1f9639e1bdf0fe7355"
UF2="ee288a58c30b7f592a41cf6f3fcf8f31eae3a16f4d84cc25b6b51bcb6ea4d0b1"
SOURCE="f908893a80899fa1164a8ad0c98838737f686d726e6c5095b1e31cd82291d426"
DESC="952407a721ad7e023ae2f0bf92f84599d620e228cbb1cdd6532efaf33e2d6f3c"
IDENTITY="T088-f908893a/elf-identity.json"
def sha(b): return hashlib.sha256(b).hexdigest()
def need(x,e):
    if not x: raise ValueError(e)
def pin(p,s):
    b=p.read_bytes()
    need(sha(b)==s,f"wrong pin {p}")
    return b
def view(addr,n,name):
    return dict(name=name,address=f"0x{addr:08x}",widthBits=32,count=n,bytes=n*4,
                literal=f"rp2040.sram read_memory 0x{addr:08x} 32 {n}")
def main():
    sh=Path(os.environ["TINYRIG_SHARED"])
    root=sh/"builder/T088-f908893a"
    a=json.loads(pin(root/"active-layout.json",ACTIVE))
    d=json.loads(pin(root/"withdrawal-layout.json",PDW))
    pin(sh/"hardware_testing/t087-alsa-runner.py",T087)
    need(a["elf_sha256"]==d["elf_sha256"]==BOOT,"layout not exact same ELF")
    need(a["boot_cookie"]["address"]=="0x200018f8" and a["boot_cookie"]["bytes"]==8 and
         a["owner_slot"]["address"]==d["owner_slot"]["address"]=="0x20002440" and
         d["owner_slot"]["expected_active_value"]=="0x20001478","wrong owner/cookie")
    need(d["withdrawal"]["address"]=="0x20001578" and d["withdrawal"]["size"]==720 and
         d["withdrawal"]["fields"]["requested_ord"]["address"]=="0x20001624" and
         d["withdrawal"]["fields"]["verified_withdrawals"]["offset"]==168,"wrong conditional PDW layout")
    p=a["p1_words"]; f=a["device"]["fields"]; cls=a["class_current"]
    checks=(("P1_W_RESET","0x20001488"),("P1_W_AMBIG","0x200014c4"),
            ("P1_W_STOP_ORD","0x20001508"),("P1_W_LATE","0x2000152c"),
            ("P1_W_START_ORD","0x20001534"),("P1_W_STOP_OWN","0x20001560"),("P1_W_CONFIG","0x2000156c"))
    for name,address in checks:
        need(p[name]["address"]==address and p[name]["bytes"]==4,f"wrong {name}")
    need([(f[k]["address"],f[k]["bytes"]) for k in ("live","irq","dispatch","q_read","pending_alt","next_alt")]==
        [("0x20001854",20),("0x20001868",20),("0x2000187c",20),("0x200018e0",1),("0x200018e4",1),("0x200018e6",1)],
        "wrong live/flags map")
    inner=cls["_audiod_fct[0]"]["selected_fields"]
    need(cls["alt_setting_1[0]"]["address"]=="0x20001d10" and cls["_usbd_dev.cfg_num"]["address"]=="0x20001bb5"
         and [(inner[k]["address"],inner[k]["bytes"]) for k in ("ep_in","ep_in_sz","ep_in_as_intf_num","mounted")]==
         [("0x20001b28",1),("0x20001b2a",2),("0x20001b2c",1),("0x20001b2d",1)],"wrong actual class byte/width")
    ident=[view(0x20002440,1,"owner"),view(0x200018f8,2,"cookie")]
    common=[view(0x20001488,16,"reset-mount-producer-alt-epoch-fault-progress-refs"),
            view(0x200018e0,2,"queue-count-ready-prepared-pending-alt-flags"),
            view(0x20001b28,2,"audio-EP-size-AS-mount"),
            view(0x20001bb4,1,"aligned-USBD-config-byte"),
            view(0x20001d10,1,"aligned-actual-class-ALT-byte")]
    idle=ident+common+[view(0x20001508,10,"stop-fence-terminal-cancel-late"),
                      view(0x20001560,4,"stop-own-refs-preload-config"),
                      view(0x20001854,15,"live-IRQ-dispatch-owner-slots"),
                      view(0x20001578,43,"PDW1-B2-FC0-phase-fault-counts-prefix")]
    full=idle+[view(0x20001624,137,"PDW1-exact-attempt-tail")]
    active=ident+common+[view(0x20001534,15,"first-arm-IRQ-consume-and-config"),
                         view(0x20001854,5,"current-software-live-owner")]
    def size(r):
        bounds=sorted((int(x["address"],0),int(x["address"],0)+x["bytes"]) for x in r)
        need(all(s%4==0 and 0x200012f8<=s<e<=0x20002470 for s,e in bounds) and
             all(x[1]<=y[0] for x,y in zip(bounds,bounds[1:])),"out of range/overlapping set")
        return sum(x["bytes"] for x in r)
    ni,nf,na=map(size,(idle,full,active))
    need((ni,nf,na)==(388,936,180),"proposal byte arithmetic")
    ci,cf,ca=(2*x+size(ident) for x in (ni,nf,na))
    w=sh/"builder/T089-f908893a"
    j=json.loads(pin(w/"package.json",PKG))
    u=pin(w/"pcm1d_probe.uf2",UF2)
    need(j["canonical"]["elf_sha256"]==BOOT and j["canonical"]["source_map_sha256"]==SOURCE
         and j["canonical"]["linked_descriptor_sha256"]==DESC and len(u)==68096 and j["uf2_file"]["sha256"]==UF2,
         "wrong linked package")
    body=[]
    for i in range(133):
        b=u[i*512:(i+1)*512]
        need(struct.unpack_from("<8I",b)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+i*256,256,i,133,0xe48bff56)
             and b[288:508]==bytes(220) and struct.unpack_from("<I",b,508)==(0x0ab16f30,),f"bad UF2 block {i}")
        body.append(b[32:288])
    body=b"".join(body)
    e=json.loads((root/"elf-identity.json").read_bytes())["linked_descriptors"]
    place=lambda k:int(e[k],0)-0x10000000
    ed=body[place("device_address"):place("device_address")+18]+body[place("configuration_address"):place("configuration_address")+127]
    need(sha(ed)==DESC and ed==bytes.fromhex(e["device_hex"]+e["configuration_hex"])
         and body[0x6f78:0x6f78+len(e["product_actual"])+1]==b"MiniMIDI V2 PCM IN YD p1d2\0","wrong package descriptor/product bytes")
    need(len(body)==34048 and body[33852:]==bytes(196) and sha(body[:33852])==j["elf_flash"]["sha256"]
         and sha(body)==j["t022_verify_payload"]["sha256"]
         and sha(body+bytes(2816))==j["t022_erase_and_expected_program"]["expected_sha256"],"wrong exact payload/tail")
    result=dict(scope="offline proposal only; no target or native dispatch",
        build=dict(elfSHA256=BOOT,sourceSHA256=SOURCE,layoutSHA256=ACTIVE,pdwSHA256=PDW,descriptorSHA256=DESC,
                   T087SHA256=T087,uf2SHA256=UF2,packageSHA256=PKG,descriptorHex=ed.hex(),identity="cafe:4009/0304 MiniMIDI V2 PCM IN YD p1d2"),
        footprint=dict(start="0x10000000",verifyEnd="0x10008500",verifyBytes=34048,writeEnd="0x10009000",sectors=9,unverifiedZeroFill=2816),
        readPlan=dict(maxReadChildren=3,maxSetsPerChild=2,footerGuard=ident,
                      idlePrefix=idle,idleAttemptTail=full[-1],preparedAndRunningPost=active,
                      oneSetBytes=dict(idlePrefix=ni,idleFull=nf,active=na),
                      perChildMaxBytes=dict(idleNoAttempt=ci,idleAttempt=cf,prepared=ca,runningPost=ca),
                      totalMaxBytes=dict(noAttempt=ci+2*ca,attempt=cf+2*ca),
                      conditionalTail="strict clean WD_NONE/0 attempts/fault/verified -> no tail. If actual attempt/fault, append tail to each authorized idle set only. No expansion on interim drift."),
        hostPlanningBounds=dict(prepareUs=400000,idleUs=350000,preparedUs=300000,readyUs=120000,readUs=20000,
                                postUs=240000,finishUs=40000,guardFrames=1536,
                                childIdleMaxUs=300000,childPreparedMaxUs=250000,childActiveMaxUs=200000,
                                activeHardMaxUs=420000,overallHardMaxUs=2000000,
                                condition="rejection budgets only; no measured claimant/timing/period/URB bounds. Requires independent active watchdog before START. Outer scope/timing separately approved." ))
    print(json.dumps(result,indent=2))

if __name__=="__main__":
    main()
