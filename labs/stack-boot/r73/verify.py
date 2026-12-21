"""Reconcile R73 without opening a device."""
import binascii, json, re
from experiment import frame, root, candidate, sha, base
results=root/'results'
index=json.loads((root.parent/'r41/full/results/index.json').read_text())
assert sha(base.read_bytes())=='44cab2e30f88c9d2a87063d2dd54a047ba2f65c6c3301dec3487161faafce550'
assert sha(candidate)==index['hash']
for i,digest in enumerate(index['sectors']):
    f=frame(i+1,f'D{i:03}')
    assert len(f)==4107 and f[:4]==b'Us\x10\x07'
    assert binascii.crc_hqx(f[4:],65535)==0 and sha(f[9:-2])==digest
    assert int.from_bytes(f[7:9],'big')==i
    damaged=bytearray(f[4:])
    damaged[5]^=1
    assert binascii.crc_hqx(damaged,65535)!=0

partial=(results/'partial.txt').read_text()
assert [int(i) for i in re.findall(r' UART D(\d+) [\d.]+ ACK',partial)]==list(range(292))
failed=(results/'reset.txt').read_text()
assert 'RECONNECT after host termination' in failed and 'handback verified' in failed
assert 'TimeoutError: boot' in failed
log=(results/'bench.txt').read_text()
assert 'B 50447350C057631C ORIGINAL' in log.split('UART D000')[0]
assert 'matched 1458176 bytes' in log and 'B window 1458176 '+index['hash'] in log
assert log.count('verified base and markers')==3
assert log.count('49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True')==6
assert log.count('MOVING True APC flagged True Counts 2 1 1 1 1')==2
assert 'handback verified, original staging bytes restored' in log and 'released silent' in log
assert re.findall(r'restored and read back (\d+) (\d+)',log)==[
    (str(i),str(min(len(candidate)-i,65536))) for i in range(0,len(candidate),65536)]
data=re.findall(r'^([.\d]+) UART D(\d+) ([.\d]+) (\w+)$',log,re.M)
accepted=[r for r in data if r[3] in ('ACK','DUP')]
assert [int(r[1]) for r in accepted]==list(range(356))
assert [r[1] for r in data if r[3]=='DENIED']==['352']
assert len(data)==357 and all(r[3]=='ACK' for r in accepted)
assert log.count('5044187858B16B0C WITNESS')==29
assert 'RESET PREFIX 1 NUL' in log
assert 'RESUMED 352' in log and log.count(' VERIFIED\n')==2
for digest in ['6b8e2237','604f4e8d']:
    assert log.count('MIX '+digest)==2
boots=re.findall(r'^BOOT (\w+) (.+?) ([.\d]+) ms$',log,re.M)
assert [b[:2] for b in boots]==[('R','ORIGINAL'),('F','ROLLBACK_WDT'),
    ('G','SAMPLER CONFIRMED'),('BR','SAMPLER CONFIRMED')]
phase=re.findall(r'^TRANSFER (\d+) (\d+) ([.\d]+) ms$',log,re.M)
assert [r[:2] for r in phase]==[('0','352'),('352','356')]
firstVerified=float(re.search(r'^([.\d]+) UART H [\d.]+ VERIFIED',log,re.M)[1])
confirmed=float(re.search(r'^([.\d]+) A BS B 50447350C057631C SAMPLER CONFIRMED',log,re.M)[1])
assert firstVerified<confirmed
print(json.dumps(dict(firstVerifiedMs=firstVerified,firstConfirmedMs=confirmed,bytes=len(candidate),sha256=sha(candidate),baud=115200,
    witness=log.count('5044187858B16B0C WITNESS'),retries=len(data)-357,
    sectorMs=[float(r[2]) for r in accepted],bootMs=[float(b[2]) for b in boots],
    sendMs=[float(t[2]) for t in phase],hashMs=[float(t) for t in
    re.findall(r' UART H ([.\d]+) VERIFIED',log)],
    resumeMs=float(re.search(r' UART P ([.\d]+) RESUMED',log)[1])),indent=2))
