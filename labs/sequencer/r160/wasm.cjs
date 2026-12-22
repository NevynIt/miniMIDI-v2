const assert=require('node:assert/strict');
const fs=require('node:fs');
const out=process.argv[2];
const bytes=name=>fs.readFileSync(out+'/'+name);
const module160=new WebAssembly.Module(bytes('take.wasm'));
assert.deepEqual(WebAssembly.Module.imports(module160),[]);
for(const block of [1,48,127,256,480]){
  for(const reload of [0,1]){
    const e=new WebAssembly.Instance(module160).exports;
    e._initialize();
    const data=Buffer.from(e.memory.buffer);
    const project=data.subarray(e.archive(),e.archive()+e.archiveBytes());
    if(reload)bytes('ref.bin').copy(project);
    assert.equal(e.start(block,reload),0);
    assert.equal(e.eventTrace()>>>0,reload?0x7c4f6473:0xdb655a8a);
    assert(project.equals(bytes('ref.bin')));
    const pcm=bytes(reload?'reload.pcm':'full.pcm');
    assert(data.subarray(e.pcm(),e.pcm()+pcm.length).equals(pcm));
    if(!reload)console.log('Wasm block',block,'player',e.footprint(),'exact creation and restart');
  }
}
