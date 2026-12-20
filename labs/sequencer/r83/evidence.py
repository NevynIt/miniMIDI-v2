"""Recheck the recorded packets against the portable replay. No board required."""
import csv
import gzip
import hashlib
import io
import json
from pathlib import Path
import sys
import wave
from packet import HEAD, NAMES, BUILD, reference, header, measured, check, decode

RESULTS = Path("r83/results")
def keep(name,data):
    if "--record" in sys.argv:
        (RESULTS/name).write_bytes(data)
    check(data==(RESULTS/name).read_bytes(),f"Evidence changed in {name}")
def checksum(data):
    return hashlib.sha256(data).hexdigest()

check(checksum((BUILD/"reference.json").read_bytes())=="c3ea7c41d9e8e4d8ea09c8d3eb7adfc6990ce718eef7ca99df22cda4a3ec9480",
      "R47 interpreter changed from baseline 2aeecf3")
ref=reference()
board={}
metrics={}
rows=[]
for mode in ("pilot","baseline","tuned","hot"):
    with gzip.open(RESULTS/(mode+".bin.gz"),"rb") as f:
        keys=list(ref) if mode!="pilot" else [(0,48,1),(2,32,1),(5,64,1),(6,48,1)]
        for serial,key in enumerate(keys,1):
            head=f.read(HEAD.size)
            data=head+f.read(header(head)["words"]*4)
            s=measured(data,key,ref[key],serial)
            name=NAMES[key[0]]
            _,observed=decode(data)
            if name in board:
                check(observed==board[name],"On-board inter-run difference "+name)
            board[name]=observed
            n=len(observed["midi"])
            if mode=="pilot": continue
            block=s["width"]
            row={"build":mode,"case":name,"sink":"keys" if s["render"] else "events",
                 "block":block,"budget":block*125000//48,"midi":n,"pulses":len(observed["pulses"]),
                 "states":len(observed["states"]),"recorded":len(observed["rows"]),
                 "kept":len(observed["take"])}
            for k,v in s.items():
                if k in ("magic","run","width","render","error","words","checksum"):continue
                if k=="firstLate" and v==0xffffffff: v=None
                if k in ("traceHash","pcm"):v=f"{v:08x}" if k!="pcm" or s["render"] else ""
                row[k]=v
            rows.append(row)
        check(f.read()==b"","Trailing packets in "+mode)
    if mode=="pilot":continue
    for block in (32,48,64):
        for sink in ("events","keys"):
            runs=[row for row in rows if row["build"]==mode and row["block"]==block and row["sink"]==sink]
            worst=max(runs,key=lambda r:r["worst"])
            print(mode,block,sink,sum(r["misses"] for r in runs),"late /",sum(r["blocks"] for r in runs),
                  "regular late",sum(r["regularLate"] for r in runs),
                  "max",worst["case"],worst["worst"]/125,"us at",worst["at"])
check(len(rows)==144,"Incomplete sweep")
summary=io.StringIO()
writer=csv.DictWriter(summary,fieldnames=rows[0].keys(),lineterminator="\n")
writer.writeheader()
writer.writerows(rows)
keep("timing.csv",summary.getvalue().encode())
# A single, human-readable MIDI trace, identical on all widths and builds.
timeline=io.StringIO()
writer=csv.writer(timeline,lineterminator="\n")
writer.writerow(["case","ordinal","frame","track","status","a","b","source","port"])
for name in NAMES:
    for i,midi in enumerate(board[name]["midi"]):
        writer.writerow([name,i,*midi])
keep("midi.csv",timeline.getvalue().encode())
(BUILD/"board.json").write_text(json.dumps({k:board[k] for k in NAMES},separators=(",",":")))
(BUILD/"metrics.json").write_text(json.dumps(rows,separators=(",",":")))
for name in NAMES:
    with wave.open(str(BUILD/(name+".wav")),"wb") as w:
        w.setparams((1,2,48000,0,"NONE","not compressed"))
        w.writeframes((BUILD/(name+".pcm")).read_bytes())
print("All 148 board traces agree with R47 and across case reruns. Counter and PCM checks passed.")
