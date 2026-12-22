// Verify the exact standalone page, including its embedded volume and WASM.
// No Web Audio, file inputs from the browser, arm emulator or network.
const assert=require('node:assert/strict')
const fs=require('node:fs')
const html=fs.readFileSync('dist/atlas.html','utf8')
function data(id) {
  const match=html.match(new RegExp('id="'+id+'">([A-Za-z0-9+/=]+)</script>'))
  assert(match,id)
  return Buffer.from(match[1],'base64')
}
const wasm=new WebAssembly.Module(data('engine'))
assert.deepEqual(WebAssembly.Module.imports(wasm),[])
const w=new WebAssembly.Instance(wasm).exports
w._initialize()
const memory=Buffer.from(w.memory.buffer)
const pack=data('disk')
assert.ok(pack.equals(fs.readFileSync('build-r132/ATLAS.FAT')))
memory.set(pack,w.volume())
memory[w.volume()+6000]^=1
assert.equal(w.boot(),0)
memory.set(pack,w.volume())
assert.equal(w.boot(),1)
for(const [file,ptr] of [['catalogue',w.plots()],['concert',w.concert()]]){
  const pcm=fs.readFileSync('build-r132/'+file+'.pcm')
  assert(ptr)
  assert(memory.subarray(ptr,ptr+pcm.length).equals(pcm))
  console.log(file,pcm.length/2,'samples exact in shipped WebAssembly')
}
for(let i=0;i<128;i++){
  assert.equal(w.choose(i,0),0)
  assert.equal(w.key(62,96),1)
  const pcm=w.pump()
  assert(memory.subarray(pcm,pcm+768).equals(memory.subarray(w.plots()+i*768,w.plots()+(i+1)*768)))
  w.silence()
}
console.log('128/128 manual WASM attacks match, changed volume refused, no host imports')
