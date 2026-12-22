"""Reproduce the checked-in source subset from the six verified exports."""
from pathlib import Path
import shutil, subprocess, sys
root=Path(sys.argv[1] if len(sys.argv)>1 else '/mnt/data/miniMIDI-parity')
dest=Path(__file__).parent/'runtime/vendor'
pins=[
'9f0381fdbae4f6fb60694682a6472f4a577f1bea','1cb16dff6f657c0baf29f5afb62c7a39b96ff009',
'e3cd03835a3d5daca817a57dbe626b63e553c542','02345b589855a09faf791e63d8e8b2844d91c57b',
'3f6a8b28eff023de9bc316c17d8c8e60891afab9','e2b76d3eae9b15e68fddf624b72fc3d24a29562f']
for i,rev in enumerate(pins,156):
    src=root/f'R{i}'
    subprocess.run(['sha256sum','-c','--quiet','SHA256SUMS'],cwd=src,check=True)
    assert rev in next(src.glob('REVISION*')).read_text()
    out=dest/f'r{i}'
    out.mkdir(parents=True,exist_ok=True)
    if i>=159:
        shutil.copytree(src/'runtime',out,dirs_exist_ok=True)
    if (src/'LICENSE').exists():shutil.copy(src/'LICENSE',out)
    for name in {156:'portable/p85.hpp portable/profile.hpp',
                 157:'r157/apc.hpp performance/controls.hpp performance/song.hpp performance/kit.hpp r66/files.hpp r135/keys.hpp GRIDPICO-LICENSE',
                 158:'graph.hpp project.hpp maps.hpp adapters.hpp'}.get(i,'').split():
        (out/name).parent.mkdir(parents=True,exist_ok=True)
        shutil.copy(src/name,out/name)
for name in ['Wood.wav','Dusk.wav','LICENSE.txt']:
    shutil.copy(root/'R161/fixtures'/name,Path(__file__).parent/'reference'/name)
# Keep the wire format, use a per-call closure instead of globals in the score codec.
p=dest/'r160/score.hpp'
s=p.read_text()
for method,alias in [('save','Write'),('load','Read'),('send','Write'),('receive','Read')]:
    start=s.index('bool '+method+'(')
    end=s.index('{',start)
    s=s[:start]+s[start:end].replace(alias+' ','auto ')+s[end:]
s=s.replace('!write || d.freeTake','d.freeTake')
s=s.replace('return score_io::save(s, write);','return write && score_io::save(s, write);')
p.write_text(s)
# Preflight held mappings before committing any change in the program pool.
p=dest/'r158/graph.hpp'
s=p.read_text().replace('  bool muted() const', '  bool blocks(const Project &p) const { return changesHeld(p); }\n  bool muted() const')
p.write_text(s)
# Keep the destination FIFO in sync while a patch is disabled. Observe
# suppressed neutral events after zone mapping, without exposing origins.
s=p.read_text()
s=s.replace(' // pure budget/availability test',' // pure budget/availability test\n  void (*silent)(void *, Byte, const Event &){};')
s=s.replace('    ++counters.internal;', '''    ++counters.internal;
    if (player.silent && e.status < 0xf0 && !(project.enabled & bit(cable)))
      player.silent(player.user, cable, e);''')
p.write_text(s)
