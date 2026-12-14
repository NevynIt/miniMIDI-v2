from pathlib import Path
import subprocess as sp, hashlib as hl, json, os
job, d, sdk, stock, share = (Path(os.environ[k]) for k in ("JOB","D","SDK","STOCK","TINYRIG_SHARED"))
repo=Path("/home/jill/minimidi-v2-container")
def digest(d): return hl.sha256(d).hexdigest()
raw=(share/"usb_device/T080-source-map-3a3cd465.json").read_bytes()
assert digest(raw)=="3a3cd465d3db8538370791c33284624a93fe5484163201e2a349e562c4de76a8"
m=json.loads(raw); (job/"evidence/source-map.json").write_bytes(raw)
p=m["plan"]; assert digest((share/p["ref"]).read_bytes())==p["sha256"]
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
