"""Private camera check. Never stores or displays an image or filename."""
from trial import *
frame=Path('/reference/.webcam/latest.jpg')
def observe():
    images=[]
    last=time.time_ns()
    pause(1.05)
    for _ in range(3):
        guard()
        for attempt in range(50):
            stamp=frame.stat().st_mtime_ns
            if stamp>last and 0<=time.time_ns()-stamp<1_500_000_000:
                break
            pause(.05)
        else:
            raise RuntimeError('No fresh frame')
        last=stamp
        gray=subprocess.check_output(['ffmpeg','-loglevel','error','-i',str(frame),'-pix_fmt','gray','-f','rawvideo','-'],timeout=2)
        check(len(gray)==640*480,'framing changed')
        images.append(bytes(gray[y*640+x] for y in range(221,311) for x in range(86,148)))
        pause(.55)
    return bytes(sorted(group)[1] for group in zip(*images))
def compare(a,b):
    return sum(abs(x-y)>30 for x,y in zip(a,b))
def verify(p,sf,ds):
    take(p,['play','@0.05','library','@0.12','still 1'])
    images=[]
    try:
        for i,k in ((sf,60),(ds,60),(sf,60)):
            print(time.strftime('%FT%TZ',time.gmtime()),'R110',ask(p,f'load {i} 0'))
            pause(.2)
            line=ask(p,'ui')
            if r.pairs(line)['phase']=='4':
                pause(.03)
                line=ask(p,'ui')
            print(line)
            expect(line,id=i,phase=5,panic=0,faults=0)
            images.append(observe())
            take(p,['clear','@0.03',f'+90 {k:02x} 60','@0.18',f'+80 {k:02x} 00','@0.20','meter','panic','@0.08','play','@0.15'])
        a,b,c=images
        print('OLED pixels',compare(a,b),compare(b,c),compare(a,c))
        check(min(compare(a,b),compare(b,c))>max(80,2*compare(a,c)),'inconclusive')
    finally:
        ask(p,'panic',True)
        ask(p,'still 0',True)
if __name__=='__main__':
    authorize()
    with desk() as p:
        take(p,['range 48 75','solo 0'])
        verify(p,53,77)
