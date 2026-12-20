"""Offline R28 placement preview. One proposal at a time, never applied."""
import argparse
from dataclasses import dataclass
from evidence import TAKES, jobs, storage

K = 1024
SLOT = 32 * 1e6 / 48000


@dataclass(frozen=True)
class Patch:
    long: bool = False
    fitted: bool = False
    mbps: int = 20
    effect: int = 88
    swap: bool = False


def assess(board, trace, base, p, *, active=True, dma_limit=8, bus_limit=16, available=2):
    local = board == "A"
    if not active:
        p = Patch(fitted=p.fitted)
    # Replace an existing short instance on the same board with overlap.
    copies = int(active) + int(p.swap)
    delay = 96*K
    internal = base + ((64+16)*K if local else 0) + copies*8*K
    internal += delay*(copies - int(p.long))
    external = 4*delay if p.long else 0
    transfer = 1024 / p.mbps if p.long else 0
    added = 10 + p.effect*copies + transfer + (6 if p.swap else 0)
    # Count traffic once per payload, per board. R16 read streams stay active.
    bus = 4.6875 + 1.171875 + 3*1.536 + (1.536 if local else 0) + copies*1.536
    dma = 2 + 3 + (2 if local else 0) + int(p.long)
    # Dry stereo pair already on D0. Reuse the return pair across a local fade.
    channels = 0 if local or not active else 2
    limits = {
        "job us": (max(trace) + added, SLOT),
        "SRAM B": (internal, 520*K),
        "PSRAM B": (external, 8192*K if p.fitted else 0),
        "bus MB/s": (bus, bus_limit),
        "DMA": (dma, dma_limit),
        "return channels": (channels, available),
    }
    return limits, sum(t + added > SLOT for t in trace)


def failures(limits):
    return [key for key, (used, cap) in limits.items() if used > cap]


def report(p, target):
    traces, base = jobs()
    sd = storage()
    print("R28  |  offline preview  |  no placement applied")
    print("RP2350 M33 150 MHz, 48 kHz, 32 frames, simulated A/B/C")
    print("R16 RAM load 119012 B included, XIP 6320 B in 8192 B flash reserve per board")
    print("R13 recorded RP2040 reads, modelled consumption 1.536 MB/s on A")
    for src, (stall, low, supply) in sorted(sd.items()):
        print(f"  {src}  peak {stall} us  minimum {low} B  mean {supply/1e6:.3f} MB/s")
    print(f"Reverb model  {p.effect} us/instance  overlap {p.swap}  "
          f"delay {'external' if p.long else 'internal'}  "
          f"PSRAM model {8 if p.fitted else 0} MiB")
    if p.long:
        print(f"Serial copy  {1024/p.mbps:.2f} us at {p.mbps} MB/s")
    print("\nBase patch, including routing reserve and SD worker")
    for board, trace in traces.items():
        limits, _ = assess(board, trace, base, p, active=False)
        print(f"  {board}  " + "  ".join(f"{key} {v[0]:g}" for key,v in limits.items()))
        if failures(limits):
            print("Base patch blocked", board, failures(limits))
            return
    fits = []
    for board in TAKES:
        trace = traces[board]
        limits, misses = assess(board, trace, base, p)
        blocked = failures(limits)
        if not blocked:
            fits.append(board)
        _, mode, count, *_ = TAKES[board]
        state = "BLOCKED" if blocked else "FITS"
        print(f"\n{board}  {count} {'chain' if mode==2 else 'compiled'} voices  "
              f"R16 peak {max(trace)} us  {state}  {misses}/{len(trace)} modelled late")
        for key, (used, cap) in limits.items():
            print(f"  {key:16} {used:11.3f} / {cap:11.3f}  remaining {cap-used:+12.3f}"
                  + ("  EXCEEDED" if key in blocked else ""))
    preview = target if target in fits else ("C" if "C" in fits else "B")
    if preview == "C":
        print("\nPreview  A D0 1–2 → C reverb → C D2 13–14 → A stereo return")
    elif preview == "B" and "B" in fits:
        print("\nPreview  A D0 1–2 → B reverb → B D1 13–14 → A stereo return")
    if target in fits:
        print(f"\nRequested {target} fits. Keep or change the route.")
    else:
        print(f"\nRequested {target} blocked. " + (
            "Alternatives: " + ", ".join(fits) if fits else
            "No fit. Try internal short delay or stop the old effect first."))
    print("Remote options use A D0 1–2 and return on B D1 or C D2 13–14.")
    print("Player decision pending. No change to the patch.")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--target", choices=list(TAKES), default="A")
    cli.add_argument("--long", action="store_true", help="384 KiB external history")
    cli.add_argument("--fitted", action="store_true", help="simulate 8 MiB PSRAM on each board")
    cli.add_argument("--mbps", type=int, choices=[10,20,40], default=20)
    cli.add_argument("--effect", type=int, default=88, help="estimated us per slot")
    cli.add_argument("--swap", action="store_true", help="overlap an old short effect")
    args = cli.parse_args()
    if args.effect < 0:
        cli.error("negative job time")
    report(Patch(args.long,args.fitted,args.mbps,args.effect,args.swap), args.target)
