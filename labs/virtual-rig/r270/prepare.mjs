import fs from 'node:fs'
import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
const root=process.env.BASE||'/mnt/data/Firmware'
const read=p=>fs.readFileSync(root+'/'+p)
const digest=b=>createHash('sha256').update(b).digest('hex')
const json=p=>JSON.parse(read(p))
const {allocate}=await import(root+'/R253/allocator.mjs')
const plan=allocate(json('R253/nodes.json'))
assert.deepEqual(plan,json('R253/golden.json'))
assert.equal(plan.format,'miniMIDI.ALLOC/1')
const audit=json('R252/out/report.json')
assert.equal(audit.format,'miniMIDI.audit/1')
assert.equal(audit.provider,digest(read('R234/SHA256SUMS')))
const wasm=new WebAssembly.Instance(new WebAssembly.Module(read('R214/build/demo.wasm'))).exports
const rows=[]
for(const pair of [[300,100],[400,150],[401,151],[700,400],[701,401]]){
 assert.equal(wasm.replay(...pair),0)
 for(let i=0;i<8;i++)rows.push([...new Uint32Array(wasm.memory.buffer,+wasm.rows+i*56,14)])
}
assert.equal(rows.join('\n')+'\n',read('R214/golden.csv').toString())
const nodes=plan.nodes.map(n=>{
 const hash=digest(read(n.image.path))
 assert.equal(n.image.sha256,hash)
 const file=n.image.path.split('/').pop()
 const a=audit.images[file.slice(0,-5)],trace=json('R252/out/'+file)
 assert.equal(a.image_sha256,hash)
 assert.equal(a.cycle_bound,null)
 assert.equal(a.strict,false)
 assert.equal(a.base,0x20000000+n.entries.find(e=>e.id==='voice').placement.sram)
 assert.equal(a.observed,trace.instructions)
 assert.equal(a.observed,Math.max(...a.counts))
 assert.equal(n.frames,32)
 const entries=n.entries.map(({id,kind,core,requires})=>({id,kind,core,requires,
   psram:n.regions.psram.some(r=>r.owner===id)}))
 return {id:n.id,cpu:n.cpu,hash,entries,rate:n.rate,frames:n.frames,counts:a.counts,
   cap:a.instruction_cap,stack:trace.stack,events:trace.events,observed:a.observed}
})
fs.writeFileSync('inputs.json',JSON.stringify({nodes,rows},null,2)+'\n')
