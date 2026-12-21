"""Measure the linked flash and SRAM spans as in R64, no device access."""
import csv
from pathlib import Path

b = Path('../build-r87')
assert 'R87 shared storage passed' in (b / 'test-studio.log').read_text()
assert 'Studio passed' in (b / 'test-studio.log').read_text()
rows = []
for board in ('pico2','pico'):
    for image in ('base','first'):
        symbols = {}
        for line in (b / (board+'-'+image+'.nm')).read_text().splitlines():
            fields = line.split()
            if len(fields) >= 3:
                symbols[fields[-1]] = (int(fields[0],16),int(fields[1],16) if len(fields)==4 else 0)
        flash = symbols['__flash_binary_end'][0] - 0x10000000
        static = symbols['__end__'][0] - 0x20000000
        ceiling = symbols['__StackLimit'][0] - symbols['__end__'][0]
        assert ceiling > 0 and flash < 2031616
        if image=='base':
            base = flash, static
            continue
        assert all(sym in symbols for sym in ('stockBoot','stockPlug','stockBlock'))
        for key, size in [('4waveE',1024),('8usbPitch',512)]:
            assert [v for k,(_,v) in symbols.items() if key in k]==[size]
        root = b / 'full/labs/usb-descriptors/build' / board
        frames = [int(line.split('\t')[1]) for file in root.glob('**/ensemble/patchbay/**/*.su')
                  for line in file.read_text().splitlines()]
        rows.append(dict(board=board,baseFlash=base[0],flash=flash,extraFlash=flash-base[0],
                         baseStaticSRAM=base[1],staticSRAM=static,extraSRAM=static-base[1],
                         staticToStackLimit=ceiling,sharedGraphSlot=symbols['modes'][1],
                         hub=symbols['inventory'][1],largestIndividualFrame=max(frames)))
with (b / 'arm.csv').open('w') as stream:
    writer = csv.DictWriter(stream,fieldnames=rows[0].keys(),lineterminator='\n')
    writer.writeheader()
    writer.writerows(rows)
print((b / 'arm.csv').read_text())
