from pathlib import Path
import struct
b=Path('build/rp')
def edit(path,a,c):
 p=Path(path);s=p.read_text();assert a in s,a;p.write_text(s.replace(a,c))
# Eight drum hits, two sustained multis and Glass from the common bank.
f=open('/mnt/data/Crossing-1.5/R178/pack/Pocket.pcm','rb')
pcm=bytearray()
idx=[]
for i in range(72):
 n=struct.unpack('<I',f.read(4))[0]
 raw=f.read(2*n)
 if i in (64,65,71) or i<8:
  if 3<=i<8:
   raw=bytearray(raw[:36000])
   for j in range(480):
    struct.pack_into('<h',raw,-2*(j+1),int(struct.unpack_from('<h',raw,-2*(j+1))[0]*j/480))
  idx.append((i,len(pcm),len(raw)//2))
  pcm+=raw
Path('flash.inc').write_text(','.join(map(str,pcm)))
Path('sounds.hpp').write_text('''#include "banks.hpp"
static const unsigned char samples[]={
#include "flash.inc"
};
static void sounds(bool external=false){
 crossing::Media m{nullptr,sizeof(samples),[](void*,unsigned off,unsigned n,unsigned char *dst){
   memcpy(dst,samples+off,n);return true;}};
''' + ''.join(' if(!external || %d<3 || %d>=64)mm159::bank[%d]={m,%d,%d};\n'%(x[0],x[0],*x) for x in idx)+'''
 if(!external) for(unsigned i=8;i<64;i++)mm159::bank[i]=mm159::bank[i%8];
 return;
}
''')
edit('main.cpp','#include "auto.hpp"','#include "auto.hpp"')
edit('main.cpp','rig.prepare();','(sounds(),rig.prepare());')
edit('rig.hpp','if(k==102 &&', '''if((k==101 || k==102) && (e.status&240)==144 && e.b)r.blink=5;
                if(k==101 && (e.status&240)==144 && e.b){
                  unsigned s=1+(e.status&15);
                  if(!(r.p.graph.patch().enabled & bit(s))){
                    static constexpr int voices[]={0,-1,-2,-8,2,4,0,1,6,5,3,2,4,0,-1,-2};
                    int v=voices[s-1];
                    if(v<0){
                      auto patch=mm159::instrument(-1-v);
                      r.p.activate(s,&patch);
                    }else r.p.program(s,mm159::Sound(v));
                  }
                }
                if(k==102 &&''')
edit('rig.hpp','unsigned choose=0','unsigned blink=0,choose=0')
a=b/'auto.hpp'
edit(a,'102 : 104','102 : 101')
edit(a,'if (!r.roles[1].generation || !r.roles[2].generation)', 'if (!r.roles[0].generation && !r.roles[1].generation)')
edit(a,'crossing::light(head.phase, now / 1000) << 8','(r.blink ? (--r.blink, 7u) : crossing::light(head.phase, now / 1000)) << 8')

edit(b/'ports.hpp','n.vid == 0x001f && n.pid == 0x0b21 && n.size == 218 &&','')
edit(b/'ports.hpp','o.ep == 3 && o.itf == 1 && o.alt == 1','o.ep && o.ep < 16 && o.alt')
edit(b/'ports.hpp','o.packet == 384','o.packet >= 192 && o.packet <= 384')
edit(b/'rp.cpp','#include "iso.h"','#include "iso.h"\nstatic uint8_t cardEP, cardIF;')
edit(b/'rp.cpp','tuh_interface_set(a, 1,','tuh_interface_set(a, cardIF,')
edit(b/'rp.cpp','req.wIndex = 1','req.wIndex = cardIF')
edit(b/'rp.cpp','if (!alt(a, 1)', '''const auto &fmt=n->options[s->endpoint.option];
  cardIF=fmt.itf;
  cardEP=fmt.ep;
  if (!alt(a, fmt.alt)''')
edit(b/'output.inc','audio_iso(iso.addr, 3,','audio_iso(iso.addr, cardEP,')
edit('emulate.py','1024*1024,UC_PROT','2*1024*1024,UC_PROT')
edit('emulate.py','0x100ff000','0x101ff000')
edit(a,'#include "stick.hpp"','#include "../../sounds.hpp"\n#include "stick.hpp"')
edit(b/'stick.hpp','  if(!medium.live())return false;', '  if(!medium.live())return false;\n  sounds(true);')
edit(a,'bool failed = false;', 'bool failed = false, tried=false;')
edit(a,'if (!stick::loaded && io.devices.get(drive)', 'if (!tried && !iso.mode && !stick::loaded && io.devices.get(drive)')
edit(a,'failed = io.prefetch(drive, 0) != Code::Ok;', 'tried = io.prefetch(drive, 0) != Code::Ok;')
edit(a,'if(io.drive.valid && !stick::loaded && !failed){if(iso.mode || !stick::load(r)){r.panic();failed=true;phase=Fault;return;}}','''if(!tried && !iso.mode && io.drive.valid && !stick::loaded && !failed){
      tried=true;
      if(!stick::load(r)){
        if(stick::loaded){r.panic();failed=true;phase=Fault;return;}
        sounds();
      }
    }''')
# Drop stale PCM on a missed service window. Preserve hard transfer errors.
edit(b/'scheduler.hpp','if (n && ((frame - last) & 2047) > 2) {\n      iso.muted = 1;', 'if (n && ((frame - last) & 2047) > 2) {\n      iso.consumed=n+depth; last=frame;')
