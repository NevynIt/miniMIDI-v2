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
# Keep the console and physical key paths on the same slot defaults.
p=Path('rig.hpp')
s=p.read_text()
i=s.index('                  if(!(r.p.graph.patch()')
j=s.index('\n                }',i)
body=s[i:j].replace('r.p.','p.')
s=s[:i]+'                  r.ensure(s);'+s[j:]
p.write_text(s.replace('  Engine &p;', '  Engine &p;\n  void ensure(unsigned s){\n'+body+'\n  }'))
rp=b/'rp.cpp'
edit(rp,'static bool mounted[','''struct Seen { unsigned vid,pid,rc; };
static Seen seen[CFG_TUH_DEVICE_MAX+1];
static unsigned rxCount,noteCount;
static Byte lastMsg[4];
static bool mounted[''')
edit(rp,'if (code != Code::Ok)\n    ++owner->errors;', '''seen[a]={vid,pid,unsigned(code)};
  if (code != Code::Ok)
    ++owner->errors;''')
edit(rp,'mounted[a] = false;', 'mounted[a] = false; seen[a]={};')
edit(rp,'tuh_midi_packet_read(i, data); k++)','''tuh_midi_packet_read(i, data); k++){
      ++rxCount;
      if((data[1]&240)==144 && data[3]){++noteCount;memcpy(lastMsg,data,4);}''')
edit(rp,'r.choice.cable != data[0] >> 4 ||','(r.choice.key!=101 && r.choice.cable != data[0] >> 4) ||')
edit(rp,'auto *s = devices.get(r.choice.key);\n        if (!s || devices.receive','''auto *s = devices.get(r.choice.key);
        if(r.choice.key==101 && data[1]>=128 && data[1]<240)
          data[0]=(r.choice.cable<<4)|(data[1]>>4);
        if (!s || devices.receive''')
edit(rp,'    tuh_midi_write_flush(i);','    }\n    tuh_midi_write_flush(i);')
inv=b/'build/inputs/usb-host/inventory.hpp'
edit(inv,'if (!pair.valid || (!in && !out) || cables != group[4]', '''// Some streaming interfaces omit the optional jack association.
    // Infer only one cable for a structurally valid bulk endpoint.
    if(pair.valid && cables<group[4]){
        if(in && !pair.rxCables){pair.rxCables=1;++cables;}
        if(out && !pair.txCables){pair.txCables=1;++cables;}
    }
    if (!pair.valid || (!in && !out) || cables != group[4]''')
edit(a,'if (!r.roles[0].generation && !r.roles[1].generation) {','if (!r.roles[0].generation && !r.roles[1].generation && !io.devices.get(usbOut)) {')
edit(a,'    phase = Ready;', '    phase = r.roles[0].generation || r.roles[1].generation ? Ready : NoPanel;')
edit('main.cpp','static void dispatch(char *s) {','#include "../../phone.hpp"\nstatic void dispatch(char *s) {')
edit('main.cpp','if (!strcmp(s, "id")) {','''if(!strcmp(s,"scan")){phone::scan(nullptr); reply=phone::reply;}
  else if(!strncmp(s,"lua ",4)) reply=phone::run(s+4);
  else if(!strcmp(s,"help")) reply="scan | state | mute | enable | panic | resume | lua return scan() | lua return note(1,60,60)";
  else if (!strcmp(s, "id")) {''')
edit('main.cpp','Crossing v1','Crossing Keys Lua')
edit('main.cpp','char line[96]','char line[240]')
edit('main.cpp','} else if (ch >= 32 && ch < 127 && pos < sizeof line)\n        line[pos++] = ch;', '''} else if(ch==8 || ch==127){if(pos)--pos;}
      else if(ch>=32 && ch<127 && pos<sizeof line) line[pos++]=ch;''')
lua=Path('../../../r44/build/lua-5.4.8/src').resolve()
files='lapi lauxlib lcode lctype ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable ltm lundump lvm lzio'.split()
with open('CMakeLists.txt','a') as f:
 f.write('\ntarget_include_directories(crossing PRIVATE '+str(lua)+')\ntarget_sources(crossing PRIVATE '+' '.join(str(lua/(x+'.c')) for x in files)+')\n')
edit(rp,'static Seen seen','Seen seen')
edit(rp,'static unsigned rxCount','unsigned rxCount')
edit(rp,'static Byte lastMsg','Byte lastMsg')
edit(rp,'static bool mounted','bool mounted')
edit(rp,'struct Seen { unsigned vid,pid,rc; };','')
with open(b/'rp.hpp','a') as f:
 f.write('\nnamespace r163 { struct Seen{unsigned vid,pid,rc;};extern Seen seen[]; extern unsigned rxCount,noteCount; extern Byte lastMsg[];extern bool mounted[]; }\n')
import shutil
shutil.copytree(lua,'luasrc',dirs_exist_ok=True)
edit('luasrc/luaconf.h','#define LUA_32BITS\t0','#define LUA_32BITS\t1')
edit('CMakeLists.txt',str(lua),str(Path('luasrc').resolve()))
pio=b/'build/pio/src/pio_usb_device.c'
edit(pio,'rport->setup_packet = pp->usb_rx_buffer + 2;', '''static uint8_t setup_copy[8];
      if(res!=8)return;
      memcpy(setup_copy,pp->usb_rx_buffer+2,8);
      rport->setup_packet=setup_copy;''')
edit(pio,'irq_set_enabled(pp->device_rx_irq_num, true);','irq_set_priority(pp->device_rx_irq_num,0x40);\n  irq_set_enabled(pp->device_rx_irq_num, true);')
edit('main.cpp','  beginBoard(rig);','''  // Service the fixed-pullup port before starting downstream enumeration.
  uint32_t until=time_us_32()+450000;
  while(!tud_mounted() && int32_t(time_us_32()-until)<0){
    pio_usb_device_task();
    tud_task_ext(0,false);
  }
  beginBoard(rig);''')
edit(a,'(r.blink ? (--r.blink, 7u) : crossing::light(head.phase, now / 1000))','(r.blink ? (--r.blink, 7u) : tud_mounted() && (now/1000)%2400>=2050 ? 0x060006u : crossing::light(head.phase, now / 1000))')
edit(b/'device.cpp','Crossing WS177','miniMIDI Lua')
import os
if os.getenv('CDC_ONLY'):
 p=b/'device.cpp'
 s=p.read_text()
 p.write_text(s[:s.index('#define INTERFACES')]+'''#define INTERFACES TUD_CDC_DESCRIPTOR(0,0,0x81,8,2,0x82,64)
'''+s[s.index('static constexpr uint8_t body'):])
 edit(p,'DESCRIPTOR(1, 4','DESCRIPTOR(1, 2')
 edit(p,'0xef, 2, 1, 64','2, 0, 0, 64')
 edit(p,'0x77, 0x01','0x78, 0x01')
 edit(rp,'  if (live == p.connected)','  p.connected=live; return;\n  if (live == p.connected)')
edit(pio,'static void __no_inline_not_in_flash_func(usb_device_packet_handler)(void) {','volatile unsigned phone_stage;\nstatic void __no_inline_not_in_flash_func(usb_device_packet_handler)(void) {')
edit(pio,'rport->setup_packet=setup_copy;', 'rport->setup_packet=setup_copy;phone_stage=2;')
edit(pio,'      reset = true;', '      reset = true;phone_stage=1;')
edit(a,'static void serviceBoard(crossing::Rig &r) {','''extern "C" volatile unsigned phone_stage;
static void serviceBoard(crossing::Rig &r) {''')
edit(a,'tud_mounted() && (now/1000)%2400>=2050 ? 0x060006u : crossing::light(head.phase, now / 1000)','''(now/1000)%2400>=2050 && (phone_stage || tud_mounted()) ?
    (tud_mounted() ? 0x060006u : (phone_stage==2 ? 0x000606u : 0x060600u)) :
    crossing::light(head.phase, now / 1000)''')
