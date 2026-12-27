const fs=require('fs'), assert=require('node:assert/strict'),x=require('../R197/core.js'),zip=require('../R191/fflate.js')
const {chromium}=require('playwright')
const originals=[]
for(const kind of ['Tracks','Rhythm']){
 const raw=new Uint8Array(fs.readFileSync('/tmp/minimidi-circuit/'+kind+'.zip'))
 const tree=zip.unzipSync(raw)
 for(const path of Object.keys(tree).filter(k=>k.startsWith(kind+'/')&&k.includes('/Sessions/00_')&&k.endsWith('.ncs')).sort()){
  const b=tree[path],p=x.parse(b)
  const m=x.bundle(p,{'source.zip':raw,'original.ncs':b,'path.txt':new TextEncoder().encode(path)})
  const u=x.unpack(m)
  assert.deepEqual(u.files['source.zip'],raw)
  assert.deepEqual(u.files['original.ncs'],b)
  assert.deepEqual(u.phrase,p)
  assert.throws(()=>x.parse(b.slice(1)))
  m[m.length-1]^=1
  assert.throws(()=>x.unpack(m))
  originals.push({path,b,p})
  console.log(path,'MMP1 and recovery exact',m.length)
 }
}
for(const {path,b,p} of originals){
 const target=originals.find(t=>t.b.length!==b.length).b
 for(const [name,base] of [['cross',target],['MMP projection',b]]){
  const q=x.convert(p,base),copy=base.slice()
  for(const [i,old,v] of q.diff){assert.equal(copy[i],old);copy[i]=v}
  assert.deepEqual(copy,q.b)
  assert.deepEqual(x.parse(copy),q.changed)
  console.log(path,name,p.notes.length,q.changed.notes.length,'lost',q.dropped,'bytes',q.diff.length)
 }
}
;(async()=>{
 const b=await chromium.launch({args:['--mute-audio','--disable-audio-output']})
 try{
 const p=await b.newPage()
 await p.goto('http://127.0.0.1:8111/circuit/')
 console.log(await p.evaluate(()=>{
 const samples=new Float64Array(30000)
 new Uint8Array(voice.memory.buffer,voice.input(),340).set(cur.bytes.slice(0x26d14,0x26d14+340))
 if(!voice.play(4,0,0))throw Error('patch')
 let peak=0
 const ptr=new Int16Array(voice.memory.buffer)
 for(let i=0;i<samples.length;i++){
 const start=performance.now()
 if(i%375===0)for(let k=60;k<66;k++)voice.note(k,100)
 const pos=voice.next()/2
 for(let j=0;j<32;j++)peak=Math.max(peak,Math.abs(ptr[pos+j]))
 samples[i]=performance.now()-start
 }
 samples.sort()
 return {peak,p99:samples[29700],max:samples.at(-1),over:samples.filter(v=>v>32/48).length}
 }))
 }finally{await b.close()}
})()
