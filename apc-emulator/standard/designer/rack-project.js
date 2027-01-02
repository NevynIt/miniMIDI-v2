
// Lower the active local routing to a single relocatable Q15 project. Preserve
// the editable plan separately. Inside the group, one direct call per instance.
import {registers} from './registers.js';
import {header,share} from './tables.js';

const q10=x=>Math.round(x*1024);
const clamp=(arg,p)=>`bound(${arg},${q10(p.min)},${q10(p.max)})`;
const output=(j,port)=>{
 if(j.module==='gate'||j.module.startsWith('sound.'))return port==='thru'?'second':'out';
 return ['high','b','action'].includes(port)?'second':'out';
};
function slot(t,shift=0){
 return `ring+${t.offset}+((block()+${(shift+t.slots)%t.slots})&${t.slots-1})*${t.stride}`;
}
export function localProject(plan,model,name,api,binding=null,loopback=false){
 const jobs=model.steps.filter(j=>j.run);
 const ensure=(ok,msg)=>{if(!ok)throw Error(msg)};
 ensure(jobs.length,'Add a module in Design or select a single module.');
 ensure(!model.reasons.length,model.reasons.join(' '));
 ensure(!jobs.some(j=>j.cpu!==0||j.bus&&!loopback),'A TDM link or a remote processor needs a distributed runtime. Save the plan or build a local group.');
 ensure(!jobs.some(j=>j.deps.some(l=>l.feedback)),'Feedback requires a separate delay read phase. Open Design to break the loop for this build.');
 // A tagged stream carries two independent velocity windows and their Q10 channel numbers.
 const tagged=t=>t.writer.module==='channelMux';
 const arena=model.arenas.find(p=>p.cpu===0);
 ensure(arena?.format==='Q15','Use Q15 for the linked rack. Native projects also support floating point.');
 // MM2 uses a full velocity vector. A single 64-byte event cell cannot hold it.
 const tracks=new Map();
 let bytes=0;
 for(const t of arena.tracks){
  const stride=t.type==='midi'?Math.max(tagged(t)?264:128,t.stride):t.stride;
  tracks.set(t.key,{...t,stride,offset:bytes});
  bytes+=stride*t.slots;
 }
 ensure(bytes+arena.meta<=arena.limit,'The held-note buffers need '+(bytes+arena.meta)+' B. Increase the buffer budget.');
 let stateWords=0;
 const offsets=jobs.map(j=>{
    const start=stateWords;
    stateWords+=api.stateWords?.(j.module)??model.types?.[j.module]?.stateWords??plan.nodes.get(j.id).definition.stateWords??64;
    return start;
 });
 const files={'minimidi.hpp':api.header,'tables.hpp':header};
 if(binding){
   ensure(jobs.some(j=>j.id===binding.id&&j.module==='audioIn')&&binding.project?.circuit,'Choose an active Circuit audio input.');
   files['patch.hpp']=binding.project.files['patch.hpp'];
   files['circuit.hpp']=binding.project.files['player.cpp'];
 }
 // Keep the original one-plane ABI and footprint for a plain MIDI input.
 // Surface profiles or multiple endpoints opt into addressed MIDI events.
 const endpoint=j=>['surface','midiIn'].includes(j.module)||
   plan.nodes.get(j.id).kind==='surface'&&!j.deps.some(l=>l.port==='in');
 const endpoints=jobs.filter(endpoint);
 // The first direct MIDI output can also deliver individual MIDI messages.
 // The velocity window alone cannot represent channels, CCs or a short tap.
 const first=jobs.find(j=>j.module==='midiOut'||j.module==='oled'||plan.nodes.get(j.id).kind==='leds');
 const direct=first?.module==='midiOut'&&!first.bypass&&first.deps.length>0&&first.deps.every(l=>{
   const j=jobs.find(j=>j.id===l.src.id);
   if(!j||!endpoint(j)||j.bypass||l.feedback)return false;
   const node=plan.nodes.get(j.id);
   return j.module==='midiIn'||(node.definition.usbMidi&&!node.values.offset)||
     (['apc','apcMk2'].includes(j.module)&&node.values.offset===36);
 });
 const addressed=jobs.some(j=>plan.nodes.get(j.id).midiSource)||direct||endpoints.length>1||endpoints.some(j=>j.module!=='midiIn');
 const bank=registers(plan,jobs);
 const samples=[];
 for(const j of jobs){
   const n=plan.nodes.get(j.id);
   const modes=n.choices.map(k=>api.sampleMode?.(k)).filter(Boolean);
   if(!modes.length)continue;
   ensure(n.sample,'Select an SD WAV for '+n.label+' in microSD samples or the wizard.');
   samples.push({id:j.id,...n.sample,stream:modes.every(k=>k==='stream')});
 }
 ensure(samples.length<=4,'The media table can mount four sample layers.');
 ensure(!samples.length||!binding,'Circuit scene and WAV players require different media mounts.');
 const code=new Map(),parts=[],lines=[],inputs=[],sinks=[],midiInputs=[];
 const indices=new Map(jobs.map((j,i)=>[j.id,i]));
 const outputValue=l=>`controls[${indices.get(l.src.id)}][${output(l.src,l.output)==='second'?1:0}]`;
 let audio=0,midi=0;
 for(const [i,j] of jobs.entries()){
  const node=plan.nodes.get(j.id),kind=node.kind;
  const reg=bank?.slots.indexOf(node)??-1,fx=bank?.inserts.indexOf(node)??-1;
  function kernel(module){
   const source=api.textFor(model,{...j,module});
   if(!code.has(source)&&!j.bypass){
    const key='kernel'+code.size;
    const body=source===api.source(module)?share(source).source:source;
    files[key+'.hpp']=body;
    parts.push(`namespace ${key} {\n#include "${key}.hpp"\n}`);
    code.set(source,key);
   }
   return code.get(source);
  }
  const kernels=(reg<0?[j.module]:node.choices).map(kernel);
  const inputNames=Object.keys(node.inputs).filter(k=>['midi','audio'].includes(node.inputs[k]));
  const params=Object.entries(node.definition.parameters).map(([k,p])=>{
   const l=j.deps.find(d=>d.port===k);
   return l?clamp(outputValue(l),p):q10(node.values[k]);
  });
  const sequence=[`    // ${j.id} · ${j.module}`,'    clearWindows();'];
  const emit=s=>sequence.push('    '+s);
  if(endpoint(j)&&!addressed)emit('copy(a.notes,keys,128);');
  if(endpoint(j)&&addressed){
   // Unaddressed keys remain the original diagnostic input. Packed APC1
   // cable/status/key events address just one external source before mapping.
   const port=midiInputs.length;
   midiInputs.push({id:j.id,module:j.module,cable:port+1,channel:node.values.channel||0,cc:node.values.cc});
   emit(`for(int n=0;n<128;++n)a.notes[n]=keys[n]>ports[${port}].notes[n]?keys[n]:ports[${port}].notes[n];`);
   emit(`a.value=ports[${port}].value;`);
  }
  if(kind==='buttons')emit('for(unsigned key=0;key<128;++key)if(keys[key]){a.value=1024;break;}');
  if(j.id===binding?.id){
   emit('if(circuitCall(mm::Process))return mm::BadValue;');
   emit('copy(a.audio,scene.audio[1].bytes,64);');
  }else if(j.module==='audioIn')emit('copy(a.audio,frame().audio[0].bytes,64);');
  if(j.module==='cc'){
   const k=inputs.length;
   inputs.push({id:j.id,source:node.midiSource,target:node.liveTarget,cc:node.cc,channel:node.channel,min:node.min,max:node.max});
   emit(`a.value=cc[${k}];`);
  }
  const routed=new Set();
  for(const l of j.deps){
   if(!l.track){
    if(j.module==='sequencer'&&l.port==='transport'){emit(`b.value=${outputValue(l)};`);continue;}
    ensure(Object.hasOwn(node.definition.parameters,l.port),'The command input '+j.id+'.'+l.port+' needs its own driver.');
    continue;
   }
   const t=tracks.get(l.track.key);
   const dest=inputNames.indexOf(l.port)===1||l.port==='feedback'?'b':'a';
   const ptr=slot(t,-l.age);
   if(tagged(t)){
    ensure(j.module==='channelDemux'&&!routed.size&&j.deps.filter(d=>d.track).length===1,'Connect MIDI MUX directly to a MIDI DEMUX.');
    emit(`copy(a.notes,${ptr},128);copy(&a.value,${ptr}+256,4);`);
   }else if(routed.has(l.port)){
    if(t.type==='midi')emit(`for(int n=0;n<128;++n)if((${ptr})[n]>${dest}.notes[n])${dest}.notes[n]=(${ptr})[n];`);
    else{
      ensure(j.module==='audioChannel','Use a Mix node before combining several audio signals.');
      emit(`for(int n=0;n<32;++n){short other; __builtin_memcpy_inline(&other,${ptr}+2*n,2);int sum=${dest}.audio[n]+other;${dest}.audio[n]=bound(sum,-32768,32767);}`);
    }
   }else{
    emit(`copy(${dest}.${t.type==='audio'?'audio':'notes'},${ptr},${t.type==='audio'?64:128});`);
    if(j.module==='channelDemux')emit('a.value=1024;');
   }
   routed.add(l.port);
   if(t.channels===2){
    ensure(j.module==='audioDemux'||j.module==='audioOut','Insert Audio DEMUX before a mono test input.');
    emit(`copy(${dest}.notes,${ptr}+64,64);`);
   }
  }
  if(j.bypass){
   if(kind==='gate')emit('out=b;second=a;');
   else emit('out=a;');
  }else{
   const clip=samples.findIndex(s=>s.id===j.id);
   const run=k=>`{ minimidi::Block c{&a,&b,&out,&second,{${params.join(',')}},states+${offsets[i]}}; ${clip>=0?'c.p[3]=sample('+clip+');':''} ${k}::rack_process(c); }`;
   const process=run(kernels[0]);
   // Each register owns one state area. Clear it on a program change,
   // keeping other voices and inserts running through the transition.
   if(reg>=0||fx>=0){
     const choice=reg>=0?`live.program[${reg}]`:`((live.fx>>${fx})&1)`;
     const words=(offsets[i+1]??stateWords)-offsets[i];
     emit(`{ static int last; int now=${choice};
      if(last!=now){__builtin_memset(states+${offsets[i]},0,${words}*sizeof(int));last=now;}
      switch(now){
        ${kernels.map((k,c)=>`case ${reg>=0?bank.layout.sounds.indexOf(node.choices[c])+1:c+1}: ${run(k)} break;`).join('\n        ')}
        default: ${fx>=0?'out=a;':''} break;
      }
    }`);
   }else emit(process);
   const paired=j.deps.find(l=>l.track&&tagged(l.track));
   if(paired){
     const ptr=slot(tracks.get(paired.track.key),-paired.age);
     emit(`{alignas(4) static mm::u8 prior[2][128];copy(prior[0],out.notes,128);copy(prior[1],second.notes,128);
    copy(a.notes,${ptr}+128,128);copy(&a.value,${ptr}+260,4);`);
     emit(process);
     emit(`for(unsigned n=0;n<128;n++){
      if(out.notes[n]<prior[0][n])out.notes[n]=prior[0][n];
      if(second.notes[n]<prior[1][n])second.notes[n]=prior[1][n];
    }}`);
   }
  }
  emit(`controls[${i}][0]=out.value;controls[${i}][1]=second.value;`);
  for(const ref of j.outputs){
   const t=tracks.get(ref.key),src=output(j,t.port);
   const ptr=slot(t,t.ahead);
   emit(`copy(${ptr},${src}.${t.type==='audio'?'audio':'notes'},${t.type==='audio'?64:128});`);
   if(tagged(t))emit(`copy(${ptr}+128,second.notes,128);copy(${ptr}+256,&out.value,4);copy(${ptr}+260,&second.value,4);`);
   if(t.channels===2)emit(`copy(${ptr}+64,${src}.notes,64);`);
  }
  if(j.module==='audioOut'){
   ensure(audio<2,'The MM2 test frame has two mono output windows.');
   emit(`copy(frame().audio[${1+2*audio++}].bytes,out.audio,64);`);sinks.push(j.id);
   if(j.deps.some(l=>l.track?.channels===2)){
     ensure(audio===1,'A stereo endpoint uses both MM2 audio windows.');
     emit('copy(frame().audio[3].bytes,a.notes,64);');audio++;
   }
  }
  if(j.module==='midiOut'||j.module==='oled'||kind==='leds'){
   ensure(midi<2,'The MM2 test frame has two MIDI or display output windows.');
   emit(`copy(frame().midi[${midi++}].notes,out.notes,128);`);sinks.push(j.id);
  }
  lines.push(sequence.join('\n'));
 }
 const thru=direct&&midiInputs.map(p=>first.deps.some(l=>l.src.id===p.id)?
    (['apc','apcMk2'].includes(p.module)?36:0):-1);
 const portBytes=midiInputs.length*388;
 // Lower each MIDI mapping to the same C++ for the Arm and WebAssembly images.
 const assignments=inputs.map((p,i)=>{
   const source=midiInputs.find(x=>x.id===p.source);
   ensure(!p.source||source,'MIDI control '+p.id+' needs an active input.');
   const condition=(source?'port=='+(source.cable-1)+'&&':'')+'key=='+p.cc+(p.channel?'&&channel=='+p.channel:'');
   if(p.target){
     const slot=bank?.slots.findIndex(n=>n.id===p.target)??-1;
     const fx=bank?.inserts.findIndex(n=>n.id===p.target)??-1;
     ensure(slot>=0||fx>=0,'MIDI control '+p.id+' needs an active register or insert.');
     if(slot>=0){
       const length=bank.slots[slot].choices.length;
       const pos=slot?'value*'+(length+1)+'/128-1':'value*'+length+'/128';
       return '      if('+condition+')live.event(0x5a050000+'+slot+',live.option('+slot+','+pos+'));';
     }
     return '      if('+condition+')live.fx=(live.fx&~(1<<'+fx+'))|((value>=64)<<'+fx+');';
   }
   return '      if('+condition+')cc['+i+']='+q10(p.min)+'+static_cast<int>(('+q10(p.max-p.min)+'LL*value)/127);';
 });
 const portCode=midiInputs.length?`
    // Same command packing as the APC Live module. Each input keeps its
    // own velocity plane and a channel mask per pitch for overlapping keys.
    if(code>=65536){
      int port=(code>>16)-1,kind=(code>>8)&240,channel=1+((code>>8)&15),key=code&255;
      if(port>=${midiInputs.length}||key>127)return mm::BadCommand;
      static const mm::u8 selected[]={${midiInputs.map(p=>p.channel)}};
      static const mm::u8 control[]={${midiInputs.map(p=>p.cc??255)}};
      if(kind!=240&&selected[port]&&selected[port]!=channel)return mm::Ok;
${direct?`      // Emit only from a linked, selected source. MM2 clears result on each call.
      static const signed char offset[]={${thru}};
      int status=(code>>8)&255;
      if(kind==160||kind==192||kind==208||kind==224||status==242||
         status==248||status==250||status==251||status==252){
        if(offset[port]==0)result((status<<16)|(key<<8)|value);
        return mm::Ok;
      }
      if(offset[port]>=0 && (kind==128||kind==144||kind==176)){
        int mapped=key+(kind==176?0:offset[port]);
        if(mapped<128 && (!offset[port]||key<40))result(((code&0xff00)<<8)|(mapped<<8)|value);
      }`:''}
      auto& input=ports[port];
      if(kind==144||kind==128){
        unsigned bit=1u<<(channel-1);
        if(kind==144&&value){input.held[key]|=bit;input.notes[key]=value;}
        else{input.held[key]&=~bit;if(!input.held[key])input.notes[key]=0;}
        return mm::Ok;
      }
      if(kind!=176)return mm::BadCommand;
      if(key==120||key==123){
        for(int i=0;i<128;++i){input.held[i]&=~(1u<<(channel-1));if(!input.held[i])input.notes[i]=0;}
      }
      if(key==control[port])input.value=value*1024;
${assignments.join('\n')}
      return mm::Ok;
    }`:'';
 const ccInit=inputs.map((p,i)=>`    cc[${i}]=${q10(p.min+(p.max-p.min)*64/127)};`).join('\n');
 const ccSet=inputs.map((p,i)=>p.source||p.target?'':`    if(code==${128+p.cc}){cc[${i}]=${q10(p.min)}+static_cast<int>((${q10(p.max-p.min)}LL*value)/127);found=true;}`).join('\n');
 files['rack.cpp']=`// Generated local rack. Commands 0..127 are notes, 128..247 select a CC.
#define MINIMIDI_BENCHMARK
#include "minimidi.hpp"
#include "module.hpp"
#include "tables.hpp"
${binding?`#define MM_IN_RACK
#include "circuit.hpp"
static mm::Frame scene;
static int circuitCall(unsigned op,int code=0){
  scene.op=op;scene.command=code;scene.value=1;
  return mm::Module<circuit::Player>::run(&scene);
}`:''}
${parts.join('\n')}
namespace local {
using minimidi::Window;
static int states[${stateWords}],controls[${jobs.length}][2],cc[${inputs.length||1}];
#ifdef MM_SHARED
[[gnu::section(".mm_ring")]]
#endif
alignas(4) static mm::u8 ring[${bytes||1}];
static mm::u8 keys[128];
static Window a,b,out,second;
${bank?.source??''}
${midiInputs.length?`struct Input{mm::u8 notes[128];unsigned short held[128];int value;};
static Input ports[${midiInputs.length}];
static_assert(sizeof ports==${portBytes});`:''}
// Volatile word stores keep Clang from folding this loop into a byte-wise memset.
static void clearWindow(Window& w){
  static_assert(alignof(Window)>=4 && sizeof(Window)%4==0);
  using Word [[gnu::may_alias]]=unsigned;
  auto dst=reinterpret_cast<volatile Word*>(&w);
  for(unsigned i=0;i<sizeof(Window)/4;++i)dst[i]=0;
}
static void clearWindows(){ clearWindow(a);clearWindow(b);clearWindow(out);clearWindow(second); }
static int bound(int x,int lo,int hi){ return x<lo?lo:x>hi?hi:x; }
static void copy(void* dst,const void* src,unsigned size){
  auto d=static_cast<mm::u8*>(__builtin_assume_aligned(dst,4));
  auto s=static_cast<const mm::u8*>(__builtin_assume_aligned(src,4));
  for(unsigned i=0;i<size;i+=4)__builtin_memcpy_inline(d+i,s+i,4);
}
struct Rack: mm::Module<Rack>{
${samples.length?` int sample(unsigned slot){
    unsigned base=frame().reserved;
    if(!base)return 0;
    unsigned offset=reinterpret_cast<const unsigned*>(base)[slot];
    return offset?int(base+offset):0;
 }`:''}
 int init(){
    __builtin_memset(states,0,sizeof states);
${bank?'    live.reset();':''}
    __builtin_memset(controls,0,sizeof controls);
    __builtin_memset(ring,0,sizeof ring);
    __builtin_memset(keys,0,sizeof keys);
${midiInputs.length?'    __builtin_memset(ports,0,sizeof ports);':''}
${ccInit}
${binding?`    scene={};scene.version=mm::abi;scene.format=mm::Q15;scene.reserved=frame().reserved;
    if(circuitCall(mm::Init))return mm::BadValue;
${binding.project.commands.split('\n').filter(Boolean).map(line=>{
 const m=/^([0-7]) 1$/.exec(line);if(!m)throw Error('Invalid Circuit mute.');
 return '    circuitCall(mm::Command,'+m[1]+');';
}).join('\n')}`:''}
    return mm::Ok;
 }
 int command(int code,int value){
    if(value<0||value>127||code<0)return mm::BadValue;
${bank?'    if((code>>24)==0x5a){result(live.event(code,value));return mm::Ok;}':''}
    if(code<128){keys[code]=value;return mm::Ok;}
${portCode}
    bool found=false;
${ccSet}
    return found?mm::Ok:mm::BadCommand;
 }
 int process(){
${lines.join('\n')}
    return mm::Ok;
 }
 int stop(){
${binding?'    circuitCall(mm::Stop);':''}
    frame().audio[1]={};frame().audio[3]={};frame().midi[0]={};frame().midi[1]={};
    return mm::Ok;
 }
};
}
MM_EXPORT(local::Rack)
`;
 return {name,...(binding?{circuit:binding.project.circuit}:{}),format:'q15',root:'rack',units:[{id:'rack',sources:['rack.cpp'],requires:[]}],
   files,mounts:[],commands:'48 104\n67 98',layout:{audioOutputs:audio,instances:jobs.length,kernels:code.size,bytes,
     samples,bank:bank?.layout,direct:!!direct,midiSink:first?.module==='midiOut'&&!first.bypass&&first.deps.length>0,state:stateWords*4+portBytes,inputs,midiInputs:addressed?midiInputs:endpoints.map(j=>({id:j.id,module:j.module,cable:0})),sinks,loopback:loopback&&jobs.some(j=>!!j.bus),tracks:[...tracks.values()].map(({id,offset,slots,stride})=>({id,offset,slots,stride}))}};
}
