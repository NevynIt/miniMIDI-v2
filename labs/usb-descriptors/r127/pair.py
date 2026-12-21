"""One-host launcher. Only ARMED crosses the launch boundary. No music forwarding."""
import argparse
import os
from pathlib import Path
import select
import subprocess
import sys
import time

from compare import compare, Trace
from take import ROOT, STOP, require

script = Path(__file__).with_name("take.py")


def run():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run",type=int)
    parser.add_argument("matrix", choices=("straight","swap","left","right","mix","onset"))
    parser.add_argument("sources", choices=("midi","A","C","both"))
    parser.add_argument("--panel", nargs=2, metavar=("ALPHA","CHARLIE"),
                        help="physical native paths, only during an authorized R122")
    parser.add_argument("--dir", type=Path, default=ROOT / "takes")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--long",action="store_true")
    group.add_argument("--cut",action="store_true")
    args = parser.parse_args()
    require(not os.path.lexists(STOP), "STOP")
    if args.panel:
        require(args.panel[0]!=args.panel[1], "the two USB paths must be different")
    os.umask(0o077)
    procs=[]
    prefix=args.dir / str(args.run)

    def cli(role, take):
        cmd = [sys.executable, "-B", script, role, str(take), "--dir", args.dir]
        if args.panel:
            cmd += ["--panel", args.panel[role=="C"]]
        return cmd

    try:
        for role in "CA":
            cmd=cli(role,args.run)+[args.matrix,args.sources]
            if args.long:
                cmd.append("--long")
            if args.cut:
                cmd.append("--cut")
            proc=subprocess.Popen(cmd,stdout=subprocess.PIPE)
            procs.append(proc)
            if args.panel:
                # The follower must already be waiting for FS before Alpha arms.
                require(select.select([proc.stdout],[],[],4)[0] and proc.stdout.readline()==b"ARMED\n",
                        role+" did not arm")
        until=time.monotonic()+(48 if args.long else 16)
        while True:
            require(not os.path.lexists(STOP), "STOP")
            codes=[p.poll() for p in procs]
            require(all(c in (None,0) for c in codes), "client failed")
            if codes==[0,0]:
                break
            require(time.monotonic()<until,"pair timeout")
            time.sleep(.02)
    finally:
        for p in reversed(procs):
            if p.poll() is None:
                p.terminate()
            try:
                p.wait(timeout=2)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()
            p.stdout.close()
    if args.panel and args.cut:
        # Only after both clients exited. The closed desk finishes on TDM alone.
        stats=subprocess.check_output(cli("C","stats"),timeout=4)
        Path(str(prefix)+"-C.stats").write_bytes(stats)
    a,c=(Trace(Path(str(prefix)+"-"+role)) for role in "AC")
    require(a.kind==("NATIVE" if args.panel else "MODEL"), "wrong source")
    print(a.kind, a.mode, a.source, a.ending, "· ms p50/p99/max at client API")
    print(*compare(a,c,True),sep="\n")


if __name__=="__main__":
    try:
        run()
    except (OSError,ValueError,RuntimeError,subprocess.SubprocessError) as err:
        sys.exit(f"Hold — {err}")
