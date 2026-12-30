// Trusted built-in projects only. Run from the APC lab. See catalogue.md.
import {readFile,writeFile,mkdtemp,rm} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {join} from 'node:path';
import {tmpdir} from 'node:os';
import {execFileSync} from 'node:child_process';
import vm from 'node:vm';
import assert from 'node:assert/strict';
import {describe,makeProject} from '../web/standard/native/catalogue.js';
import {compileProject} from '../web/standard/native/compiler.js';
import {ABI,previewPlacement} from '../web/standard/native/group.js';
import {OP,ramp,samples} from '../web/standard/native/protocol.js';
import {parseCommands} from '../web/standard/native/test-group.js';
const web=new URL('../web/standard/',import.meta.url);
const native=fileURLToPath(new URL('native/',web));
const temp=await mkdtemp(join(tmpdir(),'mm-catalogue-'));
const read=name=>readFile(new URL(name,web),'utf8');
const env=vm.createContext({});
for(const file of ['model','chains','rack-model','rack-sdk','rack-kernel'])
  vm.runInContext(await read(file+'.js'),env);
const list=describe(...vm.runInContext('[RackModel.types,ArmStudy]',env));
assert.equal(list.length,120);
const bridge=await read('native/bridge.hpp');
const sounds=new Set(),sizes={},types={};
const useArm=process.argv.includes('--emulate');
const quick=process.argv.includes('--quick');
const args=process.argv.slice(2).filter(s=>!s.startsWith('--'));
const available=[...list];
if(process.env.MM_CLIPS)for(const id of ['Region','Clip']){
  const project=JSON.parse(await readFile(join(process.env.MM_CLIPS,id+'.json'),'utf8'));
  available.push({id,project});
}
const chosen=args.length?available.filter(t=>args.includes(t.id)):available;
assert(chosen.length);
const host=String.raw`#include <cstdio>
#include <cstring>
#include "module.cpp"
int main(){
  mm::Frame input,expected;
  while(std::fread(&input,sizeof(input),1,stdin)==1){
    if(std::fread(&expected,sizeof(expected),1,stdin)!=1)return 2;
    if(mm_run(&input)!=expected.status||std::memcmp(&input,&expected,sizeof(input)))return 3;
  }
}
`;
async function exercise(bin,project,t){
  const {instance}=await WebAssembly.instantiate(bin);
  const {memory,__heap_base,mm_run}=instance.exports;
  const ptr=__heap_base.value;
  const f=Buffer.from(memory.buffer,ptr,5960), midi=f.subarray(576,704);
  const trace=[],record=()=>trace.push(Buffer.from(f));
  f.fill(0);f.writeUInt32LE(ABI);f.writeInt32LE(1,4);
  f.set(ramp('q15'),64);
  for(let i=0;i<32;++i)f.writeInt16LE(8192-i*512,320+2*i);
  if(t.id==='audioDemux')f.writeInt16LE(4224,576);
  function call(op,code=0,value=0,rc=0,save=true){
    f.writeInt32LE(op,8);f.writeInt32LE(code,16);f.writeInt32LE(value,20);
    if(save)record();
    assert.equal(mm_run(ptr),rc,t.id+' op '+op);
    if(save)record();
  }
  call(OP.init);call(OP.service);
  call(OP.command,128,180,-5);
  for(const [k,v] of parseCommands(project.commands))call(OP.command,k,v);
  const pcm=()=>samples(f.subarray(192,320),'q15');
  call(OP.process);
// Test a musical result for each catalogue entry, in addition to ABI parity.
  const second=f.subarray(704,832),value=f.readInt32LE(24);
  const x=pcm()[0],y=f.readInt16LE(448);
  switch(t.id){
    case 'surface':case 'midiIn':case 'midiOut':case 'midiChannel':case 'tdmMidi':
    case 'filter':case 'scale':case 'velocity':
    case 'launchpad':case 'p85':case 'webSurface':case 'lcd':
      assert.equal(midi[60],104);break;
    case 'sequencer':assert.equal(midi[60],104);break;
    case 'midiDelay':assert(!midi.some(Boolean));break;
    case 'audioDelay':assert(!pcm().some(Boolean));break;
    case 'audioIn':case 'audioOut':case 'tdmAudio':
      assert.equal(x,-16384);break;
    case 'audioChannel':assert.equal(x,-6553);break;
    case 'transpose':assert.equal(midi[67],104);break;
    case 'split':assert(midi[48]&&second[67]&&!midi[67]);break;
    case 'midiMux':assert(midi[60]===104&&midi[67]===93);break;
    case 'midiDemux':assert(midi[60]===104&&second[60]===104);break;
    case 'channelMux':assert(midi[60]&&second[67]&&value===1024&&f.readInt32LE(40)===2048);break;
    case 'channelDemux':assert(midi[60]&&!second[60]&&value===1024);break;
    case 'arp':assert(midi[48]&&!midi[67]);break;
    case 'fixed':assert.equal(midi[60],100);break;
    case 'gate':assert(second[60]===104&&x===8192);break;
    case 'blend':assert.equal(x,-4096);break;
    case 'analysis':assert.equal(midi[60],64);break;
    case 'audioMux':assert(x===-16384&&midi.readInt16LE()===8192);break;
    case 'audioDemux':assert(x===-16384&&y===4224);break;
    case 'fork':assert(x===-16384&&x===y);break;
    case 'pan':assert(x===-8192&&x===y);break;
    case 'drive':assert.equal(x,-21248);break;
    case 'echo':case 'room':assert.equal(x,-10650);break;
    case 'apc':case 'apcMk2':assert(midi[12]===100&&value===48*1024);break;
    case 'buttons':assert(midi[60]===100&&value===64*1024);break;
    case 'encoder':assert(midi[60]===100&&value===65*1024);break;
    case 'hid':assert(midi[61]===64&&value===64*1024);break;
    case 'leds':case 'ledStrip':assert.equal(midi[24],83);break;
    case 'keyLights':assert.equal(midi[39],83);break;
    case 'statusLed':assert.equal(midi[0],83);break;
    case 'oled':assert.equal(midi.toString('ascii',0,5),'N 060');assert(second[0]&&second[36]&&!second[125]);break;
    case 'cc':assert.equal(value,65536);break;
    case 'add':assert.equal(value,5120);break;
    case 'subtract':assert.equal(value,-1024);break;
    case 'multiply':assert.equal(value,6144);break;
    case 'min':assert.equal(value,2048);break;
    case 'max':assert.equal(value,3072);break;
    default:assert(t.id.startsWith('sound.')||t.project||['lowpass','highpass','bandpass'].includes(t.id));
  }
  call(OP.process);
  if(t.id==='midiDelay')assert.equal(midi[60],104);
  if(t.id==='audioDelay')assert.equal(pcm()[0],-16384);
  if(t.project){
    for(const n of [64,67,72])call(OP.command,n,110);
    call(OP.command,74,110,-6);
    // A source region keeps its native sample rate. The same 24,000 frames
    // last 1.09 seconds at 22,050 Hz and half a second at 48 kHz.
    const header=project.files['clip.hpp'];
    const table=name=>header.split(name+'[]={')[1].split('};')[0].split(',').map(Number);
    const step=table('step'),length=table('pcm').length;
    const slowest=Math.min(...[60,64,67,72].map(n=>step[n]));
    const end=Math.ceil(length*65536/slowest/32);
    assert(end>0&&end<12000);
    let latePeak=0,peak=0;
    for(let i=0;i<end+50;++i){
      call(OP.process,0,0,0,i===0||i===Math.floor(end/2)||i===end+49);
      const volume=Math.max(...pcm().map(Math.abs));
      peak=Math.max(peak,volume);
      if(i>=end)latePeak=Math.max(latePeak,volume);
    }
    assert(peak>0&&peak<32767,t.id+' four-voice peak '+peak);
    assert.equal(latePeak>0,t.id==='Region',t.id+' loop / end');
    console.log(t.id,'four voices, peak',peak,'after',end,'blocks',latePeak);
    for(const n of [60,64,67,72])call(OP.command,n,0);
    for(let i=0;i<10;++i)call(OP.process,0,0,0,i===9);
    assert(!pcm().some(Boolean));
  }
  if(t.id.startsWith('sound.')){
    const audio=[];
    for(let i=0;i<320;++i){
      call(OP.process,0,0,0,i===318);audio.push(...pcm());
    }
    const peak=Math.max(...audio.map(Math.abs));
    assert(peak>50&&peak<32767,t.id+' peak '+peak);
    const signature=Buffer.from(new Int16Array(audio).buffer).toString('base64');
    assert(!sounds.has(signature),'Repeated waveform '+t.name);
    if(process.env.MM_PCM)await writeFile(join(process.env.MM_PCM,t.id+'.pcm'),Buffer.from(signature,'base64'));
    sounds.add(signature);
    types[t.group]=(types[t.group]||0)+1;
    for(const k of [64,67,72])call(OP.command,k,112);
    call(OP.process);
    const gate=i=>f.readInt32LE(832+4*(9*i+5));
    assert.equal([0,1,2,3].filter(gate).length,4,t.id);
    for(const k of [60,64,67,72])call(OP.command,k,0);
    for(let i=0;i<110;++i)call(OP.process,0,0,0,i===109);
    assert(!pcm().some(Boolean),'stuck voice '+t.id);
  }
  if(['lowpass','highpass','bandpass'].includes(t.id)){
    function level(hz){
      call(OP.init);
      let energy=0;
      for(let b=0;b<80;b++){
        for(let i=0;i<32;++i)f.writeInt16LE(Math.round(4000*Math.sin((32*b+i)*hz*Math.PI/24000)),64+i*2);
        call(OP.process,0,0,0,b===79);
        if(b>=20)for(const y of pcm())energy+=y*y;
      }
      return Math.sqrt(energy/(60*32));
    }
    const [low,mid,high]=[100,1600,10000].map(level);
    assert(Math.abs(mid-2828)<160,t.id+' response at cutoff '+mid);
    if(t.id==='lowpass')assert(low>high*5);
    if(t.id==='highpass')assert(high>low*5);
    if(t.id==='bandpass')assert(mid>Math.max(low,high)*4);
    console.log(t.id,'RMS',...[low,mid,high].map(Math.round));
  }
  call(OP.stop);
  assert(!midi.some(Boolean)&&!pcm().some(Boolean));
  return Buffer.concat(trace);
}
try{
  await writeFile(join(temp,'host.cpp'),host);
  let count=0;
  for(const t of chosen){
    const p=t.project||makeProject(t,env.miniMidiHeader,bridge);
    if(t.project)await writeFile(join(temp,'module.cpp'),'#include "clip.cpp"\n');
    const bytes=sizes[t.id]={};
    try{
      const wasm=await compileProject(p,'wasm32',readFile);
      const trace=await exercise(wasm.bin,p,t);
      for(const [name,text] of Object.entries(p.files))await writeFile(join(temp,name),text);
      execFileSync('g++',['-std=c++17','-DMM_FORMAT=1','-I'+native,'-O1','-fsanitize=undefined','-fno-sanitize-recover=all','host.cpp','-o','host'],{cwd:temp});
      execFileSync(join(temp,'host'),[],{input:trace});
      for(const target of quick?[]:['rp2040','rp2350']){
        const image=await compileProject(p,target,readFile);
        const base=image.base+8192;
        const placed=previewPlacement(image,base);
        bytes[target]=placed.payload.length;
        if(useArm)execFileSync('python3',[fileURLToPath(new URL('native-sdk-arm.py',import.meta.url)),
          target,String(base),String(placed.entry),String(placed.bin.length)],{input:Buffer.concat([placed.bin,trace])});
      }
    }catch(error){console.error(t.id);throw error}
    if(++count%10===0)console.log(count,'of',chosen.length,t.id);
  }
  if(!args.length)assert.equal(sounds.size,64);
  console.log('Distinct sounds',sounds.size,types);
  for(const target of quick?[]:['rp2040','rp2350']){
    const n=Object.values(sizes).map(x=>x[target]);
    console.log(target,Math.min(...n),'to',Math.max(...n),'B per group');
  }
  if(!args.length&&!quick&&!process.env.MM_CLIPS&&!process.env.MM_CATALOGUE_SIZES)
    assert.deepEqual(sizes,JSON.parse(await read('native/group-sizes.json')),'Update the packaged Q15 group sizes.');
  if(process.env.MM_CATALOGUE_SIZES)await writeFile(process.env.MM_CATALOGUE_SIZES,JSON.stringify(sizes,null,2)+'\n');
}finally{await rm(temp,{recursive:true,force:true})}
