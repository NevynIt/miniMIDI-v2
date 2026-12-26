"""Rebuild only from the verified unconfigured Pi OS Lite image."""
import os,subprocess as sp,hashlib,shutil
from pathlib import Path as P
z=P(os.environ.get('ZERO_WORK','/mnt/data/zero-work'))
os.environ['PATH']=str(z/'tools/usr/bin')+':/usr/sbin:'+os.environ['PATH']
base=z/'base.img'
assert hashlib.file_digest(base.open('rb'),'sha256').hexdigest()=='3a120b6bd98aab534922013693c1a75b509658f8ad87cd18ce7b39a1fac4089c'
def run(*a):sp.run(a,check=True)
img='build/Zero.img'
run('cp','--reflink=auto',base,img)
run('dd','if='+img,'of=build/fs','bs=4M','skip=130','status=none')
fat=img+'@@8388608'
def boot(name,body):
    P('build/tmp').write_text(body)
    run('mcopy','-o','-i',fat,'build/tmp','::'+name)
def original(name):
    return sp.check_output(['mtype','-i',fat,'::'+name],text=True).strip()
boot('config.txt',original('config.txt')+'\n[all]\ndtparam=spi=on\n')
boot('cmdline.txt',original('cmdline.txt')+' cfg80211.ieee80211_regdom=IT rfkill.default_state=1 systemd.restore_state=0 cloud-init=disabled\n')
boot('ZERO.TXT','Awaiting first Linux startup. See START.TXT\n')
boot('START.TXT',P('README.md').read_text())
cmd=[]
def mode(path,m):cmd.append(f'set_inode_field {path} mode {m}')
def put(src,dest,exe=False):
    cmd.append(f'write {src} {dest}')
    mode(dest,'0100755' if exe else '0100644')
def directory(path):
    cmd.append('mkdir '+path)
    mode(path,'040755')
app='/opt/minimidi-crossing15'
directory(app)
root=P('build/app')
for path in sorted(root.rglob('*')):
    name=str(path.relative_to(root))
    if name.startswith('pack/') or name=='pack' or name in ('lcd','crossing','crossing.py','banks.sha256','LICENSE','GRIDPICO-LICENSE') or name.endswith('.wav'):
        dest=app+'/'+name
        if path.is_dir():directory(dest)
        else:put(path,dest,name in ('lcd','crossing'))
for name in ['radio.py','progress.sh','web.py','play.html']:
    put(name,app+'/'+name)
units='/etc/systemd/system/'
for path in sorted(P('.').glob('*.service')):
    put(path,units+path.name)
    cmd.append(f'symlink {units}multi-user.target.wants/{path.name} {units}{path.name}')
for name in ('ssh.service ssh.socket sshd.service sshd@.service sshswitch.service sshd-keygen.service regenerate_ssh_host_keys.service avahi-daemon.socket avahi-daemon.service NetworkManager-wait-online.service').split():
    cmd.append(f'symlink {units}{name} /dev/null')
directory(units+'userconfig.service.d')
put('local.conf',units+'userconfig.service.d/local.conf')
cmd+=['rm /etc/modprobe.d/rfkill_default.conf','rm /var/lib/NetworkManager/NetworkManager.state']
P('build/wifi').write_text('[main]\nNetworkingEnabled=true\nWirelessEnabled=true\n')
put('build/wifi','/var/lib/NetworkManager/NetworkManager.state')
P('build/disable').write_text('disabled\n')
put('build/disable','/etc/cloud/cloud-init.disabled')
P('build/commands').write_text('\n'.join(cmd)+'\n')
with open('build/debug.log','w') as log:
    result=sp.run(['debugfs','-w','-f','build/commands','build/fs'],stdout=log,stderr=sp.PIPE,text=True,check=True)
    assert len(result.stderr.splitlines())==1,result.stderr
run('e2fsck','-fn','build/fs')
run('dd','if=build/fs','of='+img,'bs=4M','seek=130','conv=notrunc','status=none')
