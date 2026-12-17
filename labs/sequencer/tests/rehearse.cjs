// Require the WASM performance to match every sample from the native release.
const fs = require('node:fs'),
  assert = require('node:assert/strict');
const wasm = fs.readFileSync('build/train.wasm');
const player = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
player._initialize();
player.start_train();
const expected = fs.readFileSync('build/night-train.s16');
for (let i = 0; i < expected.length; i += 256) {
  const block = Buffer.from(player.memory.buffer, player.render_train(), 256);
  if (!block.equals(expected.subarray(i, i + 256)))
    assert.fail('Stereo mismatch at ' + i / 4 + ' frames');
}
console.log('Native and WebAssembly match for all ' + expected.length / 4 + ' stereo frames.');
