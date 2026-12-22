const assert = require('node:assert/strict');
const fs = require('node:fs');
const mod = new WebAssembly.Module(fs.readFileSync('build/gaps.wasm'));
const w = new WebAssembly.Instance(mod, {}).exports;
w._initialize();
const read=(tap,mute)=>Array.from(new Uint32Array(w.memory.buffer,w.evaluate(tap,mute),10));
const native=fs.readFileSync('results/dry.txt','utf8').split('\n').slice(1,10);
for(let i=-1;i<8;i++){
  const [values,...notes]=native[i+1].split(' | ');
  const sorted=notes.sort().map(n=>Number(n.split('@')[1])/2);
  const expected=values.split(' ').slice(2).map(Number).concat(sorted);
  assert.deepEqual(read(0,i),expected);
  assert.deepEqual(read(1,i),expected);
  assert.equal(read(2,i)[8],i===-1?8:i);
}
console.log('WASM matched 18 native dry cases and all 8 wet omissions + flat control');
