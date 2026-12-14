from pathlib import Path
import subprocess as sp, hashlib as hl, json, os
job, d, sdk, stock, share = (Path(os.environ[k]) for k in ("JOB","D","SDK","STOCK","TINYRIG_SHARED"))
repo=Path("/home/jill/minimidi-v2-container")
def digest(d): return hl.sha256(d).hexdigest()
raw=(share/"usb_device/T084-source-map-f908893a.json").read_bytes()
assert digest(raw)=="f908893a80899fa1164a8ad0c98838737f686d726e6c5095b1e31cd82291d426"
m=json.loads(raw); (job/"evidence/source-map.json").write_bytes(raw)

assert len(m["files"])==len({r["scratch"] for r in m["files"]})==15
assert len(m["contracts"])==1
def copy_one(r,root,key):
    data=(root/r[key]).read_bytes()
    name=Path(r["scratch"])
    assert digest(data)==r["sha256"],r[key]
    assert not name.is_absolute() and ".." not in name.parts and name.parts[0]=="firmware"
    dst=job/"src"/name; dst.parent.mkdir(parents=True,exist_ok=True)
    with dst.open("xb") as f: f.write(data)
    print(r["sha256"],name)
for r in m["files"]: copy_one(r,repo,"source")
for r in m["contracts"]: copy_one(r,share,"ref")
o=m["overlay"]; patch=(job/"src/firmware/modules/usb_device/pcm1d/tinyusb.patch").read_bytes()
assert (share/o["ref"]).read_bytes()==patch and digest(patch)==o["sha256"]
assert len(o["files"])==5==len({r["path"] for r in o["files"]})
board=m["board"]
assert digest((d/"boards"/(board["name"]+".h")).read_bytes())==board["header_sha256"]
def git(repo,*args):
    return sp.check_output(["git","--no-optional-locks","-C",str(repo),*args])
for d,key in [(sdk,"sdk"),(stock,"tinyusb")]:
    assert git(d,"rev-parse","HEAD").decode().strip()==m[key]
    assert not git(d,"status","--porcelain","--untracked-files=all","--ignore-submodules=none")
    print(key,m[key],"clean")
assert git(sdk,"ls-tree","HEAD","lib/tinyusb").split()[2].decode()==m["tinyusb"]
arc=sp.Popen(["git","--no-optional-locks","-C",str(stock),"archive",m["tinyusb"]],stdout=sp.PIPE)
sp.run(["tar","-xf","-","-C",str(job/"overlay")],stdin=arc.stdout,check=True)
arc.stdout.close()
assert arc.wait()==0
for r in o["files"]:
    p=r["path"]; blob=r["git_blob"]; sha=r["base_sha256"]
    assert git(stock,"rev-parse",f"HEAD:{p}").decode().strip()==blob
    assert digest((stock/p).read_bytes())==digest((job/"overlay"/p).read_bytes())==digest(git(stock,"cat-file","blob",blob))==sha
    print(blob,sha,p)

old=Path(os.environ["OLD"])
parent=m["parent"]; parent_raw=(share/parent["map"]).read_bytes()
assert digest(parent_raw)==parent["sha256"]
assert digest((old/"native/pcm1d_probe.elf").read_bytes())==parent["elf_sha256"]
p=json.loads(parent_raw)
assert p["overlay"]=={k:v for k,v in m["overlay"].items() if k!="derived"} or p["overlay"]==m["overlay"]
assert p["contracts"]==m["contracts"] and p["board"]==m["board"]
original={i["scratch"]:i["sha256"] for i in p["files"]}
current={i["scratch"]:i["sha256"] for i in m["files"]}
assert current.keys()==original.keys()
assert {x for x in current if current[x]!=original[x]}== {"firmware/modules/usb_device/pcm1d/"+x for x in ("backend_tinyusb.c","wire.c")}
for f,sha in original.items():
    assert digest((old/"src"/f).read_bytes())==sha
    if current[f]==sha:
        assert (old/"src"/f).read_bytes()==(job/"src"/f).read_bytes()
print("Only backend_tinyusb.c and wire.c differ versus proven T081.")
delta=m["delta"]; data=(share/delta["path"]).read_bytes()
assert digest(data)==delta["sha256"]
(job/"evidence/delta.diff").write_bytes(data)
for name in ("backend_tinyusb.c","wire.c"):
    (job/"delta"/("pcm1d_"+name)).write_bytes((old/"src/firmware/modules/usb_device/pcm1d"/name).read_bytes())
sampler=m["sampler"]; sample_map=(share/sampler["map"]).read_bytes()
assert digest(sample_map)==sampler["sha256"]
[r]=[r for r in json.loads(sample_map)["files"] if r["sha256"]==sampler["source_sha256"]]
oldsource=(repo/r["source"]).read_bytes()
assert digest(oldsource)==r["sha256"]
newsource=(job/"src/firmware/modules/usb_device/pcm1d/backend_tinyusb.c").read_bytes()
def sampler_fn(data):
    return data.split(b"static bool publish_boot_cookie(void)",1)[1].split(b"\n}",1)[0]
assert sampler_fn(oldsource).replace(b"ep0obs_yd_boot_cookie",b"p1d2_boot_cookie")==sampler_fn(newsource)
print("T065 exact sampler body equivalent after cookie symbol rename.")
