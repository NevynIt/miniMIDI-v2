"""R112 physical contention. Requires current clearance for USB transport.
Output is hardwired to digital zero. Never retain or forward input samples.
"""
from take import *

def quiet():
    guard()
    check(not os.path.lexists(r.watch/'SILENT'),'SILENT')

def ready(a):
    expect(ask(a,'tree'),configs=4,mounts=3,cables='2/2',joins=1,lost=0,
           audio_oe=0,sd_oe=0,sm='1110',dma7=1,apc=0)
    expect(ask(a,'node 7'),hub=0,vid='2109',pid='2822')
    for i,(vid,pid) in enumerate([('8644','800b'),('001f','0b21'),('f00d','0096')],1):
        expect(ask(a,'node '+str(i)),hub=7,port=i,vid=vid,pid=pid,speed=0)
    expect(ask(a,'rack'),hub=7,card=2,profile=15,drive=1,ready=1,lost=0)

def watch(a,mode,seconds):
    deadline=time.monotonic()+seconds
    renew=0
    while time.monotonic()<deadline:
        quiet()
        if time.monotonic()>=renew:
            expect(ask(a,'keep'),mode=mode)
            expect(ask(a,'iso'),mode=mode,expired=0,mute=0,l=0,r=0,dma=0,bad=0,under=0)
            renew=time.monotonic()+.115
        time.sleep(.018)
def play(a,p,mode,source,n,sectors,name):
    quiet()
    ready(a)
    expect(ask(p,'stat'),up=1,cut=0,running=0,audio_oe=0)
    expect(ask(a,'iso'),mode=0,alt=0)
    expect(ask(a,'reads'),busy=0,errors=0,lost=0)
    try:
        expect(msg(a,f'open {mode} 19000'),ok=1,alt=mode)
        watch(a,mode,.09)
        ask(p,'clear');ask(a,'clear')
        ask(a,'paint 7')
        if sectors:ask(a,f'read {sectors}')
        expect(msg(a,f'run {source} {n}'),run=source)
        ask(p,'run 8 1')
        watch(a,mode,16.18)
    finally:
        closed=ask(a,'kill',True)
        ask(p,'stop',True)
        ask(a,'paint 0',True)
        print(closed,flush=True)
    expect(closed,mode=0,alt=0,l=0,r=0,under=0,dma=0,expired=0,music=16000,bad=0,closefail=0)
    pause(.12)
    lines=[closed,msg(a,'load'),msg(a,'stat'),msg(a,'keys'),msg(p,'stat'),msg(a,'memory'),msg(a,'reads')]
    (b/(name+'.hub')).write_text('\n'.join(lines)+'\n')
    expect(lines[2],ack=192,miss=0,drops=0,rx=192)
    expect(lines[3],held=0,pedal=0,pad=0)
    expect(lines[4],tx=192,ack=192,running=0,wrong=0,bad=0,audio_oe=0)
    expect(lines[-1],busy=0,bad=0,errors=0,lost=0)
    take(a,name)
    ask(p,'clear');ask(a,'clear')
if __name__=='__main__':
    lease()
    quiet()
    m,s,n,k=map(int,sys.argv[1:5])
    check(m in (1,3) and s in (1,2) and 1<=n<=6 and k in (0,4,32,64),'mode')
    with desk("R133") as a,bravo_port() as p:
        expect(ask(a,'id'),build='R133A',rev=3)
        play(a,p,m,s,n,k,sys.argv[5])
