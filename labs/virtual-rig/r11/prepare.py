"""Assemble the isolated runner from completed, local inputs."""
from hashlib import sha256
from pathlib import Path
import json
import shutil
import subprocess

root = Path('../build/r11')
pins = json.loads(Path('pins.json').read_text())
for source, pin in pins.items():
    path = Path('../..') / source
    if sha256(path.read_bytes()).hexdigest() != pin['sha256']:
        raise SystemExit(f"Input mismatch at {path}, expected revision {pin['commit']}")
    dest = root / pin['output']
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(path, dest)
for name in ['ports.js', 'phrase.js', 'sequencer.js']:
    shutil.copyfile(root/'r10'/name, root/'web'/name)
for path in [*Path('web').glob('*'), *Path('.').glob('*.mjs'), *Path('.').glob('*.cjs'),
             Path('package.json')]:
    shutil.copyfile(path, root/path)
shutil.copyfile('../../../LICENSE', root/'LICENSE')
shutil.copyfile('../docs/GRIDPICO-LICENSE', root/'GRIDPICO-LICENSE')
# Compile just R19's eight retained MIDI packets. No USB host code or PCM inputs.
subprocess.run(['c++','-std=c++17','-Wall','-Werror','-I'+str(root/'fixtures'),
                'phrase.cpp','-o',str(root/'phrase')], check=True)
(root/'web'/'studio.mjs').write_bytes(subprocess.check_output([root/'phrase']))
print('Verified', len(pins), 'inputs. Local runner in', root)
