"""Verify captured data independently of probe access. All timing columns are cycles."""
import argparse
import csv
import json
from pathlib import Path
from records import PATHS, SCENES, FIELDS, ROOT, RESULTS, OUT, format32, reference, unpack, verify

def require(test, message):
    if not test: raise ValueError(message)

def save(path,rows):
    with path.open("w") as f:
        writer=csv.DictWriter(f, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)

def decode(path):
    data=path.read_bytes()
    require(len(data)%128==0, "Partial row")
    out=[]
    for i in range(0,len(data),128):
        r=unpack(data[i:i+128])
        r["path"]=PATHS[r["path"]]
        r["scene"]=SCENES[r["scene"]]
        for k in ("hash","checksum"): r[k]=f'{r[k]:08x}'
        out.append(r)
    return out

def checked(rows,refs):
    out=[]
    for i,row in enumerate(rows,1):
        wire=dict(row)
        wire["path"]=PATHS.index(wire["path"])
        wire["scene"]=SCENES.index(wire["scene"])
        for k in ("hash","checksum"): wire[k]=int(str(wire[k]),16)
        parts=[int(wire[k]) for k in FIELDS]
        r=verify(format32.pack(*parts),refs[tuple(parts[:4])],i)
        duration=r["width"]*125000//48
        require(r["worst"]==max(r[k] for k in ("start","attack","hold","lift","release","quiet")), "Phases")
        require((r["misses"]>0)==(r["worst"]>duration), "Deadline accounting")
        require(r["at"]%r["width"]==0 and r["at"]<r["frames"], "Peak position")
        require(r["loadPeak"]>=r["live"] and r["mean"]<=r["worst"], "Counter range")
        p=r["path"]
        if p in (0,4,5,9):
            count=2 if p==0 else r["notes"] if p==9 else 8
            # parts.push_back grows by doubling in this GCC build. At 3
            # voices the fourth 56-byte Part is reserved but has no VM.
            spare=(1<<(count-1).bit_length())-count
            require(r["object"]==2376 and r["live"]==8979+1680*count+56*spare+2*(count>=10), f"VM payload {row}")
        else:
            count=2 if p<4 else 8 if p<9 else 16
            groups=max(1,(r["notes"]+15)//16)
            require(r["object"]==groups*(268+32*count) and not r["loadPeak"], f"Native payload {row}")
        out.append(r)
    return out

def key(r):
    return r["path"],r["scene"],r["width"],r["notes"]

def coverage(rows):
    actual={key(r) for r in rows}
    expected={(p,s,w,0) for w in (32,64) for p in range(9) for s in range(7)}
    for w in (32,64):
        for p in (9,10,11):
            for n in ((1,2,3,4,8,16) if p==9 else (*range(1,25),32,48)):
                expected.add((p,7,w,n))
    require(len(actual)==len(rows) and actual==expected,"Incomplete capture")
    by={key(r):r for r in rows}
    for w in (32,64):
        for s in range(7):
            for a,b in [(0,1),(2,3),(5,6),(7,8)]:
                require(by[a,s,w,0]["hash"]==by[b,s,w,0]["hash"],"Oscillator cross-check")
        for p in (9,10,11):
            for n in range(1,49):
                if (p,7,w,n) not in by: continue
                here=by[p,7,w,n]
                require(here["hash"]==by[p,7,96-w,n]["hash"] and not here["clips"],"Pressure PCM")
                if p==11:
                    require(here["hash"]==by[10,7,w,n]["hash"],"Table parity")

def safe(rows,w,p):
    group={}
    for r in rows:
        if r["path"]==p and r["width"]==w:
            group[r["notes"]]=group.get(r["notes"],0)+r["misses"]
    n=0
    while n+1 in group and not group[n+1]: n+=1
    return n

def repeat_plan(rows):
    commands=[]
    for w in (32,64):
        for p in (9,10,11):
            n=safe(rows,w,p)
            for x in range(max(n-1,1),min(n+1,16 if p==9 else 24)+1):
                commands.append((p,7,w,x))
        for p in (7,8):
            for scene in (2,3,4): commands.append((p,scene,w,0))
    return commands+list(reversed(commands))

def summary(rows,rechecks):
    results=[]
    for r in rows:
        k=key(r)
        trials=[r]+[v for v in rechecks if key(v)==k]
        top=max(trials,key=lambda t:t["worst"])
        result=dict(path=PATHS[k[0]],scene=SCENES[k[1]],width=k[2],notes=k[3],runs=len(trials))
        for what in ("start","attack","hold","lift","release","quiet","worst","stackRender","stackLoad"):
            result[what]=max(t[what] for t in trials)
        for what in ("misses","blocks"):
            result[what]=sum(t[what] for t in trials)
        result.update(at=top["at"],peak=r["peak"],clips=r["clips"],last=r["last"],live=r["live"],
                      loadPeak=r["loadPeak"],voices=r["voices"],hash=f'{r["hash"]:08x}')
        results.append(result)
    return results

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--capture",choices=["all","confirm"])
    args=parser.parse_args()
    refs=reference()
    def read(label):
        path=RESULTS/f"{label}.csv"
        if args.capture==label:
            raw=decode(OUT/f"{label}.bin")
            parsed=checked(raw,refs)
            if label=="all": coverage(parsed)
            save(path,raw)
        with path.open() as f: return checked(list(csv.DictReader(f)),refs)
    rows=read("all")
    coverage(rows)
    if args.capture=="all":
        (OUT/"boundaries.json").write_text(json.dumps(repeat_plan(rows)))
        extra=[]
    else:
        extra=read("confirm")
        require([key(v) for v in extra]==repeat_plan(rows),"Recheck selection")
        packed=summary(rows,extra)
        if args.capture: save(RESULTS/"summary.csv",packed)
        with (RESULTS/"summary.csv").open() as f:
            require(list(csv.DictReader(f))==[{k:str(v) for k,v in row.items()} for row in packed],"Stale page data")
    print("Verified",len(rows),"full rows plus",len(extra),"rechecks")
    for w in (32,64):
        for p in range(9,12):
            n=safe(rows+extra,w,p)
            print(w,PATHS[p],n,"consecutive counts without misses")
    print(sum(r["frames"] for r in rows+extra),"PCM frames")
