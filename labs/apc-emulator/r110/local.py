"""Deliberately start one local card performance. Keep the kill switch open."""
from mixed import *

if __name__=='__main__':
    authorize()
    quiet()
    with desk() as p:
        resume(p)
        take(p,['live','@0.12','flash','@0.1','panel','band'])
        clear(p)
        try:
            quiet()
            check(ask(p,'sim-show')=='REQUEST sim','local arm')
            # No MIDI, heartbeat, renderer or clock messages from the PC.
            # Keep CDC open exclusively for emergency cancellation.
            until=time.monotonic()+16.24
            while time.monotonic()<until:
                quiet()
                time.sleep(.007)
            read(p,'iso',mode=0,alt=0,music=16000,tx=16050,hash='f4ced78e',
                 misses=0,under=0,dma=0,rx=0,closefail=0)
            read(p,'band',held=0,active=0,playing=0,frame=768000,crc='cdca5ba3')
            read(p,'delta',faults=0)
            read(p,'panel',drops=0)
            read(p,'bars')
            meter(p)
        finally:
            safety(p)
