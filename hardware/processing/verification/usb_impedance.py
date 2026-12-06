"""Estimate local odd-mode impedance with a 2D finite-difference electrostatic solve."""
from dataclasses import dataclass
import argparse
import numpy as np
from scipy.constants import c,epsilon_0
from scipy.sparse import coo_matrix
from scipy.sparse.linalg import spsolve

@dataclass(frozen=True)
class Section:
    name:str
    copper:float
    above:float
    below:float
    dk_above:float
    dk_below:float
    mask:float=0.
    mask_dk:float=3.8

def cap(section,width,gap,spacing,air=False,side_ground=None):
    pitch=width+gap
    x=np.arange(-2,2+spacing/2,spacing)
    y=np.arange(-section.below,section.copper+section.above+spacing/2,spacing)
    xx,yy=np.meshgrid(x,y)
    eps=np.ones_like(xx) if air else np.where(yy<0,section.dk_below,section.dk_above)
    if not air and section.mask:
        eps[(yy>=0)&(yy<=section.copper+section.mask)]=section.mask_dk
    left=(abs(xx+pitch/2)<=width/2)&(yy>=0)&(yy<=section.copper)
    right=(abs(xx-pitch/2)<=width/2)&(yy>=0)&(yy<=section.copper)
    fixed=left|right
    fixed[[0,-1],:]=True
    fixed[:,[0,-1]]=True
    if side_ground is not None:
        fixed|=(abs(xx)>=pitch/2+width/2+side_ground)&(yy>=0)&(yy<=section.copper)
    u=np.zeros_like(xx)
    u[left]=-.5
    u[right]=.5
    idx=np.full_like(xx,-1,dtype=int)
    idx[~fixed]=np.arange(np.count_nonzero(~fixed))
    diagonal=np.zeros(idx.max()+1)
    rhs=np.zeros_like(diagonal)
    counts=[]
    starts=[]
    ends=[]
    sides=((slice(1,-1),slice(1,-1),slice(0,-2),slice(1,-1)),
           (slice(1,-1),slice(1,-1),slice(2,None),slice(1,-1)),
           (slice(1,-1),slice(1,-1),slice(1,-1),slice(0,-2)),
           (slice(1,-1),slice(1,-1),slice(1,-1),slice(2,None)))
    for y0,x0,y1,x1 in sides:
        a,b=idx[y0,x0],idx[y1,x1]
        e,f=eps[y0,x0],eps[y1,x1]
        w=(2*e*f/(e+f))[a>=0]
        ai=a[a>=0];bi=b[a>=0]
        diag=diagonal[ai]
        diagonal[ai]=diag+w
        known=bi<0
        rhs[ai[known]]+=w[known]*u[y1,x1][a>=0][known]
        starts.append(ai[~known]);ends.append(bi[~known]);counts.append(-w[~known])
    i=np.arange(diagonal.size)
    mat=coo_matrix((np.concatenate([diagonal,*counts]),(np.concatenate([i,*starts]),np.concatenate([i,*ends]))),
                   shape=(len(i),len(i))).tocsr()
    u[~fixed]=spsolve(mat,rhs)
    charge=0.0
    for y0,x0,y1,x1 in sides:
        mask=right[y0,x0]&~right[y1,x1]
        e,f=eps[y0,x0][mask],eps[y1,x1][mask]
        w=2*e*f/(e+f)
        charge+=np.sum(w*(u[y0,x0][mask]-u[y1,x1][mask]))
    return charge*epsilon_0

def impedance(section,width,gap,mesh,side=None):
    x=cap(section,width,gap,mesh,side_ground=side)
    y=cap(section,width,gap,mesh,air=True,side_ground=side)
    return 1/(c*np.sqrt(x*y))

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--step',type=float,default=.008)
    args=parser.parse_args()
    front=Section('F.Cu',.035,1.,.1164,1.,4.25,.010)
    inner=Section('In2.Cu',.0152,.13,.9328,4.5,4.45)
    for section in (front,inner):
        for width,gap in ((.15,.23),(.18,.20),(.20,.18)):
            i=impedance(section,width,gap,args.step)
            j=impedance(section,width,gap,args.step,.22)
            print(section.name,width,gap,round(i,1),round(j,1),flush=True)
