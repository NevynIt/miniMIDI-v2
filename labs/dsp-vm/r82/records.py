"""Shared file schema and independent R64 acceptance checks."""
import csv
from pathlib import Path
import struct
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/"build-r82"
RESULTS=ROOT/"r82/results"
PATHS="duo next2 compact2 shared2 raw8 quiet8 next compact shared vm16 compact16 shared16".split()
SCENES="touch pedal chord unison steal short note pressure".split()
FIELDS=("path scene width notes frames voices first last peak clips hash blocks mean median p99 worst at misses "
        "start attack hold lift release quiet stackLoad stackRender live loadPeak renderOps object count checksum").split()
format32=struct.Struct("<32I")
def unpack(data):
    return dict(zip(FIELDS,format32.unpack(data),strict=True))

def crc(data):
    h=2166136261
    for b in data:
        h=((h^b)*16777619)&0xffffffff
    return h

def reference():
    with (ROOT/"r64/results/render.csv").open() as f:
        rows={(r["path"],r["score"]):r for r in csv.DictReader(f)}
    results={}
    for values in format32.iter_unpack((OUT/"reference.bin").read_bytes()):
        p,s,w,n=key=values[:4]
        if s<7:
            r=rows[PATHS[p],SCENES[s]]
            fields="frames voices first last peakBeforeClip clipped".split()
            if values[4:11]!=tuple(int(r[k]) for k in fields)+(int(r["hash"],16),):
                raise ValueError(f"R64 mismatch {key}")
        results[key]=values[:12]
    if len(results)!=350: raise ValueError("Incomplete host fixture")
    return results

def verify(data, expected, counter):
    row=unpack(data)
    if row["checksum"]!=crc(data[:-4]) or row["count"]!=counter: raise ValueError("UART sequence or checksum")
    if tuple(row.values())[:12]!=expected: raise ValueError(f"PCM or events differ {row}, expected {expected}")
    if not (0 < row["median"]<=row["p99"]<=row["worst"]<12500000): raise ValueError(f"Clock error {row}")
    if row["renderOps"] or max(row["stackLoad"],row["stackRender"])>=32704: raise ValueError(f"Memory {row}")
    return row

if __name__=="__main__":
    print(len(reference()),"host references including all 126 R64 checks")
