"""48 kHz events in delivery order. Keep the original program numbers and velocities."""
import json
from pathlib import Path

b = Path("build-r76")
takes = []
pc,on,off,cc,card,ember,fail = 192,144,128,176,256,257,258

def take(name, frames, bank=1, wet=False):
    global events
    events = []
    assert frames % 64 == 0
    takes.append(dict(name=name, frames=frames, card=bank, wet=int(wet), events=events))

def send(t, status, a, value=0, source=1):
    assert t % 64 == 0
    events.append([t,status,a,value,source])

def play(t, key, vel, length, source=1):
    send(t,on,key,vel,source)
    send(t+length,off,key,0,source)

# The same four notes, then one chord. PC 3 always means Soft Keys.
for sound, name in [(3,"soft"),(0,"reed"),(1,"halo")]:
    for effect in (False,True):
        take(name+("-fx" if effect else ""),144000,0 if sound == 3 else 1,effect)
        send(0,pc,sound)
        for i,k in enumerate([62,65,69,72]):
            play(i*19200,k,48+16*i,12480)
            play(80640,k,74,34560)

# Under the pedal, keep the same A across the program boundary.
for effect in (False,True):
    take("handoff-fx" if effect else "handoff",192000,wet=effect)
    send(0,cc,64,127)
    play(0,62,90,12032)
    play(8064,69,84,34560)
    send(16000,pc,0)
    play(16000,65,92,24576)
    play(24000,69,90,22784)
    send(32000,pc,1)
    play(32000,69,105,19200)
    play(40000,74,89,18176)
    send(54016,pc,3)
    play(54016,72,80,14080)
    send(70400,cc,64,0)
    send(96000,pc,1)
    play(96000,76,88,17600)
    send(112000,pc,0)
    play(112000,69,96,18944)
    send(128000,pc,3)
    play(128000,62,98,35200)

take("card-out",172800)
send(0,pc,0)
play(0,62,96,90048)
send(16128,card,0)
send(19200,pc,1)
play(19200,65,96,75264)   # falls back to the starter
send(57600,card,1)
play(57600,69,88,14080)   # repair does not select a program
send(76800,pc,0)
play(76800,62,88,32000)   # stale release at 90048 must miss this note
send(100800,pc,1)
play(100800,69,99,36096)

take("chime-lost",153600)
send(0,pc,0)
play(0,60,92,81600)
send(9600,pc,1)
play(9600,69,98,48000)
send(12032,fail,1)        # remove Chime.wav at the next actual tail request
send(28800,pc,1)
play(28800,72,92,47040)
send(48000,pc,0)
play(48000,65,86,33600)
send(76800,card,1)
send(81600,pc,1)
play(81600,72,105,43200)

for bank, name in [(2,"missing"),(3,"changed"),(0,"absent")]:
    take(name,96000,bank)
    send(0,pc,1)
    play(0,69,96,36096)
    send(48000,card,1)
    send(48000,pc,1)
    play(48000,69,96,32000)

take("pressure",96000)
send(0,cc,64,127)
for i in range(10):
    play(0,60+i,70,12032)
send(4096,pc,0)
for i in range(8):
    play(4096,60+i,64,18048)
send(8192,pc,1)
play(8192,72,87,22400)
send(27008,pc,3)
send(36864,cc,64,0)

take("unison",28800,0)
for i in range(8):
    play(0,69,127,14400,1+i%2)

take("night",737280,wet=True)
for t,track,status,a,value in json.loads((b / "NIGHT 8/events.json").read_text()):
    send(t,status,a,value)
assert len(events) == 350

with (b / "scores.inc").open("w") as out:
    for i, t in enumerate(takes):
        t["events"].sort(key=lambda row: row[0])
        assert t["events"][-1][0] < t["frames"]
        print("static constexpr Event input%d[] = {" % i,file=out)
        for row in t["events"]:
            print("  {"+",".join(map(str,row))+"},",file=out)
        print("};",file=out)
    print("static constexpr Score scores[] = {",file=out)
    for i,t in enumerate(takes):
        print('  {"%s",%d,%d,%d,input%d},' % (t["name"],t["frames"],t["card"],t["wet"],i),file=out)
    print("};",file=out)

(b / "results/events.json").write_text(json.dumps(takes, separators=(",",":"))+"\n")
