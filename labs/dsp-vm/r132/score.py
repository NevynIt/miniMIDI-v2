from pathlib import Path
import csv, hashlib
out=Path('build-r132')
image=out/'ATLAS.FAT'
digest=Path('r132/results/pack.sha256').read_text().split()[0]
assert hashlib.sha256(image.read_bytes()).hexdigest()==digest
steps=[round(2**32*440*2**((n-69)/12)/48000) for n in range(128)]
(out/'notes.hpp').write_text('#pragma once\nnamespace atlas {\n'+
    'inline constexpr uint32_t steps[]={'+','.join(map(str,steps))+'};\n'+
    'inline constexpr uint8_t volumeHash[]={'+','.join(map(str,bytes.fromhex(digest)))+'};\n'+
    f'inline constexpr unsigned volumeBytes={image.stat().st_size};\n}}\n')
events=[]
for frame,strip,key,vel in list(csv.reader(open(out/'labs/dsp-vm/r99/results/score.csv')))[1:]:
    if int(strip) in (2,5):
        events.append('{'+','.join([frame,key,vel])+'}')
(out/'concert.inc').write_text(',\n'.join(events)+'\n')
