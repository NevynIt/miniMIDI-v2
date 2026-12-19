// Compare every delivered event and status on both builds, then check musical expectations.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const { spawnSync } = require('node:child_process');
const createSequencer = require('../build/engine.js');
const { Receiver, paths, score, call, bar, target, step, frames } = require('../examples/jump.js');
const trace = ['run,frame,tick,event,track,port,status,a,b,source,id,program,cc11,route,held_D3'];
const dir = 'build/r03';
const at = target * step;

function run(engine, name, path) {
  const commands = [...score, 'play', ...path];
  const native = spawnSync('build/replay', [], {
    input: commands.join('\n') + '\n', encoding: 'utf8', maxBuffer: 8 << 20,
  });
  assert.equal(native.status, 0, native.stderr);
  const responses = native.stdout.trim().split('\n').map(line => JSON.parse(line));
  assert.equal(responses.length, commands.length);
  const receiver = new Receiver();
  const events = [];
  function record(frame, tick, kind, data = Array(7).fill('')) {
    trace.push([name, frame, tick, kind, ...data, receiver.program, receiver.expression,
                receiver.route ? 'B' : 'A', receiver.held].join(','));
  }
  for (const [i, cmd] of commands.entries()) {
    const s = responses[i];
    const wasm = call(engine, cmd);
    // CLI snapshots also have editor data. The live WASM call omits those fields.
    s.stats.pop();
    wasm.stats.pop();
    for (const k in wasm) assert.deepEqual(s[k], wasm[k], name + ' ' + cmd + ' ' + k);
    assert.ok(s.result[0] < 2 && !s.stats[1] && !s.stats[2], cmd);
    if (cmd.startsWith('seek ')) {
      const prev = responses[i - 1];
      assert.deepEqual(s.out, []);
      assert.deepEqual(s.voices, prev.voices);
      assert.deepEqual(s.due, prev.due);
      assert.equal(s.time[0], prev.time[0]);
      record(...s.time.slice(0, 2), 'jump');
    }
    if (cmd === 'panic') {
      const prev = responses[i - 1];
      assert.equal(prev.voices.length, receiver.held);
      if (receiver.held) assert.equal(prev.voices[0][4], 50);
      record(...prev.time.slice(0, 2), 'panic');
      assert.ok(!s.voices.length && !s.due.length && !s.pending.length && !s.time[3]);
    }
    for (const row of s.out) {
      const kind = receiver.accept(row);
      record(row[0], row[1], kind, row.slice(2));
      if (cmd !== 'panic') events.push(row);
    }
  }
  assert.equal(receiver.held, 0);
  const landing = events.filter(o => o[1] === at && o[4] === 150 && o[5] === 69);
  const held = responses.at(-2).voices.length;
  console.log(`${name}: ${events.length} musical events, landing A4 ×${landing.length}, D3 ${held} → 0 on Panic`);
  return { events, landing, held, receiver };
}

async function check() {
  const engine = await createSequencer();
  const results = Object.fromEntries(Object.entries(paths).map(([k, path]) => [k, run(engine, k, path)]));
  const { straight, exact, between, backward, repeated } = results;
  const route = s => [s.receiver.program, s.receiver.expression, s.receiver.route, s.held];
  assert.deepEqual(route(straight), [1, 40, 1, 0]);
  assert.deepEqual(route(backward), route(straight));
  for (const test of [exact, between, repeated]) assert.deepEqual(route(test), [0, 112, 0, 1]);

  // Identical prefix. Only the late score rows move. Original gates and echoes keep their frames.
  const before = r => r.events.filter(o => o[0] < bar);
  const owned = r => r.events.filter(o => o[2] === 5).map(([f, , ...rest]) => [f, ...rest]);
  const after = r => r.events.filter(o => o[1] >= at && o[2] === 6);
  assert.deepEqual(before(exact), before(straight));
  assert.deepEqual(owned(exact), owned(straight));
  assert.deepEqual(owned(exact).map(o => o[0]), [84000, 102000, 102000, 120000]);
  assert.deepEqual(after(exact), after(straight).map(([f, ...o]) => [f - 7 * bar, ...o]));
  assert.equal(exact.events.filter(o => o[0] >= bar && o[1] < at).length, 0);
  assert.deepEqual(after(exact).slice(0, 2).map(o => [o[0], o[3], o[5]]), [[bar, 5, 1], [bar, 0, 69]]);
  assert.equal(between.landing.length, 0);
  // The skipped gated A4 never reserved a release. The next score message is F4.
  const first = after(between)[0];
  assert.deepEqual([first[0], first[4], first[5]], [bar + 2 * frames, 150, 65]);
  // Return across every state change to bar 2. The pluck stays on B, D stays off.
  const turn = 8 * bar + 4 * frames;
  assert.deepEqual(backward.events.filter(o => o[0] === turn).map(o => [o[1], o[4], o[5]]),
                   [[16 * step, 150, 64]]);
  assert.deepEqual(backward.landing.map(o => o[0]), [8 * bar, turn + 2 * frames]);
  assert.deepEqual(repeated.landing.map(o => o[0]), [bar, bar + 3 * frames, bar + 6 * frames]);
  for (const test of Object.values(results))
    assert.equal(test.events.filter(o => o[3] === 5).length, test === between ? 0 : 1);
  fs.mkdirSync(dir, {recursive: true});
  const csv = trace.join('\n') + '\n';
  fs.writeFileSync(dir + '/trace.csv', csv);
  if (process.argv.includes('--update')) fs.writeFileSync('fixtures/r03/trace.csv', csv);
  else assert.ok(csv === fs.readFileSync('fixtures/r03/trace.csv', 'utf8'), 'trace changed');
  console.log('R03 native and WASM agree, ' + (trace.length - 1) + ' trace rows');
}
check().catch(error => { console.error(error); process.exitCode = 1; });
