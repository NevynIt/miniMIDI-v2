import {createKeys} from './sampler/keys.js';
import {describe,catalogueProject} from './catalogue.js';

const $=id=>document.getElementById(id);
export function createLibrary({task,show,replace,canReplace,play,unlock,stopAudio,download}){
  const entries=describe(RackModel.types,ArmStudy);
  const family=$('category'),search=$('search'),select=$('selection');
  for(const name of new Set(entries.map(t=>t.group)))family.add(new Option(name,name));
  const byId=id=>entries.find(t=>t.id===id);
  function info(id){
    const t=byId(id);
    return t?`${t.group} · ${t.name} · ${t.inputs.join(', ')||'Input adapter'} → ${t.outputs.join(', ')||'Output adapter'} · ${t.inventory}`:'';
  }
  let costs={};
  fetch(new URL('group-sizes.json',import.meta.url)).then(r=>r.json()).then(data=>{
    costs=data;details();
  }).catch(()=>{}); // The linked image remains authoritative after a rebuild.
  function details(){
    show('moduleInfo',info(select.value)||'No matching module. Try another name or family.');
    const size=costs[select.value];
    const label=b=>b+' B / '+Math.ceil(b/2048)+(b<=2048?' slot':' slots');
    show('moduleSize',size?'Q15 group · RP2040 '+label(size.rp2040)+' · RP2350 '+label(size.rp2350):'');
    $('openModule').hidden=!select.value;
    $('hearModule').hidden=!Object.hasOwn(RackVoices,select.value);
  }
  function filter(){
    const words=search.value.toLowerCase().trim().split(/\s+/);
    const matches=entries.filter(t=>(!family.value||t.group===family.value)&&
      words.every(w=>[t.name,t.group,t.id,t.inventory].join(' ').toLowerCase().includes(w)));
    const previous=select.value;
    select.replaceChildren(...matches.map(t=>new Option(t.name,t.id)));
    if(matches.some(t=>t.id===previous))select.value=previous;
    show('catalogueCount',matches.length===entries.length?entries.length+' modules':matches.length+' / '+entries.length);
    details();
  }
  search.oninput=family.onchange=filter;select.onchange=details;
  filter();
  async function open(id){
    const t=byId(id);
    if(!t)throw Error('Unknown module.');
    const project=await catalogueProject(t);
    replace(project,'catalogue');
    select.value=t.id;
    details();
    $('catalogue').open=true;
    $('sampler').open=false;
  }
  $('hearModule').onclick=()=>task(async()=>{
    await unlock();
    const data=await audition(select.value);
    play([data]);
  },'moduleInfo');
  $('openModule').onclick=()=>task(async()=>{if(canReplace())await open(select.value)});
  search.onkeydown=e=>{if(e.key==='Enter'&&select.value)$('openModule').click()};

  let bank,collection,api;
  const status=(text,state='')=>show('sampleStatus',text,state);
  const program=$('program'),note=$('sampleNote'),velocity=$('sampleVelocity');
  const keys=createKeys({unlock,stopAudio,selection:()=>[bank,+program.value],voice:(...args)=>api.player(...args),status});
  function clear(){
    stopAudio();
    for(const id of ['plots','miniPlot','fluidPlot'])$(id).hidden=true;
  }
  function reset(){
    bank=null;
    keys.bind();
    clear();
    for(const id of ['audition','sampleActions','clipHint'])$(id).hidden=true;
  }
  function sampleTask(fn){
    return task(async()=>{
      api??=await import('./sampler/render.js');
      await fn();
    },'sampleStatus');
  }
  const path=$('samplePath'),pack=$('samplePack');
  function showPreset(){
    clear();
    keys.bind();
    const p=bank.index.presets[+program.value];
    const info=bank.kind==='PCM kit'?p.zones.length+' samples · MIDI keys match PCM slot numbers':bank.kind?`${bank.kind} · ${bank.index.presets.length} ${bank.kind.endsWith('project')?'scenes':'sounds'}`:
      `${p.zones.length} regions · MIDI ${Math.min(...p.zones.map(z=>z.lo))}–${Math.max(...p.zones.map(z=>z.hi))}`;
    const hint=bank.region?' · original pitch at note 60':bank.kind==='Tracks synth'?' · approximate synthesis':'';
    status(`${path.selectedOptions[0].textContent} · ${info}${hint}`+
      (bank.index.warnings.length?'\n'+bank.index.warnings.slice(0,4).join(' · '):''));
  }
  const scene=()=>bank.kind?.endsWith('project');
  async function index(kit=false){
    reset();
    status('Indexing sample regions…');
    bank=await api.openBank(collection.files,path.value);
    if(kit)bank=await bank.kit();
    $('asKit').hidden=!bank.kit&&!kit;
    $('asKit').textContent=kit?'Individual samples':'Play as kit';
    $('saveIndex').hidden=!bank.index.bytes;
    const options=bank.index.presets.map((p,i)=>({p,i})).sort((a,b)=>a.p.bank-b.p.bank||a.p.program-b.p.program);
    const label=p=>scene()||bank.region?p.title:`${p.bank} / ${p.program} · ${p.title}`;
    program.replaceChildren(...options.map(({p,i})=>new Option(label(p),i)));
    program.parentElement.hidden=kit;
    $('programLabel').textContent=scene()?'Scene':bank.region?'Sample':'Bank / program';
    for(const input of [note,velocity])input.parentElement.hidden=!!scene();
    $('auditionMini').textContent=scene()?'▶ Play scene':bank.region?'▶ Play sample':'▶ miniMIDI';
    $('makeScene').hidden=!bank.toFirmware||!document.body.classList.contains('embeddedSample');
    $('compactChoice').hidden=$('makeScene').hidden||!scene();
    $('compactScene').checked=false;
    $('makeScene').textContent=scene()?'Use whole scene in firmware':'Use patch in firmware';
    $('makeRegion').hidden=!!bank.play&&!bank.region;
    $('clipHint').textContent=!$('makeScene').hidden?
      'Use the native Circuit player for the selected scene or patch. The clip option stores only a 500 ms recording.':
      $('makeRegion').hidden?
      'Open the first 500 ms of this preview as a four-voice C++ clip for Pico.':
      'Build a four-voice Pico project from 500 ms of playback or the first matching source region. A region keeps up to 24,000 mono frames, original tuning and any complete sustain loop.';
    for(const id of ['audition','sampleActions','clipHint'])$(id).hidden=false;
    $('auditionFluid').hidden=!bank.sf;
    showPreset();
    if(kit){
      const zones=bank.index.presets[0].zones;
      if(!zones.some(z=>z.root===+note.value))note.value=zones[0].root;
      $('keyboard').open=true;
    }
  }
  function choosePack(){
    const paths=collection.packs?.get(pack.value)??collection.paths;
    path.replaceChildren(...paths.map(name=>new Option(collection.labels?.get(name)||name,name)));
    $('pathLabel').hidden=paths.length===1;
    return index();
  }
  async function choose(list){
    reset();
    $('packLabel').hidden=$('pathLabel').hidden=true;
    collection=null;
    status('Reading local files…');
    collection=await api.importFiles(list);
    const packs=collection.packs?[...collection.packs.keys()]:[];
    const title=name=>name.split('/').pop()||'Other files';
    const counts=new Map();
    for(const name of packs)counts.set(title(name),(counts.get(title(name))??0)+1);
    pack.replaceChildren(...packs.map(name=>{
      const unique=counts.get(title(name))===1;
      return new Option(unique?title(name):name,name);
    }));
    $('packLabel').hidden=!packs.length||packs.length===1&&!packs[0];
    await choosePack();
  }
  pack.onchange=()=>sampleTask(choosePack);
  path.onchange=()=>sampleTask(index);
  program.onchange=showPreset;
  note.oninput=velocity.oninput=clear;
  for(const [button,field] of [['chooseFiles','sampleFiles'],['chooseFolder','sampleFolder']]){
    $(button).onclick=()=>$(field).click();
    $(field).onchange=()=>{
      const list=[...$(field).files];
      $(field).value='';
      if(list.length)sampleTask(()=>choose(list));
    };
  }
  $('refSF').onclick=()=>sampleTask(()=>choose(api.referenceFiles()));
  $('refDS').onclick=()=>sampleTask(()=>choose(api.referenceFiles(true)));
  $('timgm').onclick=()=>sampleTask(async()=>{
    status('Loading TimGM6mb…');
    const r=await fetch(new URL('sampler/TimGM6mb.sf2',import.meta.url));
    if(!r.ok)throw Error('The TimGM bank is unavailable.');
    await choose([new File([await r.blob()],'TimGM6mb.sf2')]);
  });
  $('stopSample').onclick=()=>{stopAudio();keys.stop()};
  $('asKit').onclick=()=>sampleTask(()=>index(bank.kind!=='PCM kit'));
  $('saveIndex').onclick=()=>{
    download(new Blob([bank.index.bytes],{type:'application/octet-stream'}),'instrument.mmi');
    const first=bank.index.sources[0];
    status(bank.index.bytes.length+' B MMI1 index · Keep the original files at their relative paths, starting with '+first.path+'.');
  };
  function selection(){
    if(bank&&scene())return [bank,+program.value,60,127];
    if(!bank||!note.value||!velocity.value||!note.validity.valid||!velocity.validity.valid)
      throw Error('Use an integer note from 0 to 127 and velocity from 1 to 127.');
    return [bank,+program.value,+note.value,+velocity.value];
  }
  async function render(fluid){
    keys.stop();
    const args=selection();
    status(fluid?'Rendering in FluidSynth…':'Rendering in miniMIDI…');
    const data=await (fluid?api.fluidSynth:api.miniMidi)(...args);
    const {peak,rms}=api.stats(data);
    const panel=$(fluid?'fluidPlot':'miniPlot');
    $('plots').hidden=panel.hidden=false;
    const ctx=panel.querySelector('canvas').getContext('2d');
    ctx.clearRect(0,0,600,80);
    ctx.strokeStyle=fluid?'#c5abfc':'#63e4c1';
    ctx.beginPath();
    for(let i=0;i<600;++i){
      const a=Math.floor(data.left.length*i/600),end=Math.ceil(data.left.length*(i+1)/600);
      const samples=data.left.subarray(a,end);
      const scale=38/Math.max(.0001,peak);
      ctx.moveTo(i,40-scale*Math.min(...samples));
      ctx.lineTo(i,40-scale*Math.max(...samples));
    }
    ctx.stroke();
    panel.querySelector('p').textContent=`Peak ${peak.toFixed(4)} · RMS ${rms.toFixed(4)}`+
      (data.info?' · '+data.info:fluid?'':` · ${data.attacks} attacks · ${data.starved} starved · ${data.missing} missing`);
    const warnings=bank.index.warnings;
    const details=scene()?bank.kind:`Note ${note.value} · Velocity ${velocity.value}`;
    const name=bank.index.presets[+program.value].title;
    const silent=data.silence||(scene()?'Silent scene. '+data.info:'This note is silent. Check the key and velocity ranges.');
    const summary=peak?`${details} · 48 kHz`:silent;
    status(`${name} · ${summary}`+(warnings.length?'\n'+warnings.slice(0,4).join(' · '):''),peak?'ok':'error');
    return data;
  }
  for(const [button,fluid] of [['auditionMini',false],['auditionFluid',true]])
    $(button).onclick=()=>sampleTask(async()=>{
      await unlock();
      const audio=await render(fluid);
      play([audio.left,audio.right]);
    });
  $('makeScene').onclick=()=>sampleTask(async()=>{
    if(!canReplace()||!bank.toFirmware)return;
    status('Preparing the native player and original media…');
    replace(await bank.toFirmware(+program.value,+note.value,+velocity.value,scene()&&$('compactScene').checked),'clip');
    status('Circuit player ready.');
  });
  $('makeClip').onclick=()=>sampleTask(async()=>{
    if(!canReplace())return;
    const audio=await render(false);
    replace(await api.clipProject(audio,scene()?60:+note.value,bank.index.presets[+program.value].title),'clip');
    $('project').scrollIntoView({block:'start'});
  });
  $('makeRegion').onclick=()=>sampleTask(async()=>{
    if(!canReplace())return;
    const {project,summary}=await api.regionProject(...selection());
    replace(project,'clip');
    show('about',summary);
    $('project').scrollIntoView({block:'start'});
  });
  return {open,info,byId};
}

// Directly play the linked stock image. Build & run covers source edits.
export async function audition(id){
  const bin=Uint8Array.from(atob(RackVoices[id]),ch=>ch.charCodeAt(0));
  const {instance}=await WebAssembly.instantiate(bin);
  const {memory,__heap_base,rack_process}=instance.exports;
  const call=__heap_base.value,a=call+36,b=a+196,out=b+196,thru=out+196;
  new Int32Array(memory.buffer,call,9).set([a,b,out,thru,100*1024,0,0,0,thru+196]);
  const keys=new Uint8Array(memory.buffer,a+64,128);
  const data=new Int16Array(memory.buffer,out,32);
  const sound=new Float32Array(48000);
  keys[60]=104;
  for(let offset=0;offset<sound.length;offset+=32){
    if(offset===41600)keys[60]=0;
    rack_process(call);
    for(let i=0;i<32;++i)sound[offset+i]=data[i]/32768;
  }
  return sound;
}
