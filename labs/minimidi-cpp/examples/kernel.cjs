// D11/player.html supplies the approved identity independently of the build.
const assert = require('node:assert/strict');
const bytes = require('node:fs').readFileSync('listen.wasm');
const m = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports;
m._initialize();
assert.equal(m.render(0), 0);
const actual = require('node:crypto').createHash('sha256').update(bytes).digest();
const expected = Buffer.from('4fa0e0ee161c8576c0b75a0c0540ae0fdf597cc07471e00ed7ad305cb8a2bb02', 'hex');
new Uint8Array(m.memory.buffer, m.digest(0), 32).set(actual);
new Uint8Array(m.memory.buffer, m.digest(1), 32).set(expected);
assert.deepEqual(actual, expected);
assert(m.render(0) && m.render(1));
assert(!m.render(2) && !m.render(3));
console.log('D11 WASM render passed');
