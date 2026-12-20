// From labs/sequencer after make native build/engine.js. --update refreshes the handoff.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {spawnSync} = require('node:child_process');
const createSequencer = require('../build/engine.js');
const {bindings, commands, paths, call, bar, beat, step, Rack} = require('./fixture.js');

function replay(engine, inputs, invalid = []) {
  const proc = spawnSync('build/replay', [], {
    input: inputs.join('\n') + '\n', encoding:'utf8', maxBuffer:16<<20
  });
  assert.equal(proc.status, 0, proc.stderr);
  const responses = proc.stdout.trim().split('\n').map(line => JSON.parse(line));
  assert.equal(responses.length, inputs.length);
  const rack = new Rack();
  for (const [i, cmd] of inputs.entries()) {
    const s = responses[i];
    const wasm = call(engine, cmd, 1);
    s.stats?.pop(); wasm.stats?.pop(); // The players' pointer sizes differ.
    assert.deepEqual(s, wasm, cmd.slice(0, 40));
    assert.equal(s.result[0] > 1, invalid.includes(i), cmd.slice(0, 40));
    if (s.hex) continue;
    assert.equal(s.stats[2], 0);
    assert.ok(!s.clipped);
    if (cmd.startsWith('seek ')) {
      const prev = responses[i-1];
      assert.deepEqual(s.out, []);
      assert.deepEqual(s.changes, []);
      assert.equal(s.time[0], prev.time[0]);
      assert.deepEqual(s.time.slice(2), prev.time.slice(2));
      assert.deepEqual(s.due, prev.due);
      assert.deepEqual(s.voices, prev.voices);
    }
    rack.ingest(cmd, s);
  }
  return {responses, events:rack.events, rack};
}
function fixture(file, bytes) {
  const path = 'r04/fixtures/' + file;
  if (process.argv.includes('--update')) fs.writeFileSync(path, bytes);
  assert.ok(fs.readFileSync(path).equals(Buffer.from(bytes)), path + ' changed');
}
function roundTrip(engine, score) {
  const {responses} = replay(engine, [...score, 'state', 'pack']);
  const before = responses.at(-2);
  const hex = responses.at(-1).hex;
  const [restored, saved] = replay(engine, ['unpack '+hex,'pack']).responses;
  for (const field of ['cues','span','rows','time','patterns','mix','passes','arp','scenes'])
    assert.deepEqual(restored[field], before[field], field);
  assert.equal(saved.hex, hex);
  return hex;
}
async function check() {
  const engine = await createSequencer();
  const hex = roundTrip(engine, commands);
  const load = 'unpack '+hex;
  const edited = roundTrip(engine, [load, 'uncue 3', 'cue 0 0 2 1 21',
    'cue 6 34560000 4 1 4000 11520000 -9000 3', 'edit 10 0 34560000 0 192 99 0 0',
    'erase 11', 'put 0 0 34560000 0 176 74 105 0']);
  assert.notEqual(hex, edited);
  const edit = replay(engine, ['unpack '+edited, ...paths.straight]).events;
  assert.equal(edit.find(e=>e.kind==='on' && e.a===72).pc, 99);
  assert.deepEqual(edit.filter(e=>e.kind==='parameter' && e.target===1).map(e=>e.pan),
                   [0,4000,-333,-4666,-9000]);
  const bad = ['unpack 00',load+'01',load.slice(0,-1),load.slice(0,-3)+'xx',
               'cue 6 34560000 4 1 0 11520000 10001 8','uncue 777'];
  const protectedEdits = replay(engine, ['unpack '+edited,...bad,'pack'],bad.map((_,i)=>i+1));
  assert.equal(protectedEdits.responses.at(-1).hex, edited);

  const cols = ['run','order','frame','offset48','tick','kind','id','target','value',
    'track','port','status','a','b','source','to','bpm','instrument','effect','group','bus','pan',
    'colour','pc','cc74','heldD3','bass','guestA','guestB'];
  const trace = [cols.join(',')];
  const runs = {};
  for (const [name, path] of Object.entries(paths)) {
    const result = replay(engine, [...commands,...path]);
    const {events} = result;
    assert.deepEqual(replay(engine,[load,...path]).events, events);
    runs[name] = events;
    for (const [order, e] of events.entries()) {
      const row = {...e, run:name, order, offset48:e.frame%48};
      trace.push(cols.map(k=>row[k]).join(','));
    }
    // A gate handed off before the jump, then its echo. Compare absolute time.
    assert.deepEqual(events.filter(e=>e.track===5).map(e=>[e.frame,e.port,e.kind]),
      [[84000,0,'on'],[102000,0,'off'],[102000,2,'on'],[120000,2,'off']]);
    console.log(name, events.length, 'rows including transport markers');
  }
  const {straight,jump} = runs;
  const downbeat = straight.filter(e=>e.frame===288000);
  const order = ['tempo','instrument','effect','routes','parameter','pc','cc','on'];
  assert.deepEqual(downbeat.map(e=>e.kind), order);
  assert.ok(downbeat.every(e=>e.tick===3*bar && e.bass===1));
  assert.equal(downbeat[3].pc,null); // A change of cable never generates a PC.
  assert.equal(downbeat[5].pc,42);
  assert.equal(downbeat[5].instrument,11); // Direct slot selection survives PC 42.
  assert.equal(downbeat[7].to,'slot1+guestB');
  assert.equal(straight.find(e=>e.kind==='off' && e.track===2).frame,345600);
  assert.equal(straight.at(-1).guestA,'57+60+64'); // Key-ups went to B, not A.
  const pan = straight.filter(e=>e.kind==='parameter' && e.target===1 && e.tick>0);
  assert.equal(pan.length,9);
  for (let k=0;k<pan.length;k++) {
    assert.equal(pan[k].pan, -8000+2000*k);
    assert.equal(pan[k].frame, 288000+14400*k);
  }
  const colour = straight.find(e=>e.kind==='parameter' && e.target===2);
  assert.deepEqual([colour.frame,colour.tick,colour.frame%48],[288124,3*bar+12345,28]);
  const arrival = events => {
    const a = events.filter(e=>e.kind==='on' && e.tick===8*bar);
    assert.equal(a.length,1);
    const [e] = a;
    return [e.frame,e.a,e.bpm,e.instrument,e.effect,e.bus,e.pan,e.pc,e.cc74,e.heldD3];
  };
  assert.deepEqual(arrival(straight),[864000,69,100000,11,21,'B',8000,42,96,0]);
  assert.deepEqual(arrival(jump),[96000,69,120000,10,20,'A',0,7,28,1]);
  assert.deepEqual(jump.slice(10).map(e=>e.kind),['on','off','on','off','off']);
  // Land on the change, then go back. Repeated landings are independent visits.
  const revisit = replay(engine,[load,'play','advance 96000','seek 48','advance 1',
                                 'seek 48','advance 1','seek 16','advance 1']).events;
  for (const f of [96000,96001])
    assert.deepEqual(revisit.filter(e=>e.frame===f && e.kind!=='jump').map(e=>e.kind),order);
  assert.equal(revisit.at(-1).instrument,11);
  const between = replay(engine,[load,'play','advance 96000','seek 48 1','advance 12001']).events;
  assert.deepEqual(between.filter(e=>e.kind==='parameter').map(e=>[e.frame,e.target,e.value]),
                   [[0,1,0],[96103,2,3500],[108000,1,-6000]]);
  assert.equal(between.at(-1).instrument,10);
  assert.equal(between.at(-1).bpm,120000);
  // A live edit to an actual destination must survive skipping the score changes.
  const live = new Rack();
  for (const e of jump) {
    if (e.kind==='jump') live.accept({kind:'parameter',target:1,value:-4321});
    live.accept(e);
  }
  assert.equal(live.state.pan,-4321);
  // At the next real lap the first rows are due again.
  const lap = replay(engine,[load,'play','advance 1324801']).events;
  assert.deepEqual(lap.filter(e=>e.frame===1324800).map(e=>e.kind), order);
  assert.equal(lap.at(-1).tick,12*bar);
  fixture('switch.txt', commands.join('\n')+'\n');
  fixture('switch.sqc', Buffer.from(hex, 'hex'));
  fixture('bindings.json',JSON.stringify({...bindings, paths},null,2)+'\n');
  fixture('trace.csv', trace.join('\n')+'\n');
  console.log('R04 native/WASM and reload match.',hex.length/2,'bytes.',trace.length-1,'trace rows.');
}
check().catch(err => {console.error(err); process.exitCode = 1;});
