#!/usr/bin/env python3
"""T077 single passive file inventory. No USB/audio devnode opens or ioctls."""
import hashlib, json, os, re, runpy, stat, sys, time
from pathlib import Path
H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
BOOT=H/"T076-boot-native"
def sha(b): return hashlib.sha256(b).hexdigest()
def us(): return time.monotonic_ns()//1000
def emit(kind,**x): print(json.dumps(dict(kind=kind,us=us(),**x),separators=(",",":")),flush=True)
def need(x,e):
    if not x: raise ValueError(e)
def pin(p,s):
    b=Path(p).read_bytes()
    need(sha(b)==s,f"wrong existing receipt/source {p}")
    return b
def error(e): return dict(errno=getattr(e,"errno",None),error=str(e))
def small(p,limit=16384):
    try:
        # Only proc/sysfs text. Never use on /dev entries.
        with Path(p).open("rb") as f: b=f.read(limit+1)
        return dict(text=b[:limit].decode("utf8","replace"),truncated=len(b)>limit)
    except OSError as e:
        return error(e)
def link(p):
    try: return dict(link=str(Path(p).readlink()))
    except OSError as e: return error(e)
def stat_only(p):
    try:
        s=Path(p).lstat()
        return dict(inode=s.st_ino,dev=s.st_dev,char=stat.S_ISCHR(s.st_mode),symlink=stat.S_ISLNK(s.st_mode),
                    rdev=f"{os.major(s.st_rdev)}:{os.minor(s.st_rdev)}")
    except OSError as e:
        return error(e)
def children(p,limit):
    with os.scandir(p) as it:
        names=[]
        for i in it:
            names.append(i.name)
            if len(names)>limit: raise ValueError(f"{p}: bounded directory listing exceeded")
        return sorted(names)
def provenance():
    # Namespace IDs are local observations; no comparison against an
    # independently identified host root namespace is available.
    data={p:link(p) for p in ("/proc/self/ns/pid","/proc/1/ns/pid","/proc/self/ns/mnt","/proc/1/ns/mnt")}
    for p in ("/proc/self/status","/proc/1/status"):
        r=small(p,4096)
        if "text" in r:
            r["text"]="\n".join(l for l in r["text"].splitlines() if l.startswith(("NSpid:","NStgid:")))
        data[p]=r
    for p in ("/proc","/proc/asound","/proc/1/fd","/proc/self/fd","/dev/snd","/sys/class/sound"):
        data[p]=stat_only(p)
    r=small("/proc/self/mountinfo",8192)
    if "text" in r:
        # Do not retain unrelated mount source paths.
        r["relevantMounts"]=[
            dict(mountpoint=x[4],fs=x[x.index("-")+1],opts=x[5])
            for l in r["text"].splitlines() if
            len(x:=l.split())>=8 and "-" in x and x.index("-")+1<len(x) and
            (x[4]=="/proc" or x[4].startswith(("/proc/asound","/dev/snd","/sys/class/sound")))]
        r.pop("text")
    data["/proc/self/mountinfo"]=r
    return data
def card_nodes(parent):
    d=Path("/sys/class/sound")
    errors={}
    items=[]
    try: names=children(d,96)
    except OSError as e:
        errors[str(d)]=error(e)
        names=[]
    items.extend((d/n,n) for n in names)
    # Exact target-only sysfs ancestry fallback if the class projection
    # omits sound links. This is still only mapping, not client custody.
    for i in (0,1):
        p=parent/f"3-1:1.{i}"/"sound"
        try:
            cs=[x for x in children(p,16) if re.fullmatch("card[0-9]+",x)]
        except OSError as e:
            errors[str(p)]=error(e)
            continue
        for n in cs:
            q=p/n
            items.append((q,n))
            try: more=children(q,64)
            except OSError as e:
                errors[str(q)]=error(e)
                continue
            items.extend((q/k,k) for k in more)
    mapped=[]
    unresolved=[]
    seen=set()
    for p,n in items:
        if not re.fullmatch(r"(card[0-9]+|controlC[0-9]+|pcmC[0-9]+D[0-9]+[cp])",n):
            continue
        try: q=p.resolve(strict=True)
        except OSError as e:
            unresolved.append(dict(name=n,**error(e)))
            continue
        if parent not in q.parents or q in seen: continue
        seen.add(q)
        anchor=next((str(a) for a in q.parents if a.name in ("3-1:1.0","3-1:1.1") and a.parent==parent),None)
        nres=dict(name=n,ancestry=str(q),interface=anchor)
        if not n.startswith("card"):
            node=Path("/dev/snd")/n
            attrs=small(q/"dev",128)
            m=stat_only(node)
            nres.update(classRdev=attrs,node=str(node),charMetadata=m,
                        mappedRdev=bool(m.get("char") and attrs.get("text","").strip()==m.get("rdev")))
        mapped.append(nres)
    statuses=[]
    for x in mapped:
        m=re.fullmatch(r"pcmC([0-9]+)D([0-9]+)([cp])",x["name"])
        if not m: continue
        path=Path(f"/proc/asound/card{m[1]}/pcm{m[2]}{m[3]}")
        try:
            sub=children(path,48)
        except OSError as e:
            statuses.append(dict(path=str(path),**error(e)))
            continue
        for n in sub:
            if re.fullmatch("sub[0-9]+",n):
                p=path/n/"status"
                statuses.append(dict(path=str(p),**small(p,2048)))
    return dict(mapped=mapped,classEntries=len(names),pathsUnavailable=errors,unresolved=unresolved,pcmStatus=statuses)
def main():
    q=json.loads(pin(BOOT/"boot-observed.json","0f33096ec355004eb26a6c0c4ebe7a35cab377a5928d69847acb0f769d551f47"))
    own=json.loads(pin(BOOT/"audio-binding-final.json","e6027c41d2f8cee378f0ca60d58165fc2f7b8c670ef0bd4b21bdd83bd10fe222"))["interfaces"]
    ac=json.loads(pin(H/"T078-native/bench-shell-primary.json","a82d17e4015db786549573c265f726a1b2a97b9da45f02383d6fd8f1b45765d5"))
    need(type(ac["exit_code"]) is int and ac["exit_code"]==0 and ac["timed_out"] is False
         and ac["truncated"] is False,"not completed exact T078 primary")
    p=H/"t064-collect-t066-v2.py"
    pin(p,"33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438")
    if sys.argv[1:]==["--audit-files"]:
        emit("audit-file-only",boot=q["candidate"],scope="no device or live host files")
        return 0
    need(sys.argv[1:]==["--one-inventory-authorized"],"wrong mode")
    snap=runpy.run_path(str(p))["identity_snapshot"]
    def binding(phase):
        cur={k:snap(port) for k,port in (("yd","3-1"),("zero","3-2"))}
        a={}
        for i,w in own.items():
            n=Path(w["path"]).resolve(strict=True)
            a[i]=dict(path=str(n),inode=n.stat().st_ino,driver=str((n/"driver").resolve(strict=True)))
        emit("binding",phase=phase,observed=cur,interfaceOwners=a)
        want={i:dict(path=w["path"],inode=w["interfaceInode"],driver=w["driver"]["path"]) for i,w in own.items()}
        need(cur==q["binding"] and a==want,"current T076/T078 exact binding changed")
        return cur
    emit("plan",bootSHA256=sha((BOOT/"boot-observed.json").read_bytes()),
         sourceSHA256=sha(Path(__file__).read_bytes()),budget="one passive inventory; no /dev node opens, ioctls or claim")
    cur=binding("before")
    n=card_nodes(Path(cur["yd"]["path"]))
    emit("ALSA-mapping",**n)
    data=provenance()
    emit("local-proc-visibility",observations=data,hostClientOwnershipProven=False,
         limit="no trusted host namespace/process coverage or host PCM plus control client catalog")
    binding("after")
    emit("receipt",mappedPcm=any(x["name"].startswith("pcm") and x.get("mappedRdev") for x in n["mapped"]),
         mappedControl=any(x["name"].startswith("control") and x.get("mappedRdev") for x in n["mapped"]),
         authoritativeHostClientVisibility=False,noClientIdleInferred=False)
    return 0

if __name__=="__main__":
    try: sys.exit(main())
    except (OSError,ValueError,TypeError,KeyError) as e:
        emit("stop",error=f"{type(e).__name__}: {e}")
        sys.exit(1)
