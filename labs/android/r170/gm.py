"""Compile the pinned TimGM preset index. Sample playback uses the original SF2."""
from pathlib import Path
import struct,hashlib,html
d=Path('content/GM/TimGM6mb.sf2').read_bytes()
assert hashlib.sha256(d).hexdigest()=='c5378b62028c920cb11e4803327983fee2f2cdff5dc89c708e39da417e51c854'
def chunk(k):
    i=d.rindex(k)+8
    return i,int.from_bytes(d[i-4:i],'little')
def table(k,fmt):
    i,n=chunk(k)
    return list(struct.iter_unpack('<'+fmt,d[i:i+n]))
ph=table(b'phdr','20sHHHIII')
ins=table(b'inst','20sH')
sh=table(b'shdr','20sIIIIIBbHH')
def bags(k):
    b=table(k+b'bag','HH')
    g=table(k+b'gen','Hh')
    return [dict(g[a[0]:z[0]]) for a,z in zip(b,b[1:])]
pb,ib=bags(b'p'),bags(b'i')
offset,size=chunk(b'smpl')
programs=sorted(range(len(ph)-1),key=lambda i:(ph[i][2],ph[i][1]))
assert [ph[i][1:3] for i in programs[:128]]==[(i,0) for i in range(128)]
zones=[]
starts=[]
options=[]
for idx,i in enumerate(programs):
    name,num,bank,first,*_=ph[i]
    label=('Kit ' if bank else '')+str(num+1)+' '+name.split(b'\0')[0].decode('latin1')
    options.append('<option value="%d">%s</option>'%(16+idx,html.escape(label)))
    starts.append(len(zones))
    for p in pb[first:ph[i+1][3]]:
        assert list(p)==[41]
        j=p[41]
        for z in ib[ins[j][1]:ins[j+1][1]]:
            _,a,b,l,h,sr,root,corr,_,_=sh[z[53]]
            low,high=z[43]&255,z[43]>>8
            mode=z.get(54,0)&3
            l+=z.get(2,0)
            h+=z.get(3,0)
            assert 0<=a<b<=size//2 and (not mode or a<=l<h<=b)
            def frames(k):
                return max(1,round(48000*2**(z.get(k,-12000)/1200)))
            zones.append((low,high,a,b,l,h,mode,sr,z.get(58,root),z.get(56,100),z.get(52,0)+corr,z.get(48,0),frames(34),frames(35),frames(36),z.get(37,0),frames(38)))
starts.append(len(zones))
assert len(programs)==136
Path('out/gm.html').write_text(''.join(options))
Path('out/runtime/gm.hpp').write_text('''
struct Zone {
 int low,high,start,end,loop,until,mode,rate,root,scale,tune,loss,attack,hold,decay,sustain,release;
};
inline constexpr int sfOffset=%d, sfBytes=%d;
inline constexpr int firstZone[]={%s};
inline constexpr Zone zones[]={
%s};
'''%(offset,size,','.join(map(str,starts)),''.join('{'+','.join(map(str,z))+'},\n' for z in zones)))
