const fs=require('fs'),assert=require('node:assert/strict')
const x=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('run.wasm'))).exports
const rows=fs.readFileSync('golden.csv','utf8').trim().split('\n').slice(1)
assert.equal(rows.length,36)
for(const row of rows){
 const [s,p,g,c,...stats]=row.split(',').map(Number)
 assert(x.replay(s,p,g,c))
 const v=new Uint32Array(x.memory.buffer,x.output(),9+4096+stats[5])
 assert.deepEqual([...v.slice(0,9)],stats)
 assert.equal(v.slice(9).filter(n=>!n).length,stats[5])
 assert(v.slice(9).every(n=>n<=32*p))
 assert.equal(stats[5]===0,g===0&&c<=8)
}
console.log('PASS 36 native / WASM rows and trace bounds')
