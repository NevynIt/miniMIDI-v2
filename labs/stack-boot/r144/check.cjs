const fs=require('node:fs'),assert=require('node:assert/strict');
const w=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/quartet.wasm')),{}).exports;
w._initialize();
const pos=w.malloc(96),buf=new Uint8Array(w.memory.buffer);
function send(line){
  buf.set(new TextEncoder().encode(line+'\0'),pos);
  const a=w.control(pos);
  return new TextDecoder().decode(buf.subarray(a,buf.indexOf(0,a)));
}
const states=fs.readFileSync('results/native.txt','utf8').split('\n').filter(l=>l.startsWith('Q '));
function compare(n){
  w.advance(n);
  assert.equal(send('state'),states.shift().split(' B=')[0]);
}
w.start();w.advance(40);
assert.equal(send('edit 1 1 2 0'),'waiting');compare(500);
assert.equal(send('edit 2 2 14 1'),'waiting');compare(95);compare(800);compare(1700);
assert.equal(send('edit 3 2 0 0'),'stale');compare(0);
send('cut 4');send('edit 4 3 14 0');compare(150);send('dry');compare(300);
send('cut 0');send('mix');send('edit 5 3 6 0');compare(1000);
assert.equal(states.length,0);
console.log('Native and WASM match across all eight state and mix checks');
