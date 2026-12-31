import {readFile,writeFile} from 'node:fs/promises';
import {join} from 'node:path';
import vm from 'node:vm';
import assert from 'node:assert/strict';
import {describe,makeProject} from '../web/standard/native/catalogue.js';
import {packGroup} from '../web/standard/native/group.js';
import {crc32} from '../web/standard/native/protocol.js';
import {compileProject} from '../web/standard/native/compiler.js';
const web=new URL('../web/standard/',import.meta.url);
const read=f=>readFile(new URL(f,web),'utf8');
const env=vm.createContext({});
for(const file of ['model','chains','rack-model','rack-sdk','rack-kernel','rack-sizes'])vm.runInContext(await read(file+'.js'),env);
const [types,api,sizes]=vm.runInContext('[RackModel.types,ArmStudy,RackImageSizes]',env);
const desc=describe(types,api);
const results=(await readFile(join(process.env.FW_RESULTS,'checked.jsonl'),'utf8')).trim().split('\n').map(s=>JSON.parse(s));
assert.equal(new Set(results.map(r=>r.id)).size,120);
const updated={
 'sound.kit':'Eight percussion instruments per group of keys and eight tunings. Each key has its own attack and decay. The input gate controls release.',
 'sound.drums':'Electronic drum kit with eight percussion instruments per group of keys, eight tunings and shorter tails. The input gate controls release.',
 sequencer:'32 steps per pattern, up to 128 simultaneous pitches per step with velocity. Modes 0–4 stop, play, overdub, replace and erase. Gate and tempo are adjustable.',
 midiChannel:'One to eight notes, with latest, lowest or highest priority. Releasing a note restores a previously held key.',
 audioChannel:'Two independently adjustable inputs with mute, summed in wide precision and saturated after a one-block gain ramp.',
 analysis:'Threshold gate with hysteresis and release. Spectrum mode measures twelve semitones starting at A2 over 1,024 decimated samples and triggers notes from the selected root.',
 echo:'Interpolated echo with a 1–500 ms tap, feedback and dry/wet blend. Eight kHz delay line.',
 drive:'Adjustable pre-gain, clipping, tone smoothing and wet/dry blend.',
 room:'Four damped combs and two all-pass stages at 24 kHz. Set the decay with Amount and damping with Time.',
 oled:'Renders a five-character note or value label and a bar meter on one 128-column OLED page in the second output window. The display bus remains external.'
};
const data=JSON.parse(await read('report/r588.json'));
delete data.status.Reduced;
data.status.Kernel='Implements the block operation. See the two board timings for each stock kernel and its connected test rack.';
const bridge=await read('native/bridge.hpp');
data.headers['bridge.hpp']=bridge;
const groups={};
for(const t of data.items){
 const d=desc.find(x=>x.id===t.id);
 const row=results.find(x=>x.id===t.id);
 groups[t.id]={};
 for(const target of ['rp2040','rp2350']){
   t.raw[target].bytes=sizes[t.id][target].bytes;
   const bytes=row[target].bytes;
   groups[t.id][target]=bytes;
   Object.assign(t.groupBuild[target],{mmg:bytes,slots:Math.ceil(bytes/2048)});
 }
 if(!updated[t.id])continue;
 const p=makeProject(d,env.miniMidiHeader,bridge);
 data.files[t.id]=p.files['module.cpp'];
 Object.assign(t,{params:d.params,inputs:d.inputs,outputs:d.outputs,detail:updated[t.id],checks:'R590 · 750 blocks per target, isolated and connected.',updated:true});
 const kit=types[t.id].patch?.kit;
 if(kit){
   t.patch=types[t.id].patch;
   t.used=['wave'];
   t.checks='R594 · 64 keys, four voices and release. Isolated and connected builds replayed in Arm emulation.';
 }
 if(t.status==='Reduced')t.status='Kernel';
 for(const target of ['rp2040','rp2350','wasm32']){
   const image=await compileProject(p,target,readFile);
   if(kit){
     // Old instrument timings cannot be carried forward to a different binary.
     t.groupBuild[target]={bytes:image.bin.length};
     if(target==='wasm32')continue;
     const payload=packGroup(image);
     assert.equal(crc32(payload).toString(16),row[target].group,t.id+' mismatched evidence');
     Object.assign(t.groupBuild[target],{mmg:payload.length,slots:Math.ceil(payload.length/2048)});
   }else t.groupBuild[target].bytes=image.bin.length;
 }
}
await writeFile(new URL('native/group-sizes.json',web),JSON.stringify(groups,null,2)+'\n');
await writeFile(new URL('report/catalogue.json',web),JSON.stringify(data)+'\n');
