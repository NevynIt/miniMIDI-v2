from usb_impedance import Section, impedance
from concurrent.futures import ProcessPoolExecutor
sections=[(Section('F.Cu over In1.Cu',.035,1.,.2104,1.,4.4,.010),.218,.162),
          (Section('In2.Cu over B.Cu',.0152,1.065,.2104,4.5,4.4),.20,.18)]
def test(case):
 s,w,g,mesh,side=case
 return s.name,w,g,mesh,side,round(impedance(s,w,g,mesh,side),2)
if __name__=='__main__':
 with ProcessPoolExecutor(4) as pool:
  for row in pool.map(test,[(s,w,g,m,a) for s,w,g in sections for m in (.004,.003,.0027) for a in (None,.22)]):
   print(*row,flush=True)
