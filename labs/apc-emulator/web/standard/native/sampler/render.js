// Offline playback uses the same DSP-VM C++ player and mMedia index as the sampler lab.
import {prepare,read} from './indexer.js';
import {wave,soundfont} from './samples.js';
import encoded from './sampler-wasm.js';

const frames=48000;
const rate=48000;
const check=(yes,message)=>{if(!yes)throw Error(message)};
export function referenceFiles(decent=false){
  const tone=new Int16Array(44100);
  for(let i=0;i<tone.length;i++){
    const phase=i*Math.PI*2/100;
    tone[i]=Math.round(14000*Math.sin(phase));
  }
  const bytes=new Uint8Array(tone.buffer);
  if(decent){
    const xml='<DecentSampler><groups><group><sample path="Tone.wav" rootNote="60" loNote="0" hiNote="127"/></group></groups></DecentSampler>';
    return [new File([xml],'Sine.dspreset'),new File([wave(bytes)],'Tone.wav')];
  }
  return [new File([soundfont(bytes,'Sine')],'Sine.sf2')];
}
export function localFiles(list){
  const files=new Map();
  for(const file of list){
    const path=file.webkitRelativePath||file.name;
    check(!files.has(path),'Duplicate path. Choose the containing folder.');
    files.set(path,file);
  }
  const paths=Array.from(files.keys()).filter(p=>/\.(sf2|dspreset)$/i.test(p));
  check(paths.length,'Choose an SF2 or a .dspreset and its WAV files.');
  return {paths,files};
}
export async function importFiles(list){
  if(list.some(f=>/\.(zip|wav|cpb|ncs)$/i.test(f.name)))
    return (await import('./circuit.js')).collect(list);
  return localFiles(list);
}
export async function openBank(files,path){
  if(/\.(wav|cpb|ncs)$/i.test(path))
    return (await import('./circuit.js')).openCircuit(files,path);
  const index=await prepare(files,path);
  check(index.bytes.length<=1024*1024,'The sample index exceeds the 1 MiB player window.');
  return {index,sf:/\.sf2$/i.test(path)?files.get(path):null};
}
// The same C++ instance API serves offline rendering and interactive chords.
// Every file read finishes before vm.render() consumes the prepared pages.
export async function player(index,program){
  const bytes=Uint8Array.from(atob(encoded),c=>c.charCodeAt(0));
  const {instance}=await WebAssembly.instantiate(bytes);
  const vm=instance.exports;
  vm._initialize();
  const ram=vm.memory.buffer;
  new Uint8Array(ram,vm.image(),index.bytes.length).set(index.bytes);
  check(vm.load(index.bytes.length,program,16,1),'The player could not load this program.');
  async function block(left,right,offset){
    for(let i=0;vm.need();++i){
      check(i<128,'Too many PCM pages in one block.');
      const [id,pos,n]=new Uint32Array(ram,vm.need(),3);
      check(n>0&&n<=2048&&index.sources[id],'Invalid PCM page request.');
      const data=await read(index.sources[id].file,pos,n);
      new Uint8Array(ram,vm.scratch(),n).set(data);
      check(vm.supply(n),'PCM page was rejected.');
    }
    const l=new Int16Array(ram,vm.render(0),64);
    const r=new Int16Array(ram,vm.right(),64);
    for(let j=0;j<64;j++){
      left[offset+j]=l[j]/32768;
      right[offset+j]=r[j]/32768;
    }
  }
  function stats(){
    const [blocks,attacks,,,starved,missing,clipped]=new Uint32Array(ram,vm.counts(),7);
    return {blocks,attacks,starved,missing,clipped};
  }
  return {block,stats,send:vm.send,active:vm.active};
}
export async function miniMidi(bank,program,key,velocity){
  if(bank.play)return bank.play(program,key,velocity);
  const voice=await player(bank.index,program);
  voice.send(144,key,velocity);
  const left=new Float32Array(frames),right=new Float32Array(frames);
  for(let offset=0;offset<frames;offset+=64){
    if(offset===36032)voice.send(128,key,0);
    await voice.block(left,right,offset);
  }
  return {left,right,...voice.stats()};
}

function script(name){
  return new Promise((resolve,reject)=>{
    const el=document.createElement('script');
    el.src=new URL(name,import.meta.url);
    el.onload=resolve;
    el.onerror=()=>{el.remove();reject(Error('Could not load '+name))};
    document.head.append(el);
  });
}
let fluidReady;
async function loadFluid(){
  if(!globalThis.Module?.cwrap)await script('libfluidsynth-2.4.6.js');
  if(!globalThis.JSSynth)await script('js-synthesizer.js');
  await JSSynth.waitForReady();
}
export async function fluidSynth({index,sf},program,key,velocity){
  check(sf,'FluidSynth takes a SoundFont bank.');
  fluidReady??=loadFluid().catch(e=>{fluidReady=null;throw e});
  await fluidReady;
  const ref=new JSSynth.Synthesizer();
  ref.init(rate);
  try{
    ref.setReverbOn(false);ref.setChorusOn(false);
    const id=await ref.loadSFont(await sf.arrayBuffer());
    const preset=index.presets[program];
    ref.midiProgramSelect(0,id,preset.bank,preset.program);
    ref.midiNoteOn(0,key,velocity);
    const left=new Float32Array(frames),right=new Float32Array(frames);
    ref.render([left.subarray(0,36032),right.subarray(0,36032)]);
    ref.midiNoteOff(0,key);
    ref.render([left.subarray(36032),right.subarray(36032)]);
    return {left,right};
  }finally{ref.close()}
}
export function stats({left,right}){
  let peak=0,sum=0;
  for(const c of [left,right])for(const x of c){
    peak=Math.max(peak,Math.abs(x));sum+=x*x;
  }
  check(Number.isFinite(peak)&&Number.isFinite(sum),'Invalid audio output.');
  return {peak,rms:Math.sqrt(sum/(left.length*2))};
}

// The Pico clip is deliberately independent of the browser and sample library.
// Only the first 500 ms of one rendered note travel with this project.
export async function clipProject(audio,key,title){
  const pcm=[];
  for(let i=0;i<24000;i++){
    const fade=Math.min(1,(23999-i)/192);
    const x=((audio.left[i]??0)+(audio.right[i]??0))*16384*fade;
    pcm.push(Math.max(-32768,Math.min(32767,Math.round(x))));
  }
  return instrument({pcm,key,title,root:key,rate:48000,cents:0,velocity:127});
}

async function instrument({pcm,key,title,root,rate,cents,velocity,loopStart=0,loopEnd=0}){
  check(pcm.some(Boolean),'Choose a non-silent note before exporting.');
  const response=await fetch(new URL('clip.cpp',import.meta.url));
  check(response.ok,'Missing PCM player source.');
  const table=list=>list.map((n,i)=>(i%16?'':'\n  ')+n).join(',');
  const steps=Array.from({length:128},(_,n)=>Math.max(1,Math.min(0x1fffffff,Math.round(65536*rate/48000*2**((n-root+cents/100)/12)))));
  return {name:('PCM · '+title+' · '+key).slice(0,96),format:'q15',root:'sample',
    units:[{id:'sample',sources:['clip.cpp'],requires:[]}],
    files:{'clip.cpp':await response.text(),
      'clip.hpp':'#pragma once\nconstexpr unsigned loopStart='+loopStart+',loopEnd='+loopEnd+';\nconstexpr short pcm[]={'+table(pcm)+'\n};\nconstexpr unsigned step[]={'+table(steps)+'\n};\n'},
    commands:key+' '+velocity,mounts:[]};
}

// A small, portable sampler can carry one source region without the bank parser.
// Prefer the first attack layer covering the selected key and velocity.
export async function regionProject(bank,program,key,velocity){
  if(bank.region)return regionProject({index:await bank.region(program)},0,key,velocity);
  check(!bank.play,'Use a rendered clip for a synthesized patch or scene.');
  const {index}=bank;
  const preset=index.presets[program];
  const zone=preset.zones.find(z=>!(z.tail&1)&&key>=z.lo&&key<=z.hi&&velocity>=z.low&&velocity<=z.high);
  check(zone,'No attack region covers this note and velocity.');
  const sampleBytes=zone.bits/8;
  const length=Math.min(zone.frames,24000);
  const bytes=await read(index.sources[zone.file].file,zone.offset,length*sampleBytes*zone.channels);
  const data=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
  const loopEnd=zone.loop&&zone.end<=length?zone.end:0;
  const loopStart=loopEnd?zone.begin:0;
  const pcm=[];
  for(let i=0;i<length;++i){
    let sample=0;
    for(let c=0;c<zone.channels;++c)
      sample+=data.getInt16((i*zone.channels+c)*sampleBytes+sampleBytes-2,true);
    const fade=loopEnd?1:Math.min(1,(length-i-1)/Math.min(128,length));
    pcm.push(Math.round(sample*fade/zone.channels));
  }
  const project=await instrument({pcm,key,title:preset.title,velocity,
    root:zone.root,rate:zone.rate,cents:zone.cents,loopStart,loopEnd});
  const summary=length+' frames at '+zone.rate+' Hz · root '+zone.root+
    (loopEnd?' · loop '+loopStart+'–'+loopEnd:zone.loop?' · loop outside excerpt':' · one shot')+
    (length<zone.frames?' · trimmed from '+zone.frames+' frames':'');
  return {project,summary};
}
