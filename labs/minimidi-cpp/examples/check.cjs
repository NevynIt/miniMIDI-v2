const assert = require('node:assert/strict');
require(process.cwd() + '/listen.js')().then(m => {
  const d = process.argv[2];
  const p = m._render(1, 0);
  assert(p > 0);
  if (d === 'D01') {
    const n = 92160;
    const samples = edit => {
      const start = m._render(3, edit) / 4;
      assert(start > 0);
      return m.HEAPF32.slice(start, start + 2*n);
    };
    const a = samples(0), b = samples(1);
    assert.equal(a.length, 2*n);
    assert(a.every(Number.isFinite) && b.every(Number.isFinite));
    assert.deepEqual(a.slice(0,n), b.slice(0,n));
    assert.notDeepEqual(a.slice(n), b.slice(n));
    assert.equal(m._render(0,0), 0);
  }
  console.log(d, 'WASM render passed');
});
