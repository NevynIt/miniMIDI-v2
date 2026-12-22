import {cue, state, names} from './control.mjs'
import {readFileSync, writeFileSync, mkdirSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {strict as assert} from 'node:assert'
import {createHash} from 'node:crypto'

const build='../build-r117/', out=build+'results/'
mkdirSync(out,{recursive:true})
const module=new WebAssembly.Module(readFileSync(build+'quartet.wasm'))
assert.deepEqual(WebAssembly.Module.imports(module),[])
const x=new WebAssembly.Instance(module).exports
x._initialize()
const memory=new Uint8Array(x.memory.buffer), stride=1216, blocks=16000
const view=()=>memory.slice(x.read_state(),x.read_state()+56)
const read=()=>state(view())
const put=(msg, fault=0)=>{
  memory.set(msg,x.request_ptr())
  return names[x.issue(fault)]
}
function step(n) {
  while(n>0) {
    const count=Math.min(50,n)
    assert.ok(x.advance(count))
    n-=count
  }
}
function compare(take) {
  const native=execFileSync(build+'native',[String(take)],{maxBuffer:24*1024*1024})
  assert.equal(native.length,stride*blocks)
  assert.equal(x.start_take(take),1)
  for(let k=0;k<blocks;k+=50) {
    const ptr=x.advance(50)
    assert.ok(ptr)
    const actual=Buffer.from(memory.buffer,ptr,stride*50)
    const expected=native.subarray(k*stride,(k+50)*stride)
    if(!actual.equals(expected)) {
      const first=actual.findIndex((v,i)=>v!==expected[i])
      throw Error('Take '+take+' differs at block '+(k+Math.floor(first/stride))+', byte '+first%stride)
    }
  }
  assert.equal(x.advance(1),0)
  return native
}

const bytes=b=>Buffer.from(b).toString('hex')
const hash=()=>createHash('sha256')
const trace=['take,block,frame,request,target,revision,appliedBlock,parts,lr,room,eligible,need,got,fault,status,heard,missing,D4down,D4held,allGates,notes,Halo']
const bars=['take,bar,block,parts,lr,revision,peakDry,peakB,peakC,peakD,peakMain,peakPrint,notes,haloHits,clipCount,drops,drySHA256,mainSHA256,printSHA256']
const outcomes=[
  [[0,1,'ok']],
  [[0,1,'ok'],[2000,2,'applied'],[4000,3,'applied'],[6000,4,'applied'],[8000,5,'applied'],[10000,6,'applied'],[12000,7,'applied'],[14000,8,'applied']],
  [[0,1,'ok'],[2000,2,'applied'],[4000,2,'missing',4],[6000,3,'applied'],[7000,3,'stale'],[7200,3,'feedback'],[7999,3,'reboot',4],[8000,3,'reboot',4],[8400,4,'applied'],[10000,4,'missing',8],[11600,4,'ram',1],[12000,4,'ram',1],[14000,5,'applied']]
]
const takes=['dry','tour','faults'], samples=[]
const dry=compare(0)
let tour
function inspect(take,data) {
  const name=takes[take]
  const sha=Array.from({length:6},hash)
  for(const [k,revision,result,fault=0] of outcomes[take]) {
    const s=state(data.subarray(k*stride,k*stride+56))
    assert.deepEqual([s.revision,s.result,s.fault],[revision,result,fault],name+' boundary '+k)
  }
  let prev='',totalNotes=0,allPeak=0
  for(let bar=0;bar<8;bar++) {
    let count=0, hits=0, peak=[0,0,0,0,0,0], first
    const sums=Array.from({length:6},hash)
    for(let k=bar*2000;k<(bar+1)*2000;k++) {
      const base=stride*k, start=base+64
      const s=state(data.subarray(base,base+56)), p=s.live
      if(!first) first=s
      const [down,held,heard,missing,clip,drops,key,info]=data.subarray(base+56,start)
      const gates=info>>4, notes=info&15
      assert.equal(clip+drops,0)
      assert.equal(heard&1,1)
      assert.equal(missing,p.parts&~heard)
      assert.equal(down,(k<15000?1:0) | (k>=1000&&k<5000?2:0),'press '+k)
      assert.equal(held,(k<15375?1:0) | (k>=1000&&k<5000?2:0),'hold '+k)
      if(k>=15375) assert.equal(gates,0)
      if(take===1) {
        assert.equal(s.revision,bar+1)
        assert.equal(s.appliedAt,bar*2000)
        assert.equal(p.parts,[0,2,6,14,12,8,14,0][bar])
        assert.equal(p.lr,[9,9,6,5,1,8,9,9][bar])
        assert.equal(missing,k%2000<3?p.parts&6:0)
      }
      // Instrument input, ownership and all dry PCM must survive every edit.
      assert.equal(info,dry[base+63])
      assert.ok(data.subarray(start,start+192).equals(dry.subarray(start,start+192)),name+' dry '+k)
      if(take===2 && k>=6000 && k<7000) {
        const lost=k>=6400&&k<6404?4:k>=6650&&k<6654?2:k>=6690&&k<6694?8:0
        for(let i=1;i<=3;i++) {
          const at=start+i*192, ref=tour.subarray(at,at+192)
          if(lost&(1<<i)) {
            assert.ok(ref.some(Boolean),'empty fault control '+k)
            assert.ok(!data.subarray(at,at+192).some(Boolean))
          } else assert.ok(ref.equals(data.subarray(at,at+192)))
        }
      }
      if(take===2 && k>=7999 && k<8400) assert.equal(s.eligible,10)
      if(take===2 && k===8400) assert.equal(s.eligible,14)
      count+=notes
      if(key) hits++
      const tag=[s.request,s.revision,s.got,s.fault,s.result,heard,down,held].join('/')
      if(prev!==tag || k%2000===0 || key || k===15999)
        trace.push([name,k,k*48,s.request,s.target,s.revision,s.appliedAt,p.parts,p.lr,p.room,s.eligible,
          s.need,s.got,s.fault,s.result,heard,missing,down,held,gates,notes,key].join(','))
      prev=tag
      const pcm=new Int16Array(data.buffer,data.byteOffset+start,576)
      for(let j=0;j<6;j++) {
        const bytes=data.subarray(start+j*192,start+(j+1)*192)
        sums[j].update(bytes); sha[j].update(bytes)
        for(let n=0;n<96;n++) peak[j]=Math.max(peak[j],Math.abs(pcm[j*96+n]))
      }
      // Independent integer reference. Verify every sample before and after the
      // four mono cables. Recompute the room directly from the original A tap.
      for(let f=0;f<96;f++) {
        const scale=(value,gain)=>Math.trunc(value*gain/127)
        const sum=pcm[f]+scale(pcm[96+f],p.voice)+scale(pcm[192+f],p.wet)+scale(pcm[288+f],p.answer)
        if(sum!==pcm[384+f]) throw Error(name+' gain '+k+'/'+f)
        if(!(f&1)) {
          for(let side=0;side<2;side++) {
            const mask=p.lr>>(2*side)
            const y=((mask&1)?pcm[384+f]:0)+((mask&2)?pcm[385+f]:0)
            if(y!==pcm[480+f+side]) throw Error(name+' channel '+k+'/'+f)
          }
        }
        if(take===1 && (p.parts&4)) {
          const source=k*48+(f>>1)-144-(p.room?9000:6000)
          const tap=source<48*s.appliedAt?0:dry.readInt16LE(Math.floor(source/48)*stride+64+4*(source%48)+(f&1?0:2))
          const delay=scale(tap,p.send)
          if(pcm[192+f]!==Math.trunc(f&1?delay*3/4:delay/2)) throw Error('echo '+k+'/'+f)
        }
      }
    }
    if(take===1) for(let j=1;j<=3;j++) assert.equal(peak[j]>0,Boolean(first.live.parts&(1<<j)))
    totalNotes+=count
    allPeak=Math.max(allPeak,peak[4])
    bars.push([name,bar+1,bar*2000,first.live.parts,first.live.lr,first.revision,...peak,count,hits,0,0,
      ...[0,4,5].map(i=>sums[i].digest('hex'))].join(','))
  }
  assert.ok(!data.subarray(-1152).some(Boolean))
  const digests=sha.map(h=>h.digest('hex'))
  samples.push({name,peakMain:allPeak,inputEvents:totalNotes,stems:digests})
  console.log(name,blocks,'identical blocks in native and WASM, peak',allPeak,'events',totalNotes)
}
inspect(0,dry)
tour=compare(1); inspect(1,tour)
inspect(2,compare(2))
assert.equal(new Set(samples.map(s=>s.stems[0])).size,1)
assert.equal(new Set(samples.map(s=>s.stems[4])).size,3)

// Portable scripts for the browser and R118. No board identity is real.
const vectors=[]
const packets=readFileSync(out+'packets.csv','utf8').trim().split('\n').slice(1).map(row=>row.split(','))
for(const [fault,reason] of [[0,'applied'],[1,'missing'],[2,'missing'],[4,'missing'],[8,'missing'],
                            [16,'reboot'],[17,'ram'],[18,'feedback'],[19,'stale']]) {
  x.start_take(3)
  const before=read(), request=cue(before,1,400,{parts:14,lr:6,room:1})
  const bad=request.slice()
  bad[31]^=1
  assert.equal(put(bad),'invalid')
  const result=put(request,fault)
  const states=[]
  for(let k=0;k<=400;k+=20) {
    if(k) step(20)
    const s=read()
    assert.equal(s.revision,1)
    if(!k || s.got!==states.at(-1)?.got) states.push({through:k-1,got:s.got,result:s.result})
  }
  step(1)
  const after=read()
  assert.equal(after.result,reason)
  assert.equal(after.revision,fault?1:2)
  assert.equal(after.live.parts,fault?0:14)
  if([1,2,4,8].includes(fault)) assert.equal(after.fault,fault)
  const caseName=({0:'unanimous',1:'missing-A',2:'missing-B',4:'missing-C',8:'missing-D',16:'reboot'})[fault]
  if(caseName) {
    const example=packets.filter(q=>q[0]===caseName)
    assert.equal(example.length,7)
    assert.equal(bytes(request),example[0][6])
    assert.equal(bytes(view()),example[6][6])
    assert.equal(state(Buffer.from(example[5][6],'hex')).revision,1)
  }
  if(!fault) {
    assert.equal(put(request),'applied')
    assert.equal(put(cue(before,2,800,{parts:4})),'stale')
  }
  // For fault 18/19, inject feedback or stale base on the sender itself.
  const real=cue(before,1,400,{parts:14,lr:6,room:1,...(fault===18?{fxFrom:4}:{})})
  if(fault===19) real.set(cue({...before,revision:0},1,400,{parts:14,lr:6,room:1}))
  vectors.push({fault,request:bytes(real),result,states,afterBlock400:after})
  const broken=view(); broken[8]^=0x40
  assert.throws(()=>state(broken))
}
// A stale selected layer is not a playing layer after reboot. Editing the
// print pair alone must not accidentally arm the departed worker again.
x.start_take(3)
assert.equal(put(cue(read(),1,50,{parts:14})),'waiting')
step(51)
assert.equal(put(cue(read(),2,100,{lr:5}),16),'waiting')
step(50)
assert.equal(read().eligible,10)
assert.equal(read().live.parts,14)
assert.equal(put(cue(read(),3,150,{lr:6})),'waiting')
step(50)
assert.equal(read().eligible,10)
assert.equal(read().live.parts,10)
assert.equal(put(cue(read(),4,200,{parts:14})),'waiting')
step(50)
assert.equal(read().eligible,14)
for(const parts of [0,2,4,8,6,10,12,14]) {
  x.start_take(3)
  assert.equal(put(cue(read(),1,50,{parts})),'waiting')
  step(51)
  assert.equal(read().eligible,parts)
  assert.equal(read().need,parts|1)
  x.panic_now()
  assert.equal(read().result,'panic')
  const row=x.advance(1)
  assert.ok(!memory.subarray(row+64,row+1216).some(Boolean))
}
writeFileSync(out+'trace.csv',trace.join('\n')+'\n')
writeFileSync(out+'bars.csv',bars.join('\n')+'\n')
writeFileSync(out+'routing.json',JSON.stringify({revision:'quartet-1',rate:48000,frames:48,
  boots:[301,402,517,616],stemOrder:['A','B','C','D','Main','Print'],samples,vectors},null,2)+'\n')
console.log('All stereo sums, dry ownership, echo taps, isolated dropouts, browser vectors and Panic passed.')
