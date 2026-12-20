"""Measure receiver startup and backpressure separately from media service."""
import csv
from pathlib import Path
import subprocess
import sys
import tempfile
from receive import decode

root = Path(sys.argv[1])
cmd = [root/'external', root/'kit/2/disk.img', 'wall']
expected = {p.name:p.read_bytes() for p in (root/'kit/2/miniMIDI').iterdir()}
rows = [(root/'timing.csv').read_text().splitlines()[0]]
for i in range(15):
    for mode in ("buffered","wall"):
      with tempfile.TemporaryDirectory(dir=root) as tmp:
        dest=Path(tmp)/'snapshot'
        with subprocess.Popen(cmd[:2]+[mode],stdout=subprocess.PIPE,stderr=subprocess.PIPE) as sender:
            subprocess.run([sys.executable,'-B','receive.py',dest],stdin=sender.stdout,check=True)
            assert sender.wait(timeout=5)==0
            rows.append(f'{mode},{i},'+sender.stderr.read().decode().strip())
        assert {p.name:p.read_bytes() for p in dest.iterdir()}==expected
    result=subprocess.run(cmd,capture_output=True,check=True)
    assert decode(result.stdout)==expected
    rows.append(f'ready,{i},'+result.stderr.decode().strip())
(root/'pipeline.csv').write_text('\n'.join(rows)+'\n')
for case in ('buffered','wall','ready'):
    data=[r for r in csv.DictReader(rows) if r['case']==case]
    print(case,'median total us',sorted(int(r['total_us']) for r in data)[7],
          'worst lag us',max(int(r['max_midi_lag_us']) for r in data),
          'late events',sum(int(r['late_1ms']) for r in data))
