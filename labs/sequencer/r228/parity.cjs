const fs=require('fs'), assert=require('node:assert/strict');
const wasm=new WebAssembly.Module(fs.readFileSync('build/transport.wasm'));
assert.deepEqual(WebAssembly.Module.imports(wasm),[]);
const c=new WebAssembly.Instance(wasm).exports;
for (const line of fs.readFileSync('golden.csv','utf8').trim().split('\n').slice(-7)) {
  const values=line.split(',').map(BigInt), f=Number(values[0]);
  assert.equal(c.night(f),1);
  assert.deepEqual(values,values.map((_,i)=>c.field(f%32,i)));
}
assert.equal(c.reset(48000),1);
assert.equal(c.run(3001,250,0n,0),1);
assert.equal(c.field(0,1),11520000n);
assert.equal(c.run(1,2,92160000n,16),1);
assert.equal(c.field(16,2),8n);
assert.equal(c.field(16,0),96048n);
console.log('PASS WASM R47 clock parity ×7, R03 bar 2 → 9 at frame 96048');
