const fs=require("fs"), assert=require("assert");
const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync("out/pocket.wasm"))).exports;
e._initialize()
const pcm=new Int16Array(e.memory.buffer,e.pcm(),384);
assert.equal(e.render()&65535,0)
e.sendEvent(-2)
let ref=fs.readFileSync("out/reference.pcm"),start=performance.now();
for(let i=0;i<4000;i++){
  e.render();
  assert.ok(Buffer.from(pcm.buffer,pcm.byteOffset,768).equals(ref.subarray(i*768,(i+1)*768)),i)
}
console.log("Demo identical for all 768000 stereo frames. WASM milliseconds",performance.now()-start)
e.sendEvent(-1)
e.sendEvent(3<<24|5<<8)
assert.equal((e.render()>>16)&255,5)
new Int16Array(e.memory.buffer,e.bank(),48000).fill(10000)
e.loaded(48000)
e.sendEvent(0x02903c64)
assert.ok((e.render()&65535)>2000)
e.sendEvent(0x02803c00)
for(let i=0;i<10;++i)e.render()
assert.equal(e.render()&65535,0)
console.log("Page change, sampler attack and release passed")
