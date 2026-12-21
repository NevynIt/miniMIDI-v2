const assert = require("node:assert/strict");
const create = require("../web/r101/alpha.js");
const { readFileSync } = require("node:fs");
function crc(data) {
  let x = -1;
  for (const byte of data) {
    x ^= byte;
    for (let k = 0; k < 8; ++k) x = (x >>> 1) ^ ((x & 1) ? 0xedb88320 : 0);
  }
  return ((~x) >>> 0).toString(16).padStart(8, "0");
}
(async () => {
  const oracle = readFileSync("build/r101/test.txt", "utf8");
  for (const flash of [1, 0]) {
    const m = await create();
    m._init();
    m._bank(flash);
    assert.equal(m._state(8), flash);
    assert.equal(m._show(), 1);
    const stereo = Buffer.alloc(768000 * 4);
    let at = 0;
    for (let k = 0; at < stereo.length; ++k) {
      const n = Math.min(1 + ((7 * k) % 32), (stereo.length - at) / 256);
      const ptr = m._render(n);
      stereo.set(new Uint8Array(m.HEAP16.buffer, ptr, n * 256), at);
      at += n * 256;
    }
    const ptr = m._render(1);
    assert.ok(m.HEAP16.subarray(ptr / 2, ptr / 2 + 128).every(x => x === 0));
    assert.equal(m._state(0), 0);
    assert.equal(m._state(11), 1);
    assert.equal(m._state(4), flash ? 109 : 0);
    assert.equal(m._state(10), 0);
    if (flash) {
      const reference = [...oracle.matchAll(/bar=(\d+) stereo=(\w+)/g)];
      assert.equal(reference.length, 8);
      for (const [, bar, value] of reference) {
        const end = Number(bar) * 384000;
        assert.equal(crc(stereo.subarray(end - 384000, end)), value);
      }
      assert.equal(crc(stereo), "2e57a821");
    } else assert.notEqual(crc(stereo), "2e57a821");
    console.log("WASM 768000 frames", flash ? "flash" : "synth", crc(stereo), "final silence OK");
  }
})();
