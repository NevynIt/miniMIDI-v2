"""Verify a 12-second Prism capture after the kit host/engine.py test."""
import array
import json
import math
import sys
import wave
from pathlib import Path

root = Path(sys.argv[1])
result = json.loads((root / 'result.json').read_text())
board = result['pico']
assert result['passed'] and board['maxBlockUs'] <= 1333 and all(board['midi'])
assert len(result['midi']) == 72 and result['seconds'] == 12
with wave.open(str(root / 'return.wav')) as capture:
    assert (capture.getsampwidth(), capture.getframerate(), capture.getnchannels()) == (2,48000,4)
    raw = array.array('h', capture.readframes(capture.getnframes()))
if sys.byteorder == "big":
    raw.byteswap()
left, right, dry, quiet = (raw[i::4] for i in range(4))
assert left == right and not any(quiet) and max(map(abs,left)) < 32767
assert not any(left[-24000:])

def level(samples, hz):
    w = 2 * math.pi * hz / 48000
    return 2 * math.hypot(sum(x * math.sin(i*w) for i,x in enumerate(samples)),
                          sum(x * math.cos(i*w) for i,x in enumerate(samples))) / len(samples)

assert 4050 < level(dry[48000:96000],440) < 4140
notes = [e for e in result['midi'] if e['bytes'][0]==144 and e['bytes'][2]]
start = next(i for i,v in enumerate(left) if v) - notes[0]['ms'] * 48
amps = []
for event in notes:
    words = event['bytes']
    i = start + event['ms'] * 48 + 1920
    amps.append(level(left[i:i+7200],440 * 2**((words[1]-69)/12)))
assert len(amps)==27 and min(amps)>80, amps
print('All 27 note windows, stereo, dry 440 Hz, unused lane and final silence passed.')
print('Worst block',board['maxBlockUs'],'us. Peak',max(map(abs,left)),'.')
