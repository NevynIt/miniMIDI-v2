"""Finite R112 trials. STOP and SILENT are fail closed. No audio capture files."""
from rig112 import *
import json
def watch_for(a,n,mode):
    end=time.monotonic()+n
    due=time.monotonic()
    while time.monotonic()<end:
        quiet()
        if mode and time.monotonic()>=due:
            expect(ask(a,'keep'),mode=mode)
            due=time.monotonic()+.1
        time.sleep(max(0,min(.018,end-time.monotonic())))
    quiet()
def smoke(a):
    ready(a)
    for mode,play in [(1,0),(1,1),(2,0),(3,0)]:
        quiet()
        ask(a,'clear')
        response=ask(a,f'open {mode} 1000')
        print(response,flush=True)
        if pairs(response)['ok']!='1':continue
        try:
            watch_for(a,.085,mode)
            if play:print(ask(a,'play 1'))
            watch_for(a,.43,mode)
            print(ask(a,'iso'),flush=True)
        finally:
            print(ask(a,'kill',True),flush=True)
        print(ask(a,'load'),flush=True)
        watch_for(a,.1,0)
if __name__=='__main__':
    authorize()
    with desk() as a:
        if sys.argv[1:]==['smoke']: smoke(a)
