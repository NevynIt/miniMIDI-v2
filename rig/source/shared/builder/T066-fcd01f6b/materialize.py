from pathlib import Path
import subprocess as sp, hashlib as hl, json, os
job, d, sdk, stock, share = (Path(os.environ[k]) for k in ("JOB","D","SDK","STOCK","TINYRIG_SHARED"))
repo=Path("/home/jill/minimidi-v2-container")
def digest(d): return hl.sha256(d).hexdigest()
raw=(share/"usb_device/T065-source-map-fcd01f6b.json").read_bytes()
assert digest(raw)=="fcd01f6b79c587171ebbeeca4b5bdac63218cfef9bf6574bca1e91d9968a127b"
m=json.loads(raw); (job/"evidence/source-map.json").write_bytes(raw)
p=m["t063_plan"]; assert digest((share/p["ref"]).read_bytes())==p["sha256"]
b=m["t059_baseline"]; previous=(share/b["map"]).read_bytes()
assert digest(previous)==b["sha256"]
assert digest((share/b["receipt"]).read_bytes())==b["receipt_sha256"]
previous=json.loads(previous)
base={r["scratch"]:r for r in previous["files"]}
assert m["tinyusb_commit"]==previous["tinyusb_commit"]
assert [{"path":r["path"],"git_blob":r["git_blob"],"base_sha256":r["base_sha256"]} for r in m["overlay"]["files"]]==previous["pristine_tinyusb_inputs"]
old_raw=(share/"usb_device/T065-source-map-eab70f47.json").read_bytes()
assert digest(old_raw)=="eab70f473215f1e4abffc88be76e0fb26d9697a6ef7ac103afb41235db9ef29a"
old={r["scratch"]:r["sha256"] for r in json.loads(old_raw)["files"]}
assert {r["scratch"] for r in m["files"] if old[r["scratch"]]!=r["sha256"]}=={"ep0yd_main.c"}
assert len(m["files"])==len({r["scratch"] for r in m["files"]})==9
changes=set()
for r in m["files"]:
    data=(repo/r["source"]).read_bytes()
    name=r["scratch"]
    assert digest(data)==r["sha256"],r["source"]
    assert Path(name).name==name
    (job/"src"/name).write_bytes(data)
    if name not in base or r["sha256"]!=base[name]["sha256"]: changes.add(name)
    else: assert r["source"]==base[name]["source"]
    print(r["sha256"],name)
assert changes=={"ep0yd_main.c","CMakeLists.txt"},changes
o=m["overlay"]; patch=(job/"src/ep0obs_tinyusb.patch").read_bytes()
assert (share/o["share_patch"]).read_bytes()==patch and digest(patch)==o["sha256"]
board=m["board"]
assert digest((d/"boards"/board["header"]).read_bytes())==board["header_sha256"]
def git(repo,*args):
    return sp.check_output(["git","--no-optional-locks","-C",str(repo),*args])
for d,key in [(sdk,"sdk_commit"),(stock,"tinyusb_commit")]:
    assert git(d,"rev-parse","HEAD").decode().strip()==m[key]
    assert not git(d,"status","--porcelain","--untracked-files=all","--ignore-submodules=none")
    print(key,m[key],"clean")
assert git(sdk,"ls-tree","HEAD","lib/tinyusb").split()[2].decode()==m["tinyusb_commit"]
arc=sp.Popen(["git","--no-optional-locks","-C",str(stock),"archive",m["tinyusb_commit"]],stdout=sp.PIPE)
sp.run(["tar","-xf","-","-C",str(job/"overlay")],stdin=arc.stdout,check=True)
arc.stdout.close()
assert arc.wait()==0
for r in o["files"]:
    p=r["path"]; blob=r["git_blob"]; sha=r["base_sha256"]
    assert git(stock,"rev-parse",f"HEAD:{p}").decode().strip()==blob
    assert digest((stock/p).read_bytes())==digest((job/"overlay"/p).read_bytes())==digest(git(stock,"cat-file","blob",blob))==sha
    print(blob,sha,p)
(job/"evidence/derived.sha256").write_text("".join(f"{r['derived_sha256']}  {r['path']}\n" for r in o["files"]))
