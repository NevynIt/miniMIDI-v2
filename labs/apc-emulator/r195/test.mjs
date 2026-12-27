import assert from 'node:assert/strict';
import fs from 'node:fs';
import {createHash} from 'node:crypto';
import openReed from '../web/r94/session.js';
import {Circuit,Pattern,receiver,reed,nrpn,dumpRequest,patch} from './circuit.mjs';
const start=performance.now();
const engine=await openReed(fs.readFileSync('../web/r94/engine.wasm'));
const host=reed(engine);
for(const model of ['Tracks','Rhythm'])for(const port of ['usb:7','din:2']){
 engine.reset();
 const out=[],sink=receiver(model,port);
 const link=new Circuit(model,port,host,v=>out.push(v));
 const input=(...bytes)=>link.input({port,bytes,time:1});
 const {input:ch,target,cc}=link.route;
 const on=143+ch,control=175+ch;
 assert.equal(link.input({port:'other',bytes:[on,60,100],time:0}),false);
 for(const msg of [[on,1],[on,1,128],[on,-1,1],[on,1,2,3],[240,1,247],[242,128,0],[248,1],[1],[]])assert.equal(input(...msg),false);
 assert.equal(input(control,cc[0],76),true);
 assert.equal(engine.state().peers[0].drive,76);
 assert.equal(out.length,0);
 link.local(()=>engine.send(0,1,176,48,1),2);
 assert.deepEqual(out[0],{port,bytes:[175+target,link.route.out[0],77],time:2});
 assert.equal(link.input(out[0]),false);
 link.local(()=>host.set(0,77),3);
 assert.equal(out.length,1);
 link.local(()=>engine.send(2,3,2),4);
 assert.deepEqual(host.values(),[119,104,92]);
 assert.equal(out.length,4);
 for(const msg of out){
   assert.equal(sink.accept(msg),true);
   assert.equal(link.input(msg),false);
 }
 assert.deepEqual(sink.values,host.values());
 assert.equal(out.length,4);
 assert.deepEqual(input(207,127),{project:63,queued:true});
 assert.deepEqual(input(207,0),{project:0,queued:false});
 assert.deepEqual(input(192,63),model==='Tracks'?{synth:1,patch:63}:false);
 const parts=nrpn(16,1,19,90);
 input(...parts[0]);input(...parts[1]);assert.equal(input(control,6,99),false);
 assert.deepEqual(input(...parts[2]),{ch:16,nrpn:[1,19],value:90});
 input(191,101,0);assert.equal(input(...parts[2]),false);
 engine.send(0,0,144,71,100);
 input(on,71,100);assert.equal(engine.state().owners71,5);
 input(on,71,0);assert.equal(engine.state().owners71,1);
 input(on,71,99);input(252);assert.equal(engine.state().owners71,1);
 engine.send(0,0,128,71,0);
 engine.reset();
 const p=new Pattern(link),hash=createHash('sha256');
 const pcm=n=>hash.update(engine.render(n));
 let blocks=0;
 p.play(0);
 for(let i=1;i<=96;i++){
   const to=Math.round(i*1500/96);pcm(to-blocks);blocks=to;
   p.pulse(i*2000/96);
   assert.equal(link.step,1+Math.floor(i/6)%16);
 }
 assert.equal(engine.state().attacks,11);
 p.stop(2001);pcm(480);
 assert.equal(engine.state().active,0);
 assert.equal(engine.state().gates,0);
 assert.equal(out.length,4);
 const digest=hash.digest('hex');
 assert.equal(digest,'7ce08d69ad93661ac3ee7ae7940021a471a6f3e2e502c4c52b7304fb977092c4');
 console.log(model,port,'96 clocks, 16 steps + wrap, 11 attacks, 0 gates, PCM',digest);
 assert.equal(link.system('miniMIDI',[250],0),false);
 input(242,7,0);input(251);assert.equal(link.step,8);
 input(on,70,100);link.watchdog(502);assert.equal(engine.state().gates,0);
 input(on,72,100);link.disconnect();assert.equal(engine.state().gates,0);
 assert.equal(input(on,72,100),false);
 const local=new Circuit(model,port,host,v=>out.push(v),'miniMIDI');
 for(const b of [250,248,252]){
   local.system('miniMIDI',[b],1);assert.equal(local.input(out.at(-1)),false)
 }
 assert.equal(out.length,7);
}
assert.deepEqual(dumpRequest(1),[240,0,32,41,1,100,64,1,247]);
const reply=[240,0,32,41,1,100,0,1,0,...Array.from({length:340},(_,i)=>i%128),247];
assert.equal(patch(reply).payload.length,340);
for(const bad of [reply.slice(1),reply.slice(0,-1),reply.with(8,1),reply.with(9,128),reply.with(6,1),reply.with(5,101)])assert.equal(patch(bad),null);
console.log('Pass. Wall ms',Math.round(performance.now()-start),'RSS high water KiB',process.resourceUsage().maxRSS);
