const fs=require('node:fs'), crypto=require('node:crypto'), assert=require('node:assert/strict');
const api=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2]))).exports;
api._initialize();
const hash=(pos,bytes)=>crypto.createHash('sha256').update(new Uint8Array(api.memory.buffer,pos,bytes)).digest('hex');
for(const sd of [1,0,1]){
  assert.equal(api.demo138(sd)>>>0,0xd0b8ddb6);
  assert.equal(hash(api.audio138(),307200),'4e76f01840688ff08b5697658991462e467bbf9192ad2baeb9bfc4ef7f852d48');
  assert.equal(hash(api.fixture138(),1573376),'8c99d1bae130bb2fad48110573ff644143e3051c73863d11e30a66dba696c1cb');
  assert.equal(hash(api.fixture138()+1573376,180),'a78d20c1176be1aa03a6b85998d96f4dd4dfb4837244c07895957ac5ccf8fef1');
}
console.log('WASM saved sample, preset and stereo R134 output matched native on SD, USB and SD again.');
