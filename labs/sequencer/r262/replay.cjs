const fs=require('fs'), assert=require('node:assert/strict');
const m=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/edit.wasm'))).exports;
function bar(i) {
  const n=m.render();
  let pad=-1;
  for(let j=0;j<n;j++)if(m.field(j,3)===2)pad=m.field(j,0);
  console.log([i,m.revision(),m.field(0,4),(m.field(1,4)>>8)&127,n,pad].join(','));
}
console.log('bar,revision,firstScene,firstPitch,events,padFrame');
assert.equal(m.init(),0);bar(1);
assert.equal(m.edit(2),0);assert.equal(m.slice(),5);bar(2);
assert.equal(m.slice(),5);assert.equal(m.slice(),0);bar(3);
let i=4;
for(const op of [0,3,1]) {
  assert.equal(m.edit(op),0);
  assert.deepEqual([m.slice(),m.slice(),m.slice()],[5,5,0]);
  bar(i++);
}
