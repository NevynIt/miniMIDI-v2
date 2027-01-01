import {check,compile,files,example} from '../native/projects.js';
import {parseCommands,preview} from '../native/test-group.js';
import {describe,catalogueProject} from '../native/catalogue.js';
import {makeFirmware,sceneMedia,targets} from './package.js';
import {localProject} from './rack-project.js';
import {slotStart} from '../native/link-project.js';

export async function inspect(file){
 const {inspectHardware}=await import('./hardware.js');
 return inspectHardware(file);
}
export function processor(info){
 if(!info)return '';
 return (info.processors.find(p=>p.id===info.primary)?.platform||'').toLowerCase().match(/^rp(2040|2350)/)?.[0]||'';
}
export function flashLimit(target,hardware){
 const chip=hardware?.processors.find(p=>p.id===hardware.primary);
 const installed=chip?.memory?.find(m=>m.kind==='flash')?.nominalBytes;
 const receiverLimit=targets[target].flash*1024;
 return Math.min(receiverLimit,installed||receiverLimit);
}
export async function source(ctx,selection){
 const {mode,id,project,slot}=selection;
 const {model,graph,name,types,study,header}=ctx;
 let result;
 if(mode==='rack'){
   result=localProject(graph,model,name,{...study,header},selection.input?{id:selection.input,project}:null,selection.loopback===true);
   if(selection.events!==undefined)result.commands=selection.events;
 }else if(mode==='module'){
   const t=describe(types,study).find(t=>t.id===id);
   if(!t)throw Error('Choose a module.');
   result=await catalogueProject(t);
   const commands=Object.entries(t.params).flatMap(([name,spec],i)=>{
     const v=selection.overrides?.[id]?.[name];
     if(v===undefined)return [];
     if(!Number.isFinite(v)||v<spec.min||v>spec.max)throw Error('Check '+name+' for '+t.name);
     return [(256+i)+' '+Math.round(v*1024)];
   });
   result.commands=[result.commands,...commands].filter(Boolean).join('\n');
 }else if(mode==='song'||mode==='gain'){
   result=await example(mode);
   result.commands=mode==='song'?'1 1\n7 127':'7 50';
 }else if(['clip','project'].includes(mode)&&project){
   result=structuredClone(project);
   result.commands??='';
 }else throw Error('Open a native project or choose a source first.');
 if(selection.performance && mode==='rack'){
   const arena=model.arenas.find(p=>p.cpu===0);
   const panel=result.layout.midiInputs.some(p=>['apcMk2','apc'].includes(p.module));
   result.pool={modules:arena.moduleKiB*1024,buffers:arena.limit,other:arena.otherKiB*1024,unit:arena.pool.unit,panel};
   if(panel){
     const instrument=await example('instrument');
     for(const [name,text] of Object.entries(instrument.files))
       result.files['apc/'+name]=(name==='player.cpp'?'#define mm_run mm_panel\n':'')+text;
     result.units.push({id:'panel',sources:['apc/player.cpp']});
     result.units[0].requires.push('panel');
   }
 }
 const destination=slotStart+(slot-1)*(result.pool?.unit??2048);
 result.destination=destination;
 check(result,model.settings.board);
 parseCommands(result.commands);
 return result;
}
// The interactive player and the isolated test use the same compiled group.
export async function compileWasm(project){
 return (await compile(project,'wasm32')).bin;
}
export async function run(project,wasm=null){
 wasm??=await compileWasm(project);
 const result=await preview(wasm,project.format,files(project),parseCommands(project.commands),sceneMedia(project));
 let peak=0;
 for(const v of result.audio)peak=Math.max(peak,Math.abs(v));
 return {wasm,...result,peak};
}
export async function build(project,model,hardware,waveshare=false,ctx){
 const target=model.settings.board;
 if(hardware&&processor(hardware)!==target)throw Error('The main processor in the hardware design does not match the selected target.');
 if(hardware?.requiresReview)throw Error('Open Hardware Designer to resolve the reported hardware issues before preparing this target.');
 const arm=await compile(project,target);

 const flashBytes=Math.min(flashLimit(target,hardware),waveshare?2097152:Infinity);
 if(arm.pool){
   if(!waveshare||!ctx)throw Error('Select the matching WS34641 performance runtime.');
   const usb=hardware?.processors.find(p=>p.id===hardware.primary)?.usb;
   const pc=usb?.ports.find(p=>p.role==='device');
   const path=usb?.modes[0]?.paths.find(p=>p.id===pc?.id);
   const host=usb?.ports.find(p=>p.role==='host');
   const route=usb?.modes[0]?.paths.find(p=>p.id===host?.id);
   const pioHost=route?.controller==='pio';
   if(pioHost && (host.connector!=='USB-C 9'||route.pins?.dp!=='GP12'||route.pins?.dm!=='GP13'||pc?.connector!=='USB-C 6'||path?.controller!=='native'))
     throw Error('Use native device 6 and PIO host 9 on GP12/13.');
   if(!pioHost&&pc&&(pc.connector!=='USB-C 9'||path?.controller!=='pio'||path.pins?.dp!=='GP12'||path.pins?.dm!=='GP13'))
     throw Error('Board Live needs USB-C 9 on GP12 D+ and GP13 D−. Check Hardware Designer.');
   const tempo=[...ctx.graph.nodes.values()].find(n=>n.module==='sequencer')?.values.tempo||120;
   const {makeBoard}=await import('./ws34641.js');
   const {packed,...music}=await makeBoard(project,{arm,flashBytes,pioHost},ctx.types,tempo);
   return {arm,flashBytes,...packed,music};
 }
 const packed=await makeFirmware(project,arm,waveshare?'ws34641-serial.uf2':undefined);
 if(packed.end>flashBytes)throw Error('Flash needs '+packed.end+' bytes including the boot offset. Selected board has '+flashBytes+'.');
 const cpu=model.arenas.find(p=>p.cpu===0);
 const reserve=Math.min(64,cpu?.moduleKiB??64)*1024;
 if((packed.first-1+packed.slots)*2048>reserve)throw Error('Group needs '+packed.slots+' consecutive 2 KiB slots starting at '+packed.first+'. The available module pool has '+Math.floor(reserve/2048)+' slots.');
 return {arm,flashBytes,...packed};
}
