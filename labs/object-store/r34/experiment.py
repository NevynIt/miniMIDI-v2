"""One PC build per path. Exercise healthy and faulty file-backed media offline."""
import csv
import hashlib
from pathlib import Path
import struct
import subprocess
import sys
from receive import decode, extract
from image import names

root = Path(sys.argv[1])
kit = root/'kit'
source = kit/'1'/'disk.img'
updated = kit/'2'/'disk.img'
broken = root/'broken.img'
damage = bytearray(source.read_bytes())
payload = (kit/'1'/'miniMIDI'/'START.HTM').read_bytes()
damage[damage.index(payload)+40000] ^= 1
broken.write_bytes(damage)
trace = root/'delay.txt'
with open('../r13/trace.csv') as f:
    times = [r['us'] for r in csv.DictReader(f) if r['source']=='sf2' and r['streams']=='1']
assert len(times)==1024
trace.write_text('\n'.join(times))
header = ('case,trial,ok,first_page_us,total_us,reads,max_read_us,events_in_load,'
          'events_end,max_midi_lag_us,late_1ms,max_poll_gap_us,host_peak_KiB')
rows = []
(root/"snapshots").mkdir()
firmware = (root/'ext'/'hub_program.bin').read_bytes()
binary = (root/'external').read_bytes()


def trial(label, disk, mode='wall', repeat=1, good=1):
    for i in range(repeat):
        cmd = [root/('builtin' if label=='embedded' else 'external'),disk,mode]
        if mode in ('blocking','yielding'):
            cmd.append(trace)
        result = subprocess.run(cmd, check=True, capture_output=True)
        status = result.stderr.decode().strip()
        ok,first,total,reads,maxread,events,end,lag,late,gap,peak = map(int,status.split(','))
        assert end>=events+19 and ok==int(bool(good))
        rows.append(f'{label},{i},{status}')
        snapshot = decode(result.stdout)
        if not good:
            assert snapshot is None
            continue
        if mode=='blocking':
            assert late>0
        if mode=='yielding':
            assert lag<=50 and not late
        assert snapshot=={k:(kit/str(good)/'miniMIDI'/k).read_bytes() for k in names}
        if i==0:
            extract(snapshot,root/"snapshots"/label)
    return result.stdout


original = trial('embedded',source,repeat=31)
assert trial('external',source,repeat=31)==original
assert trial('r13_block',source,'blocking')==original
assert trial('r13_poll',source,'yielding')==original
trial('absent',root/'absent.img',good=0)
trial('corrupt',broken,good=0)
trial('removed',source,'removed',good=0)
replacement = trial('updated',updated,good=2)
assert replacement != original
# Check both against the complete captured physical UART response digests.
for response, receipt in zip((original, replacement), Path('usb/wire.sha256').read_text().splitlines(), strict=True):
    assert hashlib.sha256(response).hexdigest() == receipt.split()[0]
assert trial('restored',source)==original
assert firmware==(root/'ext'/'hub_program.bin').read_bytes() and binary==(root/'external').read_bytes()
# Host must discard damaged, incomplete or extended messages.
bad = bytearray(original)
bad[4096] ^= 1
for wire in [bad, original[:-2], original+b'!', b'']:
    try:
        decode(wire)
    except (ValueError,struct.error):
        continue
    raise AssertionError('bad transport accepted')
(root/'timing.csv').write_text(header+'\n'+'\n'.join(rows)+'\n')
print('All transfers checked. External firmware SHA-256',hashlib.sha256(firmware).hexdigest())
