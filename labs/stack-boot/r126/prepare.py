"""Only committed producer inputs, no live checkouts."""
import json
from pathlib import Path
from subprocess import check_output

def source(pin):
    return check_output(['git','show',pin])

Path('build/wire.hpp').write_bytes(source('a651c54991da:labs/audio-buffers/r120/wire.hpp'))
score=json.loads(source('d51f31f6a659:labs/sequencer/r125/fixtures/played-grid.json'))
rows=[(t,status,key,v) for _,t,_,_,status,key,v in score['rows'] if t<96000]
assert rows==[(48,146,62,32),(6048,130,62,0),(32448,146,65,64),(36048,130,65,0)]
Path('build/score.hpp').write_text('constexpr Event reed[]={'+','.join(
    '{%d,%d,%d,%d}'%r for r in rows)+'};\n')
