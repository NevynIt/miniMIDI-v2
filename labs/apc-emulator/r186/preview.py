"""Render phone previews on the image's actual ARM engine."""
import sys,wave
from crossing import Engine
e=Engine(sys.argv[1:])
assert e.call('enable')=='ok'
for note in range(60,73):
    with wave.open(str(note)+'.wav','wb') as w:
        w.setparams((2,2,48000,0,'NONE','NONE'))
        for vel,blocks in [(90,26),(0,14)]:
            assert e.call(f'op 12 1 {note} {vel}')=='ok'
            pcm=b''.join(e.block()[2] for _ in range(blocks))
            assert any(pcm)
            w.writeframes(pcm)
e.close()
