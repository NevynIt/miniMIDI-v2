"""Optional read-only R187 inventory comparison. No vendor data exported."""
from pathlib import Path
from zipfile import ZipFile
from hashlib import sha256
import json
root = Path('/tmp/minimidi-circuit')
for model in ['Tracks','Rhythm']:
    path = root/(model+'.zip')
    index = json.loads((Path('/mnt/data/Circuit/R187')/(path.name+'.json')).read_text())
    with ZipFile(path) as archive:
        rows=[r for r in index if r.get('sha256')]
        for r in rows:
            blob=archive.read(r['path'])
            assert sha256(blob).hexdigest()==r['sha256'] and len(blob)==r['size']
            if r['kind']=='cpb' and len(blob)==340:
                print(r['path'],r['sha256'],'offset 0 length 340 max byte',max(blob),'prefix',blob[:4].hex())
        print(model,len(rows),'files match R187',path.stat().st_size,sha256(path.read_bytes()).hexdigest())
