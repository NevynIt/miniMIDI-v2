"""Generate an original parser fixture and check preview, approval and exclusive save."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from check import synthetic
from tracks import Session

with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp)/'synthetic.ncs'
    dest = Path(tmp)/'edited.ncs'
    source.write_bytes(synthetic())
    args = [sys.executable,str(Path(__file__).with_name('tracks.py')),str(source),
            '--set','0.0.0.0.pitch=64']
    preview = json.loads(subprocess.check_output(args))
    assert preview['grid']=='#'+'.'*31
    assert preview['diff']==[dict(field='0.0.0.0.pitch',offset=744,length=1,old=60,new=64)]
    args += ['--write',str(dest),'--approve']
    assert subprocess.run(args+['bad'],capture_output=True).returncode and not dest.exists()
    args.append(preview['output'])
    subprocess.run(args,capture_output=True,check=True)
    assert subprocess.run(args,capture_output=True).returncode
    assert source.read_bytes()==synthetic()
    assert Session(dest.read_bytes()).edit(**{'0.0.0.0.pitch':60})==synthetic()
    s = Session(synthetic())
    for i in range(64):
        o,b = s.gap(*divmod(i,8))
        assert len(b)==(1544 if i==47 else 1520 if 16<=i<48 else 2304)
print('CLI preview, refusal, exclusive write, undo and 64 gap boundaries passed')
