const fs=require('fs'),assert=require('node:assert/strict')
const root=process.env.BASE+'/R282/build/'
const x=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(root+'slice.wasm'))).exports
assert.equal(x.replay(32,16),0)
const pcm=new Int16Array(x.memory.buffer,+x.pcm,6144)
const local=fs.readFileSync(root+'native.csv','utf8').trim().split('\n').slice(96,192).flatMap(s=>s.split(',').slice(12).map(Number))
assert.deepEqual([...pcm],local)
fs.writeFileSync('build/source.raw',Buffer.from(pcm.buffer,pcm.byteOffset,pcm.byteLength))
