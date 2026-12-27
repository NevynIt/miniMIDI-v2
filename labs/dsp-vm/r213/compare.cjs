const fs=require('fs'),assert=require('assert')
const mod=new WebAssembly.Module(fs.readFileSync('out/test.wasm'))
const fn=new WebAssembly.Instance(mod,{wasi_snapshot_preview1:{proc_exit(){throw Error('assert')}},env:{abort(){throw Error('abort')}}}).exports
fn._initialize()
const expected=fs.readFileSync('golden.txt','utf8').trim().split('\n').map(Number)
for(let i=0;i<2;i++)assert.deepStrictEqual([...new Int32Array(fn.memory.buffer,fn.replay(),128)],expected)
console.log('WASM replay x2 exact')
