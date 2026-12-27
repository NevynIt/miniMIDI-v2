"""Local-only AP. No credential is read from the network or passed on argv."""
from pathlib import Path
import os, re, subprocess, time

BOOT=Path('/boot/firmware')
UUID='bd4766d6-3a4b-47aa-b6d2-56d12abc1860'

def profile(password=''):
    security=''
    if password:
        if not re.fullmatch('[a-zA-Z0-9_-]{12,63}',password):
            raise ValueError('invalid private setup')
        security=f'[wifi-security]\nkey-mgmt=wpa-psk\nproto=rsn;\npsk={password}\n'
    return f"""[connection]
id=miniMIDI
uuid={UUID}
type=wifi
autoconnect=true
autoconnect-retries=0

[wifi]
ssid=miniMIDI
mode=ap
band=bg
channel=6
ap-isolation=1
powersave=2

{security}
[ipv4]
method=manual
address1=10.42.0.1/24
never-default=true

[ipv6]
method=disabled
"""

def run(*args):
    return subprocess.run(args,capture_output=True,timeout=35,check=True,text=True).stdout

def main():
    os.umask(0o077)
    private=BOOT/'PRIVATE.TXT'
    path=Path('/run/NetworkManager/system-connections/miniMIDI.nmconnection')
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text(profile((private.read_text().strip() or '!') if private.exists() else ''))
    run('rfkill','unblock','wifi')
    run('nmcli','radio','wifi','on')
    run('iw','reg','set','IT')
    run('nmcli','connection','load',str(path))
    while True:
        devices=run('nmcli','-t','-f','DEVICE,TYPE','device','status')
        dev=next((x.split(':')[0] for x in devices.splitlines() if x.endswith(':wifi')),None)
        if dev: break
        time.sleep(3)
    run('nmcli','-w','25','connection','up','uuid',UUID,'ifname',dev)
    with subprocess.Popen(['dnsmasq','--keep-in-foreground','--conf-file=/dev/null',
        '--port=0','--bind-interfaces','--interface='+dev,'--dhcp-authoritative',
        '--dhcp-range=10.42.0.20,10.42.0.99,255.255.255.0,4h','--dhcp-option=3',
        '--dhcp-option=6','--dhcp-leasefile=/run/minimidi-radio/leases']) as dhcp:
        try:
            while dhcp.poll() is None:
                time.sleep(8)
                if '10.42.0.1/24' not in run('nmcli','-g','IP4.ADDRESS','device','show',dev): break
        finally:
            dhcp.terminate()
if __name__=='__main__': main()
