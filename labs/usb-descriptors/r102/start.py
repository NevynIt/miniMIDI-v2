"""R102 host admission and descriptor trace. No storage or audio requests."""
from alpha import *
def scan():
    with native(True) as a,bravo_port() as p:
        expect(ask(a,'id'),host=0,rev=2)
        expect(ask(p,'id'),rev=2,run=0)
        expect(ask(p,'stat'),cut=0)
        ask(p,'clear')
        expect(ask(a,'start'),host=1)
        for t in range(16):
            pause(.5)
            tree=ask(a,'tree')
            print(tree,flush=True)
            data=expect(tree,audio_oe=0,sd_oe=0)
            if int(data['joins']) and int(data['mounts'])>=3:
                pause(.7)
                break
        tree=ask(a,'tree')
        print(tree,flush=True)
        ports=[]
        for i in range(1,10):
            row=ask(a,'node '+str(i))
            if row!='EMPTY':
                print(row,flush=True)
                m=pairs(row)
                ports.append((m['hub'],m['port'],m['vid'],m['pid']))
        print(ask(a,'pool'),flush=True)
        ha=ask(a,'stat')
        hb=ask(p,'stat')
        print(ha,hb,ask(a,'keys'),ask(a,'load'),sep='\n',flush=True)
        expect(tree,cables='2/2',joins=1,audio_oe=0,sd_oe=0)
        check(sorted(ports)==sorted([('0','0','2109','2822'),('7','1','8644','800b'),
              ('7','2','001f','0b21'),('7','3','f00d','0096')]),'Inspect topology change before proceeding')
        expect(ha,rx=0,tx=55,done=55,pictures=1,drops=0,miss=0)
        expect(hb,up=1,tx=0,lamps=55,pictures=1,bad=0,hash=pairs(ha)['lamps'],running=0)
if __name__=='__main__':
    authorize()
    scan()
