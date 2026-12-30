// R192 supplies the exact musical clock. Keep the NCS and PCM data separate from
// executable memory. Resolve the hit's sample number on the target at play time.
import {schedule,clock} from '../native/sampler/circuit-engine.js';
import {hex} from '../native/protocol.js';
const header=32+256*8;
function check(v,why){if(!v)throw Error(why)}
const u8=b=>new Uint8Array(b.buffer,b.byteOffset,b.byteLength);
export function compileScene({song,bytes,bank},scene){
  const plans=scene.chains.map((chain,i)=>schedule(clock,song,i,chain,i+1));
  const frames=Math.max(...plans.map(p=>p.frames)),rh=song.rhythm;
  const events=[],ids=new Set();
  let ambiguous=0;
  for(const [t,plan] of plans.entries()){
    let p=0,j=0;
    for(let base=0;base<frames;base+=plan.frames){
      for(const [tick,st,k,v] of plan.events){
        const at=base+tick;
        if(at>=frames)break;
        if(st===176&&k===118)p=v>>4;
        if(st===176&&k===119)j=v;
        if(st!==144&&st!==128)continue;
        let field=0;
        if(rh||t>=2&&t<=5){
          if(st===128)continue;
          field=rh?996+(8*t+p)*2600-256+8*j+5:52724+(8*t+p-16)*1704-64+j;
          const def=bytes[rh?167190+t*41:0x26fbc+(t-2)*11];
          const id=bytes[field]===255?def:bytes[field];
          if(rh&&bytes[field]===255&&bytes[167148+t]!==def)ambiguous++;
          check(bank.has(id),'Missing PCM slot '+id+'. Open the full Pack with the session.');
          ids.add(id);
        }
        events.push([at,t,st,k,v,field]);
      }
    }
  }
  events.sort((a,b)=>a[0]-b[0]);
  return {bytes,bank,frames,events,ids,ambiguous,mode:rh?1:0};
}

// A drum re-trigger cuts the preceding voice on that track. Keep the longest
// reachable prefix for each sample, including the interpolation look-ahead.
// No resampling or edits to the source files. Keep smaller packs intact.
export function trimLargeScene(data){
  const {bank,bytes,events,mode,frames,ids}=data;
  if(mode===2)return data;
  const full=header+bytes.length+12*events.length+[...ids].reduce((s,id)=>s+bank.get(id).byteLength,0);
  if(full<=2**21-131072)return data;
  const need=new Map(),end=Array(8).fill(frames);
  for(let i=events.length-1;i>=0;i--){
    const [at,t,status,key,v,field]=events[i];
    if(!field||status!==144||!v)continue;
    const def=mode?167190+t*41:0x26fbc+(t-2)*11;
    const id=bytes[field]===255?bytes[def]:bytes[field];
    const step=mode?Math.round(65536*2**((Math.max(0,Math.min(72,key-36))-12)/12)):65536;
    const last=Math.max(0,end[t]-at-1);
    need.set(id,Math.max(need.get(id)||0,Math.floor(last*step/65536)+2));
    end[t]=at;
  }
  const clips=new Map();
  let saved=0;
  for(const id of ids){
    const original=bank.get(id),clip=original.subarray(0,need.get(id)??original.length);
    saved+=original.byteLength-clip.byteLength;
    clips.set(id,clip);
  }
  return {...data,bank:clips,saved};
}
// Optional signed logarithmic quantization for small flash. The rate, duration
// and pitch are unchanged. The source bank and editable session stay untouched.
const encode=x=>(x<0?128:0)|Math.round(127*Math.log1p(255*Math.abs(x)/32768)/Math.log(256));
const decode=x=>Math.round((x&128?-32768:32767)*(256**((x&127)/127)-1)/255);
export function packMedia({bytes,bank,frames,events,ids,mode},compact=false){
  const size=header+bytes.length+events.length*12+[...ids].reduce((s,id)=>s+bank.get(id).length*(compact?1:2),0);
  check(size<=8*1024*1024,'Selected waves exceed the 8 MiB project limit.');
  const out=new Uint8Array(size),d=new DataView(out.buffer);
  const word=(i,v)=>d.setUint32(i,v,true);
  [0x3153434d,size,mode,frames,events.length,bytes.length,compact?1:0].forEach((v,i)=>word(i*4,v));
  out.set(bytes,header);
  let pos=header+bytes.length;
  for(const [at,t,st,k,v,field] of events){
    word(pos,at);out.set([t,st,k,v],pos+4);word(pos+8,field);pos+=12;
  }
  for(const id of ids){
    const wav=bank.get(id);
    word(32+8*id,pos);word(36+8*id,wav.length);
    if(compact)for(const value of wav)out[pos++]=encode(value);
    else{out.set(u8(wav),pos);pos+=wav.byteLength;}
  }
  return out;
}
const table=(n,fn)=>Array.from({length:n},(_,i)=>Math.round(fn(i))).join(',');
export async function makeScene(data,name,compact=false){
  data=trimLargeScene(data);
  const media=packMedia(data,compact);
  const res=await fetch(new URL('./circuit.cpp',import.meta.url));
  check(res.ok,'Missing Circuit player source.');
  const defs=`${compact?'#define MM_LOG_PCM\nconstexpr short logPcm[]={'+table(256,decode)+'};\n':''}constexpr unsigned mediaSize=${media.length};
constexpr unsigned increments[]={${table(128,i=>2**32*440*2**((i-69)/12)/48000)}};
constexpr unsigned speeds[]={${table(73,i=>65536*2**((i-36)/12))}};
constexpr short sine[]={${table(256,i=>32767*Math.sin(i*Math.PI/128))}};
`;
  return {name,format:'q15',root:'circuit',units:[{id:'circuit',sources:['player.cpp'],requires:[]}],
    files:{'player.cpp':await res.text(),'patch.hpp':defs},commands:'',mounts:[],
    circuit:{media:hex(media),...(compact?{compact:true}:{}),...(data.saved?{saved:data.saved}:{}),kind:['Tracks','Rhythm','Tracks patch'][data.mode],frames:data.frames,
      events:data.events.length,waves:data.ids.size,ambiguous:data.ambiguous||0}};
}
export function patchData(bytes,key,vel){
  return {bytes,frames:48000,events:[[0,0,144,key,vel,0],[36032,0,128,key,0,0]],mode:2,ids:new Set()};
}

