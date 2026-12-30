// Local USB only. The same trace can run on WebAssembly without a bench.
import {readFile,writeFile} from 'node:fs/promises';
import {spawn} from 'node:child_process';
import {createInterface} from 'node:readline';
import {fileURLToPath} from 'node:url';
import {simulator} from '../web/standard/usb/io.js';
import assert from 'node:assert/strict';
import {join} from 'node:path';
const [round,claim]=process.argv.slice(2);
const wasm=await readFile(new URL('../web/standard/usb/instrument.wasm',import.meta.url));
const sim=await simulator(wasm);
const key=(n,v=96)=>[0,144,n,v],tap=n=>[1,144,n,127,1,128,n,0];
const pad=i=>tap((4-(i>>3))*8+i%8);
const table=[];
function check(label,...ev){
 const input=ev.flat(),packet=sim.tick(input);
 const led=packet.slice(8,136),pcm=new Int16Array(packet.buffer,392,512);
 const peak=Math.max(...pcm.map(v=>Math.abs(v)));
 table.push({label,input,packet,peak});
 return {led,peak,mask:packet.slice(136,264)};
}
assert.equal(check('boot').peak,0);
assert(check('hold',key(60),key(64),key(67)).peak);
for(let i=0;i<148;i++)check('chord');
assert(check('remove first',pad(8)).peak);
assert.equal(check('remove last',pad(9)).peak,0);
assert(check('add back',pad(8)).peak);
assert(check('B',tap(85)).led[41]);
for(let j=0;j<8;++j)assert.equal(check('function',pad(32+j)).led[42],j);
assert.equal(check('TDM writer',pad(10),pad(20)).led[20]&128,128);
assert.equal(check('TDM second writer',pad(1),pad(20)).led[60],2);
check('A',pad(0),tap(85));
assert.equal(check('assign',tap(65),pad(8),pad(3)).led[96],3);
assert.equal(check('pattern',tap(66),tap(83),pad(11)).led[49],1);
assert(check('play',tap(91)).led[91]);
check('record',tap(93),key(75),key(75,0));
check('stop',tap(81));
assert.equal(check('midi thru',tap(67),pad(24),key(61)).mask[61],1);
assert.equal(check('release',key(61,0)).mask[61],0);
check('mixer',tap(68),pad(0),pad(24));
check('bank',tap(69),pad(33),pad(8),pad(39));
assert.equal(check('rack recall',pad(0),tap(86)).led[60],5);
assert.equal(check('system',tap(98),pad(6)).led[40],6);
assert.equal(check('sustain',tap(64),[0,176,64,127],key(65),key(65,0)).led[63],1);
assert.equal(check('pedal up',[0,176,64,0]).led[63],0);
check('slots',tap(71),pad(7));
assert.equal(check('polyphony',pad(31)).led[45],8);
assert.equal(check('encoder',[1,176,55,127]).led[127],89);
check('route',tap(68),pad(15),pad(24),pad(24),tap(64),pad(8));
for(let i=0;i<64;i++){
 const v=check('patch '+i,tap(65),pad(32+(i>>5)),pad(8),pad(i%32),tap(64),key(60));
 assert.equal(v.led[96],i);
 assert(v.peak>0,'silent '+i);
}
check('clear',tap(81));
// Play A and B share the same held notes. Sustain holds the gate, not the envelope.
const sustain=value=>[0,176,64,value];
const audio=()=>table.at(-1).packet.slice(392);
check('factory rack',tap(69),pad(35),pad(0),pad(39),tap(64),tap(70));
assert.deepEqual([...check('Kit on slot 2',pad(1),pad(20)).led.slice(74,82)],[5,6,7,8,1,2,3,4]);
assert(check('kick',key(60)).peak);
const kick=audio();
assert.equal(check('dry release',key(60,0)).peak,0);
assert(check('short sustained kick',sustain(127),key(60),key(60,0)).peak);
assert.deepEqual(audio(),kick);
assert(check('tail into B',tap(85)).peak);
assert.notDeepEqual(audio(),kick);
assert(check('repeat sustained kick in B',key(60),key(60,0)).peak);
assert.deepEqual(audio(),kick,'a repeated key must start a new strike even under CC64');
assert.equal(check('lift sustain',sustain(0)).peak,0);
const changes=()=>new Int16Array(audio().buffer).reduce((c,v,i,x)=>c+(i>0&&(v<0)!=(x[i-1]<0)),0);
let bass,hat;
for(let n=60;n<68;n++){
  assert(check('Kit '+n,key(n)).peak);
  if(n===60)bass=changes();
  if(n===62)hat=changes();
  assert.equal(check('release '+n,key(n,0)).peak,0);
}
assert(bass<12&&hat>160,'bass drum and closed hat must sound distinct');
assert(check('snare and crash',sustain(127),key(61),key(67)).peak);
assert(check('two tails',key(61,0),key(67,0)).peak);
assert.equal(check('panic during sustain',tap(81)).peak,0);
const strikes=new Set();
for(const bank of [0,1]){
 const select=check('choose kit',tap(65),pad(32+bank),pad(20),pad(28),tap(64));
 assert.equal(select.led[108],28+bank*32);
 for(let n=36;n<100;n++){
   assert(check('kit '+bank+' key '+n,tap(81),key(n)).peak);
   strikes.add(Buffer.from(audio()).toString('hex'));
 }
}
assert.equal(strikes.size,128,'both kits need 64 distinct attacks');
assert(check('hold crash',tap(81),sustain(127),key(67),key(67,0)).peak);
for(let n=0;n<65;++n)check('natural decay');
assert.equal(check('expired strike stays silent',tap(85)).peak,0);
assert.equal(check('end',tap(81)).peak,0);
if(process.env.FW_RESULTS)await writeFile(join(process.env.FW_RESULTS,'gesture.json'),JSON.stringify(table.map(t=>[t.label,t.input])));
console.log(table.length,'C++ packets including 64 programs, both 64-key kits and eight B functions');
if(process.env.APC_GESTURES){
 const ticks=JSON.parse(await readFile(process.env.APC_GESTURES,'utf8'));
 assert(ticks.length&&ticks.some(e=>e.length));
 table.length=0;
 const replay=await simulator(wasm);
 for(const input of ticks)table.push({input,packet:replay.tick(input),label:'browser'});
 console.log(table.length,'packets from the actual browser simulator');
}
if(process.env.APC_REFERENCE)await writeFile(process.env.APC_REFERENCE,
 JSON.stringify(table.map(t=>[t.label,t.input,Buffer.from(t.packet.subarray(8)).toString('hex')])));
if(round&&claim)for(const role of ['A','C']){
 const path=fileURLToPath(new URL('../../../configurator/native-loader/bench.py',import.meta.url));
 const proc=spawn('python3',['-B',path,role,'panel',round,claim],{stdio:['pipe','pipe','inherit']});
 const input=createInterface({input:proc.stdout})[Symbol.asyncIterator]();
 let start,peak=0,total=0,chord=0,latePackets=0;
 try{
   for(let i=0;i<table.length;i++){
     if(i===2)start=performance.now();
     const t=table[i];
     proc.stdin.write(Buffer.from(t.input).toString('hex')+'\n');
     const {value}=await input.next();
     if(i===149)chord=performance.now()-start;
     const packet=Buffer.from(value,'hex');
     assert(packet.subarray(8).equals(t.packet.subarray(8)),role+' diverged at '+i+' '+t.label);
     const us=packet.readUInt32LE(4);
     peak=Math.max(peak,us);total+=us;if(us>666)latePackets++;
   }
 }finally{proc.stdin.end()}
 const code=await new Promise(r=>proc.on('exit',r));
 assert.equal(code,0);
 console.log({role,peak,latePackets,meanMax:total/table.length,...(process.env.APC_GESTURES?{}:{chordMs:chord,availableMs:148*512/48})});
}
