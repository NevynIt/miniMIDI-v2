const fs=require("fs"),assert=require("assert"),crypto=require("crypto");
const data=fs.readFileSync("build-r159/take.wasm");
const mod=new WebAssembly.Module(data);
assert.deepStrictEqual(WebAssembly.Module.imports(mod),[]);
const api=new WebAssembly.Instance(mod).exports;
api._initialize();
const pcm=Buffer.alloc(48000*4);
for(const block of [1,32,48,127,256]){
    const size=api.start();
    assert(size>0);
    for(let i=0;i<48000;i+=block){
        const n=Math.min(block,48000-i);
        const ptr=api.render(n);
        assert(ptr);
        pcm.set(new Uint8Array(api.memory.buffer,ptr,n*4),i*4);
    }
    const trace=(api.trace()>>>0).toString(16);
    assert(fs.readFileSync("build-r159/ref.txt","utf8").includes("trace "+trace));
    assert.deepStrictEqual(pcm,fs.readFileSync("build-r159/ref.pcm"));
    console.log("wasm",data.length,"bytes, player",size,"block",block,"trace",trace,
        crypto.createHash('sha256').update(pcm).digest("hex"));
}
