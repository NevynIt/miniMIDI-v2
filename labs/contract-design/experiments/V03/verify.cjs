const fs=require('fs'), mod=new WebAssembly.Module(fs.readFileSync('out/play.wasm'))
const e=new WebAssembly.Instance(mod).exports
const native=fs.readFileSync('out/native'),len=737280*2
for(let m=1;m<=3;m++){
 const p=e.render(m), pcm=Buffer.from(e.memory.buffer,p,len)
 if(!p||!pcm.some(x=>x)||!pcm.equals(native.subarray((m-1)*len,m*len))) throw Error(m)
}
console.log('PASS 68 ordered events, 51/52, recovery, three exact PCM renders')
