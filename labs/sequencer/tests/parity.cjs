// Feed exactly the same history through the two bindings. Check musical truth separately.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const { spawnSync } = require('node:child_process');
const createSequencer = require('../build/engine.js');
const rows = fs
  .readFileSync('fixtures/atlas-prism.csv', 'utf8')
  .trim()
  .split(/\r?\n/)
  .slice(1)
  .map((line) => line.split(','))
  .map(([frame, type, source, ch, k, v]) => [+frame, type === 'on' ? 144 : 128, +k, +v, +source]);

async function compare() {
  const core = await createSequencer();
  let snapshots = 0,
    events = 0;
  function replay(commands) {
    const native = spawnSync('build/replay', [], {
      input: commands.join('\n') + '\n',
      encoding: 'utf8',
      maxBuffer: 48 * 1024 * 1024,
    });
    assert.equal(native.status, 0, native.stderr);
    const lines = native.stdout.trim().split('\n');
    assert.equal(lines.length, commands.length);
    const out = [];
    for (let i = 0; i < lines.length; i++) {
      const arm = JSON.parse(lines[i]);
      const wasm = JSON.parse(core.ccall('run', 'string', ['string', 'number'], [commands[i], 1]));
      // A sink contains three host pointers. sizeof is specific to the target.
      assert.ok(wasm.stats.pop() < 80000 && arm.stats.pop() < 80000);
      assert.deepEqual(wasm, arm, commands[i]);
      snapshots++;
      events += wasm.out.length;
      out.push(...wasm.out);
    }
    return out;
  }
  const trace = replay([
    'load 0 42',
    'tempo 100000',
    'length 0 0 69120000 1',
    ...rows.map(([f, st, k, v, src]) => ['put', 0, 0, f * 100, 0, st, k, v, src].join(' ')),
    'play',
    'advance 691200',
  ]);
  assert.deepEqual(
    trace.map((o) => [o[0], ...o.slice(4, 8)]),
    rows
  );
  for (const song of [1, 2, 3, 4, 5]) {
    const setup = ['load ' + song + ' 1234', 'vary 5 1 124', 'play', 'request 1 0 1 1 0'];
    const a = replay([...setup, 'advance 252801']);
    const b = replay([
      ...setup,
      'advance 1',
      'advance 47',
      'advance 48',
      'advance 51',
      'advance 5760',
      'advance 246894',
    ]);
    assert.deepEqual(a, b);
  }
  const arp = replay([
    'load 0 70',
    'tempo 120000',
    'route 1',
    'play',
    'dub 3',
    'advance 230',
    'in 1 3 147 60 100 2',
    'in 1 3 147 64 100 2',
    'advance 20000',
    'in 1 3 131 64 0 2',
    'in 1 3 131 60 0 2',
    'advance 10000',
    'end',
    'advance 96000',
    'undo 3 0',
  ]);
  assert.deepEqual(
    arp.filter((e) => e[3] === 0).map((e) => [e[0] - 96000, ...e.slice(4, 8)]),
    arp.filter((e) => e[3] === 1).map((e) => [e[0], ...e.slice(4, 8)])
  );
  replay([
    'load 1 193',
    'play',
    'dub 4',
    'in 0 4 148 45 100 1',
    'advance 666',
    'in 0 4 132 45 0 1',
    'advance 140000',
    'in 0 4 180 74 40 1',
    'end',
    'request 0 0 1 1 0',
    'request 0 0 2 1 0',
    'undo 4 0',
    'mix 5 12 99 30 -1 2 0 0 3 440000',
    'advance 329299',
    'seek 20',
    'pause',
    'step',
    'play',
    'request 9 2 0 1 0 178 1 127 0',
    'one',
    'advance 4000',
    'stop',
    'advance 60000',
    'panic',
  ]);
  const pulses = (delta) => Array.from({ length: 32 }, () => ['in 4 0 248 0 0 0', 'advance ' + delta]).flat();
  replay([
    'load 2 478',
    'play',
    'dub 6',
    ...pulses(1000),
    'advance 9600',
    ...pulses(1250),
    'one',
    'stop',
    ...pulses(1200),
  ]);
  replay([
    'load 0 77',
    'free 4 0',
    'in 0 4 148 49 100 3',
    'advance 8000',
    'in 0 4 132 49 0 3',
    'advance 222400',
    'close',
    'advance 40000',
    'beats 4 0 8 0',
    'advance 410071',
    'request 7 4 0 1 0',
    'advance 100000',
  ]);
  replay([
    'load 0 1',
    ...Array.from({ length: 49 }, (_, i) => 'request 8 0 0 2 120 176 74 ' + i + ' 0'),
    'advance 130',
  ]);
  console.log(
    'Native/WASM matched',
    snapshots,
    'snapshots and',
    events,
    'ordered events including the complete Atlas reference'
  );
}
compare().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
