// Compare the actual native and WASM deliveries and every PCM word, before encoding.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {spawnSync, execFileSync} = require('node:child_process');
const os = require('node:os');
const {createHash} = require('node:crypto');
const {hz, frames, names, stride, fields, engine, bounce, pair, wave} = require('./print.js');
const root = 'build/r25/';
const wasm = engine(fs.readFileSync(root + 'print.wasm'));
const rawBytes = frames * 2 * stride;
const bytes = a => Buffer.from(a.buffer, a.byteOffset, a.byteLength);
const hash = a => createHash('sha256').update(bytes(a)).digest('hex');
const labels = ['A-Glass','B-Felt'];
const read = file => fs.readFileSync('r24/fixtures/' + file, 'utf8');
const json = x => JSON.stringify(x, null, 2) + '\n';
const record = process.argv.includes('--record');
const widths = [48,127,4096,1];
const blocks = [512,512,512,512,512];
const kinds = ['tempo','instrument','effect','routes','parameter'];
assert.equal(os.endianness(),'LE');
function table(file) {
  const lines = read(file).trim().split('\n');
  const columns = lines.shift().split(',');
  return lines.map(line => Object.fromEntries(line.split(',').map((x,i) => [columns[i],x])));
}
const take = table('take.csv');
const reference = table('trace.csv').filter(r => r.run === 'replay');
const start = JSON.parse(read('start.json'));
assert.equal(reference.length, 60);
assert.equal(start.lengthFrames, frames);
assert.equal(start.hz, hz);
assert.deepEqual(start.held.map(k => start.startFrame - k.onFrame), [96000,12000,4033]);

function evidence(name, content) {
  fs.writeFileSync(root + name, content);
  const target = 'r25/evidence/' + name;
  if (record) fs.writeFileSync(target, content);
  assert.equal(fs.readFileSync(target,'utf8'),content,'Changed ' + name);
}
function native(version, width) {
  const p = spawnSync(root + 'print',[version,width],{maxBuffer:32<<20});
  assert.equal(p.status,0,p.stderr.toString().slice(0,320));
  const [ms,size] = p.stderr.toString().trim().split(' ').map(Number);
  const {buffer,byteOffset,byteLength} = p.stdout;
  assert.equal(byteLength,rawBytes + fields.length * take.length * 4);
  return {ms,bytes:size, pcm:new Int16Array(buffer,byteOffset,rawBytes/2),
    trace:new Int32Array(buffer,byteOffset+rawBytes,fields.length*take.length)};
}
function deliveries(numbers, v) {
  assert.equal(numbers.length, reference.length * fields.length);
  const rows = reference.map((old,i) => {
    const source = take[i];
    const x = Object.fromEntries(fields.map((f,j) => [f,numbers[i * fields.length + j]]));
    const count = key => old[key] ? old[key].split('+').length : 0;
    assert.equal(x.id,+source.id);
    assert.equal(x.frame,+source.frame);
    assert.equal(x.frame + start.startFrame,+old.absoluteFrame);
    assert.equal(x.type,kinds.indexOf(source.kind));
    assert.equal(x.value,v && x.id===13 ? 10 : +source.value);
    assert.deepEqual([x.frame,x.id,x.source,x.slot,x.effect,x.group,x.pan,x.held,x.guestA,x.guestB],
      [+old.frame,+old.id,+old.source,v ? 10 : +old.slot1,+old.fx1,+old.group,
        +old.pan,count('held'),count('guestA'),count('guestB')]);
    return x;
  });
  assert.deepEqual(rows.slice(0,7).map(r=>r.ringing),[3,2,3,2,2,2,0]); // pedal holds both Ds
  assert.deepEqual(rows.filter(r=>r.frame===192000).map(r=>r.id),[12,13,14,15,16,17,18,19]);
  assert.deepEqual(rows.filter(r=>r.frame===249600).map(r=>r.id),[31,32,33]);
  assert.equal(rows[16].pcB,42);
  assert.equal(rows[22].pan,7638);
  assert.equal(rows.at(-1).ringing,1);
  return rows;
}
function compare(a,b,channels=2) {
  assert.equal(a.length,b.length);
  let first = -1, max = 0, count = 0, energy = 0;
  for (let i=0;i<a.length;i++) {
    const delta = Math.abs(a[i]-b[i]);
    if (delta) {
      if (first < 0) first = Math.floor(i/channels);
      max = Math.max(max,delta);
      energy += delta*delta;
      ++count;
    }
  }
  return {firstFrame:first,changedSamples:count,peakLSB:max,rmsLSB:+Math.sqrt(energy/a.length).toFixed(6)};
}
function exportFiles(pcm, dir) {
  const path = root + dir + '/';
  fs.mkdirSync(path,{recursive:true});
  for (let i=0;i<pcm.length;i+=stride) {
    for(let c=0;c<2;++c) {
      let sum = 0;
      for(let j=2;j<stride;j+=2) sum += pcm[i+c+j];
      if (sum !== pcm[i+c]) throw Error('Stem sum at ' + i/stride);
    }
  }
  const wav = names.map((name,i) => {
    const samples = pair(pcm,i);
    let peak = 0, first = -1, last = -1;
    for (let s=0; s<samples.length; ++s) {
      if (!samples[s]) continue;
      if (first < 0) first = s >> 1;
      last = s >> 1;
      peak = Math.max(peak,Math.abs(samples[s]));
    }
    assert.ok(peak > 0 && peak < 32767);
    const file = wave(samples);
    fs.writeFileSync(path+name+'.wav',file);
    return {name,first,last,peak,sha256:hash(file)};
  });
  assert.ok(wav[1].first < 240 && wav[1].last === 191999);
  assert.equal(wav[2].first,192000);
  assert.ok(wav[4].first >= 192000 + 21600);
  assert.equal(wav[5].first,168000);
  assert.equal(wav[0].last,frames-2);
  return wav;
}
function stats(ms) {
  const median = [...ms].sort((a,b)=>a-b)[Math.floor(ms.length/2)];
  return {ms:ms.map(t=>+t.toFixed(3)),medianMs:+median.toFixed(3),
    timesRealtime:+(frames*1000/hz/median).toFixed(1)};
}
function suite(driver,version) {
  const run = width => driver === 'native' ? native(version,width) : bounce(wasm,version,width);
  const warm = run(512);
  const events = deliveries(warm.trace,version);
  const times = [];
  for (const width of [...blocks,...widths]) {
    const result = run(width);
    if (width === 512) times.push(result.ms);
    assert.ok(bytes(result.trace).equals(bytes(warm.trace)),driver+' trace changed at '+width);
    assert.ok(bytes(result.pcm).equals(bytes(warm.pcm)),driver+' PCM changed at '+width);
  }
  const start = performance.now();
  const wav = exportFiles(warm.pcm,driver+'/'+labels[version]);
  const exportMs = +(performance.now()-start).toFixed(2);
  const time = {rendererBytes:warm.bytes,...stats(times),verifyAndWriteMs:exportMs};
  console.log(driver,labels[version],time.medianMs+' ms',time.timesRealtime+'×','peak',wav[0].peak);
  return {...warm,events,wav,time};
}
function testGuardrails() {
  assert.equal(wasm.start_print(2),0);
  assert.equal(wasm.start_print(0),frames);
  assert.equal(wasm.print_block(0),0);
  assert.equal(wasm.print_block(4097),0);
  assert.equal(wasm.print_trace(),0);
  assert.equal(wasm.print_rows(),0);
  assert.ok(wasm.print_block(6000-1-4096));
  assert.ok(wasm.print_block(4096));
  assert.equal(wasm.print_rows(),1);
  assert.ok(wasm.print_block(1));
  assert.equal(wasm.print_rows(),1); // [0,6000)
  assert.ok(wasm.print_block(1));
  assert.equal(wasm.print_rows(),3);
}
testGuardrails();
const report = {revision:'afterimage-1', hz, frames, stereoPairs:names.length,
  repeatBlocks:blocks.length,otherWidths:widths,outputs:{}};
const timing = {cpu:os.cpus()[0].model,arch:os.arch(),node:process.version,
  compiler:execFileSync(process.env.CXX || 'g++',['--version'],{encoding:'utf8'}).split('\n')[0],
  wasm:execFileSync('em++',['--version'],{encoding:'utf8'}).split('\n')[0].replace(/ \([0-9a-f]{40}\)$/, ''),
  width:512,seconds:frames/hz,versions:{}};
const passes = labels.map((label,v) => {
  const a = suite('native',v), b = suite('wasm',v);
  assert.deepEqual(a.events,b.events);
  const diff = compare(a.pcm,b.pcm,stride);
  assert.equal(diff.changedSamples,0,json(diff));
  assert.deepEqual(a.wav,b.wav);
  report.outputs[label] = {events:a.events.length,maxFrameError:0,nativeVsWasm:diff,wav:a.wav};
  timing.versions[label] = {native:a.time,wasm:b.time};
  return a;
});
const [a,b] = passes;
assert.equal(wasm.print_block(1),0);
const csv = [fields.join(',')+',valueB,slotB'];
a.events.forEach((row,i)=>{
  const edit = b.events[i];
  assert.deepEqual({...row,value:row.id===13?10:row.value,slot:10},edit);
  csv.push([...fields.map(k=>row[k]),edit.value,edit.slot].join(','));
});
evidence('events.csv', csv.join('\n')+'\n');
report.glassVsFelt = Object.fromEntries(names.map((name,i) => [name,
  compare(pair(a.pcm,i),pair(b.pcm,i))]));
const d = report.glassVsFelt;
assert.equal(d.mix.firstFrame,192000);
assert.equal(d['keys-b'].firstFrame,192000);
assert.ok(d.echo.firstFrame >= 213600);
for (const name of ['keys-a','room','bass','bell']) assert.equal(d[name].changedSamples,0);
evidence('comparison.json', json(report));
fs.writeFileSync(root+'timing.json',json(timing));
if (record) fs.writeFileSync('r25/evidence/timing.json',json(timing));
console.log('Native ↔ WASM · all 60 frames, states and 14 channels exact. Six stems sum to each mix.');
console.log('Glass ↔ Felt · first mix difference',d.mix.firstFrame,'· echo',d.echo.firstFrame);
