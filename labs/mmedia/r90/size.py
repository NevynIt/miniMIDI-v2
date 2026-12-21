"""Measure four linked boundaries, with the R76 Studio link convention."""
from pathlib import Path
import sys
import csv

base = Path(sys.argv[1])
with (base/'results/links.csv').open('w') as f:
    rows = csv.writer(f, lineterminator='\n')
    rows.writerow('board,editor,page_bytes,flash,delta_flash,static_ram,delta_ram'.split(','))
    for board in ('pico', 'pico2'):
        for version in ('stock', 'tiny', 'rich', 'fallback'):
            key = f'{board}-{version}'
            table = {}
            for line in (base/(key+'.nm')).read_text().splitlines():
                words = line.split()
                if len(words) >= 3:
                    table[words[-1]] = int(words[0], 16)
            if version == 'fallback':
                assert {'revision', 'value', 'change', 'restore', 'turn'} <= table.keys()
            end = table['__flash_binary_end']
            assert f'0x{end:08x}' in (base/(key+'.map')).read_text()
            flash = end-0x10000000
            ram = table['__end__']-0x20000000
            if version=='stock':
                baseline = flash, ram
                size = 0
            else:
                size = (base/(version+'.htm')).stat().st_size
                assert size <= flash-baseline[0]+512 and flash < 2031616
            rows.writerow([board,version,size,flash,flash-baseline[0],ram,ram-baseline[1]])
print((base/'results/links.csv').read_text())
