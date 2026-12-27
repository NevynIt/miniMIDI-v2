const fs = require('fs'), assert = require('node:assert/strict');
const wasm = new WebAssembly.Module(fs.readFileSync('build/clock.wasm'));
assert.deepEqual(WebAssembly.Module.imports(wasm), []);
const c = new WebAssembly.Instance(wasm).exports;
for (const row of fs.readFileSync('golden.csv','utf8').trim().split('\n').slice(1)) {
  const [epoch, start, rate, tick, ok, frame, frames] = row.split(',').map(BigInt);
  if (!tick) assert.equal(c.start(epoch, start, Number(rate)), 1);
  assert.equal(c.step(), Number(ok));
  assert.deepEqual([c.epoch(), BigInt.asUintN(64,c.first()), c.frames(), c.rate()],
                   [epoch, frame, Number(frames), Number(rate)]);
}
console.log('PASS WASM golden rows including refusal, no imports');
