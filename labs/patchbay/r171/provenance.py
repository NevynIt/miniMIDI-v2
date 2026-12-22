"""Verify the documented source pins against local Git objects."""
import subprocess as sp
from pathlib import Path
import sys
from catalog import pins, player, requirements
base=Path(sys.argv[1])
def git(*args):
    return sp.check_output(['git',*args])
for name in ['one-minimidi.md','build-record.md']:
    doc=git('show',f'{requirements}:docs/{name}')
    assert doc==(base/'R164/baseline'/name).read_bytes()
print('Requirements and checklist',requirements)
pin=player+':labs/virtual-rig/r164'
names=git('ls-tree','--full-tree','-r','--name-only',pin).decode().splitlines()
checked=0
for name in names:
    if name.startswith(('runtime/','reference/')):
        assert git('show',pin+'/'+name)==(base/'R164'/name).read_bytes(),name
        checked+=1
assert checked==67
print('Player, media, fixtures and harness',player,checked,'files match')
for n,(lab,rev) in pins.items():
    folder=base/f'R{n}'
    stamp=(folder/'REVISION').read_text().split()[-1]
    sp.run(['git','merge-base','--is-ancestor',rev,stamp],check=True)
    record=(folder/'build-record.md').read_bytes()
    original=git('show',f'{stamp}:labs/{lab}/r{n}/build-record.md')
    if n==168:  # stage.sh relocates the document and rewrites three link prefixes
        original=original.replace(b'](results/',b'](r168/results/').replace(b'](../artifacts/',b'](artifacts/').replace(b'](../web/',b'](web/')
    assert record==original
    for s in [player,requirements,rev]:
        assert s.encode() in record
    print(n,lab,rev,'→',stamp,'record identical')
