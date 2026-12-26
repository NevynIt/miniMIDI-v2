"""Exercise the extracted AP supervisor offline with process and radio doubles."""
import sys,tempfile,os
from pathlib import Path
from unittest.mock import patch
root=Path('build/verify/root').resolve()
sys.path.insert(0,str(root/'opt/minimidi-crossing15'))
import radio
units=root/'etc/systemd/system'
for name in ['mini-web','mini-progress','mini-radio','minimidi-crossing15']:
    unit=(units/(name+'.service')).read_text()
    for arg in unit.split('ExecStart=')[1].splitlines()[0].split():
        if arg.startswith('/'):
            assert (root/arg[1:]).exists(),arg
    assert 'network-online.target' not in unit
    if name=='minimidi-crossing15':
        assert 'NetworkManager' not in unit and 'AF_UNIX' in unit
for name in ['sshswitch.service','sshd@.service','ssh.socket','ssh.service','avahi-daemon.socket']:
    assert os.readlink(units/name)=='/dev/null'
print('Unit entrypoints, network-independent player and administration masks verified')
with tempfile.TemporaryDirectory() as d:
    folder=Path(d)
    radio.BOOT=folder
    path=folder/'test.nmconnection'
    calls=[]
    def invoke(*args):
        calls.append(args)
        if 'DEVICE,TYPE' in args:
            return 'dummy:wifi' if calls.count(args)>1 else ''
        if 'IP4.ADDRESS' in args:
            return '10.42.0.1/24' if calls.count(args)==1 else ''
        return ''
    with patch.object(radio,'Path',lambda _:path), patch.object(radio,'run',invoke), \
         patch.object(radio.time,'sleep'), patch.object(radio.subprocess,'Popen') as proc:
        dhcp=proc.return_value.__enter__.return_value
        dhcp.poll.return_value=None
        for private in [False,True]:
            if private:(folder/'PRIVATE.TXT').write_text('offline_test_only')
            calls.clear()
            radio.main()
            assert ('iw','reg','set','IT') in calls and ('rfkill','unblock','wifi') in calls
            assert ('wifi-security' in path.read_text())==private
            assert '--interface=dummy' in proc.call_args.args[0]
            assert dhcp.terminate.called
        (folder/'PRIVATE.TXT').write_text('')
        try:radio.main()
        except ValueError:pass
        else:raise AssertionError
print('Mock AP delayed radio, open and private starts, lease process, address loss teardown and invalid private refusal passed')
