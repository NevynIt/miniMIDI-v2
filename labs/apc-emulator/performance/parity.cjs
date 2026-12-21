const assert = require("node:assert/strict");
const fs = require("node:fs");
(async () => {
  const m = await require("../web/live/core.js")();
  m._init();
  const tap = (n) => {
    m._input(1, 144, n, 127);
    m._input(1, 128, n, 0);
  };
  m._page(3);
  tap(91);
  let hash = 1,
    clipped = 0;
  for (let block = 0; block < 7500; block++) {
    if (block === 750) tap(83);
    let at = m._render(1) / 2;
    for (let i = at; i < at + 128; i++) {
      let x = m.HEAP16[i];
      hash = (Math.imul(hash, 33) + (x & 65535)) >>> 0;
      if (Math.abs(x) >= 32767) clipped++;
    }
  }
  const expected = fs.readFileSync("build/live/native.log", "utf8").match(/hash ([a-f0-9]+)/)[1];
  assert.equal(hash.toString(16).padStart(8, "0"), expected);
  assert.equal(clipped, 0);
  assert.equal(m._state(39, 0), 0);
  console.log("PASS native and WASM · 480000 stereo frames · " + expected);
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
