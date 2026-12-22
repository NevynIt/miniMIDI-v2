import {readFileSync, writeFileSync, mkdirSync} from 'node:fs'
import {spawnSync} from 'node:child_process'
import {createHash} from 'node:crypto'
import assert from 'node:assert/strict'
const dir='../build-r100/', results=dir+'results/'
mkdirSync(results,{recursive:true})
const module=new WebAssembly.Module(readFileSync(dir+'score.wasm'))
assert.deepEqual(WebAssembly.Module.imports(module),[])
const api=new WebAssembly.Instance(module).exports
api._initialize()
const memory=Buffer.from(api.memory.buffer)
const names=['APC','guest','PC','overflow','legacy','panic']
const headlines=['take,blocks,frames,peak,rails,loss,staleFIFO,late,denied,stereoSHA256,allBytesSHA256']
const events=['take,block,frame,APC,guest,PC,clip,down,pedals,connected,samples,focus,page,scene,pending,status,stale,overflow,late,denied,apcSession,guestSession,pcSession,lampWrites,peak']
const times=['take,blocks,worstNs,worstBlock,atLeast1ms'], rolls=[]
const bytes=324, blocks=8000
let first
for(const [mode,name] of names.entries()){
  const run=spawnSync(dir+'score',[String(mode)],{maxBuffer:4<<20})
  assert.equal(run.status,0,run.stderr.toString())
  times.push(run.stderr.toString().trim())
  const raw=run.stdout
  assert.equal(raw.length,blocks*bytes)
  assert.equal(api.begin_take(mode),1)
  for(let k=0;k<blocks;k+=50){
    const ptr=api.advance(50)
    assert.ok(ptr)
    const actual=memory.subarray(ptr,ptr+50*bytes), native=raw.subarray(k*bytes,(k+50)*bytes)
    if(!actual.equals(native)){
      const d=actual.findIndex((v,i)=>v!==native[i])
      throw Error(name+' block '+(k+Math.floor(d/bytes))+' byte '+d%bytes)
    }
  }
  assert.equal(api.advance(1),0)
  first??=raw
  assert.ok(first.subarray(0,bytes*1500).equals(raw.subarray(0,bytes*1500)))
  const keys=k=>raw.subarray(k*bytes+302,k*bytes+322)
  const writes=k=>raw.readUInt16LE(k*bytes+322)
  const tones=[62,65,69,62], lost=mode<3?mode:0
  assert.deepEqual([...keys(749).slice(0,6)],[...tones,15,7])
  assert.equal(keys(750)[8],5)
  assert.deepEqual([keys(825)[9],keys(825)[11],keys(950)[9]],[3,1,2])
  assert.deepEqual([...keys(1499).slice(0,6)],[...tones,8,7])
  const after=keys(1500)
  const expected=mode>=4?[0,0,0,0]:tones.map((n,i)=>i===lost?0:n)
  assert.deepEqual([...after.slice(0,4)],expected)
  assert.equal(after[5],mode>=4?0:7^(1<<lost))
  assert.equal(after[6],mode>=3?7:7^(1<<lost))
  assert.equal(after[13],mode<3?2:mode===3?32:0)
  assert.equal(after[14],mode===3?1:0)
  assert.equal(after[11],mode!==5?1:0)
  if(mode===5){
    assert.equal(keys(2125)[16]-keys(2124)[16],2)
  } else {
    assert.equal(keys(1999)[10],0)
    assert.equal(keys(2000)[10],1)
    assert.equal(keys(2000)[11],0)
    assert.equal(keys(2750)[6],7)
    assert.equal(keys(2750)[lost],0)
    assert.equal(keys(3125)[lost],tones[lost])
    assert.equal(keys(3125)[15],mode===4?0:2)
    assert.equal(keys(3750)[lost],0)
    if(mode===0) assert.equal(writes(2756)-writes(2749),55)
    if(mode===3) assert.equal(writes(1506)-writes(1499),55)
  }
  const roll={name,tracks:[[],[],[],[]],wave:[],lamps:[],notes:expected}
  let rails=0, peak=0, window=0, afterPeak=0
  const hash=createHash('sha256')
  for(let k=0;k<blocks;k++){
    const row=keys(k)
    const panic=mode===5 && k>=1500
    assert.equal(row[12],panic?2:k>=7750?0:1,name+' status at '+k)
    const pair=raw.subarray(k*bytes,k*bytes+192)
    hash.update(pair)
    if(mode===3) assert.ok(pair.equals(first.subarray(k*bytes,k*bytes+192)))
    const pcm=new Int16Array(pair.buffer,pair.byteOffset,96)
    let top=0
    for(const s of pcm){top=Math.max(Math.abs(s),top);rails+=Math.abs(s)>=32767}
    peak=Math.max(peak,top)
    if(panic || k>=7750) assert.equal(top,0)
    if(k>=1500 && k<1875) afterPeak=Math.max(top,afterPeak)
    window=Math.max(window,top)
    if(k%25===24){roll.wave.push(window);window=0}
    for(let i=0;i<4;i++){
      const n=row[i],t=roll.tracks[i],last=t.at(-1),d=(row[4]>>i)&1
      if(n){
        if(last && last[1]===k && last[2]===n && last[3]===d) last[1]++
        else t.push([k,k+1,n,d])
      }
    }
    if(k===1499)
      for(let j=0;j<55;j++)roll.lamps.push(raw.readUInt16LE(k*bytes+192+2*j))
    if([0,125,375,625,749,750,825,950,1000,1499,1500,1506,1874,1875,1999,2000,2125,2500,2750,2756,3000,3125,3750,4000,6000,7750,7999].includes(k))
      events.push([name,k,k*48,...row,writes(k),top].join(','))
  }
  assert.ok(peak>0&&!rails)
  assert.equal(afterPeak===0,mode===5)
  const last=keys(7999)
  headlines.push([name,blocks,blocks*48,peak,rails,last[14],last[13],last[15],last[16],
    hash.digest('hex'),createHash('sha256').update(raw).digest('hex')].join(','))
  rolls.push(roll)
  console.log(name,blocks,'identical sampled blocks. Peak',peak,'held at loss',expected)
}
for (const mode of [0,1,2,3,4,5]){
  for (const at of [0,10,750,1005,1505,2017,3000,4202,7800]){
    assert.equal(api.begin_take(mode),1)
    for(let k=0;k<at;k+=50) assert.ok(api.advance(Math.min(50,at-k)))
    assert.equal(api.panic_now(),1)
    assert.equal(api.try_record(),1)
  }
}
writeFileSync(results+'events.csv',events.join('\n')+'\n')
writeFileSync(results+'takes.csv',headlines.join('\n')+'\n')
writeFileSync(dir+'host.csv',times.join('\n')+'\n')
writeFileSync(dir+'rolls.json',JSON.stringify(rolls))
console.log('54 emergency interruptions and Record attempts stayed silent')
