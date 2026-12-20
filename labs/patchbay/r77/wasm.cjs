const fs = require('node:fs')
const name = process.argv[2]
const api = new WebAssembly.Instance(new WebAssembly.Module(
  fs.readFileSync('../build-r77/'+name+'.wasm'))).exports
api._initialize()
const raw = fs.readFileSync(0)
const input = Buffer.from(api.memory.buffer,api.inputs(),364)
const stride = (name==='old'?196:489)*4
const out=Buffer.alloc(raw.length/364*stride)
for(let offset=0,i=0;offset<raw.length;offset+=364,i+=stride){
  raw.copy(input,0,offset,offset+364)
  const result=api.step()
  if(!result) throw Error('Rejected slot '+offset/364)
  out.set(new Uint8Array(api.memory.buffer,result,stride),i)
}
process.stdout.write(out)
