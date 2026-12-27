import tempfile,subprocess,zipfile,hashlib
from pathlib import Path
for profile,sha in [('Tracks','2b58c7c4e4b1190a2c30ad9205143390ed671bae8fadd1ad0f6907b6d545e898'),('Rhythm','a46c9a995d7cfa00d6589975f5169cbcc45c1d46d91417082c0c55ce879f0a99')]:
 path=Path('/tmp/minimidi-circuit')/(profile+'.zip')
 assert hashlib.sha256(path.read_bytes()).hexdigest()==sha
 with tempfile.TemporaryDirectory() as d, zipfile.ZipFile(path) as z:
    for i,n in enumerate(z.namelist()):
        if n.endswith('.ncs') and not n.startswith('__'):
            (Path(d)/str(i)).write_bytes(z.read(n))
    print(profile,flush=True)
    subprocess.run(['node','test.cjs',d],check=True)
