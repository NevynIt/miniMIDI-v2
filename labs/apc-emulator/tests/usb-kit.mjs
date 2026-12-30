// Exercise the normal MM2 module, a linked MIDI → instrument → audio graph
// and both APC views. The only amplitude change on the APC is slot gain.
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import vm from 'node:vm';
import {describe,makeProject} from '../web/standard/native/catalogue.js';
import {compileProject} from '../web/standard/native/compiler.js';
import {makeReference,OP} from '../web/standard/native/protocol.js';
import {testPatch} from '../web/standard/designer/patch.js';
import {localProject} from '../web/standard/designer/rack-project.js';
import {share} from '../web/standard/designer/tables.js';
import {simulator} from '../web/standard/usb/io.js';
const web=new URL('../web/standard/',import.meta.url);
const read=file=>readFile(new URL(file,web),'utf8');
const env=vm.createContext({structuredClone,console});
for(const f of ['model','chains','rack-catalogue','rack-model','rack-sizes','rack-memory','rack-plan','rack-sdk','rack-kernel'])
  vm.runInContext(await read(f+'.js'),env);
const [m,k,b]=vm.runInContext('[RackModel,ArmStudy,BlockPlan]',env);
const entries=describe(m.types,k);
const apc=JSON.parse(await read('usb/project.json'));
const wasm=await readFile(new URL('usb/instrument.wasm',web));
const tap=n=>[1,144,n,127,1,128,n,0];

async function player(project){
  const built=await compileProject(project,'wasm32',readFile);
  const ref=await makeReference(built.bin,'q15');
  const call=(op,...args)=>assert.equal(ref.call(op,...args).rc,0);
  call(OP.init);call(OP.service);
  return (key,velocity)=>{
    call(OP.command,key,velocity);
    const samples=[];
    ref.blocks(16,bytes=>samples.push(...new Int16Array(bytes.buffer,bytes.byteOffset,32)));
    return samples;
  };
}

for(const [bank,id] of ['sound.kit','sound.drums'].entries()){
  const entry=entries.find(t=>t.id===id);
  const file=id.slice(6)+'.hpp';
  assert.equal(apc.files[file],share(entry.source).source,'Refresh the APC build from '+id);
  const single=await player(makeProject(entry,env.miniMidiHeader,await read('native/bridge.hpp')));
  const {rack}=testPatch(m,id);
  const graph=m.compile(rack);
  const connected=await player(localProject(graph,b.calculate(graph,b.fresh()),rack.name,{...k,header:env.miniMidiHeader}));
  const panel=await simulator(wasm);
  // Slot 2, Assign, bank, register 13, program, Play and enable register.
  panel.tick([33,65,bank,20,12,64,20].flatMap(tap));
  const distinct=new Set();
  for(let n=36;n<100;n++){
    if(n===68)panel.tick(tap(85));
    const samples=single(n,100);
    assert(samples.some(Boolean));
    distinct.add(samples.join(','));
    assert.deepEqual(connected(n,100),samples,id+' rack '+n);
    const block=panel.tick([0,144,n,100]);
    assert.deepEqual([...new Int16Array(block.buffer,392,512)],samples.map(s=>(s*92)>>7),id+' APC '+n);
    assert(!single(n,0).some(Boolean));
    assert(!connected(n,0).some(Boolean));
    panel.tick([0,128,n,0]);
  }
  assert.equal(distinct.size,64);
  console.log(id,'64 keys matched as a module, in a rack and on APC A/B');
}
