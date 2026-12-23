from pathlib import Path
import struct,wave
bank = Path('content')
files = sorted((bank/'Kit').glob('*.wav'))+[bank/'Tones'/(name+'-C4.wav') for name in 'Bass Reed Pad Lead Bell Pluck Organ Glass'.split()]
assert len(files)==72
with open('assets/Pocket.pcm','wb') as out:
    for f in files:
        with wave.open(str(f)) as w:
            assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(48000,1,2)
            out.write(struct.pack('<I',w.getnframes()))
            out.write(w.readframes(w.getnframes()))
