const { createHash } = require('node:crypto');
const assert = require('node:assert/strict');
const { takes } = require('../docs/results/r02.json');
const createR02 = require('../build/site/engine.js');

createR02().then(m => {
  for (const { metrics, stress, pcm_sha256 } of takes) {
    const ptr = m._render(metrics.lead, +stress);
    assert.ok(ptr);
    const data = Buffer.from(m.HEAP16.buffer, ptr, metrics.frames * 8);
    assert.equal(createHash("sha256").update(data).digest("hex"), pcm_sha256);
  }
  assert.equal(m._render(0, 0), 0);
  assert.equal(m._render(4, 1), 0);
  console.log("WASM replay matches 21 physical capture digests");
}).catch(e => { console.error(e); process.exitCode = 1; });
