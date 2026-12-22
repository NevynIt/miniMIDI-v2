// Compare the actual Live sink messages with a separate musical expectation.
// Node 22. Output bytes are interleaved little-endian PCM16 followed by R97 mono.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const { execFileSync } = require('node:child_process');
const { crc32 } = require('node:zlib');
const path = require('node:path');
const out = path.resolve('build/r106');
const bar = 96000, stop = 768000, end = stop + 24000, panic = 672096;
const crc = b => crc32(b).toString(16).padStart(8, '0');
const csv = (header, rows) => header + '\n' + rows.map(row => row.join(',') + '\n').join('');
const clip = [[0, 62, 32], [5, 65, 64], [16, 69, 96], [23, 72, 127]];

function expected() {
  const sink = [];
  function note(f, track, key, vel, gate, src = 4 + track) {
    sink.push([f, track, src, 144 + track, key, vel]);
    if (gate) sink.push([f + gate, track, src, 128 + track, key, 0]);
  }
  // Focused keys and CC64 enter before scheduled events. Live sends pedal
  // to each direct strip in addition to the ordinary Keys -> Reed cable.
  for (const [k, key, vel] of clip) note(6000 * k + 48, 2, key, vel, 6000, 14);
  for (const [i, [, key]] of clip.entries()) note(666000, 2, key, 68 + 4*i, 18048, 14);
  for (const [f, v] of [[672048, 127], [756000, 0]]) {
    for (let t = 0; t < 8; ++t) sink.push([f, t, t+12, 176, 64, v]);
    sink.push([f, 2, 0, 176, 64, v]);
  }
  for (let b = 0; b < 8; ++b) {
    const f = b * bar, root = b % 2 ? 43 : 38;
    if (b !== 4 && b !== 5) {
      // Factory A, two downbeat hits at the first sixteenth of each bar.
      for (const [k, n, v] of [[0,60,115],[0,62,55],[2,62,55],[4,61,115],[6,63,85],
                                [8,60,115],[10,62,55],[12,61,115],[14,62,55]])
        note(f + 6000*k, 0, n, v, 0);
      for (const k of [0,3,7,10,12]) note(f + 6000*k, 1, root + (k === 10 ? 7 : 0), 102, 4980);
    }
    note(f, 3, root+12, 79, 44400);
    note(f+48000, 3, root+19, 79, 44400);
    if (b >= 2 && b % 2 === 0)
      for (const [k, key, vel] of clip) note(f + 6000*k, 2, key, vel, 4980);
  }
  return sink.sort((a,b) => a[0]-b[0] || a[1]-b[1]);
}

function decode(text, bytes) {
  const rows = text.trim().split('\n').map(s => s.split(','));
  const read = tag => rows.filter(r => r[0] === tag).map(r =>
    r.slice(1).map((s, i) => tag === 'S' && i === 15 ? s : Number(s)));
  const state = read('S');
  return {
    bytes, text, controls: read('G'), deliveries: read('N'), cells: read('C'),
    state, at: frame => state.find(s => s[0] === frame), summary: read('T')[0],
    fault: read('X'), steals: read('V'),
    stereo: bytes.subarray(0, 4*end), mono: bytes.subarray(4*end),
  };
}
function equalBytes(a, b, label) {
  if (a.equals(b)) return;
  const i = a.findIndex((v,i) => v !== b[i]);
  throw new Error(label + ' first differing byte ' + i + ', ' +
    (i < 4*end ? 'stereo frame ' + (i>>2) : 'fold frame ' + ((i-4*end)>>1)));
}
function signal(b, start, until, channels = 2) {
  let first = -1, last = -1, peak = 0;
  const part = b.subarray(start*channels*2, until*channels*2);
  for (let i=0; i<part.length; i+=2) {
    const v = Math.abs(part.readInt16LE(i));
    if (v === 0) continue;
    last = start + Math.floor(i / (2*channels));
    if (first < 0) first = last;
    peak = Math.max(peak, v);
  }
  return [first,last,peak,crc(part)];
}

async function test(profile) {
  const dir = path.join(out, profile);
  const mod = await require(path.join(dir, 'live.js'))();
  // [D4 input frame, actual attack frame, direct (14) or clip (6)].
  const grid = [[0,0,14],[0,0,6],[0,192000,6],[48,48,14],[48,192000,6],
                [2976,2976,14],[2976,192000,6],[3024,3024,14],[3024,6000,6],[3024,198000,6]];
  const observed = execFileSync(path.join(dir,'run'), ['grid'], {encoding:'utf8'});
  assert.equal(observed,mod.UTF8ToString(mod._gridProbe()));
  if (process.argv.includes('--sanitize'))
    assert.equal(observed,execFileSync(path.join(dir,'sanitize'), ['grid'], {encoding:'utf8'}));
  assert.deepEqual(observed.trim().split('\n').map(line=>line.split(',').map(Number)),grid);
  console.log(profile + ' D4 at frame 0 doubled. +48 and +2976 single. +3024 records on step 2.');
  function run(pass, width = 48) {
    const raw = path.join(dir,'last.pcm');
    const params = [String(pass),String(width),raw];
    const text = execFileSync(path.join(dir,'run'), params, {encoding:'utf8'});
    const bytes = fs.readFileSync(raw);
    assert.equal(bytes.length, 6*end);
    const label = [profile,pass,width].join('/');
    if (process.argv.includes('--sanitize')) {
      assert.equal(execFileSync(path.join(dir,'sanitize'), params, {encoding:'utf8'}), text, label);
      equalBytes(bytes, fs.readFileSync(raw), label + ' sanitized');
    }
    const compare = () => {
      const report = mod.UTF8ToString(mod._rehearse(pass,width));
      assert.equal(text, report, label);
      const heap = mod.HEAP16.buffer;
      equalBytes(bytes.subarray(0,4*end), Buffer.from(heap,mod._samples(),4*end),label);
      equalBytes(bytes.subarray(4*end), Buffer.from(heap,mod._folded(),2*end),label + ' mono');
    };
    compare();
    if (pass === 0) compare();
    fs.unlinkSync(raw);
    return decode(text,bytes);
  }
  const takes = Array.from({length:8}, (_,i) => run(i));
  const [mix,rhythm,reed,cutTail,backTail,fault,synth,reference] = takes;
  const manual = run(8);
  assert.deepEqual(manual.deliveries, mix.deliveries);
  assert.deepEqual(manual.cells, mix.cells);
  assert.deepEqual(manual.state, mix.state);
  equalBytes(manual.bytes,mix.bytes,'manual blank clip setup');
  assert.equal(manual.summary[2] - mix.summary[2], 2); // setup-only downbeat
  const wide = run(0,64);
  assert.deepEqual(wide.deliveries,mix.deliveries);
  assert.deepEqual(wide.controls,mix.controls);
  equalBytes(wide.bytes,mix.bytes,'64-frame control');
  assert.deepEqual(mix.deliveries, expected());
  assert.equal(mix.controls.length,48);
  for (const [i,[f,seq]] of mix.controls.entries()) {
    assert.equal(seq, i);
    assert.equal(f%48, 0);
    if (i) assert(f>=mix.controls[i-1][0]);
  }
  for (const take of takes) {
    assert.deepEqual(take.cells,clip);
    assert.equal(signal(take.stereo,stop,end)[2],0);
    assert.equal(signal(take.mono,stop,end,1)[2],0);
    assert(signal(take.stereo,0,stop)[2] < 32767);
    assert.deepEqual(take.summary.slice(6), [0,0]); // late and dropped
  }
  for (const take of [mix,synth,reference]) {
    assert.deepEqual(take.deliveries,mix.deliveries);
    assert.deepEqual(take.controls,mix.controls);
    assert.deepEqual(take.state.map(s=>s.slice(0,11).concat(s.slice(12))),
                     mix.state.map(s=>s.slice(0,11).concat(s.slice(12))));
  }
  assert.deepEqual(mix.summary,[25,48,74,0,0,0,0,0]);
  assert.deepEqual(synth.summary,[25,48,0,0,0,0,0,0]);
  assert.deepEqual(reference.summary,[25,48,0,74,1,0,0,0]);
  assert.deepEqual(reference.steals,[[672000,1]]);
  assert.equal(mix.at(0)[2],1);
  assert.equal(mix.at(168000)[2],0);
  assert.equal(mix.at(198000)[12],32);
  assert.equal(mix.at(354000)[12],116);
  for (const [f,enabled,pending,lamps] of [[383952,255,3,2],[384000,252,0,0],
                                          [575952,252,3,2],[576000,255,0,1],[768000,255,0,0]]) {
    assert.deepEqual(mix.at(f).slice(4,6),[enabled,pending]);
    assert.deepEqual(mix.at(f).slice(13,15),[lamps,lamps]);
  }
  // Simultaneous A4, then C5. Releasing the clip cannot release the live chord.
  assert.equal(mix.at(672000)[7] & 0x4040,0x4040);
  assert.equal(mix.at(678000)[7] & 0x4040,0x4000);
  assert.deepEqual(mix.at(684048).slice(8,10),[0,1]);
  assert.equal(mix.at(714000)[7] & 0x4040,0x4040);
  assert.equal(mix.at(719040)[7],0x4000);
  assert.equal(mix.at(756000)[7] & 0x4000,0);
  assert.deepEqual(mix.at(stop).slice(6,12),[0,0,0,0,0,0]);
  assert.deepEqual(signal(rhythm.stereo,384000,576000).slice(0,3),[-1,-1,0]);
  assert.equal(signal(rhythm.stereo,576000,stop)[0],576000);
  assert.equal(signal(reed.stereo,0,stop)[0],50);
  for (const [t,f] of [[cutTail,384000],[backTail,576000]]) {
    equalBytes(mix.stereo.subarray(0,4*f),t.stereo.subarray(0,4*f),'before tail probe');
    assert.deepEqual(signal(t.stereo,f,stop).slice(0,3),[f,f+49705,864]);
  }
  equalBytes(mix.stereo.subarray(0,4*panic),fault.stereo.subarray(0,4*panic),'before Panic');
  assert.equal(signal(fault.stereo,panic,end)[2],0);
  assert.equal(fault.summary[5],11);
  assert.deepEqual(fault.deliveries.filter(e=>e[0]>=panic),
                   [[676980,1,5,129,43,0],[676980,2,6,130,69,0],[716400,3,7,131,55,0]]);
  for (const s of fault.state.filter(s=>s[0]>=panic)) {
    assert.deepEqual(s.slice(1,4),[0,0,1]);
    assert(s.slice(6,12).every(n=>n===0));
  }
  console.log(profile + ' native / WASM matched 8 passes, manual setup and the split 64-frame diagnostic.');
  return takes;
}

function fixtures(takes) {
  const [mix,rhythm,reed,cutTail,backTail,fault,synth,reference] = takes;
  const files = {};
  const name = ['flash','rhythm','reed','break_tail','return_tail','panic','synth','bank'];
  const score = 'frame,sequence,origin,session,cable,status,data1,data2';
  files['score.csv'] = csv(score, mix.controls.map(([f,i,...m])=>[f,i,'Replay',25,...m]));
  files['panic.csv'] = csv(score, fault.fault.map(([f,...m],i)=>[f,41+i,'Replay',25,...m]));
  files['clip.csv'] = csv('step0,key,velocity',mix.cells);
  files['deliveries.csv'] = csv('frame,sequence,track,source,status,data1,data2',
    mix.deliveries.map(([f,...m],i)=>[f,i,...m]));
  files['states.csv'] = csv('block_frame,playing,recording,panic,enabled,pending,down,held,keys,pedal,voices,samples,tone,kit_lamp,bass_lamp,lamps_crc32',
    mix.state);
  files['bars.csv'] = csv('pass,bar,begin,end,stereo_first,stereo_last,stereo_peak,stereo_crc32,mono_first,mono_last,mono_peak,mono_crc32',
    takes.flatMap((t,i) => Array.from({length:9},(_,j)=>{
      const start = j===8 ? 0 : j*bar, until = j===8 ? stop : start+bar;
      return [name[i],j===8?'all':j+1,start,until,...signal(t.stereo,start,until),...signal(t.mono,start,until,1)];
    })));
  const edges = [
    ['rhythm_before',rhythm,0,384000],['rhythm_break',rhythm,384000,576000],
    ['rhythm_back',rhythm,576000,stop],['break_tail',cutTail,384000,576000],
    ['return_tail',backTail,576000,stop],['reed_in',reed,0,192000],
    ['reed_repeat',reed,192000,384000],['after_stop',mix,stop,end],
    ['after_panic',fault,panic,end],
  ];
  files['edges.csv'] = csv('probe,begin,end,first_nonzero,last_nonzero,peak,stereo_crc32',
    edges.map(([id,t,a,b])=>[id,a,b,...signal(t.stereo,a,b)]));
  for (const [key,data] of Object.entries(files)) {
    const f='r106/fixtures/'+key;
    if (process.argv.includes('--update')) fs.writeFileSync(f,data);
    else assert.equal(fs.readFileSync(f,'utf8'),data,'stale fixture '+key);
  }
  console.log(mix.controls.length+' gestures / '+mix.deliveries.length+' deliveries / 4 recorded steps');
  for(const t of [mix,synth,reference]) console.log(t.summary.slice(2,5).join('/')+' flash/bank/steals, stereo '+signal(t.stereo,0,stop).join('/')+', mono '+signal(t.mono,0,stop,1).join('/'));
  console.log(files['edges.csv'].trim());
}
(async()=>{
  const base=await test('r101'), fast=await test('r105');
  base.forEach((take,i)=>{
    equalBytes(take.bytes,fast[i].bytes,'R101 versus R105 pass '+i);
    assert.equal(take.text,fast[i].text);
  });
  fixtures(fast);
})().catch(err=>{ console.error(err); process.exitCode=1; });
