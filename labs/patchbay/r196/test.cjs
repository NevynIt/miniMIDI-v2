const fs=require('fs'), assert=require('node:assert/strict'), crypto=require('crypto')
const {inspect,preview}=require('./fields'), archive=require('./zip')
const hash=b=>crypto.createHash('sha256').update(b).digest('hex')
const wasm=fs.readFileSync('rack.wasm')
const w=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports
w._initialize()
const io=new Int16Array(w.memory.buffer,w.buffer(),480)
function run(n,control){
  w.clearRack()
  const out=[]
  for(let base=0;base<n;base+=32){
    for(let i=0;i<32;i++)io.set([0,0,100,64,0,0,0,0,0,0,0,0,64],15*i)
    for(let i=0;i<32;i++)Object.assign(io.subarray(i*15,i*15+13),control(base+i))
    w.process()
    for(let i=0;i<32;i++)out.push([io[15*i+13],io[15*i+14]])
  }
  return out
}
const at=run(64,i=>({0:8000,2:i<31?100:i===31?50:i===32?0:127,3:i===31?0:127}))
assert.deepEqual(at.slice(30,34),[[0,8000],[4000,0],[0,0],[0,10160]])
const impulse=i=>({0:i?0:16000,4:127})
const echo=run(36032,impulse)
assert.deepEqual(echo.flatMap(([l],i)=>l?[[i,l]]:[]),[[0,16000],[12000,8000],[24000,4000],[36000,2000]])
const room=run(48000,i=>({0:i?0:16000,5:127}))
assert.equal(room.slice(1).findIndex(x=>x[0]!==0)+1,1301)
assert.equal(room[1301][0],500)
assert.deepEqual(room,run(48000,i=>({0:i?0:16000,5:127})))
const spill=run(24032,i=>({...impulse(i),8:+(i===12000)}))
assert.equal(spill[12000][0],0);assert.equal(spill[24000][0],4000)
assert.equal(run(12032,i=>({...impulse(i),8:+!i}))[12000][0],0)
const duck=run(608,i=>({0:8000,1:+!i,6:127}))
assert.deepEqual([0,24,48,96,336,576].map(i=>duck[i][0]),[8000,4000,0,0,4000,8000])
for(const mode of [1,2]){
  const out=run(6016,i=>({0:mode===1?1000:i===0?8000:0,7:i>=3000&&i<6000?mode:0}))
  assert.deepEqual([3000,4500,6000].map(i=>out[i][0]),mode===1?[1000,0,1000]:[8000,0,0])
}
assert(run(48000,i=>({0:-32768,2:127,4:127,5:127,6:127,7:1,8:1})).every(x=>x[0]===-32768))
console.log('PASS gain/pan automation 30..33',at.slice(30,34),'echo 12000/24000/36000, room 1301, reset, bypass, duck, gate, repeat')
console.log('room nonzero frames after impulse',room.slice(1).filter(x=>x[0]).length,'WASM file',wasm.length,'linear memory',w.memory.buffer.byteLength,'rack + IO bytes',w.bytes())
for(let i=0;i<32;i++)io.set([4000,+!i,110,60,99,110,120,2,0,5,50,80,74],15*i)
for(let i=0;i<10000;i++)w.process()
let times=[]
for(let j=0;j<21;j++){
 const t=performance.now()
 for(let i=0;i<15000;i++)w.process()
 times.push((performance.now()-t)/15)
}
times.sort((a,b)=>a-b)
console.log(process.version,require('os').cpus()[0].model,'median / max batch mean us per block',times[10],times[20])
for(const file of ['city.ncs','pier.ncs','tiles.ncg']){
 const b=fs.readFileSync(file), out=inspect(b,file)
 if(!out.lanes){assert.equal(out.fields[15].raw[6],111);continue}
 const edit=preview(b,file,0,0,55)
 assert.equal(edit.old,80)
 assert.equal(edit.copy[edit.offset],55)
 assert.equal(b[edit.offset],80)
 b[edit.offset]=255
 assert.throws(()=>preview(b,file,0,0,20))
}
async function check(){
 const evidence=[]
 for(const kind of ['Tracks','Rhythm']){
   const zip=fs.readFileSync((process.argv[2]||'/tmp/minimidi-circuit')+'/'+kind+'.zip')
   const digest=hash(zip)
   assert.equal(digest,kind==='Tracks'?'2b58c7c4e4b1190a2c30ad9205143390ed671bae8fadd1ad0f6907b6d545e898':'a46c9a995d7cfa00d6589975f5169cbcc45c1d46d91417082c0c55ce879f0a99')
   assert.throws(()=>archive(zip.subarray(0,200)))
   let mismatch=0,center=0,side=0,count=0,locks=0
   const globals=new Set()
   for(const {name,read} of archive(zip)){
     const b=await read(), original=b.slice(), o=inspect(b,name)
     evidence.push({pack:kind+'.zip',archiveSHA256:digest,name,size:b.length,sha256:hash(b),...o})
     assert.throws(()=>inspect(b.slice(1),name))
     if(!o.lanes){assert.equal(o.fields.length,16); for(const f of o.fields.slice(1))delete f.raw;continue}
     assert.equal(o.kind,kind)
     count++
     for(const pos of [0,4]){
       const bad=b.slice();bad[pos]^=1;assert.throws(()=>inspect(bad,name))
     }
     assert.throws(()=>preview(b,name,0,0,128))
     for(const f of o.fields){
       if(f.label.includes('sidechain')&&f.raw[4])side++
       if(f.label.startsWith('first'))locks+=f.raw.filter(x=>x!==255).length
     }
     globals.add(o.fields.filter(f=>['room?','delay?','bypass?'].includes(f.label)).flatMap(f=>f.raw).join(','))
     for(const [i,l] of o.lanes.entries()){
       if(l.values[1]===64)center++
       const alt=o.fields.find(f=>f.label===l.label+' alternate pair')
       if(alt&&alt.raw.some((x,k)=>x!==l.values[k+2]))mismatch++
       for(const [k,v] of l.values.entries()){
         const {copy,offset,old}=preview(b,name,i,k,v^1)
         assert.deepEqual(copy.slice(0,offset),b.slice(0,offset))
         assert.deepEqual(copy.slice(offset+1),b.slice(offset+1))
         assert.equal(copy[offset],v^1)
         assert.deepEqual(preview(copy,name,i,k,old).copy,b)
       }
     }
     assert.deepEqual(original,b)
   }
   assert.equal(count,kind==='Tracks'?31:16)
   console.log(kind,{count,center,nonzeroDepth:side,disagreeingDrumPairs:mismatch,block0NonFF:locks,globals:[...globals]})
 }
 assert.equal(evidence.length,48)
 const signature=o=>o.fields.filter(f=>['room?','delay?','bypass?'].includes(f.label)).flatMap(f=>f.raw).join(',')
 const shared=evidence.filter(o=>o.kind==='Rhythm'&&evidence.some(t=>t.kind==='Tracks'&&signature(t)===signature(o)))
 assert.equal(shared.length,7)
 console.log('Rhythm sessions with a matching Tracks global tuple',shared.length)
 fs.writeFileSync('evidence.json',JSON.stringify(evidence)+'\n')
}
check().catch(e=>{console.error(e);process.exitCode=1})
