"""Independent expectation in absolute frames and milli-ticks at 48 kHz."""
print("mode,frame,status,key,value")
def row(*args):
    print(*args,sep=',')
def pair(mode,f,end,key,v):
    row(mode,f,144,key,v)
    row(mode,end,128,key,0)
for mode,cycle in enumerate([[60,64,67],[67,64,60],[60,64,67,64],[60,72,64,76,67,79]]):
    for i in range(8):
        key=cycle[i%len(cycle)]
        pair(mode,5+i*6000,3005+i*6000,key,{0:96,4:88,7:80}[key%12])
# R228 six intervals then 500 milli-BPM slew every 240 frames.
phase=next_hit=0
release=None
for f in range(70000):
    rate=120000 if f<7200 else max(100000,120000-500*(1+(f-7200)//240))
    if release is not None and phase>=release:
        row(4,f,128,48,0)
        release=None
    if f<64000 and phase>=next_hit:
        row(4,f,176,74,(8768+2*(f%24000))//512)
        row(4,f,144,48,94)
        release=phase+360000000
        next_hit+=720000000
    phase+=rate
for i,v in enumerate([108,72,48]):
    pair(5,31+i*9000,3031+i*9000,72,v)
for f,key in zip([6000,12000,20000,28000,36000,44000],[60,64,67,64,60,64]):
    pair(6,f,f+(3000 if f<12000 else 4000),key,{60:96,64:88,67:80}[key])
