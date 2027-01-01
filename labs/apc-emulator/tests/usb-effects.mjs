// Functional checks for long-lived state that eight-block parity alone misses.
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
import assert from 'node:assert/strict';
import {describe,makeProject} from '../web/standard/native/catalogue.js';
import {compileProject} from '../web/standard/native/compiler.js';
import {ABI,OP} from '../web/standard/native/protocol.js';
const web=new URL('../web/standard/',import.meta.url);
const read=name=>readFile(new URL(name,web),'utf8');
const env=vm.createContext({});
for(const file of ['model','chains','rack-model','rack-sdk','rack-kernel'])
  vm.runInContext(await read(file+'.js'),env);
const list=describe(...vm.runInContext('[RackModel.types,ArmStudy]',env));
const bridge=await read('native/bridge.hpp');
async function load(id){
 const project=makeProject(list.find(t=>t.id===id),env.miniMidiHeader,bridge);
 const {bin}=await compileProject(project,'wasm32',readFile);
 const {instance:{exports:{memory,__heap_base,mm_run}}}=await WebAssembly.instantiate(bin);
 const p=__heap_base.value;
 const f=Buffer.from(memory.buffer,p,5960);
 f.fill(0);f.writeUInt32LE(ABI);f.writeInt32LE(1,4);
 const run=(op,x=0,y=0)=>{
   f.writeInt32LE(op,8);f.writeInt32LE(x,16);f.writeInt32LE(y,20);
   assert.equal(mm_run(p),0,id+' op '+op+' '+x+' '+y);
 };
 run(OP.init);run(OP.service);
 return {main:new Int16Array(memory.buffer,p+64,32),aux:new Int16Array(memory.buffer,p+320,32),
   audio:new Int16Array(memory.buffer,p+192,32),notes:f.subarray(576,704),second:f.subarray(704,832),
   key:(n,v)=>run(OP.command,n,v),set:(i,v)=>run(OP.command,256+i,v*1024),
   process(n=1){while(n--)run(OP.process)}};
}
{
 const s=await load('sequencer');
 s.set(0,300);s.set(1,2);s.set(2,50);s.set(3,2);
 s.key(60,77);s.key(70,68);s.process();
 assert.equal(s.notes[60],77);assert.equal(s.notes[70],68);
 s.key(60,0);s.key(70,0);s.process(38);
 assert(s.notes.every(v=>!v));
 s.set(3,1);s.process(112);
 assert.equal(s.notes[60],77);
 s.set(3,0);s.process();s.set(3,4);s.process();
 s.set(3,1);s.process();assert(s.notes.every(v=>!v));
 s.set(3,0);s.process();s.set(3,3);s.key(127,101);s.process();
 assert.equal(s.notes[127],101);
 s.set(3,5);s.key(127,0);s.key(48,106);s.process(300);
 assert.equal(s.notes[48],106);
 s.key(48,0);s.process(300);assert(s.notes.every(v=>!v));
 s.set(3,1);s.process();assert.equal(s.notes[127],101);
 assert.equal(s.notes[48],0);
}
{
 const s=await load('midiChannel');
 s.set(0,1);s.key(0,34);s.process();s.key(127,100);s.process();
 assert.equal(s.notes[127],100);assert.equal(s.notes[0],0);
 s.set(1,1);s.process();assert.equal(s.notes[0],34);
 s.set(1,2);s.process();assert.equal(s.notes[127],100);
 s.key(127,0);s.process();assert.equal(s.notes[0],34);
}
{
 const s=await load('audioChannel');
 s.main.fill(20000);s.aux.fill(22000);
 s.set(0,100);s.set(1,100);s.process();assert.equal(s.audio[0],32767);
 s.set(3,1);s.process();assert.equal(s.audio[0],32767);assert.equal(s.audio[31],20000);
 s.set(2,1);s.process();assert.equal(s.audio[31],0);
}
{
 const s=await load('analysis');
 s.main.fill(5000);s.set(3,2);s.process();assert(s.notes[60]);
 s.main.fill(2700);s.process(20);assert(s.notes[60]);
 s.main.fill(0);s.process(5);assert(!s.notes[60]);
 s.set(2,1);
 for(let block=0;block<256;block++){
   for(let j=0;j<32;j++)s.main[j]=Math.round(23000*Math.sin((32*block+j)*2*Math.PI*110/48000));
   s.process();
 }
 assert.equal(s.notes.indexOf(Math.max(...s.notes)),60);
}
{
 const s=await load('echo');
 s.set(0,100);s.set(1,50);s.set(2,500);s.main.fill(20000,0,6);s.process();s.main.fill(0);
 s.process(749);s.process();assert.equal(s.audio[0],20000);
 s.process(750);assert.equal(s.audio[0],10000);
}
{
 const s=await load('room');
 s.set(0,100);s.main[0]=30000;s.process();s.main.fill(0);
 let count=0;
 for(let block=0;block<500;block++){s.process();if(s.audio.some(v=>v))++count}
 assert(count>150);
}
{
 const s=await load('drive');
 s.main.fill(8000);s.set(0,0);s.process();assert(s.audio.every(v=>v===8000));
 s.set(0,100);s.process();assert(s.audio[31]>22000);
}
{
 const s=await load('oled');
 s.key(101,90);s.process();assert.equal(s.notes.toString('ascii',0,5),'N 101');
 assert.equal(s.second[0],127);assert(s.second.slice(36).some(v=>v));
}
console.log('Sequencer, key priority, mixer, spectral/gate, echo, reverb, drive and OLED passed in compiled WASM.');
