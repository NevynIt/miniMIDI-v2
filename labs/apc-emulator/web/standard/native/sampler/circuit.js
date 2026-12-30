// Read-only local Pack import. Preserve archive + directory identity even when
// multiple Packs have exactly the same project names and sample numbers.
import {wav,validPath,pack,fingerprint,read as slice} from './indexer.js';
import {archive,read,wave,scenes,synth,renderScene} from './circuit-engine.js';

const requireOK=(ok,reason)=>{if(!ok)throw Error(reason)};
const directory=name=>name.slice(0,name.lastIndexOf('/')+1);
const base=name=>name.slice(name.lastIndexOf('/')+1);
const number=(name,fallback)=>Number(base(name).match(/^\d+/)?.[0]??fallback);
const ext=name=>name.split('.').at(-1).toLowerCase();
const supported=/\.(cpb|ncs|wav|dspreset|sf2)$/i;
const order=new Intl.Collator('en',{numeric:true});
const MiB=1024*1024;
const ignored=path=>path.split('/').some(s=>s==='__MACOSX'||s.startsWith('._'));

export async function collect(list){
  const files=new Map(),paths=[],labels=new Map(),groups=new Set(),packs=new Map();
  let packed=0,expanded=0,entries=0;
  function add(name,file){
    requireOK(validPath(name)&&!files.has(name),'Duplicate or invalid file path. Open a single parent folder.');
    files.set(name,file);
  }
  for(const file of list){
    const path=file.webkitRelativePath||file.name;
    if(ignored(path))continue;
    if(ext(path)!=='zip'){
      if(supported.test(path))add(path,file);
      continue;
    }
    requireOK((packed+=file.size)<=128*MiB,'Select up to 128 MiB of ZIP files at once.');
    for(const entry of archive(new Uint8Array(await file.arrayBuffer()))){
      requireOK(++entries<=8192,'Too many archive entries.');
      if(ignored(entry.name)||!supported.test(entry.name))continue;
      requireOK((expanded+=entry.size)<=128*MiB,'The unpacked samples exceed 128 MiB.');
      requireOK(validPath(entry.name),'Invalid archive path.');
      add(path+'/'+entry.name,new File([await entry.read()],base(entry.name)));
    }
  }
  const names=[...files.keys()].sort(order.compare);
  const primary=names.filter(p=>/\.(sf2|dspreset)$/i.test(p));
  // Preserve the instrument as the first selection when its region WAVs accompany it.
  for(const p of [...primary,...names.filter(p=>/\.(wav|cpb|ncs)$/i.test(p))]){
    const fmt=ext(p);
    if(fmt==='wav'||fmt==='cpb'){
      const id=directory(p)+fmt;
      if(groups.has(id))continue;
      groups.add(id);
    }
    const parts=p.split('/');
    parts.pop();
    const subdir=parts.at(-1)?.toLowerCase();
    const isPack=['pcm','patches','sessions'].includes(subdir);
    if(isPack)parts.pop();
    const pack=isPack?parts.join('/'):'';
    if(!packs.has(pack))packs.set(pack,[]);
    packs.get(pack).push(p);
    if(fmt==='wav'||fmt==='cpb'){
      const dir=isPack?'':directory(p).slice(0,-1);
      labels.set(p,(dir?dir+' · ':'')+(fmt==='wav'?'Samples':'Synth patches'));
    }else if(fmt==='ncs')labels.set(p,'Project · '+base(p).slice(0,-4));
    paths.push(p);
  }
  requireOK(paths.length,'Choose an SF2, a .dspreset with WAVs, or a Circuit Tracks or Rhythm Pack.');
  const priority={sf2:0,dspreset:0,wav:1,cpb:2,ncs:3};
  for(const rows of packs.values())rows.sort((a,b)=>priority[ext(a)]-priority[ext(b)]);
  return {paths,files,labels,packs};
}

function siblings(files,path){
  return [...files.keys()].filter(p=>directory(p)===directory(path)&&ext(p)===ext(path)).sort(order.compare);
}
function mono(samples,info){return {left:samples,right:samples,info}}
function result(kind,presets,play,warnings=[]){
  requireOK(presets.length,'This bank is empty.');
  return {kind,index:{presets,warnings},play};
}

function samples(files,path){
  const names=siblings(files,path);
  const presets=names.map((p,i)=>({title:base(p),bank:0,program:number(p,i)}));
  async function source(i){
    const file=files.get(names[i]),data=await wav(file);
    requireOK(data.frames&&data.rate>0,'Missing audio frames or sample rate.');
    return {file,data};
  }
  const bank=result('Samples',presets,async(i,key,velocity)=>{
    const {file,data:w}=await source(i);
    const step=w.rate/48000*2**((key-60)/12);
    const frames=Math.min(60*48000,Math.ceil(w.frames/step));
    const count=Math.min(w.frames,Math.ceil(frames*step)+1);
    const bytes=await slice(file,w.offset,count*w.size);
    const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
    const sample=offset=>w.bits===16?view.getInt16(offset,true)/32768:
      (view.getInt16(offset+1,true)*256+view.getUint8(offset))/8388608;
    const channels=Array.from({length:w.channels},(_,ch)=>{
      const out=new Float32Array(frames);
      for(let j=0;j<frames;j++){
        const pos=Math.min(w.frames-1,j*step),k=Math.floor(pos),off=k*w.size+ch*w.bits/8;
        const x=sample(off),y=k+1<count?sample(off+w.size):x;
        out[j]=(x+(y-x)*(pos-k))*velocity/127;
      }
      return out;
    });
    const info=`${w.frames} source frames · ${w.rate} Hz · PCM${w.bits}`+
      (frames*step<w.frames?' · first 60 s':'');
    return {left:channels[0],right:channels[1]||channels[0],info};
  });
  const numbered=names.length<=128&&names.length>1&&names.every(p=>/^\d+/.test(base(p))&&number(p)<128);
  const kitReady=numbered&&new Set(names.map(p=>number(p))).size===names.length;
  // Build an MMI1 instrument over the source files. Each zone still points
  // at the PCM data chunk in the owner's original WAV, including after export.
  async function index(indices,kit){
    const sources=[],zones=[];
    for(const i of indices){
      const {file,data:w}=await source(i);
      const root=kit?number(names[i]):60;
      const loop=!kit&&w.loop&&w.loop[0]<w.loop[1]&&w.loop[1]<=w.frames;
      const dir=directory(names[i]).match(/(?:^|\/)(PCM\/)$/i)?.[1]||'';
      const path=dir+base(names[i]);
      zones.push({...w,file:sources.length,root,cents:0,lo:kit?root:0,hi:kit?root:127,
        low:1,high:127,gain:1,pan:0,attack:0,decay:0,sustain:1,release:kit?0.4:0.05,
        loop:loop?1:0,begin:loop?w.loop[0]:0,end:loop?w.loop[1]:0,tail:0,position:1,length:1});
      sources.push({file,path,crc:await fingerprint(file)});
    }
    const title=kit?'PCM kit':presets[indices[0]].title;
    const entries=[{bank:0,program:0,title,zones}];
    return {sources,presets:entries,bytes:pack(sources,entries),warnings:[]};
  }
  bank.region=i=>index([i],false);
  if(kitReady)bank.kit=async()=>({kind:'PCM kit',index:await index(names.map((_,i)=>i),true)});
  return bank;
}

async function patches(files,path){
  const records=[],presets=[],warnings=[];
  for(const [index,name] of siblings(files,path).entries()){
    const file=files.get(name);
    if(file.size%512!==340||file.size>3924){warnings.push('Unknown bank size · '+base(name));continue}
    const bytes=new Uint8Array(await file.arrayBuffer());
    for(let i=0;i<bytes.length;i+=512){
      const record=bytes.subarray(i,i+340);
      if(!record.some(Boolean))continue;
      if(record.some(x=>x>127)){warnings.push('Invalid patch · '+base(name)+' / '+i/512);continue}
      const title=new TextDecoder().decode(record.subarray(0,16)).split('\0')[0].trim();
      records.push(record);
      presets.push({title:title||base(name),bank:number(name,index),program:i/512});
    }
  }
  requireOK(records.length,'No readable Tracks patches. '+warnings.slice(0,2).join(' · '));
  const group=result('Tracks synth',presets,(i,key,velocity)=>{
    const pcm=new Float32Array(48000),stats={rejected:0,silentSynth:0};
    synth(pcm,[[0,144,key,velocity],[36032,128,key,0]],records[i],1,stats);
    requireOK(!stats.rejected,'Unsupported Tracks patch.');
    const audio=mono(pcm,'Tracks synth approximation');
    // R194 uses these four base gains for both oscillators, ring and noise.
    if(stats.silentSynth&&!records[i].subarray(54,58).some(Boolean))
      audio.silence='All four base mixer levels are zero. This patch is silent in the Tracks approximation.';
    return audio;
  },warnings);
  group.toFirmware=async(i,key,velocity)=>{
    const {makeScene,patchData}=await import('../../designer/circuit-project.js');
    return makeScene(patchData(records[i],key,velocity),'Tracks · '+presets[i].title);
  };
  return group;
}

// A session can only resolve samples in its own Pack. The same collection of
// immutable File objects is reused while browsing scenes in the same folder.
const sessions=new WeakMap();
async function project(files,path){
  const file=files.get(path);
  requireOK([160780,169092].includes(file.size),'Unknown or truncated .ncs file');
  const bytes=new Uint8Array(await file.arrayBuffer()),song=read(bytes);
  const pack=directory(path).replace(/(^|\/)Sessions\/$/i,'$1');
  let cache=sessions.get(files);
  if(cache?.pack!==pack){
    const bank=new Map(),warnings=[];
    let size=0;
    for(const [name,wavFile] of files){
      if(!name.startsWith(pack))continue;
      const match=name.slice(pack.length).match(/^PCM\/(\d+)[^/]*\.wav$/i);
      if(!match)continue;
      const id=+match[1];
      requireOK(!bank.has(id),'Duplicate PCM slot '+id+' in '+pack);
      requireOK((size+=wavFile.size)<=128*MiB,'This PCM bank exceeds 128 MiB.');
      try{bank.set(id,wave(new Uint8Array(await wavFile.arrayBuffer())))}
      catch(e){warnings.push(base(name)+' · '+e.message)}
    }
    if(!bank.size)warnings.push('Open the entire Pack folder or ZIP to include its PCM samples.');
    cache={pack,bank,warnings};sessions.set(files,cache);
  }
  const {bank,warnings}=cache;
  const rows=scenes(song,bytes),kind=song.rhythm?'Rhythm':'Tracks';
  const presets=rows.map(({name},i)=>({title:name,bank:number(path,0),program:i}));
  const group=result(kind+' project',presets,i=>{
    const {pcm,stats}=renderScene({song,bytes,bank},rows[i]);
    const info=`${stats.waves} PCM hits · ${stats.missing} missing`+
      (stats.conflicts?` · ${stats.conflicts} ambiguous hits`:'')+
      (stats.midi?` · ${stats.midi} external MIDI notes`:'')+
      (stats.rejected?` · ${stats.rejected} unsupported patches`:'');
    return {...mono(pcm,info),stats};
  },warnings);
  const {compileScene,makeScene}=await import('../../designer/circuit-project.js');
  group.compile=i=>compileScene({song,bytes,bank},rows[i]);
  group.toFirmware=async (i,_key,_velocity,compact=false)=>{
    return makeScene(group.compile(i),kind+' · '+rows[i].name,compact);
  };
  return group;
}

export function openCircuit(files,path){
  switch(ext(path)){
    case 'wav':return samples(files,path);
    case 'cpb':return patches(files,path);
    case 'ncs':return project(files,path);
    default:throw Error('Unsupported Pack entry.');
  }
}
