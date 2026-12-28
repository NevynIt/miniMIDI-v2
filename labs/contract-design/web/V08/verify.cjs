const assert=require('node:assert/strict'),fs=require('fs')
process.chdir("build")
const api=require('./build/runtime.cjs'),ref=[]
const render=api.renderScene
api.renderScene=(...args)=>{
 globalThis.cutLog=[]
 const out=render(...args)
 out.ends=globalThis.cutLog
 if(args[0].solo==null)ref.push(out)
 return out
}
require('./build/retrigger.cjs')
process.chdir("..")
for(const rhythm of [false,true]){
 const b=Buffer.alloc(rhythm?169092:160780)
 b.write(rhythm?'RUSE':'USER')
 b.writeUInt32LE(b.length,4)
 b[12]=1;b[52]=120;b[53]=50;b[35]=231
 const read=bytes=>({song:api.read(bytes),raw:Buffer.from(bytes)})
 const save=({raw,song})=>{
  const copy=Buffer.from(raw)
  assert(song.bpm>=40&&song.bpm<=240)
  copy[52]=song.bpm
  return copy
 }
 const orig=Buffer.from(b),doc=read(b)
 assert.deepEqual(save(doc),b)
 doc.song.bpm=121
 const edit=save(doc)
 assert.equal(read(edit).song.bpm,121)
 assert.deepEqual([...edit.keys()].filter(i=>edit[i]!==b[i]),[52])
 const preview=doc=>doc.song.tracks.slice(2).map(t=>'omit '+t.name)
 assert.equal(preview(doc).length,6)
 assert.deepEqual(b,orig)
 console.log(rhythm?'Rhythm':'Tracks','reader round trip exact, only BPM byte 52 changed, cancelled two-lane projection')
}
;(async()=>{
 const x=await require('./build/player.js')()
 const native=fs.readFileSync('build/native'),size=24000*16+131*4
 assert.equal(native.length,12*size)
 for(let m=0;m<6;m++){
  const run=r=>{const p=x._replay(m,r);return Buffer.from(x.HEAPU8.slice(p,p+size))}
  const a=run(0),b=run(1)
  assert(a.equals(b))
  for(let j=0;j<2;j++)assert(a.equals(native.subarray((2*m+j)*size,(2*m+j+1)*size)))
  const u=(f,k)=>a.readUInt32LE(f*16+4*k)
  if(m===5){const events=Array.from({length:5},(_,i)=>a.readUInt32LE(384000+i*4));assert.deepEqual(events.map(v=>[v>>>17,(v>>>14)&7,v&127]),[[0,0,127],[31,1,127],[32,1,0],[32,0,64],[96,0,0]])}
  const cuts=[]
  for(let f=0;f<(m===5?128:24000);f++){
   const v=a.readFloatLE(f*16)
   if(u(f,1))cuts.push(f)
   if(m<4){
    const oracle=ref[[0,1,3,4][m]]
    assert.equal(Math.fround(.76*Math.tanh(v*.55)),oracle.pcm[f])
    assert.equal(u(f,3)&2,2)
   }
   if(m===4)assert.equal(u(f,3)&28,28)
   if(m===5){
    assert.equal(u(f,2),f<32?127:96)
    assert.equal(u(f,3),f===31?3:f<96?1:0)
   }
  }
  if(m<4)assert.deepEqual(cuts,ref[[0,1,3,4][m]].ends)
  if(m<4)assert.deepEqual(cuts,m%2?[3000,7000,15000,19000]:[3000,7000,12000,15000,19000])
  console.log(m,'PC = WASM = lead 2, cuts',cuts.join(','),'PB',a.readUInt32LE(size-8),'RR',a.readUInt32LE(size-4))
 }
})().catch(e=>{console.error(e.message);process.exitCode=1})
