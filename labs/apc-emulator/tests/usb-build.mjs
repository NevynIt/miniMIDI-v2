// Generate a normal editable MM2 project. Reuse the instrument library from the rack.
import vm from 'node:vm';
import {readFile,writeFile,copyFile} from 'node:fs/promises';
import {join} from 'node:path';
import {header,share} from '../web/standard/designer/tables.js';
import {compileProject} from '../web/standard/native/compiler.js';
const web=new URL('../web/standard/',import.meta.url),dir=process.env.FW_RESULTS;
if(!dir)throw Error('Set FW_RESULTS to a private build directory');
const read=f=>readFile(new URL(f,web),'utf8');
const env=vm.createContext({});
for(const file of ['model','chains','rack-model','rack-sdk','rack-kernel'])vm.runInContext(await read(file+'.js'),env);
const programs=vm.runInContext('Object.values(RackModel.types).filter(t=>t.patch).sort((a,b)=>a.program-b.program)',env);
if(programs.length!==64)throw Error('Expected 64 patches');
const {ArmStudy,miniMidiHeader}=vm.runInContext('({ArmStudy,miniMidiHeader})',env);
// Link the catalogue modules directly for APC. Omit their private sine copies.
const kits=programs.filter(t=>t.patch.kit);
const modules={};
for(const t of kits){
 const file=t.key.substring(6)+'.hpp';
 modules[file]=share(ArmStudy.source(t.key)).source;
}
const rows=programs.map(({name,patch:p})=>{
 const w=p.weights||[],sum=w.reduce((x,y)=>x+y,0);
 const values=[p.attack,Math.ceil(32767/p.decay),Math.round(32767*p.sustain/100),
   p.ratio*10.24,p.index,p.pulse*2.56,p.cutoff,p.sweep,p.noise*2.56,p.bend*10.24,p.tone*10.24,
   ['FM','Additive','Subtractive','Percussion'].indexOf(p.engine),w.length,p.kit];
 return '  {'+values.map(x=>Math.round(x||0)).join(',')+',{'+w.map(x=>Math.round(x*1024/sum)).join(',')+'}}, // '+name;
});
const files={'player.cpp':await read('usb/player.cpp'),'engine.hpp':await read('usb/engine.hpp'),
 'minimidi.hpp':miniMidiHeader,...modules,
 'instrument.hpp':await read('usb/instrument.hpp'),'tables.hpp':header,
 'patches.hpp':'// Generated from rack-model.js by tests/usb-build.mjs\ninline constexpr Program patch[64]={\n'+rows.join('\n')+'\n};\n'};
const project={name:'APC Key 25 mk2 · Standard A + B',format:'q15',root:'instrument',
 units:[{id:'instrument',sources:['player.cpp'],requires:[]}],commands:'60 96',mounts:[],files};
await writeFile(join(dir,'APC.json'),JSON.stringify(project));
await writeFile(new URL('usb/project.json',web),JSON.stringify(project,null,2)+'\n');
const wasm=await compileProject(project,'wasm32',readFile);
await writeFile(new URL('usb/instrument.wasm',web),wasm.bin);
for(const [name,data] of Object.entries(files))await writeFile(join(dir,name),data);
console.log('APC module WASM',wasm.bin.length);
