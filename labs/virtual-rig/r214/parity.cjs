const x=new WebAssembly.Instance(new WebAssembly.Module(require('fs').readFileSync('build/demo.wasm'))).exports
for(const [pb,rr] of [[300,100],[400,150],[401,151],[700,400],[701,401]]){
 const rc=x.replay(pb,rr)
 if(rc)throw Error(rc)
 for(let i=0;i<8;i++)console.log(new Uint32Array(x.memory.buffer,+x.rows+i*56,14).join(','))
}
