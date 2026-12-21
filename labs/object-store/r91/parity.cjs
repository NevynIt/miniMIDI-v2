const fs = require('node:fs'), crypto = require('node:crypto'), assert = require('node:assert/strict');
const read = f => fs.readFileSync(process.argv[2]+'/r91/'+f);
const mod = new WebAssembly.Module(read('restore.wasm'));
assert.deepEqual(WebAssembly.Module.imports(mod), []);
const api = new WebAssembly.Instance(mod).exports;
api._initialize();
const mem = Buffer.from(api.memory.buffer), disk=mem.subarray(api.image(),api.image()+(8<<20));
const text = pos => mem.toString('utf8',pos,mem.indexOf(0,pos));
const hash = data => crypto.createHash('sha256').update(data).digest('hex');
let count=0, renders=0;
const images={day:read('day.img')};
for(const step of JSON.parse(read('parity.json'))){
  if(fs.lstatSync('/tmp/minimidi-watch-20261219/STOP',{throwIfNoEntry:false}))process.exit(97);
  if(step.reset){ images[step.reset].copy(disk);continue; }
  if(step.keep){ images[step.keep]=Buffer.from(disk);continue; }
  const msg = 'Step '+(++count)+' op '+step.op;
  assert.equal(text(api.action(step.op,step.arg)),step.result,msg);
  assert.deepEqual(JSON.parse(text(api.state())),step.state,msg);
  assert.equal(hash(disk),step.disk,msg);
  if(step.trace){
    renders++;
    const [frames,events]=step.state.meter;
    const trace=[frames*2,frames*2,events*20].map((n,i)=>hash(mem.subarray(api.trace(i),api.trace(i)+n)));
    assert.deepEqual(trace,step.trace,msg);
  }
}
console.log(count,'native/WASM states and FAT16 hashes agree, including', renders,'digital renders.');
