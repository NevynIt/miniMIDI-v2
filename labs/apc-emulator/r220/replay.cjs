const fs=require('node:fs'),assert=require('node:assert/strict');
const p=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/panel.wasm'))).exports;
assert.equal(p.begin(400),0);
for(const line of fs.readFileSync('inputs.txt','utf8').trim().split('\n')){
 assert.equal(p.step(...line.split(' ').map(Number)),0);
 for(let i=0;i<p.field(0,0);i++)console.log([5,6,7,8,9,10,11].map(k=>p.field(i,k)).join(','));
}
