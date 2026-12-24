from pathlib import Path
import shutil
b=Path('build/rp')
orig=Path('../app/build/rp')
def edit(p,a,c):
 p=Path(p);s=p.read_text();assert a in s,a;p.write_text(s.replace(a,c))
def span(p,a,z,c):
 p=Path(p);s=p.read_text();i=s.index(a);p.write_text(s[:i]+c+s[s.index(z,i):])
# Restore R166 UAC2 + CDC + two bidirectional MIDI cables, without the
# unrelated read-only mass storage snapshot.
d=b/'device.cpp'
shutil.copy(orig/'device.cpp',d)
edit(d,', TUD_MSC_DESCRIPTOR(7, 0, 5, 0x85, 64)','')
edit(d,'DESCRIPTOR(1, 8','DESCRIPTOR(1, 7')
edit(d,'0x66, 0x01','0x80, 0x01')
edit(d,'Crossing R166','Crossing Live 1.5')
edit(b/'tusb_config.h','CFG_TUD_AUDIO 0','CFG_TUD_AUDIO 1')
edit(b/'tusb_config.h','SW_BUF_SZ 768','SW_BUF_SZ 1536')
rp=b/'rp.cpp'
src=(orig/'rp.cpp').read_text()
span(rp,'static void nativeReset','static void connect',src[src.index('static void nativeReset'):src.index('static void connect')])
edit(rp,'// Publish only',src[src.index('extern "C" bool tud_audio'):src.index('// Publish only')]+'// Publish only')
edit(rp,'owner->receivePCM = false;\n  }\n  if (r->wIndex == 2)', 'owner->receivePCM = active;\n  }\n  if (r->wIndex == 2)')
edit(rp,'owner->sendPCM = false;\n  }\n  return r->wValue', 'owner->sendPCM = active;\n  }\n  return r->wValue')
edit(rp,'    receivePCM=false;', '    tud_audio_clear_ep_out_ff();')
edit(b/'rp.hpp','  uint32_t errors{};', '''  uint32_t errors{},pcSent{},pcRead{},pcShort{},renderMax{},slow{},clipCount{};
  bool mirror=false, silent=false;''')
edit(rp,'return tud_audio_write(s, 192) == 192;', '''if(tud_audio_write(s,192)==192){++owner->pcSent;return true;}
           ++owner->pcShort;return true;''')
# Computer playback joins only the downstream card. Never send it back into capture.
edit(rp,'  bool ok = external.write(f, n, in,', '''  int16_t mix[96];
  if(owner->receivePCM && owner->inputAlt && n<=48 && tud_audio_available()>=4*n &&
     tud_audio_read(mix,4*n)==4*n){
    ++owner->pcRead;
    for(unsigned i=0;i<2*n;i++){
      int x=int(in[i])+int(mix[i])/2;
      if(x>32767 || x< -32768)++owner->clipCount;
      mix[i]=owner->silent ? 0 : int16_t(std::clamp(x,-32768,32767));
    }
    in=mix;
  }
  bool ok = external.write(f, n, in,''')
edit(rp,'if (!s || devices.receive(s->port.lease, f, data)', '''if(connected && mirror && r.choice.key==101 && !tud_midi_packet_write(data))++errors;
        if (!s || devices.receive(s->port.lease, f, data)''')
edit('rig.hpp','if(quiet) memset','io.silent=quiet;\n    if(quiet) memset')
# Decouple PC MIDI channel mode from the ordinary downstream keyboard role.
edit('rig.hpp','if (k == din || (k == 105 && r.plain))', '''if(k==105 && r.computer && e.status<240){
                  unsigned slot=1+(e.status&15);
                  if((e.status&240)==144 && e.b){r.ensure(slot);r.blink=5;}
                  if(!r.p.play(slot,e.status&240,e.a,e.b))++r.refused;
                  return true;
                }
                if (k == din || (k == 105 && r.plain))''')
edit('rig.hpp','bool quiet=false;', 'bool computer=true; bool quiet=false;')
edit('rig.hpp','if (view > 1)','if (view > 1 || (view && computer))')
edit('rig.hpp','if (c == Change::Input)','''if(k==105 && computer && c==Change::Detach){
      for(unsigned s=1;s<=16;s++)if(p.graph.patch().enabled & bit(s))p.play(s,176,123,0);
    }
    if (c == Change::Input)''')
edit('console.hpp','return reason(rig.pcKeys(true));','{rig.computer=true;return ok;}')
edit('console.hpp','return reason(rig.pcKeys(false));','{rig.computer=false;return ok;}')
edit('console.hpp','    return "invalid";\n  }\n};','''    if(!strcmp(s,"mirror on")){io.mirror=true;return ok;}
    if(!strcmp(s,"mirror off")){io.mirror=false;return ok;}
    if(!strcmp(s,"audio")){
      snprintf(reply,sizeof reply,"UAC out=%u in=%u pcRead=%lu pcSent=%lu short=%lu peak=%u clip=%lu maxUs=%lu slow=%lu late=%u drops=%u",
        io.inputAlt,io.outputAlt,(unsigned long)io.pcRead,(unsigned long)io.pcSent,
        (unsigned long)io.pcShort,rig.peak,(unsigned long)io.clipCount,
        (unsigned long)io.renderMax,(unsigned long)io.slow,rig.late,rig.drops);
      return reply;
    }
    return "invalid";
  }
};''')
edit(b/'auto.hpp','    if (!io.devices.get(usbOut)) {','''    if(r.io.connected && !r.p.graph.muted())r.p.enabled=true;
    if (!io.devices.get(usbOut)) {''')
edit('main.cpp','Native Lua / PIO host','Live 1.5 UAC2 MIDI Lua')
span('main.cpp','    if (int32_t(time_us_32() - due)', '    if (rig.offset+player.frame()', '''    // Pace the producer against the real PIO consumer. Refill after
    // short bursts instead of permanently losing a millisecond of reserve.
    uint32_t now=time_us_32();
    bool card=iso.mode && !iso.muted;
    unsigned queued=iso.produced-iso.consumed;
    if(card ? queued<7 : int32_t(now-due)>=0){
      nextBlock();
      unsigned cost=time_us_32()-now;
      if(cost>rig.io.renderMax)rig.io.renderMax=cost;
      if(cost>1000)++rig.io.slow;
      if(card){
        due=now+1000;
        if(!queued && iso.consumed)++rig.late;
      }else{
        due+=1000;
        if(int32_t(now-due)>3000){++rig.late;due=now+1000;}
      }
    }
''')
edit(rp,'iso.wait = 4;', 'iso.wait = 8;')
# Optimise DSP and transport hot loops separately from SDK code.
edit('CMakeLists.txt','target_compile_options(${lib} PRIVATE -Os','target_compile_options(${lib} PRIVATE -O2')
edit(b/'auto.hpp','    if (!r.roles[0].generation && !r.roles[1].generation && !io.devices.get(usbOut)) {','    if (!io.connected && !r.roles[0].generation && !r.roles[1].generation && !io.devices.get(usbOut)) {')
edit('rig.hpp','    io.sendPCM = restorePC && io.outputAlt && p.enabled;', '    io.sendPCM = io.outputAlt; io.receivePCM = io.inputAlt;')
edit('main.cpp','scan | state | mute','scan | audio | keys | apc | mirror on/off | state | mute')
edit(b/'fake.hpp','unsigned tud_audio_write(const void *, unsigned n) {','''static int16_t pcRecord[96];
unsigned tud_audio_write(const void *src, unsigned n) {
  assert(n==192);memcpy(pcRecord,src,n);''')
edit('rig.hpp','if (view > 1 || (view && computer))','if (view > 1)')
edit('main.cpp','      rig.paint(1);','      if(!rig.computer)rig.paint(1);')
# Specialise only the verified six-op return, keeping the VM's saturating
# subtract before multiplication and its rounding. Do not change project IDs.
engine=Path('inputs/common/runtime/vendor/r159/engine.cpp')
edit(engine,'  if (u.kind == VM)\n    return run(s, u, in);','''  if(u.kind==253){
    auto old=fromWord(s.r[0]);
    auto next=add(old,scale(sub(in,old),fromWord(s.r[1])));
    s.r[0]=toWord(next);
    return next;
  }
  if (u.kind == VM)
    return run(s, u, in);''')
edit(engine,'    code = u;','''    code = u;
    if(u.kind==VM && u.count==6 && !memcmp(u.code,programs[2].code,6*sizeof(u.code[0])))code.kind=253;''')
edit(engine,'#include "engine.hpp"','#include "engine.hpp"\n#include <cstring>')
edit('console.hpp','    if(!strcmp(s,"mirror on"))','''    if(sscanf(s,"gm %u %u",&a,&b)==2 && bit(a) && b>=1 && b<=136){
      auto patch=mm159::instrument(0);
      memcpy(patch.voice.literal[0],"TGM",3);
      patch.voice.literal[0][3]=b-1;
      return mm159::reason(p.activate(a,&patch));
    }
    if(sscanf(s,"pocket %u %u",&a,&b)==2 && bit(a) && b>=1 && b<=8){
      auto patch=mm159::instrument(b-1);
      return mm159::reason(p.activate(a,&patch));
    }
    if(!strcmp(s,"audio clear")){
      io.pcSent=io.pcRead=io.pcShort=io.renderMax=io.slow=io.clipCount=0;
      rig.peak=rig.late=rig.drops=0;
      return ok;
    }
    if(!strcmp(s,"mirror on"))''')
edit(rp,'if (inputAlt && !receivePCM)','if (inputAlt && (!receivePCM || !iso.mode))')
# Bidirectional raw USB MIDI alongside the local player.
edit(b/'rp.hpp','bool mirror=false, silent=false;', '''unsigned toHub{},toComputer{},bridgeDropped{},destinations{};
  bool mirror=true,forward=true,silent=false;''')
edit(rp,'void Ports::poll(Frame f) {',Path('../../bridge.inc').read_text()+'\nvoid Ports::poll(Frame f) {')
edit(rp,'  Byte data[4];\n  for (unsigned i = 0; i < 64 && connected', '''  if(host && connected)findOutputs(*this);
  Byte data[4];
  for (unsigned i = 0; i < 64 && connected''')
edit(rp,'    Byte c = data[0] >> 4;', '''    Byte c = data[0] >> 4;
    if(host && forward && c<2)bridgeOut(*this,data);''')
edit(rp,'      ++rxCount;', '''      ++rxCount;
      if(connected && mirror){
        Byte copy[4];memcpy(copy,data,4);
        unsigned cable=data[0]>>4;
        for(unsigned dest=0;dest<2;dest++){
          if(paths[dest].idx==i && paths[dest].cable==cable){cable=dest;break;}
        }
        copy[0]=Byte(((cable<2?cable:0)<<4)|(data[0]&15));
        if(tud_midi_packet_write(copy))++toComputer;else ++bridgeDropped;
      }''')
edit(rp,'        if(connected && mirror && r.choice.key==101 && !tud_midi_packet_write(data))++errors;','')
edit('console.hpp','    if(!strcmp(s,"mirror on"))','''    if(!strcmp(s,"bridge on")){io.forward=io.mirror=true;return ok;}
    if(!strcmp(s,"bridge off")){io.forward=io.mirror=false;return ok;}
    if(!strcmp(s,"bridge")){
      snprintf(reply,sizeof reply,"toPC=%d toHub=%d outputMask=%u sentPC=%u sentHub=%u dropped=%u",
       io.mirror,io.forward,io.destinations,io.toComputer,io.toHub,io.bridgeDropped);
      return reply;
    }
    if(!strcmp(s,"mirror on"))''')
edit('main.cpp','if(!strcmp(s,"scan"))','''if(phone::shell || !strcmp(s,"lua")){
    reply=phone::interactive(s);
    tud_cdc_write_str(reply);
    tud_cdc_write_str(phone::shell?"\\r\\nlua> ":"\\r\\n");
    tud_cdc_write_flush();return;
  }
  if(!strcmp(s,"scan"))''')
edit('main.cpp','    if (tud_cdc_available()) {','''    if(!tud_mounted() && phone::shell){phone::leave();pos=0;}
    if (tud_cdc_available()) {''')
edit('main.cpp','scan | audio | keys','lua | bridge on/off | scan | audio | keys')
# Live monitor mute deliberately leaves the engine clock running. Permit
# Studio's read-only export after mute while retaining all other idle checks.
edit('main.cpp','if (player.enabled || player.tape.active()', 'if ((player.enabled && !rig.quiet) || player.tape.active()')
edit('main.cpp','if(!tud_mounted() && phone::shell){phone::leave();pos=0;}', '''static bool previousDtr=false;
    const bool dtr=tud_cdc_connected();
    if(!tud_mounted() || (previousDtr && !dtr)){
      if(phone::shell)phone::leave();
      pos=0;
    }
    previousDtr=dtr;''')
# Keep the ISR's flash working set separate from the audio inner loops.
runtime=Path('inputs/common/runtime')
mobile=runtime/'mobile.hpp'
edit(mobile,'  void render(Sample *lr','  __attribute__((section(".time_critical.rack"))) void render(Sample *lr')
edit(mobile,'    double pos =','    uint64_t phase=0, step=1ull<<32;\n    double pos =')
edit(mobile,'n.increment = std::exp2((int(a) - 60) / 12.0);','n.step = uint64_t(4294967296.0 * std::exp2((int(a) - 60) / 12.0));')
span(mobile,'                if (loop && n.pos','                if (n.sample < 64)', '''                if (loop && n.phase >= (144000ull<<32))
                  n.phase -= 91200ull<<32;
                unsigned i = n.phase>>32;
                if(i>=pcm.size())return true;
                short pair[2]{};
                unsigned count=1+bool(uint32_t(n.phase) && i+1<pcm.size());
                if(!pcm.media.get(pcm.offset+2*i,2*count,pair)) {
                  crossing::fault=true;
                  return true;
                }
                tone=pair[0];
                if(count==2)tone+=int((int64_t(pair[1]-tone)*uint32_t(n.phase))/4294967296ll);
                if(loop && i>=139200){
                  int fade=int(i-139200);
                  tone=(tone*(4800-fade)+pcm[i-91200]*fade)/4800;
                }
''')
edit(mobile,'n.pos += n.increment;', 'n.phase += n.step;')
edit(mobile,'          x = detail::process','          if(p.insert[k].kind) x = detail::process')
# Iterate the sounding pages once per block rather than scanning idle slots at 48 kHz.
edit(mobile,'''    for (unsigned frame = 0; frame < frames; frame++) {
      int64_t left = 0, right = 0;
      for (auto &page : pages) {''','''    int32_t sum[96]{};
    if(frames>48){render(lr,48);render(lr+96,frames-48);return;}
    for(auto &page:pages){
      for(unsigned frame=0;frame<frames;++frame){''')
edit(mobile,'if (page.notes.empty() && !page.tail)\n          continue;', 'if (page.notes.empty() && !page.tail) break;')
edit(mobile,'left += (amp','sum[frame*2] += (amp')
edit(mobile,'right += (amp','sum[frame*2+1] += (amp')
edit(mobile,'''      *lr++ = clip(left);
      *lr++ = clip(right);
    }''','''    }
    for(unsigned i=0;i<frames*2;i++)lr[i]=clip(sum[i]);''')
# Force a complete lamp sweep after startup and on request. Bound each burst.
edit('rig.hpp','  bool painted[2]{};', '''  bool painted[2]{};
  unsigned cursor[2]{},blocked{},panelRx{},lit{},lampTx{};''')
edit('rig.hpp','if(k==103&&e.a==91','if(k==103)++r.panelRx;\n                if(k==103&&e.a==91')
edit('rig.hpp','  bool paint(unsigned view)', '  bool paint(unsigned view,unsigned budget=55)')
edit('rig.hpp','    for (unsigned i = 0; i < 55; i++) {','''    if(!view){lit=0;for(auto &lamp:image.lamps)lit+=lamp[3]!=0;}
    for (unsigned i = cursor[view]; i < 55; i++) {''')
edit('rig.hpp','v[3]}) != Code::Ok)\n        return false;', '''v[3]}) != Code::Ok){
        cursor[view]=i;if(!view)++blocked;return false;
      }
      if(!view)++lampTx;''')
edit('rig.hpp','      ++paints;\n    }','''      ++paints;
      if(!--budget && i<54){cursor[view]=i+1;return true;}
    }
    cursor[view]=0;''')
edit('rig.hpp','      painted[k == 106] = false;', '      {painted[k == 106] = false;cursor[k==106]=0;}')
edit('main.cpp','      rig.paint(0);','''      static unsigned refresh=0;
      if(rig.roles[2].generation && ++refresh==200){
        refresh=0;rig.painted[0]=false;rig.cursor[0]=0;
      }
      rig.paint(0,8);''')
edit('main.cpp',' + 1200;', ' + (rig.cursor[0]?240:1200);')
edit('main.cpp','scan | audio | keys','panel | repaint | patch [slot] | scan | audio | keys')
edit('console.hpp','    if (!strcmp(s, "state"))',Path('../../panel.inc').read_text()+'    if (!strcmp(s, "state"))')
edit('main.cpp','panel | repaint','panel | lamps | home | repaint')
edit('main.cpp','rig.paint(0,8);','if(player.frame()>=rig.testUntil)rig.paint(0,8);')
edit('rig.hpp','  unsigned cursor','  Frame testUntil{};\n  unsigned cursor')
edit('rig.hpp','if(k==103)++r.panelRx;', 'if(k==103){++r.panelRx;r.blink=5;}')
edit('rig.hpp','      auto rc = p.attach(k, t, wire.view(physical).info.path);','''      auto rc = p.attach(k, t, wire.view(physical).info.path);
      if(k==103 && rc==Code::Ok){p.a.panel.setPage(live::Home);testUntil=0;}''')
edit(b/'rp.hpp','  Discovery devices;', '''  unsigned apcBytes{},rawPanel{},knob{},delta{};
  bool apcPad();
  Discovery devices;''')
edit(rp,'static Cable nativeMidi','''static Byte panelIndex=none;
extern "C" void tuh_midi_tx_cb(uint8_t idx,uint32_t bytes){
  if(owner && idx==panelIndex)owner->apcBytes+=bytes;
}
static Cable nativeMidi''')
edit(rp,'    c = {Byte(idx), o.cable};','''    c = {Byte(idx), o.cable};
    if(r.choice.key==103)panelIndex=Byte(idx);''')
edit(rp,'void Ports::poll(Frame f) {','''bool Ports::apcPad(){
  for(auto &r:routes)if(r.epoch && r.choice.key==103){
    auto idx=hostMidi[&r-routes].index;
    if(idx>=CFG_TUH_MIDI || !tuh_midi_mounted(idx))return false;
    Byte msg[]={0x19,0x96,0,21};
    bool a=tuh_midi_packet_write(idx,msg);
    msg[2]=7;
    bool b=tuh_midi_packet_write(idx,msg);
    tuh_midi_write_flush(idx);
    return a && b;
  }
  return false;
}
void Ports::poll(Frame f) {''')
edit(rp,'      ++rxCount;', '''      ++rxCount;
      if(i==panelIndex && data[0]>>4==1){
        ++rawPanel;
        if(data[1]==176 && data[2]>=48 && data[2]<=55){knob=data[2]-47;delta=data[3];}
      }''')
edit(engine,'Sample synth(State &s,','__attribute__((section(".time_critical.synth"))) Sample synth(State &s,')
edit(engine,'  if (u.kind != Drum)\n    return native(u.kind)->group(0, r);','''  if(u.kind==FM2)return voice<2>(0,r);
  if (u.kind != Drum)
    return native(u.kind)->group(0, r);''')
edit(engine.parent/'r159-native.inc','static constexpr uint32_t table[]','static constexpr uint32_t table[] __attribute__((section(".time_critical.fmwave")))')
# The Key 25 mk2 has one physical MIDI interface. Own both logical cables
# through the keybed's mounted TinyUSB index, even without a Panel option.
edit(b/'auto.hpp','o.kind == Kind::Panel ? 103','o.kind == Kind::Panel ? 0')
edit(b/'rp.hpp','  bool apcPad();','  bool apcPad();\n  bool apcSend(Byte status,Byte note,Byte velocity);')
edit(rp,'if(r.choice.key==103)panelIndex=Byte(idx);','''if(r.choice.key==102 && node.vid==0x09e8 && node.pid==0x004e)panelIndex=Byte(idx);''')
span(rp,'bool Ports::apcPad()', 'void Ports::poll(Frame f)', '''static Byte apcIndex(Ports &io){
  for(auto &r:io.routes)if(r.epoch && r.choice.key==102 &&
      r.choice.vid==0x09e8 && r.choice.pid==0x004e){
    auto idx=hostMidi[&r-io.routes].index;
    if(idx<CFG_TUH_MIDI && tuh_midi_mounted(idx))return idx;
  }
  return none;
}
bool Ports::apcSend(Byte status,Byte note,Byte velocity){
  auto idx=apcIndex(*this);
  Byte msg[]={0x19,status,note,velocity};
  return idx!=none && tuh_midi_packet_write(idx,msg);
}
bool Ports::apcPad(){
  return apcSend(0x96,0,21) && apcSend(0x96,7,21);
}
''')
edit(rp,'if(i==panelIndex && data[0]>>4==1)', 'if(data[0]>>4==1 && i==apcIndex(*this))')
edit(rp,'      if(connected && mirror){','''      if((data[0]>>4)==1 && i==apcIndex(*this) &&
         (data[0]&15)==(data[1]>>4) && (data[1]==128 || data[1]==144 || data[1]==176)){
        auto ticket=devices.graph.view(103).ticket;
        if(!ticket.generation || devices.graph.receive(ticket,{f,data[1],data[2],data[3]})!=Code::Ok)++errors;
      }
      if(connected && mirror){''')
edit(rp,'if(host && connected)findOutputs(*this);','''if(host && connected){
    findOutputs(*this);
    auto idx=apcIndex(*this);
    if(idx!=none) {paths[1]={idx,1};destinations|=2;}
  }''')
edit('rig.hpp','    auto physical = k;', '''    if(k==102){
      auto ticket=wire.view(103).ticket;
      if(c==Change::Attach && !ticket.generation){
        IO sink{};
        sink.user=&io;
        sink.send=[](void *ctx,const Event &e){
          return static_cast<Ports*>(ctx)->apcSend(e.status,e.a,e.b);
        };
        if(wire.attach({103,Panel|MidiOut,Path::UsbHost},sink,ticket)==Code::Ok)
          change(103,Change::Attach);
        else ++refused;
      }else if(c==Change::Detach && ticket.generation){
        if(wire.detach(ticket,offset+p.frame())!=Code::Ok)++refused;
        change(103,Change::Detach);
      }
    }
    auto physical = k;''')
