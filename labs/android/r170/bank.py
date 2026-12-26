from balance import balance
from pathlib import Path
import struct,wave
bank = Path('content')
files = sorted((bank/'Kit').glob('*.wav'))+[bank/'Tones'/(name+'-C4.wav') for name in 'Bass Reed Pad Lead Bell Pluck Organ Glass'.split()]
assert len(files)==72
report=open("out/drum-power.csv","w")
print("bank,pad,oldPeak,oldRMS,oldHP250,newPeak,newRMS,newHP250",file=report)
with open('assets/Pocket.pcm','wb') as out:
    for i,f in enumerate(files):
        with wave.open(str(f)) as w:
            assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(48000,1,2)
            out.write(struct.pack('<I',w.getnframes()))
            raw=w.readframes(w.getnframes())
            out.write(balance(raw,i,report) if i<64 else raw)
