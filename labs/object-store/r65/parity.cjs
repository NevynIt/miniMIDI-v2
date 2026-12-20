// Feed the native handoff to WebAssembly, including its whole-image hashes.
const fs = require('node:fs');
const {join} = require('node:path');
const assert = require('node:assert/strict');
const {createHash} = require('node:crypto');
const read = f => fs.readFileSync(join(process.argv[2], f));
const api = new WebAssembly.Instance(new WebAssembly.Module(read('saves.wasm'))).exports;
api._initialize();
const ram = Buffer.from(api.memory.buffer);
const image = ram.subarray(api.image(), api.image()+(8<<20));
read('night.img').copy(image);
function put(s, offset) {
  const pos = api.buffer()+offset;
  ram.write(s+'\0', pos);
  return pos;
}
const text = pos => ram.toString('utf8',pos,ram.indexOf(0,pos));
const label = i => text(api.label(i));
const get = api.field;
const rows = read('replay.jsonl').toString().trim().split('\n').map(JSON.parse);
for (const row of rows) {
  const {op,name,arg} = row;
  const before = get(16);
  const status = text(api.act(put(op,0),put(name,96),arg));
  const files = {};
  for(let i=0;i<get(0);i++)files[label(i)]=get(20+i);
  assert.deepEqual({op,name,arg,status,writes:get(16)-before,
    current:label(-2),revision:get(2),boot:label(-1),dirty:get(7),writable:get(15),
    tone:[3,4,5,6].map(get),files,sha256:createHash('sha256').update(image).digest('hex')},row);
}
console.log(rows.length+' native/WASM commands and whole FAT16 image hashes matched.');
