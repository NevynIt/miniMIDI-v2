"""Reconcile local transcripts with the rebuilt R44 spans, no device access."""
import re, json, subprocess
from costs import sizes
from trial import pins, root, images, sha, upper, image, IDS, candidate, frame
pins()
results=root/'results'
log=(results/'bench.txt').read_text()
first=(results/'first.txt').read_text()
assert 'TimeoutError: mm.write' in first and 'verified silent handback' in first
for text in (log,first):
    for i in images:
        prior=re.search(r'prior '+str(i)+r' (\w{64})',text)[1]
        assert re.findall('verified upper '+str(i)+r' (\w{64})',text)[-1]==prior
    assert text.count('49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True')==6
    assert text.count('MOVING True APC flagged True Counts 2 1 1 1 1')==2
    assert text.count('GP4..9 idle')==6 and 'RESTORE ERRORS []' in text
    assert 'idle slot 0 bridges off' in text
assert 'released silent' in log
assert log.count('resident unchanged')==3
assert log.count('matched 1458176 bytes '+image)==3
assert log.count('saved sector '+sha(bytes([67])*256+b'\xff'*3840))==5
assert ' WROTE\n' in log and ' NO SD BACKEND\n' in log
assert 'note 72 play 0 saved 67 heap 0' in log
assert 'note 60 play 0 saved 67 heap 0 peak 0' in log
assert log.count('LUA ERROR')==9
assert re.findall(r'restored and read back (\d+) (\d+)',log)==[
    (str(i),str(min(len(candidate)-i,65536))) for i in range(0,len(candidate),65536)]*3
for i in range(356):
    assert frame(i+1,f'D{i:03}')[9:-2]==candidate[4096*i:4096*i+4096]
for i,f in images.items():
    expected=bytearray(f.read_bytes())
    if i==1: expected[28672:28928]=bytes([67])*256
    if i==2: expected[40960:42496]=b''.join(bytes([x])*256 for x in (0x41,0x51,0x73,0x42,0x52,0x64))
    assert log.count('verified base '+str(i)+' '+sha(expected))==3

references={
    'T':'8a55cc207fbd:labs/audio-buffers/r42/results/times.json',
    'U':'a917680e32aa:labs/stack-boot/r73/results/times.json',
    'I':'01861f2a89bc:labs/stack-boot/r41/full/results/times.json'
}
def parse(mode):
    previous=json.loads(subprocess.check_output(['git','show',references[mode]],cwd=root))
    assert previous['sha256']==image and previous['bytes']==len(candidate)
    trial=log.split('BEGIN '+mode+'\n')[1].split(' END '+mode+'\n')[0]
    assert f'DETAIL @B {IDS[1]} sampler {mode} {image}' in trial
    assert re.findall(r':activate B \w+ sampler '+mode+r' (\w) '+image+r' [\d.]+ (\w+)',trial)==[('F','DENIED'),('F','SENT'),('G','SENT')]
    assert len(re.findall(r':activate B wrong [\d.]+ DENIED',trial))==2
    assert len(re.findall(r"mm.activate\('B'\) [\d.]+ LUA ERROR",trial))==2
    assert trial.count('WAIT LOCAL')==2 and trial.count(' VERIFIED\n')==2
    boots=re.findall(r'^BOOT (.+) ([\d.]+) ms$',trial,re.M)
    assert [b[0] for b in boots]==['ORIGINAL','ROLLBACK_WDT','SAMPLER CONFIRMED','SAMPLER CONFIRMED']
    for digest in ['6b8e2237','604f4e8d']:
        assert trial.count('MIX '+digest)==2
    phases=re.findall(r'^TRANSFER (\d+) (\d+) ([\d.]+) ms$',trial,re.M)
    assert [p[:2] for p in phases]==[('0','352'),('352','356')]
    cmd='UART' if mode=='U' else ':sector '
    frames=re.findall(r'^[\d.]+ '+cmd+r'(\d+) ([\d.]+) (.+)$',trial,re.M)
    accepted=[f for f in frames if f[2] in ('ACK','DUP')]
    assert [int(f[0]) for f in accepted]==list(range(356))
    assert [f[0] for f in frames if f[2]=='DENIED']==['352']
    receipts=re.findall(r'^DETAIL @\d+ 1 (\d+) 1368 1368 1368 (\w+)\|SEEN\|\d+ \d+ 0 1 1$',trial,re.M)
    if mode=='T':
        assert len(receipts)==357 and all(a=='1' for a,_ in receipts)
        assert [x for _,x in receipts]==[f[2] for f in frames]
    else:
        assert not receipts
    waits=[float(n) for n in re.findall(r'LOCAL WAIT ([\d.]+) ms',trial)]
    assert len(waits)==2 and max(waits)<95000
    return dict(localWaitMs=waits,priorMs=round(sum(previous['sendMs']),2),sendMs=[float(p[2]) for p in phases],bootMs=[float(b[1]) for b in boots],
        sectorMs=[float(f[1]) for f in accepted],retries=len(frames)-357,
        resumeMs=float(re.search(r':resume ([\d.]+) RESUMED 352',trial)[1]),
        hashMs=[float(n) for n in re.findall(r':verify ([\d.]+) VERIFIED',trial)],
        witness=trial.count(IDS[2]+' WITNESS'))
print(json.dumps(dict(bytes=len(candidate),sha256=image,linked=sizes(),
    peak=max(map(int,re.findall(r'heap 0 peak (\d+)',log))),
    modes={m:parse(m) for m in 'TUI'}),indent=2))
