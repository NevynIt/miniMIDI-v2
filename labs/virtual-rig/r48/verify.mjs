import {strict as assert} from 'node:assert'
import {spawnSync} from 'node:child_process'
import {mkdirSync,readFileSync,writeFileSync} from 'node:fs'
import {createHash} from 'node:crypto'
import {slots,frames,rate,length,cols,stride,cases,run,keys,writers,ownership,pitches,taps,wave} from './trace.mjs'

const out='../build/r48/', folder=out+'cases/'
mkdirSync(folder,{recursive:true})
const wasm=await WebAssembly.compile(readFileSync(out+'rig.wasm'))
assert.deepEqual(WebAssembly.Module.imports(wasm),[])
const engine=(await WebAssembly.instantiate(wasm)).exports
engine._initialize()
const sha=data=>createHash('sha256').update(data).digest('hex')
const traces={}, events=[], metrics=[]
function sample(t,frame) { return [...t.pcm.slice(frame*4,frame*4+4)] }
function changed(a,b,n) {
  const pos=[]
  for(let f=0;f<length;++f) if(a.pcm[4*f+n]!==b.pcm[4*f+n]) pos.push(f)
  return pos
}
const timings=[]
for(const c of cases) {
  const raw=Buffer.alloc(slots*stride*4)
  const before=performance.now()
  const t=traces[c.id]=run(engine,c,(v,k)=>raw.set(new Uint8Array(v.buffer,v.byteOffset,v.byteLength),k*stride*4))
  timings.push(performance.now()-before)
  // Compare every byte, including events, all 16 lane words and four taps.
  const native=spawnSync(out+'native',[c.trial,c.panic??slots,c.resume??slots],{maxBuffer:raw.length+1})
  assert.equal(native.status,0,native.stderr?.toString())
  assert(raw.equals(native.stdout),'native diverged in '+c.id)
  if(c.id==='reference') {
    const lane=Buffer.alloc(slots*1024)
    for(let k=0;k<slots;++k) raw.copy(lane,k*1024,(k+1)*stride*4-1024,(k+1)*stride*4)
    writeFileSync(out+'wasm.pio',lane)
    writeFileSync(out+'slots.csv','slot,epoch,owners,present,offered_epoch,effective_slot,down_switchback,lane,audio,A_flags,B_flags,C_flags\n'+
      Array.from({length:slots},(_,k)=>{
        const r=t.row(k)
        return [k,r.epoch,writers(r),writers(r,true),r.offer,r.effective,keys(r).join(' ')||'-',
          r.lane,r.audio,r.flagsA,r.flagsB,r.flagsC].join(',')
      }).join('\n')+'\n')
  }
  writeFileSync(folder+c.id+'.s16le',t.pcm)
  const csv=ownership(t)
  writeFileSync(folder+c.id+'.csv',csv)
  events.push(...t.events.map(e=>[c.id,...Object.values(e)].join(',')))
  const against=c.id==='stale'||c.id==='pedal'?'pair':c.id==='panic'?'stuck':'reference'
  const tracks=taps.map((name,i)=>{
    const bytes=Buffer.from(wave(t.pcm,i)).subarray(44)
    const changes=changed(t,traces[against],i)
    return {name,sha256:sha(bytes),different:changes.length,first:changes[0]??null,last:changes.at(-1)??null}
  })
  let differentOwnership=0
  for(let k=0;k<slots;++k) {
    const r=t.row(k), base=traces[against].row(k)
    assert.equal(r.held,keys(r).length,'dry count at '+c.id+' '+k)
    assert.equal(r.gates,(r.notes1?1:0)|(r.notes2?2:0))
    assert.equal((r.flagsA|r.flagsB|r.flagsC)&0x800,0)
    if(r.low!==base.low||r.high!==base.high||r.notes1!==base.notes1||r.notes2!==base.notes2||r.other!==base.other)
      ++differentOwnership
  }
  metrics.push({id:c.id,trial:c.trial,panic:c.panic??null,resume:c.resume??null,against,differentOwnership,
    observations:sha(raw),pcm:sha(t.pcm),ownership:sha(csv),tracks})
  console.log(c.id.padEnd(10), 'native = WASM, changed samples vs',against,tracks.map(x=>x.different),'changed note slots',differentOwnership)
}
const {reference:ref,frame,grant,midi,missing,pair,stale,pedal,stuck,panic}=traces
const flags=(t,bit)=>Array.from({length:slots},(_,k)=>k).filter(k=>t.row(k).flagsB&bit)
assert.deepEqual(flags(ref,128),[1012,1620,2185,4088,5543,5765,6088])
assert.deepEqual(flags(ref,256),[1610])
assert.deepEqual(flags(ref,0xfe00),[])
assert.deepEqual([ref.row(7499).first,ref.row(7499).second],[48,175])
assert.deepEqual(keys(ref.row(2197)),[62,69])
assert.deepEqual(sample(ref,70304),[471,-2097,94,0])
assert.equal(ref.row(1399).present,7)
for(let k=1400;k<1632;++k) assert.equal(ref.row(k).present,3)
assert.equal(ref.row(1632).present,7)
assert.deepEqual(sample(ref,52224),[438,-1537,0,0])
assert.deepEqual(flags(frame,0x400),[2197])
assert.deepEqual(flags(frame,0x200),[])
assert.deepEqual(changed(frame,ref,0),[70317])
assert.deepEqual(changed(frame,ref,1),[70317,70413,82413])
assert.deepEqual(changed(frame,ref,2),[70317])
assert.deepEqual(sample(frame,70317),[0,0,0,0])
assert.equal(grant.row(1620).flagsA&0x200,0x200)
assert.equal(grant.row(1629).flagsB&0x2000,0x2000) // preparing 1632
assert.equal(grant.row(1631).epoch,2)
assert.equal(grant.row(1632).epoch,0)
assert.equal(grant.row(7499).present,0)
assert.deepEqual(keys(grant.row(7499)),[74])
assert(grant.pcm.subarray(1632*32*4).every(x=>!x))
assert.deepEqual(flags(midi,0x1000),[1490])
assert.deepEqual(flags(missing,0xfe00),[])
assert.deepEqual(missing.pcm,ref.pcm)
for(const t of [midi,missing]) {
  const different=[]
  for(let k=0;k<slots;++k) if(t.row(k).low!==ref.row(k).low) different.push(k)
  assert.deepEqual(different,Array.from({length:1922},(_,i)=>1490+i))
  assert.equal(t.row(7499).first,47)
  assert.deepEqual(keys(t.row(1490)),[72])
}
for(const t of [pair,stale,pedal]) {
  assert.deepEqual([t.row(2159).gates,t.row(2160).gates,t.row(2196).path1,t.row(2197).path1],[0,3,1,2])
  assert.deepEqual([t.row(2220).gates,t.row(2240).gates,t.row(7499).attacks],[2,0,2])
}
assert.deepEqual(stale.pcm,pair.pcm)
assert.deepEqual(stale.events.map(e=>e.result),['attack','attack','changed','stale','stale','duplicate','release','release'])
assert.equal(stale.row(2210).gates,2)
assert.deepEqual([pedal.row(2210).gates,pedal.row(2210).down,pedal.row(2210).pedal],[3,2,1])
assert.deepEqual([pedal.row(2220).path1,pedal.row(2220).pedal,pedal.row(2225).gates,pedal.row(2226).stale],[0,0,2,1])
assert.deepEqual(pitches(stuck.row(2475).notes2),[60,62])
assert.deepEqual(pitches(stuck.row(7499).notes2),[60])
assert(stuck.pcm.slice(-128).some(x=>x))
function quiet(t,stop,resume) {
  assert(t.pcm.subarray(stop*128,resume*128).every(x=>x===0))
  for(let k=stop;k<resume;++k) {
    const r=t.row(k)
    assert.equal(r.paused,1)
    assert.equal(r.gates|r.down|r.pedal|r.held|r.other,0)
    assert.equal(r.epoch,ref.row(k).epoch)
  }
  if(resume<slots) assert.equal(t.row(resume).paused,0)
}
quiet(panic,2260,2400)
assert.deepEqual(panic.events.slice(5).map(e=>e.result),['silenced','muted','muted','resumed','stale','orphan','attack','release'])
assert.deepEqual(pitches(panic.row(2475).notes2),[62])
assert.equal(panic.row(7499).gates,0)
assert.deepEqual(panic.pcm.slice(0,2260*128),stuck.pcm.slice(0,2260*128))
// Panic over a grant, over a withdrawal, on frame zero and for just one slot.
for(const [stop,resume] of [[2195,2400],[1397,1634],[0,slots],[2161,2162],[2150,slots],[7499,slots]]) {
  const test=run(engine,{trial:5,panic:stop,resume})
  quiet(test,stop,resume)
  assert.deepEqual(flags(test,0xfe00),[])
  if(stop===2195) assert.equal(test.row(2197).path1,2)
}
// Slot 600 carries D4, prepared at 597. Each short Panic must remove
// a waiting message, even when Resume happens before its delivery.
for(const stop of [597,598,599]) {
  const edge=run(engine,{trial:0,panic:stop,resume:stop+1})
  assert.equal(edge.row(600).first,0)
  assert.deepEqual(keys(edge.row(600)),[])
  assert.equal(edge.pcm[603*128],0)
  assert.equal(edge.row(1162).first,2) // orphan release and the next attack
  assert.deepEqual(keys(edge.row(1162)),[69])
}
const fresh=run(engine,{trial:0,panic:596,resume:597})
assert.deepEqual(keys(fresh.row(600)),[62])
const second=run(engine,{trial:0,panic:2476,resume:2477})
assert.equal(second.row(2477).other,0)
assert.deepEqual(run(engine,cases[0]).pcm,ref.pcm)
// Optional digital diagnostics must never stall the engine. A capacity and
// contention model only. One external write copies 256 bytes. Internal SRAM
// retains a rolling 64-slot tail even when the external consumer stalls.
function storage(expanded,blocked=0) {
  const ring=Buffer.alloc(64*256), queue=Buffer.alloc(4*256), indices=new Uint16Array(4)
  const psram=expanded?Buffer.alloc(8*1024*1024):null
  let pending=0, head=0, written=0, lost=0
  function drain(){
    for(let n=0;n<2 && pending;++n) {
      queue.copy(psram,indices[head]*256,head*256,head*256+256)
      head=(head+1)%4
      --pending
      ++written
    }
  }
  const trial=run(engine,findStale,(v,k)=>{
    const start=v.byteOffset+(cols+6*8)*4
    const block=new Uint8Array(v.buffer,start,256)
    ring.set(block,(k%64)*256)
    if(!expanded) return
    if(pending===4) ++lost
    else {
      const index=(head+pending)%4
      indices[index]=k
      queue.set(block,index*256)
      ++pending
    }
    // Withhold all service at the handover, then allow two writes per slot.
    if(k<2197 || k>=2197+blocked) drain()
  })
  while(pending) drain()
  assert.deepEqual(trial.pcm,stale.pcm)
  assert.deepEqual(trial.data,stale.data)
  const pcm=Buffer.from(stale.pcm.buffer)
  for(let k=slots-64;k<slots;++k)
    assert(ring.subarray(k%64*256,(k%64+1)*256).equals(pcm.subarray(k*256,(k+1)*256)))
  if(expanded && !blocked) assert(psram.subarray(0,pcm.length).equals(pcm))
  return {expanded,blocked,written,lost}
}
const findStale=cases.find(c=>c.id==='stale')
const captureModel=[storage(false),storage(true),storage(true,8)]
assert.deepEqual(captureModel.map(c=>[c.written,c.lost]),[[0,0],[7500,0],[7495,5]])
console.log('Internal tail retained in all profiles. Blocked storage dropped 5 diagnostic blocks only.')
writeFileSync(folder+'events.csv','case,slot,frame,action,pc,path,generation,serial,midi,result,gates\n'+events.join('\n')+'\n')
writeFileSync(folder+'summary.json',JSON.stringify({producer:'827357d5287d2acb5d210ab2d373a57d53906498',
  rate,framesPerSlot:frames,slots,channels:4,observationBytes:stride*4,stateAndObservation:engine.footprint(),
  ownershipBytes:engine.receiverBytes(),oscillatorBytes:engine.toneBytes(),captureModel,cases:metrics},null,2)+'\n')
console.log('10 runs including observation copies, host ms',timings.map(n=>n.toFixed(1)).join(' '))
console.log('Panic boundaries and deterministic reset passed')
