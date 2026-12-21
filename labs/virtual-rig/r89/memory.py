"""Use the linked images for SRAM spans and model a separate optional capture bank."""
from pathlib import Path
from subprocess import check_output
import re

root = Path('../build/r89')
print('Build checks only. All sizes in bytes.')
print('target,arch,flash_span,static_ram,stack_reserve,heap_reserve,sram_left,rack,report')
for board, cpu, ram in [('pico2', 'v8-M.mainline', 520 * 1024), ('pico', 'v6S-M', 264 * 1024)]:
    elf = root / board / 'patch_views.elf'
    arch = check_output(['arm-none-eabi-readelf', '-A', elf], text=True)
    assert 'Tag_CPU_arch: ' + cpu in arch
    symbols = check_output(['arm-none-eabi-nm', '-S', elf], text=True)
    def address(name):
        return int(re.search(r'^([0-9a-f]+) [A-Z] '+name+'$', symbols, re.M)[1], 16)
    def size(name):
        return int(re.search(r'^[0-9a-f]+ ([0-9a-f]+) b '+name+'$', symbols, re.M)[1], 16)
    sections = check_output(['arm-none-eabi-size', '-A', elf], text=True)
    flash = address('__flash_binary_end') - 0x10000000
    static = address('__bss_end__') - 0x20000000
    stack = address('__StackTop') - address('__StackBottom')
    heap = int(re.search(r'^\.heap\s+(\d+)', sections, re.M)[1])
    free = ram - static - stack - heap
    assert stack == 4096 and free > 0
    print(board, cpu, flash, static, stack, heap, free, size('_ZL7storage'), size('_ZL6report'), sep=',')
expanded = 8 * 1024**2
pcm = 4 * 48000 * 16 * 2
assert pcm <= expanded
print('Modeled RP2350 8 MiB bank, optional four-second 16-channel PCM16 capture')
print('capacity', expanded, 'capture', pcm, 'left', expanded - pcm)
print('Renderer uses 0 external bytes, 0 SD bytes. No timing or physical claims.')
