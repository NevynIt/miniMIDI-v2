const assert = require('node:assert/strict');
const fs = require('node:fs');
const { framePlan, balanceFrame } = require('node:vm').runInNewContext(
  fs.readFileSync(__dirname + '/allocate.js', 'utf8') + '\n;({framePlan, balanceFrame})'
);

let tests = 0;
function check(counts, gap) {
  ++tests;
  const plan = framePlan(counts, gap);
  const writers = 1 + counts.slice(1).filter(Boolean).length;
  const switches = writers > 1 ? writers : 0;
  assert.equal(plan.changes, switches);
  const cost = gap * switches + (1 + counts.reduce((x, y) => x + y, 0)) * 16;
  assert.equal(plan.spare, 256 - cost);
  if (cost > 256) return assert.equal(plan.spans.length, 0);
  let at = 0, last = 0, changes = 0;
  const seen = Array(counts.length).fill(0);
  for (const s of plan.spans) {
    assert.equal(s.pos, at);
    if (s.kind === 'audio') {
      assert.equal(s.width, 16);
      ++seen[s.board];
      if (s.board !== last) {
        assert(s.board > last);
        ++changes;
        last = s.board;
      }
    }
    at += s.width;
  }
  assert.equal(at, 256);
  assert.equal(changes + Number(last !== 0), switches);
  assert.equal(plan.spans[0].kind, 'sync');
  assert.equal(plan.spans.filter(s => s.kind === 'gap').length, gap ? switches : 0);
  if (switches && gap) assert.equal(plan.spans.at(-1).kind, 'gap');
  assert.equal(seen.join(), counts.join());
}

for (let g = 0; g <= 16; ++g) {
  for (let boards = 1; boards <= 16; ++boards) {
    const counts = balanceFrame(boards, g);
    check(counts, g);
    const plan = framePlan(counts, g);
    assert(plan.spare >= 0 && plan.spare < 16);
    assert.equal(plan.audio, plan.capacity);
  }
  for (let n = 0; n < 4096; ++n) check([n >> 8, (n >> 4) & 15, n & 15], g);
}
console.log(tests, 'patch maps checked');
