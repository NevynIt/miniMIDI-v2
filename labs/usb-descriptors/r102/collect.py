"""Extract MIDI-only evidence from the original operator logs. No board calls."""
from pathlib import Path
import re
folder=Path(__file__).resolve().parents[1]
private=folder/'build/r102'
public=folder/'r102/results'

def lines(path):
    clean=[]
    for row in (private/path).read_text().splitlines():
        if 'uid=' in row: row=re.sub('uid=[0-9A-Fa-f]+','uid=[omitted]',row)
        if not row or 'profile=four' in row:
            continue
        if row.startswith('T ') or row.startswith('OK PINS'):
            continue
        if row.startswith(('bravo ','alpha ')):continue
        if re.search('[a-fA-F0-9]{16}|/workspace/|/home/|/tmp/',row):
            raise ValueError(f'Unexpected private data in {path}')
        clean.append(row)
    return clean

def save(name,entries):
    text=''
    for title,log in entries:
        text+=title+'\n'+'\n'.join(lines(log))+'\n\n'
    (public/name).write_text(text.rstrip()+'\n')

if __name__=='__main__':
    save('hub.txt',[
        ('1. Pilot v1. One hub and three children. No physical APC.','first-tree'),
        ('2. Final v2. First attempt timed out. No replay.','second-tree'),
        ('3. Final v2. Fresh RAM boot, baseline window.','third-tree'),
        ('4. Final v2. Fresh RAM boot, check after Bravo reboot.','fourth-tree'),
        ('Final check at normal tempo.','recovery-log')])
    save('runs.txt',[
        ('Six timed eight-bar passes. Each trace starts with empty counters.','baseline-log'),
        ('Additional eight bars in two seconds, outside baseline.','fast-notes')])
    save('faults.txt',[
        ('Invalid cable, overflow and three software disconnects.','edges'),
        ('First reboot request, bridge closed too early. Previous state remained.','restart'),
        ('Second request with flush and dwell.','restart-2'),
        ('Repeat with flush and dwell.','restart-3')])
    save('release.txt',[
        ('Initial probe self-test.','idle-start.txt'),
        ('Assigned Bravo rev 2 install. P1 SWD.','installed-final'),
        ('Final status and release. P1/P4 pings and P3 status checked separately.','handback')])
