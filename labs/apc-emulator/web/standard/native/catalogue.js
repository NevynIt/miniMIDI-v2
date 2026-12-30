// The editor and the planner share the rack definitions, kernels and headers.
// This also lets a saved project rebuild without consulting a newer catalogue.
export function describe(types,study){
  return Object.values(types).map(t=>({
    id:t.key,name:t.name,group:study.engine(t)||t.group,inventory:t.inventory,
    inputs:Object.keys(t.inputs),outputs:Object.keys(t.outputs),params:t.parameters,
    stateWords:t.stateWords||64,source:study.source(t.key)
  }));
}
function fixture(t){
  if(t.id==='channelDemux')return '60 104\n260 1024';
  if(t.id==='cc')return '260 65536';
  if(['hid','encoder','buttons'].includes(t.id))return '260 1024';
  if(t.group==='Parameters')return '256 2048\n257 3072';
  if(['apc','apcMk2'].includes(t.id))return '12 100\n260 49152';
  if(t.id==='sequencer')return '60 104';
  if(t.id==='arp'||t.id==='split')return '48 100\n67 85';
  if(t.id==='midiMux'||t.id==='channelMux')return '60 104\n195 93';
  if(t.id==='transpose')return '60 104\n256 7168';
  if(['Sources','Surfaces','MIDI','Displays & lights'].includes(t.group)||
    t.id.startsWith('sound.')||/midi|gate|tdmMidi/i.test(t.id))return '60 104';
  return '';
}
export function makeProject(t,header,bridge){
  const values=Object.entries(t.params).map(([name,p],i)=>
    '  {'+[p.value,p.min,p.max].map(n=>Math.round(n*1024)).join(', ')+'},  // '+(256+i)+' '+name+' (Q10)');
  const settings=`
// Commands 0..127 set held velocities on A, 128..255 on B.
// Controls 256..259 and A/B input values 260..261 use Q10.
namespace rack {
struct Setting { int initial, low, high; };
constexpr Setting settings[4]={
${values.join('\n')}
};
}
#include "bridge.hpp"
`;
  const source=t.source+(t.stateWords>64?'\n#define RACK_PRIVATE_WORDS '+t.stateWords+'\n':'')+settings;
  return {name:t.name,format:'q15',root:'rack',units:[{id:'rack',sources:['module.cpp'],requires:[]}],
    files:{'module.cpp':source,'bridge.hpp':bridge,'minimidi.hpp':header},
    commands:fixture(t),mounts:[],moduleId:t.id};
}
export async function catalogueProject(t){
  const response=await fetch(new URL('bridge.hpp',import.meta.url));
  if(!response.ok)throw Error('Missing rack adapter.');
  return makeProject(t,globalThis.miniMidiHeader,await response.text());
}
