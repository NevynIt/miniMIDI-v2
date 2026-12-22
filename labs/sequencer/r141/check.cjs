const assert = require('node:assert/strict');
const fs = require('node:fs');
const createReel = require('../build/r141/reel.js');

(async () => {
  const wasm = await createReel();
  const lines = fs.readFileSync('r141/fixtures/report.csv', 'utf8').trim().split('\n').slice(1);
  let mode, turns = [], checked = 0;
  function get(dry) {
    const ptr = wasm._samples(dry) >>> 1;
    return wasm.HEAP16.slice(ptr, ptr + 384000);
  }
  for (const line of lines) {
    const [boards,cmd,gain,fault,kept,error] = line.split(',').map(Number);
    if (mode !== boards) {
      mode = boards;
      turns = [];
      wasm._resetReel(mode === 2);
    }
    assert.equal(wasm.UTF8ToString(wasm._runTurn(cmd,gain,fault)), line);
    if (error) {
      assert.equal(kept, turns.length);
      continue;
    }
    const tape = get(0);
    if (cmd === 1) {
      const dry = get(1), old = turns.at(-1);
      assert(dry.some((v,i) => i%2 && v !== dry[i-1]));
      if (kept > 1) {
        assert.equal(dry.findIndex(v => v !== 0) >> 1, 6000);
        for (let i=0; i<dry.length; i++) dry[i] += Math.trunc(old[i]*gain/10000);
      }
      turns.push(dry);
    }
    if (cmd === -1) turns.pop();
    assert.equal(turns.length, kept);
    assert.deepEqual(tape, turns.at(-1));
    checked++;
  }
  wasm._stopReel();
  console.log(`PASS ${lines.length} native/WASM rows, ${checked} complete stereo turns, every sample checked`);
})().catch(err => { console.error(err); process.exitCode = 1; });
