const fs=require('fs'),assert=require('assert')
const mod=new WebAssembly.Module(fs.readFileSync('out/num.wasm'))
assert.deepStrictEqual(WebAssembly.Module.imports(mod),[])
const a=new WebAssembly.Instance(mod).exports
a._initialize()
for(const [name,args,expected] of JSON.parse(fs.readFileSync('out/vectors.json')))assert(a[name+'208'](...args)===expected)
for(let x=-32768;x<=32767;x++)assert(a.encode208(a.decode208(x))===x)
assert(a.encode208(NaN)===0&&a.encode208(Infinity)===32767&&a.encode208(-Infinity)===-32768)
console.log('WASM exact')
