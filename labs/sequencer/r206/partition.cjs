// Feed the original R192 synthetic song through a non-aligned render partition,
// then recover the 32-frame groups on an absolute timeline across low-word wrap.
const fs = require('fs'), assert = require('node:assert/strict');
const lab = require('path').resolve(process.argv[2]);
const {example, schedule} = require(lab+'/r192/profile.js');
function load(file) {
  return new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(file))).exports;
}
const engine = load(lab+'/r192/clock.wasm'), clock = load('build/clock.wasm');
engine._initialize();
for (const rhythm of [false, true]) {
  const song = example(rhythm);
  const a = schedule(engine,song,0,[0,1],1,257);
  const b = schedule(engine,song,0,[0,1],1,32);
  assert.deepEqual(a,b);
  const origin = 4294967296n - 96000n;
  assert.equal(clock.start(73n,origin,48000),1);
  let i = 0;
  for (let k=0; k<a.frames; k+=32) {
    assert.equal(clock.step(),1);
    const f = clock.first();
    assert.equal(f,origin+BigInt(k));
    while (i<a.events.length && origin+BigInt(a.events[i][0])<f+BigInt(clock.frames())) {
      const offset=origin+BigInt(a.events[i][0])-f;
      assert.equal(offset,BigInt(b.events[i][0]%32));
      i++;
    }
  }
  assert.equal(i,a.events.length);
  assert.equal(a.events.filter(e=>e[1]===144)[5][0],96000);
  console.log('PASS R192',rhythm?'Rhythm':'Tracks',i,'events across 6000 blocks, pattern 2 at 2^32');
}
