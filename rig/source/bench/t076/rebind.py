from pathlib import Path
import hashlib,os
p=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing/t067-load-boot.py"
b=p.read_bytes()
assert hashlib.sha256(b).hexdigest()=="c7eb64602cd597c905c28496b377cb219109732389f89ed7c5e0d2d5c55b0936"
s=b.decode()
s=s.replace("T067: two separate","T076 exact T075: two separate",1)
s=s.replace('B=H.parent/"builder/T066-fcd01f6b"','B=H.parent/"builder/T075-022524f2ba6c"')
s=s.replace('A=H/"T067-load-native"','A=H/"T076-load-native"').replace('D=H/"T067-boot-native"','D=H/"T076-boot-native"')
s=s.replace('879ae29a3e1f0ff193a439cfd3da08bc2909bbb39e013f9797929de7c539c4b5','85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63')
s=s.replace('PRIOR="ec9e84ff269f45d7012500ee290b6db22e4caa361cf5dff49dc5545f23d26ace"','PRIOR="369be5be774694fa0ce43e3377411a62e2924d0dbc75604ff640caf5690952ef"')
s=s.replace('FOOT=dict(writeStart=0x10000000,writeEnd=0x10006000,verifyBytes=21760,unverifiedZeroTailBytes=2816)',
'''FOOT=dict(start=0x10000000,verifyEnd=0x10008f00,verifyBytes=36608,writeEnd=0x10009000,
          sectors=9,unverifiedZeroTailBytes=256)''')
s=s.replace('OLD_ADDR="68"','OLD_ADDR="70"')
a=s.index('    plan=m["bind_exact_T066"]'); z=s.index('def snap_stable',a)
s=s[:a]+'''    plan=json.loads(pin(H/"T075-runner/T075-independent-payload.json",
        "d64d08a07b31944ace4e3469fcac957c159c18f9199b36cc6ef289a0dd809340"))
    can=plan["candidate"]
    need(plan["footprint"]==FOOT and can["uf2SHA256"]==UF2,"unexpected independent footprint")
    f=json.loads(pin(B/"bench-fallback-receipt-v1.json",
        "645f1f3abd0c286920fa7b14214d3cfb9dc075073c106a95e90c4afde02c9970"))
    manifest=json.loads(pin(B/"build-manifest.json",can["manifestSHA256"]))
    need(manifest["artifacts"]["uf2"]["sha256"]==UF2==f["verified"]["uf2"]["decoded_sha256"] and
         f["build_manifest"]["sha256"]==can["manifestSHA256"] and manifest["build"]==can["build"],
         "Builder manifest/fallback crosslink mismatch")
    d=pin(B/"linked-device-config.bin",can["descriptorSHA256"])
    need(d.hex()==plan["descriptorHex"] and len(d)==145,"wrong linked descriptor")
    encoded=pin(B/"mm_pcm1g_capture.uf2.b64",
                "e17ed6dce8bd70ef72c58673f33042a0e77d10ecd8435b81bd581f38f38a6f02")
    uf2=base64.b64decode(b"".join(encoded.split()),validate=True)
    need(len(uf2)==73216 and sha(uf2)==UF2,"missing/corrupt exact private UF2")
    chunks=[]
    for i in range(143):
        b=uf2[i*512:(i+1)*512]
        need(struct.unpack_from("<8I",b)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+256*i,256,i,143,0xe48bff56)
             and struct.unpack_from("<I",b,508)==(0x0ab16f30,),f"bad UF2 block {i}")
        chunks.append(b[32:288])
    body=b"".join(chunks)
    need(len(body)==FOOT["verifyBytes"] and sha(body)==plan["payloadSHA256"] and
         body[0x78a4:0x78a4+18]+body[0x7824:0x7824+127]==d and
         sha(body+bytes(256))==plan["predictedStockProgramSHA256"],"wrong selected addressed range/body")
    m["PROFILE"]=plan["profile"]
    prior=json.loads(pin(H/"T067-boot-continuation-native/verified-boot.json",PRIOR))["binding"]
    return m,plan,uf2,prior
'''+s[z:]
s=s.replace('need(match_prior(z,prior["zero"]),"Zero guard mismatch")','need(z==prior["zero"],"Zero guard mismatch")')
a=s.index('def old('); z=s.index('def await_fresh',a)
s=s[:a]+'''def old(m,prior):
    y=snap_stable(m["identity_snapshot"],"3-1")
    need(y==prior["yd"],"not exact held T067 inert 003:070")
    return y
'''+s[z:]
s=s.replace('    (work/"candidate.uf2").write_bytes(uf2)','    (work/"candidate.uf2").write_bytes(uf2)\n    need(pin(work/"candidate.uf2",UF2)==uf2,"UF2 scratch copy mismatch before target action")')
s=s.replace('    event("verified-load-only",footprint=FOOT', '    event("verified-load-only",footprint=FOOT')
a=s.index('def boot('); z=s.index('def main()',a)
s=s[:a]+'''def audio_binding(work,y,z,version):
    # No character-device opens; exact projected interface ownership, not a claim.
    seen={}
    parent=Path(y["path"])
    for n,sub in ((0,"01"),(1,"02")):
        name=f"3-1:1.{n}"
        p=(parent/name).resolve(strict=True)
        need(p.parent==parent and p.name==name,"wrong audio interface projection")
        fields={k:(p/k).read_text().rstrip("\\n") for k in
                ("bInterfaceNumber","bInterfaceClass","bInterfaceSubClass","bInterfaceProtocol","bAlternateSetting")}
        need(tuple(fields[k] for k in ("bInterfaceNumber","bInterfaceClass","bInterfaceSubClass","bInterfaceProtocol"))==
             (f"{n:02x}","01",sub,"20"),"wrong AC/AS class projection")
        d=p/"driver"
        try:
            t=d.lstat()
        except FileNotFoundError:
            drv=dict(state="not-listed")
        else:
            need(d.is_symlink(),"not a driver symlink")
            target=d.readlink()
            try:
                resolved=d.resolve(strict=True)
            except FileNotFoundError:
                drv=dict(state="unresolved-link",link=str(target))
            else:
                drv=dict(state="bound",link=str(target),path=str(resolved),name=resolved.name)
        s=p/"interface"
        try:
            text=s.read_bytes()
        except FileNotFoundError:
            text=None
        if n==1 and text is not None: need(text.rstrip(b"\\n")==b"Mono S16 capture","wrong cached AS string")
        if n==0: need(text is None,"unexpected AC0 interface string")
        seen[str(n)]=dict(path=str(p),fields=fields,driver=drv,
                          cachedStringHex=None if text is None else text.hex(),interfaceInode=p.stat().st_ino)
    save(work/f"audio-binding-{version}.json",dict(interfaces=seen,yd=y,zero=z,
        stringsScope="sysfs cached device strings; AS if projected; raw IAD/LANGID not acquired"))
    return seen

def boot(m,plan,prior,work,gate,primary_hash):
    q=json.loads(pin(A/"writer-pass.json",gate))
    need(q["candidate"]==plan["candidate"] and q["footprint"]==FOOT and q["writer"]["clean"] is True,
         "wrong accepted writer checkpoint")
    primary=json.loads(pin(A/"bench-shell-primary.json",primary_hash))
    need(type(primary["exit_code"]) is int and primary["exit_code"]==0 and
         primary["timed_out"] is False and primary["truncated"] is False,"unclean primary writer status")
    events=[json.loads(line) for line in primary["output"].splitlines() if line.startswith("{")]
    ends=[x for x in events if x["kind"]=="verified-load-only"]
    w=pin(A/"picotool-load-raw.log",q["writer"]["rawSHA256"])
    need(check_writer(w)==q["writerSummary"] and len(ends)==1 and
         ends[0]["checkpointSHA256"]==gate and ends[0]["writerSHA256"]==q["writer"]["rawSHA256"],
         "primary writer or raw summary mismatch")
    cmd=[x["argv"] for x in events if x["kind"]=="command" and len(x["argv"])>1 and x["argv"][1]=="load"]
    addr=q["romBinding"]["yd"]["fields"]["devnum"]
    need(len(cmd)==1 and Path(cmd[0][0]).name=="picotool" and
         cmd[0][1:]==["load","-v","candidate.uf2","--bus","3","--address",addr,"--vid","0x2e8a"],
         "wrong original selected stock writer")
    same=rom(m,prior,work,q["romBinding"])
    save(work/"before-reset-rom.json",same)
    event("phase",mode="separate-normal-boot",writerSHA256=q["writer"]["rawSHA256"],writerPrimarySHA256=primary_hash)
    ocd(work,work/"openocd-reset-run.log","boot")
    y=await_fresh(work/"boot-samples.jsonl",m,prior,same["yd"],"app")
    need(y["descriptorHex"]==plan["descriptorHex"] and y["fields"]["manufacturer"]=="MiniMIDI",
         "wrong actual 145-byte T075 descriptor or manufacturer")
    z=zero(m,prior)
    need(z==same["zero"] and y==snap_stable(m["identity_snapshot"],"3-1"),"fresh app/probe became unstable")
    a=audio_binding(work,y,z,"first")
    b=audio_binding(work,y,z,"final")
    need(z==zero(m,prior) and y==snap_stable(m["identity_snapshot"],"3-1"),"app/probe drift across audio snapshots")
    binding=dict(yd=y,zero=z)
    d=dict(schema="T075-boot-observed-v1",candidate=plan["candidate"],footprint=FOOT,
           writer=dict(**q["writer"],primarySHA256=primary_hash),
           reset=dict(clean=True,rawSHA256=sha((work/"openocd-reset-run.log").read_bytes())),
           rom=dict(devnum=int(same["yd"]["fields"]["devnum"]),sysInode=same["yd"]["sysInode"]),
           binding=binding)
    save(work/"boot-observed.json",d)
    event("fresh-boot-only",address=y["fields"]["devnum"],identity=binding,observerInvoked=False,
          audioOwnerFirst={k:v["driver"] for k,v in a.items()},audioOwnerFinal={k:v["driver"] for k,v in b.items()},
          bootObservedSHA256=sha((work/"boot-observed.json").read_bytes()))
'''+s[z:]
s=s.replace('    event("phase",mode=args[0],sourceSHA256=', '    event("phase" if args[0]=="--load-only" else "boot-wrapper",mode=args[0],sourceSHA256=')
Path("scratch/t076/t076-load-boot.py").write_text(s)
