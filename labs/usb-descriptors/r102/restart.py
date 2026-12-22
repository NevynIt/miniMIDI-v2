"""R102 recovery test. Reboot only a verified and stopped Bravo."""
from alpha import *

def test():
    with native(True) as a:
        before=expect(ask(a,'tree'),cables='2/2',audio_oe=0,sd_oe=0)
        expect(ask(a,'keys'),held=0,pedal=0,pad=0)
        with bravo_port() as p:
            expect(ask(p,'stat'),up=1,running=0)
            expect(ask(p,'id'),rev=2)
            guard()
            p.write(b'REBOOT\n')
            p.flush()
            pause(.18)
        pause(1.0)
        for _ in range(40):
            tree=ask(a,'tree')
            if int(pairs(tree)['joins'])>int(before['joins']):break
            pause(.1)
        pause(.12)
        with bravo_port() as p:
            row=ask(p,'stat')
            print(tree,row,ask(a,'keys'),sep='\n')
            expect(tree,joins=int(before['joins'])+1,lost=int(before['lost'])+1,used='7/32',sd_oe=0,audio_oe=0)
            expect(row,running=0,tx=0,up=1,lamps=55,pictures=1,bad=0)
if __name__=='__main__':
    authorize()
    test()
