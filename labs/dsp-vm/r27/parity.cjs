"use strict";
const assert = require("node:assert/strict");
const {createHash} = require("node:crypto");
const create = require("../build-r27/music.js");
const runs = require("../build-r27/runs.json");

async function compare() {
  const m = await create();
  const lengths = [64, 1, 49, 48, 47, 32];
  let total = 0;
  for (const run of runs) {
    const hash = createHash("sha256");
    const width = m._reset_take(run.score, run.glide);
    assert.equal(width, 29);
    const plan = run.edits;
    let start = 0, index = 0, seq = 0;
    while (start < 576000) {
      if (index < plan.length && plan[index][0] === start) {
        assert.equal(m._patch_take(...plan[index++].slice(1)), start);
      }
      const until = plan[index]?.[0] ?? 576000;
      const n = Math.min(until - start, lengths[seq++ % lengths.length]);
      const offset = m._pull_take(n);
      assert.ok(offset);
      hash.update(m.HEAPU8.subarray(offset, offset + n * width * 2));
      start += n;
    }
    assert.equal(m._clipped(), 0);
    assert.equal(m._pull_take(1), 0);
    assert.equal(hash.digest("hex"), run.sha256, run.name);
    total += start;
  }
  console.log("WASM and native matched", runs.length, "performances,", total, "frames, all 29 fields.");
}
compare().catch(error => { console.error(error); process.exitCode = 1; });
