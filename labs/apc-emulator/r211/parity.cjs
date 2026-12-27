const fs=require('node:fs'),assert=require('node:assert/strict');
const read=name=>fs.readFileSync('build/'+name);
const p=new WebAssembly.Instance(new WebAssembly.Module(read('pixel.wasm'))).exports;
const bytes=(ptr,n)=>new Uint8Array(p.memory.buffer,ptr,n);
bytes(p.capture(),115200).set(read('start.rgb'));
for(let i=0;i<4;i++){
 assert.equal(p.reset(i,255),0);
 assert.equal(p.tick(7),6);
 assert.deepEqual([p.submit(0),p.submit(1),p.submit(0)],[0,3,0]);
 for(let frame=0;frame<2;frame++){
   let r;
   for(let n=0;n<226;n++){r=p.tick(256);if(r!==6)break}
   assert.equal(r,7);
   assert.deepEqual(Buffer.from(bytes(p.wire(),p.info(3))),read(i+'.bin'));
 }
 console.log([i,...[3,10,7,8,9,12,13].map(k=>p.info(k)),p.info(11).toString(16)].join(','));
}
