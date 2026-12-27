// Fixed local test driver. All output paths belong to a fresh scratch directory.
const x=require('./core.js'),fs=require('fs'),assert=require('node:assert/strict')
const read=n=>new Uint8Array(fs.readFileSync(n)),save=(n,b)=>fs.writeFileSync(n,b,{flag:'wx'})
const [root,source,template,render]=process.argv.slice(2)
const assets={'source.zip':read(source)}
let p
if(render){
  const b=assets['render.wav']=read(render)
  const pcm=new Int16Array(b.buffer,44)
  const notes=[]
  for(let i=0;i<16;i++){
    let peak=0
    for(const n of pcm.subarray(i*6000,(i+1)*6000))peak=Math.max(peak,Math.abs(n))
    if(peak)notes.push([i,0,60,Math.max(1,Math.round(peak*127/32768)),5])
  }
  p={bpm:120,steps:16,notes,projection:'First two seconds, level envelope only'}
}else{
  const b=assets['original.ncs']=read(root+'/source.ncs')
  assets['path.txt']=read(root+'/path.txt')
  p=x.parse(b)
  assert.throws(()=>x.parse(b.slice(0,-1)))
}
const m=x.bundle(p,assets)
save(root+'/exchange.mmp',m)
const u=x.unpack(read(root+'/exchange.mmp'))
for(const [k,v] of Object.entries(assets))assert.deepEqual(u.files[k],v)
assert.deepEqual(p,u.phrase)
m[m.length-1]^=1
assert.throws(()=>x.unpack(m))
const plan=x.convert(u.phrase,read(template))
assert(plan.changed.notes.length>0)
save(root+'/new.ncs',plan.b)
save(root+'/diff.json',JSON.stringify(plan.diff))
console.log('phrase',p.notes.length,'lost',plan.dropped,'bytes changed',plan.diff.length)
