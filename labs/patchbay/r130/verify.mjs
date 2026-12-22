import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs'
import {spawnSync} from 'node:child_process'
const out='../build-r130/', dir=out+'results/'
mkdirSync(dir,{recursive:true})
const module=new WebAssembly.Module(readFileSync(out+'reflections.wasm'))
assert.deepEqual(WebAssembly.Module.imports(module),[])
const wasm=new WebAssembly.Instance(module).exports
wasm._initialize()
const memory=Buffer.from(wasm.memory.buffer)
const frames=768000, blocks=16000, bytes=1168, cols=12
const takes=['Bypass','Echo','Octave','Loss']
const summary=['take,frames,blockedBlocks,nonzeroL,nonzeroR,nonzeroSolo,soloPeak,stereoPeak,rails,mainSHA256,allBytesSHA256']
const trace=['take,frame,Ablock,receiveBlock,offset,L,R,solo,Main,Charlie,BravoHalf,Halo,plus,minus,mono,side,slipLeak,status,wire,bootC,revision,activeB,strikesB,HaloHits,heard']
const statistics=['take,signal,nonzero,peak,first,last']
const names=['L','R','solo','Main','Charlie','BravoHalf','Halo','plus','minus','mono','side','slipLeak']
const times=['take,meanNs,worstNs,worstBlock,atLeast1ms,liveDrops,stageHits,stageSteals,bravoStrikes,bravoSteals,bravoLosses,haloHits,haloSteals']
const digest=b=>createHash('sha256').update(b).digest('hex')
const points=new Set([0,47,48,50,6049,6050,12050,32448,384000,390000,390001,390002,408048,414048,414050,440448,446448,480048,522048,528048,576000,666000,672000,756000,767999])
for (const n of [8642,14040,14080,14330,14333,14458]) for(const d of [-1,0,17,47,48]) points.add(n*48+d)
const dry=new Int16Array(frames), main=new Int16Array(frames), clean=new Int16Array(frames)
let haloDigest
for (const [take,name] of takes.entries()){
  const run=spawnSync(out+'native',[String(take)],{maxBuffer:24<<20})
  assert.equal(run.status,0,run.stderr.toString())
  const timing=run.stderr.toString().trim()
  times.push(timing)
  const metrics=timing.split(',').map(Number)
  assert.deepEqual(metrics.slice(5),[0,72,0,take>=2?4:0,0,0,4,0])
  const raw=run.stdout
  assert.equal(raw.length,bytes*blocks)
  assert.equal(wasm.begin_take(take),1)
  assert.equal(wasm.advance(51),0)
  for(let n=0;n<blocks;n+=50){
    const ptr=wasm.advance(50)
    assert.ok(ptr,name+' WASM stopped at '+n)
    const actual=memory.subarray(ptr,ptr+50*bytes), reference=raw.subarray(n*bytes,(n+50)*bytes)
    if(!actual.equals(reference)){
      const i=actual.findIndex((v,j)=>v!==reference[j])
      throw Error(name+' differs at block '+(n+Math.floor(i/bytes))+' byte '+i%bytes)
    }
  }
  assert.equal(wasm.advance(1),0)
  assert.equal(wasm.silence(),1)
  assert.equal(wasm.advance(1),0)
  const x=new Int16Array(raw.buffer,raw.byteOffset,raw.length/2)
  const first=new Array(cols).fill(-1), last=first.slice(), count=new Array(cols).fill(0), peak=count.slice()
  const halo=new Int16Array(frames), rendered=new Int16Array(frames)
  let blocked=0, rails=0, common=0, harmony=0, ref=0, actual=0
  for(let k=0;k<blocks;++k){
    const q=k*584, [status,wire,boot,rev,active,strikes,hits]=x.subarray(q+576,q+584)
    const gap=take===3 && (k===8642 || k===14040 || (k>=14080 && k<14333))
    assert.equal(status,gap?k===14040?3:2:0)
    if(gap) ++blocked
    assert.equal(boot,take===3 && k>=14080?518:517)
    assert.equal(rev,take===3 && k>=14330?3:2)
    if(take===3 && k===8642) assert.equal(wire,8)
    if(take===3 && k===14080) assert.equal(wire,6)
    if(take===3 && k===14040) assert.equal(wire,0)
    if(k===blocks-1) assert.deepEqual([active,strikes,hits],[0,take>=2?4:0,4])
    for(let i=0;i<48;++i){
      const f=k*48+i,p=q+i*cols
      const l=x[p],r=x[p+1],wet=x[p+2],base=x[p+3],c=x[p+4],b=x[p+5],h=x[p+6]
      const plus=x[p+7], minus=x[p+8], folded=x[p+9], side=x[p+10], leak=x[p+11]
      if(take===0) {dry[f]=l;main[f]=base}
      rendered[f]=base
      if(base!==main[f]) throw Error('Main changed at '+f)
      // Independent oracle from the original mono stem. Signed divisions
      // truncate toward zero, including both odd negative taps.
      const start=take===3 && k>=14333?14333*48:0
      const echo=(f-start>=6000?Math.trunc(dry[f-6000]/2):0)+(f-start>=12000?Math.trunc(dry[f-12000]/4):0)
      if(!gap && c!==echo) throw Error('Charlie differs at '+f)
      if(gap){
        if(l||r||wet) throw Error('Leaked a partial block at '+f)
        if(clean[f])++ref
        if(base)++actual
      } else if(l!==dry[f] || wet!==r-l || wet!==(take===0?0:echo+b)){
        throw Error(name+' difference failed at '+f)
      }
      if(take===2) clean[f]=wet
      if(b) {
        assert.ok(take>=2 && f>=384000 && f<576000)
        if(c) ++harmony
      }
      halo[f]=h
      if(plus!==base+h || minus!==base-h || folded!==base || side!==h ||
         folded!==(plus+minus)/2 || side!==(plus-minus)/2) throw Error('Halo decoding failed at '+f)
      const prev=f?main[f-1]:0, prior=f?halo[f-1]:0
      if(leak!==Math.trunc((plus+prev-prior)/2)-Math.trunc((base+prev)/2))
        throw Error('Skew measurement failed at '+f)
      if(h && base) ++common
      for(let j=0;j<cols;++j){
        const mag=Math.abs(x[p+j])
        if(mag){
          if(!count[j]++)first[j]=f
          last[j]=f
          if(mag>peak[j])peak[j]=mag
          if(mag>=32767)++rails
        }
      }
      if(points.has(f)) trace.push([name,f,103+k,106+k,i,...x.subarray(p,p+cols),...x.subarray(q+576,q+584)].join(','))
    }
  }
  assert.equal(rails,0)
  assert.ok(count[0]>0 && count[1]>0 && common>0 && count[11]>0 && peak[6]>0)
  assert.equal(count[2]===0,take===0)
  if(take===0)haloDigest=digest(halo)
  assert.equal(digest(halo),haloDigest)
  if(take===1)assert.equal(first[2],first[0]+6000)
  if(take>=2) {assert.equal(first[5],414048);assert.ok(harmony>0)}
  if(take===3){
    assert.ok(ref>0 && actual>0)
    for(const n of [8642,14040,14080]) assert.ok(clean[n*48+17] && main[n*48+17])
  }
  names.forEach((v,j)=>statistics.push([name,v,count[j],peak[j],first[j],last[j]].join(',')))
  summary.push([name,frames,blocked,...count.slice(0,3),peak[2],Math.max(peak[7],peak[8]),rails,digest(rendered),digest(raw)].join(','))
  console.log(name, 'matched 768000 frames, blocked',blocked,'first solo',first[2],'shared harmony',harmony,'backing + Halo',common,'slip',count[11],'peak',peak[11])
}
for(const t of [0,1,2,3]) for(const at of [0,126,8125,8642,14081,14458,15999]){
  assert.equal(wasm.begin_take(t),1)
  for(let i=0;i<at;i+=50) assert.ok(wasm.advance(Math.min(50,at-i)))
  assert.equal(wasm.silence(),1)
  assert.equal(wasm.advance(1),0)
}
console.log('28 mid-take stops held until a fresh start')
for(const [file,rows] of Object.entries({takes:summary,trace,signals:statistics}))
  writeFileSync(dir+file+'.csv',rows.join('\n')+'\n')
writeFileSync(out+'host.csv',times.join('\n')+'\n')
