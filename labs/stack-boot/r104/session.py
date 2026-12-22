"""One R104 silent exchange on the assigned panel. No flash writes."""
import sys, time, subprocess, json, os
from pathlib import Path
import serial
HUB=Path('/workspace/labs/probe-hub/labs/probe-hub')
sys.path.insert(0,str(HUB/'bringup/update'))
from upload import Client, bridge, check
PROBE='50444668805F701C'
A='A1257247063E2178'
D='5044466888A8CC1C'

def gate():
    check(not os.path.lexists('/tmp/minimidi-watch-20261219/STOP'),'STOP')

def live():
    gate()
    status=subprocess.check_output(['python3','/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py','status'],text=True)
    check('Active R104 by stack-boot (9114dc5b2ea8)' in status.splitlines(),'claim')
    gate()

def alpha():
    p=Path('/sys/bus/usb/devices/5-1')
    check((p/'serial').read_text().strip()==A,'UID')
    check((p/'product').read_text().strip()=='miniMIDI Halo Link','app')
    port,=p.parent.glob('5-1:1.0/tty/ttyACM*')
    return serial.Serial('/dev/lab-serial/'+port.name,115200,timeout=.5,exclusive=True)

def cmd(a,line):
    gate()
    a.write(line.encode()+b'\n')
    return a.readline().decode().strip()

def wait_until(t):
    while time.monotonic()<t:
        gate()
        time.sleep(min(.05,max(0,t-time.monotonic())))

def run():
    live()
    data={}
    with alpha() as a, bridge(PROBE,3,D) as port:
        c=Client(port,D)
        def identity(mode):
            gate()
            st=c.status()
            check(st['mode']==mode and (mode=='loader' or st['build']=='Halo104'),'identity')
            data.setdefault('p3',[]).append(mode)
        def record(key,line):
            print(key,line)
            data[key]=line
            return line
        identity('app')
        check('build=Halo104' in cmd(a,'id'),'Alpha')
        old=record('before',c.line('halo')).split()[1]
        for k in 'sync soft strong duplicate late lost crc scene stop panic timeout badreq'.split():
            record(k,cmd(a,k))
        check(cmd(a,'run')=='RUN','start')
        start=time.monotonic()
        wait_until(start+2.5)
        check(c.line('update')=='OK update','maintenance')
        wait_until(start+3.6)
        identity('loader')
        wait_until(start+5.4)
        check(c.line('reboot')=='OK reboot '+D,'reboot')
        wait_until(start+6.6)
        identity('app')
        new=record('fresh',c.line('halo')).split()[1]
        check(old!=new,'generation')
        wait_until(start+16.2)
        for i in range(1,9):
            k=f'row{i}'
            record(k,cmd(a,k))
        for k in ['soft','sync','strong']:
            record('retry_'+k,cmd(a,k))
        record('alpha',cmd(a,'halo'))
        record('delta',c.line('halo'))
    Path('results/take.json').write_text(json.dumps(data,indent=2)+'\n')

if __name__=='__main__':
    run()
