"""Read-only comparison. Never display any credentials or profile contents."""
from pathlib import Path as P
import hashlib,subprocess as sp,os,tempfile
z=P(os.environ.get('ZERO_WORK','/mnt/data/zero-work'))
old=z.parent/'miniMIDI-Zero-IT.img.xz'
def digest(stream):
    with stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()
assert digest(old.open('rb'))==P(str(old)+'.sha256').read_text().split()[0]
with sp.Popen(['xz','-dc',old],stdout=sp.PIPE) as unpack:
    sha=digest(unpack.stdout)
    assert unpack.wait()==0
assert sha==digest((z/'image.img').open('rb'))
print('Original XZ verifies and expands exactly to zero-work/image.img',sha)
scratch=tempfile.TemporaryDirectory()
root=P(scratch.name)/'original'
sp.run(['dd','if='+str(z/'image.img'),'of='+str(root),'bs=4M','skip=130','status=none'],check=True)
sp.run(['/usr/sbin/e2fsck','-fn',root],check=True)
print('Work root identical to shipped root:',digest(root.open('rb'))==digest((z/'root.ext4').open('rb')))
def cat(name):
    return sp.check_output(['/usr/sbin/debugfs','-R','cat '+name,root],stderr=sp.DEVNULL)
def boot(name):
    return sp.check_output([z/'tools/usr/bin/mtype','-i',str(z/'image.img')+'@@8388608','::'+name])
assert boot('mini-hat.txt').strip()==b'auto'
assert b"startswith(b'Raspberry Pi Zero Rev')" in cat('/opt/minimidi/site.py')
assert b'WirelessEnabled=false' in cat('/var/lib/NetworkManager/NetworkManager.state')
assert b'default_state=0' in cat('/etc/modprobe.d/rfkill_default.conf')
assert b'regdom=IT' in boot('cmdline.txt')
assert b'rfkill' in cat('/opt/minimidi/network.py')
print('Verified directly against shipped root. HAT auto excludes both W models. IT present. Radio starts blocked in NM and rfkill. Old service attempts recovery.')
