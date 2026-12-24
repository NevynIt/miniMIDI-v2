from pathlib import Path
import shutil,re,subprocess,json,html,sys
root=Path(__file__).resolve().parent
pin=Path('/mnt/data/Crossing-1.5/R178')
old=Path('/mnt/data/miniMIDI-parity/R167/MIDI-Room')
dest=Path(sys.argv[1])
for path in [pin,old]:
    subprocess.run(['sha256sum','--quiet','-c','SHA256SUMS'],cwd=path,check=True)
assert pin.joinpath('REVISION').read_text().strip().startswith('e440397')
shutil.copytree(old,dest,dirs_exist_ok=True,ignore=shutil.ignore_patterns('resources.mjs','check.wasm','SHA256SUMS','REVISION','README.md'))
for p in [*root.glob('*.mjs'),*root.glob('*.cjs'),*root.joinpath('web').glob('*')]:
    shutil.copyfile(p,dest/p.relative_to(root))
for path in ['player.wasm','pack/Pocket.pcm','pack/GM/TimGM6mb.sf2',*pin.joinpath('pack').glob('*.mmp')]:
    p=pin/path
    shutil.copyfile(p,dest/'web'/p.name)
text=pin.joinpath('android/assets/index.html').read_text().split('<select id="gm"')[1].split('</select>')[0]
names=re.findall(r'<option[^>]*>([^<]+)',text)
assert len(names)==136
(dest/'web/names.mjs').write_text('export default '+json.dumps(list(map(html.unescape,names))))
server=dest/'server.mjs'
server.write_text(server.read_text().replace("mmp:'application/octet-stream'", "pcm:'application/octet-stream',sf2:'application/octet-stream',mmp:'application/octet-stream'"))
# Keep the existing panel. Apply Android's pointer capture path to both surfaces.
panel=dest/'web/panel.js'
subprocess.run(['patch','--no-backup-if-mismatch',panel],input=(pin/'android/sweep.patch').read_bytes(),check=True)
panel.write_text(panel.read_text().replace('el.matches(".pad")','el.matches(".pad,.key")').replace('hit.closest(".pad")','hit.closest(".pad,.key")'))
for name in ['NOTICE.txt','GPL-2.txt']:
    shutil.copyfile(pin/'pack/GM'/name,dest/('TimGM-'+name))
shutil.copyfile(pin/'pack/LICENSE.txt',dest/'Pocket-LICENSE.txt')
