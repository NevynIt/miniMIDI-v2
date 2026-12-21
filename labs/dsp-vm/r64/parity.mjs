import { readFileSync } from 'node:fs';
import { strict as assert } from 'node:assert';
import init from '../build-r64/r64.mjs';
const m = await init();
const rows = readFileSync("build-r64/results/render.csv","utf8").trim().split("\n").slice(1);
const programs = ["duo","next2","compact2","shared2","raw8","quiet8","next","compact","shared"];
const scenes = ["touch","pedal","chord","unison","steal","short","note"];
assert.equal(rows.length, 63);
for (const row of rows) {
  const [name,score,n,voices,first,last,peak,clips,hash]=row.split(",");
  const offset = m._render(programs.indexOf(name), scenes.indexOf(score),127,69);
  assert(offset);
  const pcm = m.HEAP16.subarray(offset/2,offset/2+Number(n));
  const check = pcm.reduce((h,v)=>Math.imul(h^(v&65535),16777619)>>>0,2166136261);
  assert.equal(check.toString(16),hash,row);
  assert.equal(m._statAt(1)>>>0,check);
  assert.equal(pcm.findIndex(v=>v),Number(first));
  assert.equal(pcm.findLastIndex(v=>v),Number(last));
  assert.deepEqual([0,2,3,4].map(i=>m._statAt(i)),[n,voices,peak,clips].map(Number));
  if (name==="duo" || name==="shared") {
    assert.deepEqual(Buffer.from(pcm.buffer,pcm.byteOffset,pcm.byteLength),
      readFileSync("build-r64/"+name+"-"+score+".s16le"));
  }
}
console.log("63 native/WASM matches, 14 complete PCM comparisons");
