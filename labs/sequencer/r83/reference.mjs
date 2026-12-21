// Compare the integrated native and WASM replay against both original R47
// line interpreters, starting each case with an idle, freshly loaded score.
import fs from 'node:fs';
import {execFileSync} from 'node:child_process';
import assert from 'node:assert/strict';
import createNight from '../build/r47/player.js';
import offline from '../build/r83/offline.js';
const out='build/r83/';
const cases=JSON.parse(fs.readFileSync(out+'lines.json'));
const old=await createNight(), integrated=await offline();
const expected={};
const run=(bin,args=[],input)=>execFileSync(bin,args,{input,maxBuffer:32<<20});
for(const [id,[name,lines]] of Object.entries(Object.entries(cases))){
  const replies=run('build/r47/run',[],lines.join('\n')+'\n').toString().trimEnd().split('\n');
  const log={midi:[],cues:[],bars:[],pulses:[],notices:[],states:[],moves:[],rows:[],take:[],held:[],opening:[]};
  lines.forEach((c,i)=>{
    const text=old.ccall('run','string',['string'],[c]);
    assert.ok(text===replies[i],name+' R47 native vs WASM '+i+' '+c);
    const s=JSON.parse(text);
    for(const k of ['midi','cues','bars','pulses','notices'])log[k].push(...s[k]);
    if(!c.startsWith('advance ')){
      log.states.push([s.frame,s.tick,s.bpm,s.result,s.armed,s.recording,s.revision,s.running,s.clock,s.halo,s.pending,s.id]);
    }
    if(c.startsWith('move ')||c==='revert')log.moves.push([s.frame,4,s.take.find(r=>r[0]===4)[1]]);
    if(s.length) {
      log.opening=[s.startFrame,s.length,s.opening.milliBpm,...s.barFrames,...s.opening.pedal,...s.opening.programPlusOne];
      log.held=s.opening.held;
      log.take=s.take;
    }
    log.rows=s.rows;
  });
  expected[name]=log;
  let previous,samples;
  for(const w of [32,48,64]) for(const audio of [0,1]){
    const args=[Number(id),w,audio];
    const native=run(out+'native',args.map(String));
    const p=integrated._execute(...args);
    assert.ok(p);
    const data=integrated.HEAPU8;
    const words=native.readUInt32LE(24),n=124+4*words;
    const trace=native.subarray(124,n);
    assert.ok(native.subarray(0,n).equals(data.subarray(p,p+n)),name+' integrated trace mismatch '+w);
    if(previous) assert.ok(previous.equals(trace),name+' ordering changed with block size or sink '+w);
    previous=trace;
    fs.writeFileSync(out+name+'-'+w+'-'+audio+'.ref',native.subarray(0,n));
    if(audio) {
      const pcm=native.subarray(n), q=integrated._samples();
      assert.ok(pcm.equals(data.subarray(q,q+pcm.length)),name+' PCM mismatch '+w);
      if(samples) assert.ok(samples.equals(pcm),name+' PCM changed with width '+w);
      samples=pcm;
    }
  }
  fs.writeFileSync(out+name+'.pcm',samples);
  console.log(name,log.midi.length,'MIDI',log.pulses.length,'out pulses',log.states.length,'states',log.take.length,'kept',samples.length/2,'PCM frames');
}
fs.writeFileSync(out+'reference.json',JSON.stringify(expected));
