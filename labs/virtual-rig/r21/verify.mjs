import assert from 'node:assert/strict'
import { readFileSync, writeFileSync } from 'node:fs'
import { gunzipSync } from 'node:zlib'
import { execFileSync } from 'node:child_process'
import { simulate, compare, evidence, fingerprint, slots, frames, faults, profiles, storeTrace } from './model.mjs'
import { phrase } from '../web/three/phrase.js'
import { valid, compatible } from '../web/three/ports.js'

const out = '../build/r21/'
const inputs = JSON.parse(readFileSync(out+'inputs.json'))
const module = new WebAssembly.Module(readFileSync(out+'peer.wasm'))
assert.deepEqual(WebAssembly.Module.imports(module), [])
const results = {cases:[], profiles:[], led:inputs.led}
const arrivals = ['score,lead,fault,slot,frame,order,status,key,velocity,applied,dry_tag_slot,wet_tag_slot']
const execute = (program, args) => execFileSync(out+program,args.map(String),{maxBuffer:3000000})
const bytes = a => Buffer.from(a.buffer,a.byteOffset,a.byteLength)

async function run(opts, base) {
  const r = simulate(module,opts)
  const {lead,fault,tabs,queue,block,pcm,mix,boards} = r
  const native = execute('native',[lead,faults.indexOf(fault),Number(tabs),...queue,block])
  assert.equal(native.length,2400000)
  assert(bytes(pcm).equals(native.subarray(0,pcm.byteLength)), 'native and WASM taps')
  assert(bytes(mix).equals(native.subarray(pcm.byteLength)), 'native and WASM output')
  const s = compare(r,base || r)
  const physical = await evidence(r, inputs)
  if (physical) assert(physical.match)
  if (!queue.some(Boolean) && !block) {
    for (const row of (base||r).played) {
      const [k,,order]=row
      const found = r.played.find(other=>other[0]===k && other[2]===order)
      if (found) assert.deepEqual(found,row)
      arrivals.push([tabs?'R10':'R02',lead,fault,...row,Number(!!found),...r.receipts.map(link=>link[k])].join(','))
    }
  }
  const {peaks,touched,...metrics} = s
  results.cases.push({lead,fault,tabs,queue,block,physical,metrics,
    boards:boards.map(b=>[b.faults,b.misses,b.held.at(-1),b.peakJob,b.peakLag]),
    transport:await fingerprint(pcm),selected:await fingerprint(mix)})
  return [r,s]
}

function trace(name, r, s, clean) {
  const data = gunzipSync(readFileSync('../../audio-buffers/docs/results/'+name+'.csv.gz'))
  const rows = data.toString().trim().split(/\r?\n/).slice(1)
  assert.equal(rows.length,slots)
  for (let k=0;k<slots;k++) {
    const tag = j=>r.pcm[(k*frames+j)*4+3]
    let same = 1
    for (let j=0;j<frames;j++) if (tag(j)!==clean.pcm[(k*frames+j)*4+3]) same=0
    const observed = [k,k*frames,tag(2)-1,tag(3)-1,tag(4)>>4,tag(4)&15,tag(5)>>4,tag(5)&15,
                      tag(6),tag(7),s.peaks[0][k],s.peaks[1][k],s.peaks[2][k],same]
    assert.equal(observed.join(','),rows[k],name+' slot '+k)
  }
  console.log(name, 'all 7,500 rows × 14 fields matched')
}

let total=0, baseline
for (const lead of [1,2,3]) {
  const [clean] = await run({lead})
  if (lead===2) baseline=clean
  const [slow] = await run({lead,fault:'slow'},clean)
  for (const r of [clean,slow]) {
    const stress = r === slow
    const s = compare(r,clean)
    const takes = inputs.takes.filter(t=>t.lead===lead && t.slow===stress)
    assert.equal(takes.length,stress?3:4)
    for (const t of takes) {
      assert.equal(r.boards[1].misses,t.misses)
      assert.deepEqual([s.onset[0]-19200,s.onset[2]-19200],t.delays)
      total++
    }
    assert.equal(s.onset[3]-s.onset[1],12000)
    assert.deepEqual(r.played,inputs.score)
    for (const [k] of inputs.score) {
      const dropped = stress && lead === 1 && k%120 === 60
      for (let i=0;i<2;i++) assert.equal(r.receipts[i][k],dropped ? -1 : k+r.hop*(i+1))
    }
    assert.deepEqual(r.played.filter(row=>row[0]===3225).map(row=>row[3]),[128,144])
    assert.equal(r.boards[1].held.at(-1),0)
    assert(bytes(r.pcm).equals(execute('reference',stress?[lead,'--stress']:[lead])))
    if (!stress && lead===2) trace('base2',r,s,clean)
    if (stress && lead===1) {
      trace('load1',r,s,clean)
      assert.deepEqual(s.differences,[731,731,1457,70,1457])
      assert.equal(s.changed,2204)
      assert.deepEqual(s.first.slice(0,3),[21184,21248,21248])
      assert.deepEqual(s.missing,[4,4])
      assert.deepEqual(r.boards.map(b=>b.faults),[62,0,62])
      assert.equal(r.feedback.length,41)
    } else assert.equal(s.changed,0)
  }
}
assert.equal(total,21)
console.log(total,'retained hardware digests, six native references and 48 ordered events matched')
const [c,cs] = await run({fault:'restartC'},baseline)
const loss = inputs.loss
assert.equal(c.grant,1620)
assert.equal(c.events.find(e=>e[0]===c.grant && e[2]==='Epoch grant')[3],'Accepted')
assert.deepEqual([c.boards[0].faults,c.cut,c.back,c.wet,cs.fresh,cs.differences[4],cs.zeros],
                 [loss.missing,loss.cut,loss.back,loss.wet,loss.repeat,loss.changed,loss.zeros])
assert.deepEqual(c.boards.map(b=>b.starts),[1,1,2])
for (let k=0;k<slots;k++) {
  assert.equal(c.epoch[k],k<c.cut?1:k<c.back?0:2)
  assert.equal(c.direct[k],Number(k>=c.cut && k<c.wet))
}
for (let i=0;i<c.mix.length;i++) {
  const channel=i>=c.cut*frames && i<loss.repeat ? 1 : 2
  assert.equal(c.mix[i],baseline.pcm[i*4+channel], 'independent dry/wet splice at '+i)
}
assert.deepEqual([cs.longest,cs.start],[6527,54849])
assert.deepEqual(c.played,inputs.score)
const [stale] = await run({fault:'stale'},baseline)
assert.equal(stale.boards[0].faults,6100)
assert.equal(stale.events.find(e=>e[0]===stale.grant && e[2]==='Epoch grant')[3],'Rejected or absent')
assert(stale.direct.subarray(c.cut).every(Boolean))
const [b,bs] = await run({fault:'restartB'},baseline)
assert.deepEqual([bs.attacks,bs.releases,bs.differences[4],bs.longest],[23,23,16920,4480])
assert.deepEqual(b.played,inputs.score.filter(row=>![1490,1537].includes(row[0])))
assert.deepEqual(b.boards.map(board=>board.starts),[1,2,1])
assert.equal(b.boards[1].held[c.cut],0)
assert.equal(b.played.find(row=>row[0]>=c.back && row[3]===144)[0],1912)
const [drop,ds] = await run({fault:'drop'},baseline)
assert.equal(drop.boards[1].held[1490],1)
assert.equal(baseline.boards[1].held[1490],0)
assert.deepEqual([ds.attacks,ds.releases,ds.differences[4],ds.differences[3]],[24,23,0,3848])
console.log('R23 window, all 240,000 selected samples, stale grant, missing synth and dropped release passed')

const [tabs] = await run({tabs:true})
const replay = inputs.router.trace
for (const [, ,from,to,midi] of replay) assert(compatible(from,to) && valid(from,midi))
assert.deepEqual(tabs.played.map(([k,,, ...bytes])=>[k,...bytes]),
                 phrase.map(e=>[600+e.offset*48/frames,...e.bytes]))
assert.deepEqual(tabs.played.map(([k,,, ...bytes])=>[k,bytes]),
                 replay.filter(r=>r[3]==='voices').map(r=>[r[0],r[4]]))
assert.deepEqual(tabs.feedback.map(([k,,msg])=>[k,msg]),
                 replay.filter(r=>r[3]==='pads').map(r=>[r[0],r[4]]))
assert(tabs.feedback.every(([k,arrived])=>arrived-k===6))
assert.deepEqual(inputs.router.p95,{voices:1.5,pads:1.7})
assert.deepEqual(inputs.led,{pairs:117,corners:[0,7,32,39],positions:40,strip:66})
console.log('R10 dispatch order, intended offsets, 18 notes and 18 palette replies matched')

// +1 allows 666 2/3 us less 62.5 us of guard. B uses 214 us.
// The 1 us increment below crosses the publication limit exactly.
const [quick] = await run({lead:1,queue:[0,390,0]},simulate(module,{lead:1}))
const [late] = await run({lead:1,queue:[0,391,0]},quick)
assert.equal(quick.boards[1].misses,0)
assert.equal(late.boards[1].misses,slots)
assert.equal(late.boards[0].faults,slots-2)
assert(late.mix.every(v=>v===0))
const [noC] = await run({queue:[0,0,1800]},baseline)
assert.equal(noC.boards[2].misses,slots)
assert(noC.mix.every((v,i)=>v===baseline.pcm[i*4+1]))
const [flash] = await run({lead:1,block:360},quick)
const [busy] = await run({lead:1,block:600},quick)
const [safe] = await run({block:600},baseline)
assert.deepEqual([flash.boards[0].misses,busy.boards[0].misses,safe.boards[0].misses],[0,62,0])
assert.deepEqual([flash.boards[0].peakLag,busy.boards[0].peakLag],[492*6,732*6])
assert.deepEqual(safe.pcm,baseline.pcm)
assert.deepEqual(busy.pcm,quick.pcm) // missed publications contained no events
const [worst] = await run({lead:3,fault:'restartB',tabs:true,queue:[1800,1800,1800],block:600},
                          simulate(module,{lead:3,tabs:true}))
// At 1,800 us queue delay, A's 2,511 us completion delays the next
// 111 us job to 1,955 1/3 us. Both exceed +3 minus the guard (1,937.5).
assert.deepEqual([...worst.boards[0].lag.slice(59,63)],[11466,15066,11732,11466])
assert.deepEqual([...worst.boards[0].late.slice(59,63)],[0,1,1,0])
assert.equal(worst.boards[0].misses,124)
for (const input of [{lead:0},{lead:4},{queue:[0,0,-1]},{queue:[0,0,1801]},{queue:[0]},{fault:'unknown'},{block:80}])
  assert.throws(()=>simulate(module,input),RangeError)
const [absent] = await run({queue:[1800,0,0],fault:'restartC'},baseline)
assert.equal(absent.boards[0].misses,7500)
assert.equal(absent.played.length,0)
assert(!absent.epoch.includes(2))
assert(absent.mix.every(sample=>!sample))
console.log('Queue boundaries, aligned dry fallback and synthetic bus stalls passed')

for (const profile of profiles) {
  const {ring,...usage} = storeTrace(baseline,profile)
  assert(usage.internal<=usage.ram && usage.external<=usage.bank)
  for (let k=usage.first;k<slots;k++) {
    const start = (k%usage.capacity)*frames*4
    assert(bytes(ring.subarray(start,start+frames*4)).equals(bytes(baseline.pcm.subarray(k*frames*4,(k+1)*frames*4))))
  }
  results.profiles.push({...profile,...usage})
}
assert.deepEqual(results.profiles.map(p=>p.capacity),[491,1515,7500])
const reduced = storeTrace(baseline,profiles[2],false)
const stock = storeTrace(baseline,profiles[1])
assert.deepEqual(reduced,stock)
console.log('Verified every retained slot, internal fallback and '+results.cases.length+' native/WASM comparisons')
writeFileSync(out+'verified.json', JSON.stringify(results,null,2)+'\n')

writeFileSync(out+'events.csv',arrivals.join('\n')+'\n')
const cases=['score,lead,fault,qA_us,qB_us,qC_us,blockA_us,lateA,lateB,lateC,badA,badB,badC,maxA_ticks,maxB_ticks,maxC_ticks,attacks,releases,missingOffB,missingOffC,dryFrame,bypassFrame,echoFrame,repeatFrame,dryDiff,bypassDiff,wetDiff,tagDiff,returnDiff,returnZeros,transportSHA256,returnSHA256,physicalMatch']
for(const r of results.cases) {
  const m=r.metrics
  cases.push([r.tabs?'R10':'R02',r.lead,r.fault,...r.queue,r.block,...[1,0,4].flatMap(i=>r.boards.map(b=>b[i])),
              m.attacks,m.releases,...m.missing,...m.onset,...m.differences,m.zeros,r.transport,r.selected,
              r.physical?.match ? (r.fault==='restartC'?'R23_window':'R02_all') : 'model'].join(','))
}
writeFileSync(out+'cases.csv',cases.join('\n')+'\n')
