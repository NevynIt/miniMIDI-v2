"""Fresh FatFs extraction and a stopped-by-default browser on the same take."""
from pathlib import Path
import json
import os
import subprocess
import time

def live(r, directory, results, zipfile, command):
    start=time.monotonic()
    with r.bravo_port() as bravo:
        r.expect(r.ask(bravo,'stat'),up=1,cut=0,audio_oe=0,running=0)
        r.ask(bravo,'clear')
        command('rearm',events=0,held=0,pad=0,pedal=0,misses=0)
        try:
            assert r.ask(bravo,'run 16 1')=='OK armed'
            r.pause(.16)
            r.expect(r.ask(bravo,'stat'),running=1)
            with (results/'offline.log').open('w') as log:
                job=subprocess.Popen(['bash',Path(__file__).with_name('browser.sh'),directory,results,zipfile],
                                     stdout=log,stderr=subprocess.STDOUT,env={**os.environ,'SHORT_PLAY':'1'})
                try:
                    while job.poll() is None:
                        if time.monotonic()-start>29: raise TimeoutError('browser')
                        r.pause(.04)
                    assert job.returncode==0
                finally:
                    if job.poll() is None:
                        job.terminate()
                        job.wait()
            mid=r.ask(bravo,'stat')
            r.expect(mid,running=1,wrong=0)
            print('BROWSER',round(time.monotonic()-start,3),mid,flush=True)
            data=json.loads((results/'checks.json').read_text())
            patch=data['edit']
            assert patch=={'format':'NIGHT8-REED-1','attack':127,'release':0}
            a,b=data['renders'][-1]['crc32']
            command('take %d %d'%(patch['attack'],patch['release']),hits=6,drops=0,ok=1,left=a,right=b)
            r.pause(max(0,start+32.5-time.monotonic()))
            end=r.ask(bravo,'stat')
            print('BROWSER END',end,flush=True)
            r.expect(end,tx=384,ack=384,running=0,bad=0,wrong=0,audio_oe=0)
            command('stat',events=384,held=0,pedal=0,pad=0,misses=0,errors=1,timeout=0)
        finally:
            r.ask(bravo,'stop',True)
            r.ask(bravo,'clear',True)
