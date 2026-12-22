import {readFileSync, writeFileSync} from 'node:fs'
import {crc32} from 'node:zlib'
import assert from 'node:assert/strict'
import {fields, readBlock, records, stride, hex, bar, stop, end} from './trace.mjs'

const dir = new URL('../build/r108/',import.meta.url)
const csv = name => readFileSync(new URL('input/labs/sequencer/r106/fixtures/'+name+'.csv',dir),'utf8')
  .trim().split(/\r?\n/).slice(1).map(s=>s.split(','))
const inputs = name => csv(name).map(([time,index,origin,...data])=>{
  assert.equal(origin,'Replay')
  return [time,index,...data,1].map(Number)
})
const score = inputs('score'), panic = score.slice(0,41).concat(inputs('panic'))
const delivered = csv('deliveries').map(row=>row.map(Number))
const reference = csv('bars'), states = csv('states')
const sums = {}, roll = [], bars = [], stress = [], packets = []
const peak = bytes => {
  let value = 0
  for (let i=0;i<bytes.length;i+=2) value = Math.max(value, Math.abs(bytes.readInt16LE(i)))
  return value
}
const checksum = bytes => hex(crc32(bytes))
const only = (rows, code) => rows.filter(r=>r[0]===code).map(r=>r.slice(1))

export function checkWidth(a,b) {
  // Compare identical sample instants. Width-specific intervals and variable
  // numbers of model USB paint calls do not move a musical edge.
  const data = take => records(take).filter(row => 'NGLW'.includes(row[0]))
  assert.deepEqual(data(a),data(b))
  for (const stream of ['mono','stereo']) assert.ok(a[stream].equals(b[stream]),'diagnostic '+stream)
  let common = 0
  for (let j=0;j<b.blocks.length;j+=stride) {
    const last = b.blocks.readUInt32LE(j+4)
    if (last%48) continue
    const i = (last/48-1)*stride
    assert.ok(a.blocks.subarray(i+8,i+stride).equals(b.blocks.subarray(j+8,j+stride)),
      'diagnostic state mismatch at frame '+last)
    common++
  }
  assert.ok(common>=end/192)
  return common
}

export function evidence(take, name, scenario, width, common) {
  const count = take.blocks.length / stride, rows = records(take)
  const gestures = only(rows,'G'), notes = only(rows,'N')
  const last = readBlock(take,count-1)
  const at = frame => readBlock(take,frame/48)
  const panicRun = scenario==='panic', lost = scenario==='loss', pressure = scenario==='pressure'
  const card = ['bank','late','answer'].includes(scenario)
  const id = card ? 'bf5ab681' : scenario==='synth' ? '00000000' : '3cc6d644'
  assert.equal(hex(last.bankId),id)
  assert.equal(last.last,end)
  assert.equal(last.held | last.down | last.samples | last.voices | last.scheduled | last.seqVoices,0)
  assert.deepEqual(only(rows,'T'),[[0,0,0,0,0]]) // limited, rails, late, music drops, conflicts
  assert.ok(!take.stereo.subarray((panicRun ? 672096 : stop)*4).some(Boolean))
  assert.ok(!take.mono.subarray((panicRun ? 672096 : stop)*2).some(Boolean))
  assert.deepEqual([last.drops,last.stale,last.refused,last.blocked],
    [pressure?1:0,pressure?16:lost?1:0,lost||pressure?1:0,panicRun?11:0])
  if (!lost && !pressure) {
    const original = gestures.filter(r => r[0]<end && r[2]===25)
    if (scenario==='answer') original.forEach((g,i)=>{g[1]=i}) // Guest has its own events
    assert.deepEqual(original,panicRun ? panic : score)
    if (panicRun) {
      const expected = delivered.filter(r => r[0]<672096)
      if (name==='stock') expected.push([676980,169,1,5,129,43,0],[676980,170,2,6,130,69,0],[716400,171,3,7,131,55,0])
      assert.deepEqual(notes,expected)
      assert.deepEqual(gestures.slice(-2).map(r=>r.slice(3)),[[1,144,91,127,1],[1,128,91,0,1]])
    } else {
      const regular = notes.filter(r => r[3]!==1).map((r,i)=>[r[0],i,...r.slice(2)])
      assert.deepEqual(regular,delivered)
    }
  }
  if (scenario==='late') assert.deepEqual(only(rows,'W'),[[671952,4,2,0]])
  if (scenario==='answer') {
    assert.deepEqual(only(rows,'W'),[[671904,0,2,2]])
    assert.deepEqual(notes.filter(r=>r[3]===1).map(([f,,...data])=>[f,...data]),
      [[690000,3,1,144,74,80],[714000,3,1,128,74,0],[738000,3,1,144,84,60],[762000,3,1,128,84,0]])
  }
  if (lost || pressure) {
    assert.ok(!notes.some(r=>r[5]===75))
    if (lost) assert.deepEqual(only(rows,'R'),[[width===48?672432:672448,55]])
  }
  const key = [name,scenario,width].join('/')
  sums[key] = Object.fromEntries(Object.entries(take).map(([k,v])=>[k,checksum(v)]))
  roll.push([name,scenario,width,count,common,gestures.filter(g=>g[0]<end).length,
    notes.length,only(rows,'L').length,...Object.values(sums[key]),'match'])
  if (width!==48) return

  assert.equal(count,16500)
  assert.equal(last.steals,card ? 1 : 0)
  if (card) assert.deepEqual([at(671952).steals,at(672000).steals],[0,1])
  // Fixtures from the independently published Sequencer run. Check the full
  // flash state vector, including all 55 lamp packets' CRC and both owner masks.
  if (scenario==='flash') for (const row of states) {
    const frame = +row[0], b = at(frame)
    assert.deepEqual([row[0],...fields.slice(2,16).map(k=>String(b[k])),hex(b.lamps)],row,'state '+frame)
  }
  const labels = only(rows,'L')
  if (name==='stock' && scenario==='flash') packets.push(...labels)
  const packet = Buffer.alloc(55*4)
  let change = 0, lampCRC = 0
  for (let f=0;f<end;f+=48) {
    const i = (f/48)*stride
    assert.equal(take.blocks.readUInt32LE(i),f)
    assert.equal(take.blocks.readUInt32LE(i+4),f+48)
    assert.equal(take.blocks.readUInt32LE(i+20*4),last.bankId)
    while (labels[change]?.[0]===f) {
      const [,slot,...bytes] = labels[change++]
      assert.equal(bytes[0],25)
      packet.set(bytes,slot*4)
      lampCRC = crc32(packet)
    }
    assert.equal(take.blocks.readUInt32LE(i+16*4),lampCRC)
    if (panicRun && f>=672096) {
      const b = at(f)
      assert.equal(b.panic,1)
      assert.equal(b.held | b.down | b.playing | b.samples | b.voices | b.pedal | b.keySession | b.panelSession,0)
    }
    if (!panicRun && !lost && !pressure && f>=666000 && f<756000) assert.equal(at(f).liveKeys,4)
  }
  assert.equal(change,labels.length)
  if (panicRun) {
    const n = name==='stock' ? 4 : 0
    assert.deepEqual([at(672096).scheduled,at(672096).seqVoices,only(rows,'Q').length],[n,n,n])
    assert.equal(at(716400).seqVoices,0)
  }
  if (lost || pressure) {
    const f = at(672096)
    assert.deepEqual([f.liveKeys,f.pedal,f.held,f.keySession],[0,0,pressure?0xe2:0xe0,0])
    assert.equal(at(672144).keySession,lost?49:41)
    assert.ok(at(672144).held & (1<<6))
    assert.equal(at(678000).liveKeys,1)
    assert.equal(at(684048).liveKeys,0)
    assert.deepEqual(notes.filter(r=>r[0]<672096),delivered.filter(r=>r[0]<672096))
  }
  if (!panicRun && !lost && !pressure) {
    assert.equal(at(384000).enabled,252)
    assert.equal(at(576000).enabled,255)
    assert.equal(at(756000).liveKeys,0)
    assert.equal(last.sdHits+last.flashHits,scenario==='synth'?0:74)
  }
  if (name==='stock' || panicRun) {
    for (const frame of [0,48,192000,384000,576000,666000,672048,672096,672144,672288,
                          676944,678000,684048,716400,719040,756000,768000]) {
      const b=at(frame)
      stress.push([name,scenario,frame,hex(b.lamps),hex(b.down),hex(b.held),b.liveKeys,b.pedal,b.samples,
        b.keySession,b.panelSession,b.guestSession,b.panic,b.scheduled,b.seqVoices,b.drops,b.stale,b.refused,b.blocked])
    }
  }
  for (let i=0;i<=8;i++) {
    const number = i===8?'all':String(i+1), begin=i===8?0:i*bar, finish=i===8?stop:begin+bar
    const pcm = take.mono.subarray(begin*2,finish*2), lr = take.stereo.subarray(begin*4,finish*4)
    const actual = [peak(lr),checksum(lr),peak(pcm),checksum(pcm)]
    const oracle = reference.find(r=>r[0]===scenario && r[1]===number)
    if (oracle) assert.deepEqual(actual.map(String),[oracle[6],oracle[7],oracle[10],oracle[11]],key+' bar '+number)
    const b = at(finish-48), first = at(begin)
    if (name==='stock' || panicRun) bars.push([name,scenario,number,begin,finish,id,...actual,
      b.flashHits+b.sdHits - (begin ? at(begin-48).flashHits+at(begin-48).sdHits : 0),
      b.steals - (begin ? at(begin-48).steals : 0),
      notes.filter(r=>r[0]>=begin && r[0]<finish).length,hex(first.lamps),hex(first.held)])
  }
}

export function saveEvidence() {
  const save = (name,header,rows) => writeFileSync(new URL(name+'.csv',dir),
    header+'\n'+rows.map(row=>row.join(',')).join('\n')+'\n')
  save('lamps','block_frame,index,cin_cable,status,note,value',packets)
  save('runs','player,case,width,blocks,common_ends,inputs,deliveries,lamp_packets,state_crc,trace_crc,stereo_crc,mono_crc,native_vs_wasm',roll)
  save('bars','player,case,bar,start,end,bank_crc,stereo_peak,stereo_crc,mono_peak,mono_crc,hits,steals,deliveries,start_lamps,start_held',bars)
  save('checkpoints','player,case,frame,lamps,down,held,live,pedal,samples,keys_session,panel_session,guest_session,panic,scheduled,seq_voices,drop,stale,refused,blocked',stress)
  writeFileSync(new URL('native.json',dir),JSON.stringify(sums)+'\n')
}
