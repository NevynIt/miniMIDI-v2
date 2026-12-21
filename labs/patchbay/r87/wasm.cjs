const fs = require('node:fs')
const api = new WebAssembly.Instance(new WebAssembly.Module(
  fs.readFileSync('../build-r87/stock.wasm'))).exports
api._initialize()
const raw = fs.readFileSync(0), target = Buffer.from(api.memory.buffer), result = []
for(let i=0;i<raw.length;){
  const n=16+20*raw.readUInt32LE(i+12)
  raw.copy(target,api.inputs(),i,i+n)
  const p=api.step()
  if(!p) throw Error('Rejected block at '+i)
  result.push(Buffer.from(target.subarray(p,p+4*target.readUInt32LE(p))))
  i+=n
}
process.stdout.write(Buffer.concat(result))
