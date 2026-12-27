const fs=require('node:fs'),assert=require('node:assert/strict');
const p=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/apc.wasm'))).exports;
assert.equal(p.start(),1);
for(const line of fs.readFileSync('inputs.txt','utf8').trim().split('\n')){
 const [op,c,s,n,v]=line.split(' ').map(Number);
 const r=[()=>p.send_packet(c,s,n,v),p.apply,p.rival,()=>p.refuse(v),p.refresh][op]()||0;
 console.log([op,r,p.field(8),p.field(0),p.field(5)&255,p.field(7),p.field(9),p.field(10),op?0:p.field(12),op===4?p.lamp(0):0,op===4?p.lamp(1):0].join(','));
}
