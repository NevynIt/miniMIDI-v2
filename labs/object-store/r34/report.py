"""Measure the linked address ranges. Include initialized RAM in both ledgers."""
import csv
from pathlib import Path
import statistics
import subprocess
import sys

root = Path(sys.argv[1])
sizes = {}
for build in ('embedded', 'ext'):
    elf = root/build/'hub_program.elf'
    symbols = subprocess.check_output(['arm-none-eabi-nm',elf],text=True)
    table = {row[2]:int(row[0],16) for line in symbols.splitlines()
             if len(row:=line.split())==3 and row[0][0].isdigit()}
    assert not {'disk_write','f_write','f_mkfs','tuh_msc_write10'} & table.keys()
    size = table['__flash_binary_end']-0x10000000
    assert size==elf.with_suffix('.bin').stat().st_size
    sizes[build]=size
    print(build,'flash',size,'static RAM',table['__bss_end__']-0x20000000,
          'stack reservation',table['__StackTop']-table['__StackBottom'])
gross=(root/'kit/1/kit.bin').stat().st_size
net=sizes['embedded']-sizes['ext']
print('kit',gross,'overhead',gross-net,'saved',net)
with (root/'timing.csv').open() as f:
    rows=list(csv.DictReader(f))
for name in ('embedded','external'):
    samples=[r for r in rows if r['case']==name]
    print(name)
    for k in ('first_page_us','total_us','max_read_us','max_midi_lag_us','late_1ms','host_peak_KiB'):
        v=sorted(int(r[k]) for r in samples)
        print(k,'p50',statistics.median(v),'p95',v[29],'max',max(v))
