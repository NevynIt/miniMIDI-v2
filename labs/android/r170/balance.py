"""Measure drum energy in the first 200 ms, including a small speaker proxy."""
from math import exp, sin, pi, tanh, sqrt, log10
from array import array

def power(x):
    y=z=p=q=0.
    a=1-exp(-2*pi*250/48000)
    for v in x[:9600]:
        p+=v*v
        y+=a*(v-y)
        z+=a*(v-y-z)
        q+=(v-y-z)**2
    return sqrt(p/9600),sqrt(q/9600)

def balance(raw,index,report):
    x=array('h',raw)
    pad=(0,2,6,3,4,5,1,7)[index%8]
    rms,hp=power(x)
    if pad in (0,4,5):
        # Retain low bass and add a short pitch-tracking stack above it.
        base=(57 if pad==0 else 76 if pad==4 else 102)*(1+.018*(index//8))
        for i in range(14400):
            t=i/48000
            phase=2*pi*base*(t+.011*(1-exp(-t/.009)))
            body=sin(phase*4)+.86*sin(phase*6)+.52*sin(phase*8)
            x[i]=round(.77*x[i]+(7500 if pad==0 else 4700)*exp(-t/.061)*body)
    target=(2100,940,1530,1270,1470,1390,970,1000)[pad]
    gain=target/power(x)[1]
    y=array('h',(round(24900*tanh(gain*v/24900)) for v in x))
    new,phone=power(y)
    def db(v):return round(20*log10(v/32768),2)
    print(index//8+1,'Kick Tick Snare Clap Low Tom Hat Air'.split()[pad],
          *map(db,(max(map(abs,array('h',raw))),rms,hp,max(map(abs,y)),new,phone)),sep=',',file=report)
    return y.tobytes()
