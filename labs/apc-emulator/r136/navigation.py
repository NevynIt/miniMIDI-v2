"""Panel cable only after staging. Verify folder, next page, return and load."""
from matrix import *
def panel_action(p,packet,**fields):
    midi(packet,1)
    pause(.13)
    expect(ui(p),**fields)

if __name__=='__main__':
    authorize()
    with desk() as p:
        try:
            fresh(p,'native folder controls',25)
            panel_action(p,'90 42 7f 80 42 00',kind=1,id=25)
            panel_action(p,'90 43 7f 80 43 00',row=0,total=189,kind=3)
            panel_action(p,'b0 31 01',row=32)
            panel_action(p,'90 01 7f 80 01 00',row=0)
            panel_action(p,'90 21 7f 80 21 00',row=1,ord=0)
            panel_action(p,'b0 30 7f',row=0,ord=0)
            panel_action(p,'90 07 7f 80 07 00',phase=5,ord=0)
            strike(60,98,.1)
            meter(p,notes=1,hits=1)
            fresh(p,'native DS folder controls',71,(48,75))
            panel_action(p,'90 42 7f 80 42 00',kind=0)
            panel_action(p,'90 43 7f 80 43 00',kind=2)
            panel_action(p,'90 07 7f 80 07 00',id=71,phase=5)
            strike(60,98,.16)
            meter(p,notes=1,hits=1)
        finally:
            print(ask(p,'panic',True))
