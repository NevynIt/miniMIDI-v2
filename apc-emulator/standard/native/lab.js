import {createLibrary} from './library.js';
import {Connection,hex,OP} from './protocol.js';
import {example,files,compile,check} from './projects.js';
import {parseCommands,preview,testGroup} from './test-group.js';
import {packGroup} from './group.js';
import {slotStart,slotEnd} from './link-project.js';

const $=id=>document.getElementById(id);
const show=(id,text,state='')=>{ $(id).textContent=text; $(id).dataset.state=state; };
const formatAddress=n=>'0x'+n.toString(16);
const option=(text,value)=>new Option(text,String(value));
const manifest='Project';
const info={
  instrument:'APC Key 25 mk2 · 16 slots and 64 programs. Run plays key 60. Use APC Live for the interactive USB controller.',
  song:'Four units read a song, schedule notes and render PCM. Change command 7 to adjust the trim.',
  gain:'Gain calls a separate scale library. Command 7 sets the level of a test ramp in percent.',
  starter:'One module copies audio window 0 to window 1. Edit process() to change the output.'
};
let project,selected,meta,arm,wasm,reference,connection,context,sound,dirty=false,busy=false;
const slotBytes=2048;
for(let base=slotStart;base<slotEnd;base+=slotBytes)
  $('base').add(option((base-slotStart)/slotBytes+1+' · '+formatAddress(base),base));

function update(){
  for(const el of document.querySelectorAll('button,select,input,textarea')) el.disabled=busy||!project;
  $('open').disabled=busy;
  for(const id of Object.keys(info))$(id).disabled=busy;
  $('connect').disabled=busy||!navigator.serial;
  $('connect').textContent=connection?'Disconnect':'Connect';
  $('stop').hidden=!connection?.board?.live;
  const target=$('target').value;
  const chip=connection?.board?.target;
  const same=chip===target;
  if(!navigator.serial){
    show('serial','Unavailable');
    show('board','Web Serial is unavailable in this browser. You can still build, listen and download both images.');
  }else if(chip){
    show('board',chip.toUpperCase()+' · '+(connection.board.live?'Group running':'Idle')+
      (same?'':' · Select the matching processor and rebuild.'),same?'ok':'error');
  }else show('board','Connect a board running the MM2 receiver.');
  $('transfer').disabled=busy||!same||connection?.board.live||!reference||!arm||!$('trust').checked;
  $('listen').disabled=busy||!reference;
  $('retry').disabled=busy||!wasm;
  $('apcPreview').hidden=!wasm||project?.root!=='instrument'||project.format!=='q15';
  $('remove').hidden=selected===manifest;
}

async function task(work,report='status'){
  if(busy)return;
  busy=true;
  update();
  try{await work()}
  catch(error){
    show(report,error.message||String(error),'error');
    if(report==='status')$('status').scrollIntoView({block:'nearest'});
  }finally{busy=false;update()}
}

function clearAudio(){
  reference=null;
  stopAudio();
  $('signal').removeAttribute('d');
  $('empty').textContent='Build to render the first half second';
  $('empty').hidden=false;
  show('trace','');show('events','');show('digest','');show('measured','');
  $('trust').checked=false;
}
function invalidate(message='Source changed. Build again to test it.'){
  dirty=true;
  arm=wasm=null;
  clearAudio();
  $('size').hidden=true;
  for(const opt of $('base').options)opt.disabled=false;
  show('adjusted','');$('adjusted').hidden=true;
  show('status',message);
  imports();
  update();
}
function imports(){
  const map=$('map');
  map.replaceChildren();
  const line=text=>{
    const p=document.createElement('p');p.textContent=text;map.append(p);
  };
  if(!arm){
    line('Declared calls · build to inspect linked symbols');
    for(const unit of project.units)line(unit.id+' → '+(unit.requires?.join(', ')||'no dependencies'));
    return;
  }
  line(arm.order.join(' → '));
  for(const d of arm.dependencies)line(d.from+' → '+d.to+' · '+d.symbol);
  if(!arm.dependencies.length)line('No cross-unit imports');
}

function activate(file){
  selected=file;
  const editor=$('code');
  editor.value=file===manifest?meta:project.files[file];
  editor.setAttribute('aria-label',file===manifest?'Project manifest':file+' source');
  editor.scrollTop=editor.scrollLeft=0;
  $('tabs').replaceChildren(...[...Object.keys(project.files),manifest].map(name=>{
    const b=document.createElement('button');
    b.textContent=name;b.setAttribute('aria-pressed',name===file);
    b.onclick=()=>activate(name);
    return b;
  }));
  $('remove').hidden=file===manifest;
  numberLines();
}
function numberLines(){
  const n=$('code').value.split('\n').length;
  $('numbers').textContent=Array.from({length:n},(_,i)=>i+1).join('\n');
  $('numbers').scrollTop=$('code').scrollTop;
  show('fileStatus',(selected===manifest?'JSON':'C++17')+' · '+n+' lines');
}
$('code').onscroll=()=>{ $('numbers').scrollTop=$('code').scrollTop; };
$('code').oninput=()=>{
  if(selected===manifest)meta=$('code').value;
  else project.files[selected]=$('code').value;
  numberLines();invalidate();
};
function setUnits(){
  const {name,root,units}=project;
  meta=JSON.stringify({name,root,units},null,2);
  $('unit').replaceChildren(...units.map(u=>option(u.id,u.id)));
  $('unit').value=root;
  show('project',name);
}
function applyManifest(){
  try{
    const {name,root,units}=JSON.parse(meta);
    const next={...project,name,root,units};
    check(next,$('target').value);
    project=next;
    setUnits();
    if(selected===manifest){$('code').value=meta;numberLines()}
  }catch(error){activate(manifest);throw error}
}

function mountList(){
  const slots=files(project);
  $('mounts').replaceChildren(...[0,1].map(i=>{
    const row=document.createElement('div');
    row.className='row mount';
    const label=document.createElement('span');
    label.textContent='File '+i+' · '+(slots[i]?.length||0)+' B';
    const input=document.createElement('input');
    input.type='file';input.hidden=true;
    const mount=document.createElement('button'),remove=document.createElement('button');
    mount.textContent='Choose file';
    remove.textContent='Clear';remove.hidden=!slots[i]?.length;
    mount.onclick=()=>input.click();
    function replace(bytes){
      while(project.mounts.length<=i)project.mounts.push('');
      project.mounts[i]=hex(bytes);
      mountList();invalidate('Data changed. Rebuild to use these files.');
    }
    input.onchange=()=>task(async()=>{
      const f=input.files[0];if(!f)return;
      input.value='';
      if(f.size>2048)throw Error('Each mounted file can hold up to 2 KiB.');
      replace(new Uint8Array(await f.arrayBuffer()));
    });
    remove.onclick=()=>replace(new Uint8Array());
    row.append(label,input,mount,remove);return row;
  }));
}

const designerMode=window.parent===window?null:new URL(location.href).searchParams.get('designer');
if(designerMode){
  document.body.classList.add('embedded',designerMode==='sample'?'embeddedSample':'embeddedEditor');
  if(designerMode==='sample'){
    $('makeClip').textContent='Use rendered clip in firmware';
    $('makeRegion').textContent='Use source region in firmware';
  }else{
    $('sendBuild').hidden=false;
    $('sendBuild').onclick=()=>task(async()=>{
      applyManifest();parseCommands($('commands').value);
      sendToDesigner({...project,commands:$('commands').value});
    });
  }
  window.addEventListener('message',e=>{
    if(e.origin===location.origin&&e.source===window.parent&&e.data?.kind==='designer-stop'){
      $('stopSample').click();stopAudio();
    }
  });
}
function sendToDesigner(project){
  stopAudio();
  window.parent.postMessage({kind:'designer-project',mode:designerMode,project},location.origin);
}
function use(next,key){
  const commands=next.commands??(key==='song'?'1 1\n7 127':key==='gain'?'7 50':'');
  parseCommands(commands);
  next.base??=slotStart;next.mounts??=[];
  check(next,$('target').value);
  if(key==='clip'&&designerMode==='sample')return sendToDesigner(next);
  project=next;
  $('base').value=next.destination??next.base;
  $('format').value=next.format;
  $('commands').value=commands;
  setUnits();
  const url=new URL(location.href);
  if(key==='instrument')url.searchParams.set('instrument','apc');
  else url.searchParams.delete('instrument');
  if(library.byId(next.moduleId))url.searchParams.set('module',next.moduleId);
  else url.searchParams.delete('module');
  if(url.href!==location.href)history.replaceState(null,'',url);
  const description=library.info(next.moduleId)?'Edit the rack kernel below. Build & run tests the loaded source.':'';
  show('about',description||(key==='clip'?'One mono PCM note · command number sets pitch, value sets velocity.':info[key])||
    'Imported project · review the dependencies, files and commands before running.');
  for(const id of ['song','gain','instrument'])$(id).setAttribute('aria-pressed',id===key);
  mountList();
  activate(next.units.find(u=>u.id===next.root).sources[0]);
  invalidate('Clang and LLD load on first build. Your source stays in this browser.');
  dirty=false;
}
const canReplace=()=>!dirty||confirm('Discard unsaved project changes?');
for(const id of ['gain','song','instrument'])$(id).onclick=()=>task(async()=>{
  if(canReplace())use(await example(id),id);
});
$('starter').onclick=()=>task(()=>{
  if(!canReplace())return;
  use({name:'Thru',format:'q15',root:'thru',units:[{id:'thru',sources:['thru.cpp'],requires:[]}],
    files:{'thru.cpp':document.querySelector('#guide pre code').textContent+'\n'}},'starter');
  $('project').scrollIntoView({block:'start'});
});
$('add').onclick=()=>task(()=>{
  const name=$('filename').value.trim(),unit=$('unit').value;
  applyManifest();
  const next=structuredClone(project);
  if(Object.hasOwn(next.files,name))throw Error('That file already exists.');
  next.files={...next.files,[name]:name.endsWith('.cpp')?'#include "module.hpp"\n':'#pragma once\n'};
  if(name.endsWith('.cpp')){
    const owner=next.units.find(u=>u.id===unit);
    if(!owner)throw Error('Choose a unit from the updated manifest.');
    owner.sources.push(name);
  }
  check(next,$('target').value);
  project=next;setUnits();$('filename').value='';
  activate(name);invalidate();
});
$('remove').onclick=()=>task(()=>{
  applyManifest();
  const next=structuredClone(project);
  delete next.files[selected];
  for(const u of next.units)u.sources=u.sources.filter(f=>f!==selected);
  next.units=next.units.filter(u=>u.sources.length);
  for(const u of next.units)if(u.requires)u.requires=u.requires.filter(id=>next.units.some(v=>v.id===id));
  check(next,$('target').value);
  if(!confirm('Remove '+selected+' and any empty unit?'))return;
  project=next;setUnits();activate(Object.keys(next.files)[0]);invalidate();
});
function download(blob,name){
  const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;
  a.click();setTimeout(()=>URL.revokeObjectURL(a.href),30000);
}
$('open').onclick=()=>$('import').click();
$('import').onchange=()=>task(async()=>{
  const f=$('import').files[0];$('import').value='';
  if(!f||!canReplace())return;
  if(f.size>2*1024*1024)throw Error('Open a JSON project up to 2 MiB.');
  use(JSON.parse(await f.text()));
});
$('save').onclick=()=>task(()=>{
  applyManifest();parseCommands($('commands').value);
  const json=JSON.stringify({...project,commands:$('commands').value},null,2);
  const file=new Blob([json],{type:'application/json'});
  if(file.size>2*1024*1024)throw Error('Project exceeds the 2 MiB import limit.');
  download(file,project.root+'.json');dirty=false;
  show('status','Downloaded '+project.root+'.json','ok');
});
$('group').onclick=()=>download(new Blob([packGroup(arm)]),project.root+'-'+arm.target+'.mmg');
$('elf').onclick=()=>download(new Blob([arm.elf]),project.root+'-'+arm.target+'.elf');
$('apcPreview').onclick=()=>playApcBuild(wasm.bin,'../usb/');
$('wasm').onclick=()=>download(new Blob([wasm.bin]),project.root+'.wasm');
$('format').onchange=()=>{project.format=$('format').value;invalidate('Audio format changed. Rebuild both targets.')};
$('base').onchange=()=>{
  project.destination=+$('base').value;
  dirty=true;
  $('trust').checked=false;
  show('measured','');
  if(arm){
    reportBuild();
    show('status','Placement updated. The same group can be loaded again.','ok');
  }
  update();
};
$('target').onchange=()=>{const before=dirty;invalidate('Processor changed. Rebuild for '+$('target').value.toUpperCase()+'.');dirty=before};
$('commands').oninput=()=>{dirty=true;clearAudio();show('status',wasm?'Run again to apply the commands.':'Build to apply the commands.');update()};

function reportBuild(){
  const {bytes,code,data,zero,rodata}=arm.footprint;
  const total=packGroup(arm).length;
  const count=Math.ceil(total/slotBytes);
  for(const opt of $('base').options)opt.disabled=Number(opt.value)+total>slotEnd;
  if(+$('base').value+total>slotEnd){
    $('base').value=slotStart;
    project.destination=slotStart;
    $('memory').open=true;
    show('adjusted','That start slot cannot fit the group. Slot 1 is selected for preview.');
  }else show('adjusted','');
  $('adjusted').hidden=!$('adjusted').textContent;
  arm.destination=+$('base').value;
  const start=(arm.destination-slotStart)/slotBytes;
  $('size').hidden=false;
  show('bytes',bytes.toLocaleString('en-US')+' B · '+arm.target.toUpperCase());
  show('slots',count+' × 2 KiB');
  $('pool').replaceChildren(...Array.from({length:(slotEnd-slotStart)/slotBytes},(_,i)=>{
    const segment=document.createElement('span');
    segment.title='Slot '+(i+1);
    if(i>=start&&i<start+count)segment.className='used';
    return segment;
  }));
  show('breakdown',`${code} code · ${rodata} constants · ${data} data · ${zero} zeroed · ${bytes-code-rodata-data-zero} padding (B)\n${arm.fixups.length} address fixes · ${total-bytes} B placement data\n${formatAddress(arm.destination)} → entry ${formatAddress(arm.entry+arm.destination-arm.base)} · WASM ${wasm.bin.length} B`);
  imports();
}

function plot(audio){
  const path=[];
  for(let i=0;i<600;i++){
    const slice=audio.subarray(i*40,i*40+40);
    const y=s=>72-70*Math.max(-1,Math.min(1,s));
    path.push('M'+i+' '+y(Math.min(...slice)).toFixed(2)+'V'+y(Math.max(...slice)).toFixed(2));
  }
  $('signal').setAttribute('d',path.join(''));
  $('empty').hidden=true;
}
async function render(){
  clearAudio();
  show('status','Running the WebAssembly reference…');
  reference=await preview(wasm.bin,project.format,files(project),parseCommands($('commands').value));
  plot(reference.audio);
  if(project.moduleId){
    const first=reference.first;
    const keys=first.bytes.subarray(128);
    const held=notes=>Array.from(notes,(v,i)=>v?i+' × '+v:'').filter(Boolean).slice(0,8).join(', ');
    const a=held(keys),b=held(first.second);
    const detail=project.moduleId==='oled'?new TextDecoder().decode(keys.subarray(0,5)):
      [a&&'A '+a,b&&'B '+b].filter(Boolean).join(' · ');
    show('events',['First block',detail,'Value '+(first.result/1024)].filter(Boolean).join(' · '));
  }
  show('status','Both targets built. WebAssembly rendered 24,000 samples.','ok');
  show('digest','CRC32 · '+reference.burst.crc.toString(16).padStart(8,'0'));
  show('trace',reference.calls.map(c=>{
    const op=Object.keys(OP).find(key=>OP[key]===c.op);
    return op+(op==='command'?' '+c.code+' '+c.value:'')+' → '+c.result.rc+' · result '+c.result.result;
  }).join('\n'));
}
$('build').onclick=()=>task(async()=>{
  applyManifest();parseCommands($('commands').value);
  arm=wasm=null;clearAudio();$('size').hidden=true;imports();
  show('status','Compiling and linking for '+$('target').value.toUpperCase()+'…');
  const compiled=await compile(project,$('target').value);
  show('status','Building the WebAssembly reference…');
  wasm=await compile(project,'wasm32');
  packGroup(compiled);
  arm=compiled;reportBuild();
  await render();
});
$('retry').onclick=()=>task(render);
async function unlock(){
  context??=new AudioContext();await context.resume();return context;
}
function stopAudio(){sound?.stop();sound=null}
function play(channels){
  const buffer=context.createBuffer(channels.length,channels[0].length,48000);
  channels.forEach((c,i)=>buffer.copyToChannel(c,i));
  sound?.stop();
  sound=context.createBufferSource();sound.buffer=buffer;
  const volume=context.createGain();
  let peak=1;
  for(const c of channels)for(const sample of c)peak=Math.max(peak,Math.abs(sample));
  volume.gain.value=.18/peak;
  sound.connect(volume).connect(context.destination);
  sound.start();
}
$('listen').onclick=()=>task(async()=>{await unlock();play([reference.audio])});
$('trust').onchange=update;
$('connect').onclick=()=>task(async()=>{
  if(connection){
    const c=connection;connection=null;
    await c.close();show('measured','');return;
  }
  const port=await navigator.serial.requestPort();
  const link=new Connection(port);
  await link.open();connection=link;
  show('measured','Receiver recognized.','ok');
},'measured');
$('stop').onclick=()=>task(async()=>{
  const r=await connection.call(OP.stop);
  if(r.rc)throw Error('Stop returned '+r.rc);
  show('measured','Group stopped.');
},'measured');
$('transfer').onclick=()=>task(async()=>{
  const link=connection;
  if(!link||!arm||!reference||!$('trust').checked)return;
  show('measured','Checking receiver…');
  const b=await testGroup(link,arm,files(project),reference,(sent,total)=>show('measured',`Sent ${sent} of ${total} B`));
  show('measured',`Output matched · ${reference.count} blocks\n${formatAddress(link.placement.base)} · ${link.placement.patches} address fixes in ${link.placement.us} µs\n${(b.total/reference.count).toFixed(1)} µs mean · ${b.peak} µs peak · ${b.late} at least 667 µs. Group stopped.`,'ok');
},'measured');
navigator.serial?.addEventListener('disconnect',event=>{
  if(connection?.port!==event.target)return;
  const link=connection;connection=null;
  link.close().catch(()=>{});
  show('measured','Receiver disconnected.','error');update();
});
function jump(){
  if(['#catalogue','#sampler'].includes(location.hash))$(location.hash.slice(1)).open=true;
  if(location.hash==='#receiver'){$('receiver').open=true;$('receiver').scrollIntoView()}
}
addEventListener('hashchange',jump);
jump();
const library=createLibrary({task,show,replace:use,canReplace,play,unlock,stopAudio,download});
task(async()=>{
  const id=new URL(location.href).searchParams.get('module');
  if(library.byId(id))await library.open(id);
  else if(new URL(location.href).searchParams.get('instrument')==='apc')use(await example('instrument'),'instrument');
  else use(await example('song'),'song');
});
