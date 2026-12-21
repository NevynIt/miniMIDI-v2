const fs = require('node:fs')
const api = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('../build-r75/unison.wasm'))).exports
api._initialize()
const raw = fs.readFileSync(0)
const input = Buffer.from(api.memory.buffer, api.inputs(), 364)
const out = Buffer.alloc(raw.length / 364 * 784)
for (let off = 0, pos = 0; off < raw.length; off += 364, pos += 784) {
  raw.copy(input, 0, off, off + 364)
  const address = api.step()
  if (!address) throw Error('Rejected input at slot ' + off / 364)
  out.set(new Uint8Array(api.memory.buffer, address, 784), pos)
}
process.stdout.write(out)
