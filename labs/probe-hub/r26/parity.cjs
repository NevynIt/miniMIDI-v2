// Compare just the logical event fields, never padding.
const fs = require('node:fs');
const {strict: assert} = require('node:assert');
const code = new WebAssembly.Module(fs.readFileSync('build/r26/inspector.wasm'));
assert.deepEqual(WebAssembly.Module.imports(code), []);
const api = new WebAssembly.Instance(code).exports;
api._initialize();
const read = (offset, length) => Buffer.from(api.memory.buffer, offset, length);
const result = JSON.parse(fs.readFileSync(0,'utf-8')).map(args => {
  const size = args[1];
  if (!api.capture(...args)) {
    assert.equal(api.points() | api.events() | api.rows() | api.drops() | api.levels() | api.bins(0),0);
    return null;
  }
  assert.equal(api.bins(2),0);
  assert.equal(api.retained(),99356);
  return {
    samples:read(api.points(),size*12).toString('base64'),
    events:Array.from({length:api.rows()}, (_,i)=>read(api.events()+i*16,13).toString('hex')),
    lost:api.drops(),
    levels:Array.from(new Float64Array(api.memory.buffer,api.levels(),12)),
    bins:[0,1].map(c=>read(api.bins(c),4*(size/2+1)).toString('base64'))
  };
});
process.stdout.write(JSON.stringify(result));
