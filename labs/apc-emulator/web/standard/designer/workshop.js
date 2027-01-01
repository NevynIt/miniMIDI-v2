'use strict';
// The planner owns the rack and its allocation. The workshop owns the selected
// build input and discards results whenever those inputs or the target change.
const MediaTools = [
 ['Circuit Tracks','Sessions with drum samples and retrigger cuts','Native scene · RP2040 + RP2350'],
 ['Circuit Rhythm','Sessions with one active sample per track','Native scene · RP2040 + RP2350'],
 ['Circuit synth patches','Tracks patches and banks · approximate synthesis','Native patch · RP2040 + RP2350'],
 ['Circuit PCM kit','WAVs, the sample map and playable keys','One region'],
 ['SoundFont','miniMIDI PCM16 banks and presets','One region or note'],
 ['FluidSynth','Browser reference player for SoundFont banks','Comparison only'],
 ['Decent Sampler','Loose .dspreset and WAV files','One region or note'],
 ['PCM sampler','Four voices with tuning and a complete sustain loop','Native C++ project']
];

function firmwareWorkshop(host) {
 const root=$('rackEditor'),esc=escapeRack;
 const api=()=>import('./prepare.js');
 const sizes=new Map(),testRacks=new Map(),scope=new Map();
 let state={mode:'rack',id:'sound.piano',slot:1},query='',hardware=null,hardwareText='';
 const requested=new URL(location.href).searchParams.get('module');
 if(requested&&Object.hasOwn(RackModel.types,requested)){state.mode='module';state.id=requested}
 let key='',revision=0,status='',notice='',busy=false,trial=null,firmware=null,project=null;
 let comparison=[],checking=0;
 let audio,sound,dialog,frame,frameMode,testing=false,take=null,cancelCapture=false;
 const hx=v=>'0x'+v.toString(16).padStart(8,'0');
 const bytes=n=>n.toLocaleString('en-US')+' B';
 const menu=(value,label,current)=>`<option value="${esc(value)}" ${value===current?'selected':''}>${esc(label)}</option>`;
 const button=(action,label,cls='',off=false)=>`<button type="button" class="${cls}" data-fw="${action}" ${off?'disabled':''}>${esc(label)}</button>`;
 const pick=(id,label,ext)=>`<label class="file-label">${label}<input type="file" id="${id}" accept="${ext}"></label>`;
 const details=(title,body)=>`<details><summary>${esc(title)}</summary>${body}</details>`;
 const rows=list=>`<dl>${list.map(([name,v])=>`<div><dt>${esc(name)}</dt><dd>${esc(v)}</dd></div>`).join('')}</dl>`;
 const bars=list=>{
   const total=list.reduce((s,[,b])=>s+b,0);
   return `<div class="fw-bar" aria-hidden="true">${list.map(([,n],i)=>`<i class="c${i}" style="width:${100*n/(total||1)}%"></i>`).join('')}</div>
    <div class="fw-legend">${list.map(([k,n],i)=>`<span><i class="c${i}"></i>${esc(k)} <b>${bytes(n)}</b></span>`).join('')}</div>`;
 };
 function stop(){if(sound){sound.stop();sound=null}}
 function invalidate(){
   stop();revision++;busy=false;project=trial=firmware=take=null;status=notice='';
 }
 function context(){
   return {model:host.model(),graph:host.plan(),name:host.rack().name,types:RackModel.types,study:ArmStudy,header:globalThis.miniMidiHeader};
 }
 let boardName='';
 // Each assignment is an editable CC module, with a parameter cable or a
 // live register/insert destination. No device ID from the browser is saved.
 let mappingOpen=false;
 const previews=new Map();
 function sampleControls(){
   const layers=[...host.plan().nodes.values()].filter(n=>n.choices.some(k=>RackModel.types[k].patch?.sample));
   if(!layers.length)return '';
   return '<details open><summary>microSD samples</summary><p>Each layer has its own WAV. The project saves the path. For browser playback, attach a local copy. Reserve sample memory under Memory → Other.</p>'+
     layers.map(n=>{
       const {path='',root=60,kib=32}=n.sample||{};
       const file=previews.get(n.id);
       return `<fieldset data-sample="${esc(n.id)}"><legend>${esc(n.label)}</legend>
       <label>WAV path on card<input name="path" value="${esc(path)}" placeholder="Samples/Piano.wav"></label>
       <label>Root MIDI note<input name="root" type="number" min="0" max="127" value="${root}"></label>
       <label>Memory in KiB<input name="kib" type="number" min="4" max="255" value="${kib}"></label>
       <label class="file-label">Local preview · ${file?.path===path?esc(file.wav.name):'Choose WAV'}<input type="file" name="wav" accept=".wav"></label>
       </fieldset>`;
     }).join('')+'</details>';
 }
 function controls(){
   const graph=host.plan(),rack=host.rack();
   const nodes=[...graph.nodes.values()];
   const inputs=nodes.filter(n=>(n.kind==='surface'||n.module==='midiIn')&&
     !graph.edges.some(e=>e.to===n.id&&e.toPort==='in'));
   if(!inputs.length)return '';
   const destinations=[];
   for(const node of nodes){
     const label=node.label+' · '+node.id+' · ';
     if(node.switchable&&((node.kind==='generator'&&(node.choices.length>1||node.layerList))||
       ['biquad','pan','room','echo','drive'].includes(node.kind)))
       destinations.push([node.id+':@',label+(node.kind==='generator'?'program':'on / off')]);
     for(const pin of Object.keys(node.definition.parameters))
       if(!inputs.includes(node)&&!rack.cables.some(c=>c.to===node.id&&c.in===pin))
         destinations.push([node.id+':'+pin,label+pin]);
   }
   const assignments=nodes.filter(n=>n.module==='cc');
   const name=id=>graph.nodes.get(id)?.label||'Any input';
   const list=assignments.map(n=>{
     const lines=rack.cables.filter(c=>c.from===n.id).map(c=>name(c.to)+' · '+c.in);
     if(n.liveTarget)lines.push(name(n.liveTarget)+' · '+(graph.nodes.get(n.liveTarget).kind==='generator'?'program':'on / off'));
     return `<div class="fw-tools"><span>${esc(name(n.midiSource))} · ${n.channel?'Ch '+n.channel:'All'} · CC ${n.cc} → ${esc(lines.join(', ')||'Unpatched')}</span>${button('dropCC:'+n.id,'Remove')}</div>`;
   }).join('');
   const first=inputs[0];
   return `<details id="fwMappings" ${mappingOpen?'open':''}><summary>MIDI controls · ${assignments.length}</summary>
     <p>Map a knob, pedal or fader to a rack control. A program changes one sound layer. An on / off control switches at 64. Use Design to edit the CC module, learn a controller or change its range.</p>
     ${list}<div class="fw-tools">
     <label>From<select id="fwCCSource">${inputs.map(n=>menu(n.id,n.label+' · '+n.id,first.id)).join('')}</select></label>
     <label>Channel<select id="fwCCChannel">${Array.from({length:17},(_,i)=>menu(i,i||'All',first.values.channel||0)).join('')}</select></label>
     <label>CC number<input type="number" id="fwCCNumber" min="0" max="119" step="1" value="${first.values.cc??1}"></label>
     <label>Destination<select id="fwCCDest">${destinations.map(([v,t])=>menu(v,t,'')).join('')}</select></label>
     ${button('addCC','Add mapping','',!destinations.length)}</div></details>`;
 }
 function addControl(){
   const id=$('fwCCSource').value,channel=+$('fwCCChannel').value;
   const source=host.plan().nodes.get(id),cc=$('fwCCNumber').valueAsNumber;
   if(!Number.isInteger(cc)||cc<0||cc>119)throw Error('Use CC 0–119.');
   if(channel&&source.values.channel&&channel!==source.values.channel)
     throw Error(source.label+' receives only channel '+source.values.channel+'.');
   const [to,pin]=$('fwCCDest').value.split(':');
   const dest=host.plan().nodes.get(to);
   mappingOpen=true;
   host.revise(r=>{
     const n=RackModel.add(r,'cc');
     Object.assign(n,{midiSource:id,channel,cc});
     if(pin==='@')n.liveTarget=to;
     else{
       const spec=dest.definition.parameters[pin];
       n.min=spec.min;n.max=spec.max;
       RackModel.wire(r,n.id,'value',to,pin);
     }
   });
 }
 function wave(){
   return boardName&&host.model().settings.board===(boardName.startsWith('RP2040')?'rp2040':'rp2350');
 }
 function musicBoard(){
   return wave()&&state.mode==='rack'&&!state.input&&host.model().steps.some(j=>j.run&&['mpkMini3','midiKeys','circuitTracks','microFreak','pads8','apcMk2','apc'].includes(j.module))&&host.model().steps.some(j=>j.run&&j.module==='audioOut');
 }
 function boardPanel(){
   if(!musicBoard())return '';
   const music=firmware?.music;
   const zero=boardName==='RP2040-PiZero',native=boardName==='RP2040 USB';
   const nativePC=hardware.processors[0].usb.modes[0].paths.some(p=>p.controller==='pio'&&hardware.processors[0].usb.ports.some(q=>q.id===p.id&&q.role==='host'));
   const pc=native?'native USB':zero?'J1':nativePC?'port 6':'port 9';
   const live=location.port==='8103'?location.origin.replace(/:8103$/,':8115')+'/hardware-design/board.html':'/minimidi/configurator/hardware-design/board.html';
   return `<section class="fw-card"><h4>${boardName} · Play on the board</h4>
   ${native?'<p>Native USB for MIDI input, Board Live and audio capture. No host socket on this profile.</p>':`<p>${zero?'PIO USB J2':nativePC?'PIO USB-C 9':'Native USB-C 6'} supports a hub with up to seven devices including an optional UAC1 48 kHz stereo output. Assign MIDI ports in Board Live. Connect the PC to ${pc} for Board Live. Install through ${zero?'J1':'port 6'}. Use one power source. The board keeps running without the browser.</p>`}
   <p>Memory sets the module and buffer budgets. Build links the selected controller and rack together.</p>
   <div class="fw-tools">
   <a class="nativeLink" href="${live}" target="_blank" rel="noopener">Board Live ↗</a></div>
   ${music?`<p>Ready · ${bytes(music.uf2.length)} UF2 · ${esc(music.inputs.join(' · '))}.</p>
   <p>${music.bridge?'USB MIDI on '+pc+' · '+(music.bridge===1?'Direct rack events with channel selection.':'Processed notes on channel 1 only.')+' The first MIDI port carries the rack. Other ports reach individual USB instruments. Board Live uses a separate serial interface.':'USB MIDI off. Connect a MIDI monitor as the first MIDI or display output to enable the bridge.'}</p>
   <div class="fw-tools">${music.profile&&navigator.serial?button('resident','Load rack over USB','hot'):''}${button('host','Download performance UF2','hot')}${navigator.serial?button('boot',music.profile?'Restart in BOOTSEL':'Restart MM2 in BOOTSEL'):''}${window.showDirectoryPicker?button('drive','Write to BOOTSEL drive'):''}</div>
   ${music.profile?'<p>Load into RAM with the resident loader or copy a performance UF2 to set the startup rack.</p>':`<p>Installing replaces the serial receiver. After installation, hold BOOT while connecting ${zero?'J1':'port 6'} for later updates. If drive access fails, copy the performance UF2 manually.</p>`}`: '<p>Choose Build below to prepare a performance UF2.</p>'}
   </section>`;
 }
 function boards(){
   const chip=host.model().settings.board;
   const opts=[['rp2040',wave()&&chip==='rp2040'?'RP2040-PiZero':'Pico · RP2040'],['rp2350',wave()&&chip==='rp2350'?'WS34641 · RP2350':'Pico 2 · RP2350']];
   return `<div class="fw-top"><div><h3>Firmware Designer</h3><span>${esc(hardware?.name||'Stock board')} · ${musicBoard()?'USB host + PC':'USB serial'}</span></div>
     <label>Build target<select id="fwTarget" aria-label="Build target">${opts.map(([id,n])=>menu(id,n,chip)).join('')}</select></label></div>
     <div class="fw-tools">${pick('fwHardware','Hardware YAML','.yaml,.yml')+pick('fwOpen','Open project','.yaml,.yml,.json')+button('save','Save project')}</div>
     ${hardware?details(hardware.processors.length+' processor'+(hardware.processors.length===1?'':'s')+' · '+(hardware.requiresReview?'Needs review':'Hardware input'),rows(hardware.processors.map(p=>[p.id,p.platform+' · '+((p.resources?.sramBytes||0)/1024)+' KiB SRAM']))+
       hardware.review.map(r=>`<p>${esc(r)}</p>`).join('')+hardware.verification.filter(v=>v.result==='failed').map(v=>`<p>${esc(v.id||v.component)} failed verification.</p>`).join('')+
       '<p>Only the main processor is packaged. Check the selected image for physical I/O support.</p>'+button('detach','Use stock board')):''}`;
 }
 const list=Object.values(RackModel.types);
 const tools=()=>MediaTools.map(([title,text,scope])=>`<li><strong>${esc(title)}</strong><span>${esc(text)}</span><b>${esc(scope)}</b></li>`).join('');
 function filterModules(){
   const words=query.toLowerCase().trim().split(/\s+/);
   return list.filter(t=>words.every(w=>[t.key,t.name,t.group,ArmStudy.engine(t),t.inventory].join(' ').toLowerCase().includes(w)));
 }
 function options(){
   const entries=filterModules();
   if(entries.length&&!entries.some(t=>t.key===state.id))state.id=entries[0].key;
   return entries.map(t=>menu(t.key,t.name+' · '+(ArmStudy.engine(t)||t.group),state.id)).join('');
 }
 function moduleDetail(){
   const t=RackModel.types[state.id];
   if(!t||!filterModules().length)return '<p>No matching module.</p>';
   const board=host.model().settings.board,trace=sizes.get(state.id),size=trace?.[board],raw=RackImageSizes[t.key]?.[host.model().settings.board]?.bytes;
   const rack=testRacks.get(t.key)?.[board],cap=scope.get(t.key);
   return `${cap?`<p><b>${esc(cap[0])}</b> · ${esc(cap[1])}</p>`:''}<p>${esc(t.inventory)} · ${size?bytes(size.bytes)+' linked':raw?bytes(raw)+' kernel':'Size after linking'} · ${esc(t.key)}</p>
     ${size?.total!=null?`<p>Measured on ${board.toUpperCase()} · ${(size.total/trace.blocks).toFixed(1)} µs mean · ${size.peak} µs peak · ${size.late} late in ${trace.blocks} stock blocks.</p>`:size?'<p>Arm emulation matched the browser. Physical timing is pending.</p>':''}
     ${rack?`<p>With test routing · ${bytes(rack.bytes)}${rack.peak==null?'':' · '+rack.peak+' µs peak'}. Open test rack to edit the same connections.</p>`:''}
     ${['apc','apcMk2'].includes(t.key)?'<p><a class="nativeLink" href="usb/">Play Standard A + B</a> · '+button('apc','Load live C++ project')+'</p>':''}
     <div class="fw-params">${Object.entries(t.parameters).map(([k,p])=>`<label>${esc(k)} ${esc(p.unit||'')}<input type="number" data-fw-param="${esc(k)}" min="${p.min}" max="${p.max}" step="${p.step||'any'}" value="${esc(state.overrides?.[t.key]?.[k]??p.value)}"></label>`).join('')}</div>
     <div class="fw-tools"><button data-rack="addType:${esc(t.key)}" data-initial="${esc(JSON.stringify(state.overrides?.[t.key]||{}))}">Add to rack</button>
     ${button('patch','Open test rack')+button('edit','Edit C++')}<a class="nativeLink" href="inventory.html#catalogue?query=${encodeURIComponent(t.key)}" target="_blank" rel="noopener">Results ↗</a></div>`;
 }
 function sceneDetail(){
   const c=state.project?.circuit;
   if(!c)return '';
   const muted=(state.project.commands||'').split('\n');
   return `<p>${esc(c.kind)} · ${(c.frames/48000).toFixed(2)} s · ${esc(c.events)} events · ${esc(c.waves)} samples · ${bytes(c.media.length/2)} in flash</p>
   <div class="fw-mutes">${Array.from({length:c.kind==='Tracks patch'?1:8},(_,i)=>`<label><input type="checkbox" data-mute="${i}" ${muted.includes(i+' 1')?'checked':''}>Mute ${i+1}</label>`).join('')}</div>
   ${c.compact?'<p>Compact sample data · 8-bit logarithmic. Reopen the scene for original PCM16.</p>':''}
   ${c.saved?`<p>Saved ${bytes(c.saved)} by omitting sample tails beyond the next hit or the scene end. Source files are unchanged.</p>`:''}
   ${c.ambiguous?`<p class="fw-warning">${esc(c.ambiguous)} ambiguous hits use the saved track defaults.</p>`:''}
   <p>The chip reads the original session or patch and the selected PCM. The browser prepares event times. Tracks synthesis is approximate. Mixer automation and Grid FX are omitted. Use Try in browser to hear this build.</p>`;
 }
 function assess(m,selection){
   const board=m.settings.board;
   const bad=[...m.reasons],notes=[...m.warnings],lines=[];
   const active=m.steps.filter(v=>v.run);
   const stock={id:'P0',platform:board.toUpperCase(),resources:{sramBytes:1024*RackMemory.sramKiB(board)}};
   const processors=hardware?.processors||[stock];
   if(!active.length)bad.push('Choose at least one active module.');
   if(hardware&&processors[0]?.id!==hardware.primary)bad.push('The main board has no matching processor.');
   if(hardware&&!processors[0]?.platform.toLowerCase().startsWith(board))bad.push('The selected processor differs from the hardware design.');
   if(hardware?.requiresReview)bad.push('Resolve the hardware checks listed above.');
   for(const a of m.arenas){
     const chip=processors[a.cpu],pool=a.pool;
     if(!chip){bad.push('No processor for P'+a.cpu+' in the selected hardware.');continue}
     const cap=chip.resources.sramBytes;
     if(!cap)bad.push('No SRAM budget for '+chip.id);
     else{
       const deployed=a.cpu===0&&firmware?.music?.memory;
       lines.push(['P'+a.cpu+' · '+(deployed?'Linked SRAM':'Planned SRAM'),bytes(deployed?.reserved??pool.committed)+' / '+bytes(cap)]);
       if(pool.committed>cap)bad.push(chip.id+' runs out of SRAM.');
     }
     const rate=chip.resources.nominalClockHz;
     if(rate&&a.mhz*1e6>rate)notes.push(chip.id+' uses '+a.mhz+' MHz in the plan, above its nominal '+rate/1e6+' MHz.');
     if(!pool.complete)bad.push('P'+a.cpu+' needs a complete module placement.');
     if(chip.platform.toLowerCase().indexOf(board)!==0)notes.push('Check the target for '+chip.id+' before assigning code.');
   }
   if(m.arenas.length===1&&active.length){
     const time=active.reduce((sum,j)=>sum+j.cost,0);
     lines.push(['Local build · serial estimate',time.toFixed(1)+' / 666.7 µs']);
     if(time>32000/48)notes.push('Serial execution may miss the block deadline. Verify the whole rack.');
   }
   if(active.some(j=>j.cpu!==0||j.bus))notes.push(selection.loopback&&active.every(j=>j.cpu===0)?'TDM loopback only. No data will leave this processor.':'TDM and remote processors require a distributed build.');
   if(hardware){
     const profiles=hardware.components.join(' ');
     const io=[['audioOut',/codec|dac|audio|i2s|usb|pcm/i,'audio output'],['audioIn',/codec|adc|audio|i2s|usb/i,'audio input'],['oled',/oled|ssd1306/i,'OLED'],['tdmAudio',/tdm|compute|processing/i,'TDM audio']];
     for(const [id,re,label] of io)if(active.some(j=>j.module===id&&j.id!==selection.input)&&!re.test(profiles+' '+hardware.buses.join(' ')))notes.push('No explicit '+label+' in the selected hardware.');
   }
   const summary=bad.length?'Check placement':notes.length?'Review rack':'Within planned budgets';
   return {summary,bad,notes,lines};
 }
 function readiness(){
   if(state.mode!=='rack')return '';
   const m=host.model(),{summary,bad,notes,lines}=assess(m,state);
   return `<section class="fw-card" id="fwFit"><h4>${summary}</h4>
   ${rows([...lines,['Busiest core · plan',m.peak.toFixed(1)+' / 666.7 µs']])}
   ${bad.map(msg=>`<p class="fw-error">${esc(msg)}</p>`).join('')}
   ${notes.map(msg=>`<p class="fw-warning">${esc(msg)}</p>`).join('')}
   <p>The planner checks reservations and scheduled work. Build checks the linked single-core image. Physical I/O and timing with other devices still need a separate test.</p>
   <div class="fw-tools"><label class="file-label">Compare racks<input type="file" id="fwCompare" multiple accept=".yaml,.yml"></label>${comparison.length?button('clear','Clear results'):''}</div>
   <div id="fwComparisons">${comparison.map((r,i)=>details(r.name+' · '+r.verdict,rows(r.lines)+r.messages.map(v=>'<p>'+esc(v)+'</p>').join('')+(r.plan?button('apply:'+i, 'Open rack'):'') )).join('')}</div></section>`;
 }
 function choose(){
   const m=host.model();
   const modes=[['rack','Rack'],['module','Modules'],['clip','Samples'],['project','C++']];
   let body;
   if(state.mode==='rack'){
     const active=m.steps.filter(j=>j.run);
     body=`<h4>${esc(host.rack().name)}</h4><p>${active.length} active nodes · ${m.tracks.length} buffer tracks · ${m.arenas.length} processor${m.arenas.length===1?'':'s'}</p>
      <div class="fw-chips">${active.map(j=>`<button data-plan="job:${j.id}" title="${esc(j.module)}">${esc(j.name)}</button>`).join('')}</div>
      ${state.project?.circuit?`<label>Circuit source · ${esc(state.project.name)}<select id="fwInput">${menu('','Disconnected',state.input)}${active.filter(j=>j.module==='audioIn').map(j=>menu(j.id,j.name+' · '+j.id,state.input)).join('')}</select></label>`:''}
      ${state.input?sceneDetail():''}
      ${sampleControls()}
      ${controls()}
      ${details('Test notes and MIDI CC',`<p>One pair per line. Use 0–127 for a note, 128 + controller number for a connected CC. Follow it with a value from 0 to 127. Use 0 to release a key. The test plays all commands before block one.</p>
         <label>Commands<textarea id="fwEvents" rows="3" maxlength="1600">${esc(state.events??'48 104\n67 98')}</textarea></label>`)}
      ${active.some(j=>j.bus)&&active.every(j=>j.cpu===0)?`<label><input id="fwLoopback" type="checkbox" ${state.loopback?'checked':''}> Loop back TDM channels in memory for this test</label>`:''}
      <p>The local build links the selected routes and program choices in one Q15 group. It calls each node in order on one core. ${musicBoard()?'The performance image adds the hub, MIDI, audio and PC drivers.':'The serial test image leaves physical I/O to a board integration.'}</p>
      <div class="fw-tools"><button data-rack="tab:Design">Edit routing</button><button data-plan="view:Inventory">Full inventory</button><button data-plan="view:Memory">Plan memory</button></div>

      ${m.settings.requests.length?`<p class="fw-warning">Unlinked service requests · ${esc(m.settings.requests.join(', '))}</p>`:''}`;
   }else if(state.mode==='module'){
     const opts=options();
     body=`<label>Search all ${list.length} modules<input id="fwFind" type="search" value="${esc(query)}" placeholder="Name, category or ID"></label>
       <label>Build a single module<select id="fwModule">${opts}</select></label>
       <div id="fwSpec">${moduleDetail()}</div>
       <p><a class="nativeLink" href="designer/miniMIDI-120.zip" download>120 test racks, C++ and both UF2 targets · 13 MB ↓</a></p>`;
   }else if(state.mode==='clip'){
     body=`<h4>${esc(state.project?.name||'Packs and sample libraries')}</h4>
       <p>Open a Circuit Tracks or Rhythm ZIP with its samples, a SoundFont or a Decent Sampler folder. Audition full scenes in the browser. Choose a whole scene, a synth patch, a sample region or a 500 ms clip. If a scene exceeds flash, try Compact samples in the sampler.</p>
       ${sceneDetail()}
       ${state.project?.circuit?button('route','Create rack from scene','hot'):''}
       ${button('samples',state.project?'Choose another sample':'Open sampler','hot')}
       ${details('8 readers, players and export options','<ul class="fw-media">'+tools()+'</ul>')}`;
   }else{
     body=`<h4>${esc(state.project?.name||'Native project')}</h4><p>Open the multi-file editor or load a saved JSON project. Four notes links a score, sequencer and sampler.</p>
       <div class="fw-tools">${button('apc','APC · A + B')+button('song','Four notes')+button('gain','Gain')+button('edit','Open editor')+pick('fwJson','Import C++ project','.json')}</div>`;
   }
   return `<div class="fw-modes">${modes.map(([id,n])=>`<button data-fw="mode:${id}" aria-pressed="${id===state.mode||id==='project'&&['song','gain'].includes(state.mode)}">${n}</button>`).join('')}</div>${body}`;
 }
 function memory(){
   const m=host.model(),cpu=m.arenas.find(p=>p.cpu===0);
   const shared=musicBoard(),unit=shared?cpu.pool.unit:2048;
   const capacity=shared?cpu.pool.capacity:Math.min(32,Math.floor((cpu?.moduleKiB??64)/2));
   const slots=firmware?.slots||0;
   const start=state.slot-1;
   const invalid=start>=capacity?'<option selected disabled>Choose another slot</option>':'';
   let detail='';
   if(firmware?.music){
     const f=firmware,a=f.arm.footprint,h=f.music,r=h.memory;
     detail=`<h4>Linked group · ${bytes(f.payload.length)}</h4>
       ${bars([['Code',a.code],['Constants',a.rodata],['Initial data',a.data],['Layout and relocations',r.length-a.code-a.rodata-a.data]])}
       ${rows([['Placement records',f.arm.fixups.length],['Allocated slots',bytes(slots*unit)],['Private state including controller',bytes(r.privateBytes)],['Active rings',bytes(r.ringBytes)],['USB and runtime',bytes(r.system)],['Other',bytes(f.arm.pool.other)],['Total reserved',bytes(r.reserved)+' / '+r.sram/1024+' KiB'],['Free SRAM',bytes(r.sram-r.reserved)]])}
       <h4>Performance flash · ${bytes(h.end)} / ${bytes(f.flashBytes)}</h4>
       ${bars([['USB runtime',h.core],['Gap',131072-h.core],['Boot record',h.end-131072],['Free',f.flashBytes-h.end]])}`;
   }else if(firmware){
     const f=firmware,a=f.arm.footprint,extra=f.payload.length-a.code-a.rodata-a.zero-a.data;
     detail=`<h4>Linked group · ${bytes(f.payload.length)}</h4>
       ${bars([['Code',a.code],['Constants',a.rodata],['Data',a.data+a.zero],['Layout',extra]])}
       ${rows([['First address',hx(f.destination)],['Placement records',f.arm.fixups.length],['Unused in slots',bytes(slots*2048-f.payload.length)],['Frame in receiver','5,960 B']])}
       <h4>Flash · ${bytes(f.end)} / ${bytes(f.flashBytes)}</h4><p>${bytes(f.used)} programmed · ${bytes(f.flashBytes-f.end)} left after the image</p>
       ${bars([['Receiver',f.core],['Gap',65536-f.core],['Boot record',f.end-65536],['Free',f.flashBytes-f.end]])}
       ${project.circuit?`<p>Scene media · ${bytes(project.circuit.media.length/2)} read directly from flash, included in the boot record.</p>`:''}
       <p>The boot record starts at 0x10010000. It contains the linked group, test commands, input and mounts. The gap stays untouched.</p>`;
   }
   const layout=state.mode==='rack'&&project?.layout;
   return `<section class="fw-card fw-memory"><div class="fw-top"><h4>Module placement</h4><label>First slot<select id="fwSlot">${invalid}${Array.from({length:capacity},(_,i)=>menu(i+1,'M'+(i+1),state.slot)).join('')}</select></label></div>
     <div class="fw-slots">${Array.from({length:capacity},(_,i)=>`<span class="${i>=capacity?'locked':i>=start&&i<start+slots?'used':i===start?'first':''}">${i+1}</span>`).join('')}</div>
     <p>${capacity} available × ${unit/1024} KiB · ${slots?slots+' used':'outline marks the start'}. ${shared?'Code and placement records share the module pool.':'The serial receiver supports up to 32 slots.'}</p>
     ${state.mode==='rack'&&cpu?`<h4>Planner budgets · P0</h4>${rows([['Buffers',bytes(firmware?.music?.memory.ringBytes??cpu.used)+' / '+cpu.kib+' KiB'],['Modules',cpu.moduleKiB+' KiB'],['SRAM',m.settings.board==='rp2040'?'264 KiB':'520 KiB']])}`:''}
     ${layout?details('Linked buffers · '+bytes(layout.bytes),'<p>Inside the group, each MIDI window holds 128 key velocities. A MIDI MUX carries two tagged windows. State adds '+bytes(layout.state)+' across '+layout.instances+' nodes. '+(shared?'The linked sizes below include controller state and alignment.':'Both are included in Data.')+'</p>'+rows(layout.tracks.map(t=>['B'+t.id+' · +'+t.offset,t.slots+' × '+t.stride+' B']))):''}
     ${detail}</section>`;
 }
 function results(){
   const ready=!!trial,canBuild=!testing&&!busy&&(!['clip','project'].includes(state.mode)||state.project)&&(state.mode!=='module'||filterModules().length);
   let plot='';
   if(trial){
     const points=[];
     for(let i=0;i<220;i++){
       let v=0;
       for(let k=Math.floor(i*trial.audio.length/220);k<Math.floor((i+1)*trial.audio.length/220);k++)v=Math.max(v,Math.abs(trial.audio[k]));
       const y=v*28/(trial.peak||1);
       points.push(`M${i} ${30-y}v${2*y}`);
     }
     plot=`<svg class="fw-wave" viewBox="0 0 220 60" aria-label="Audio peak envelope"><path stroke="currentColor" d="${points.join('')}"/></svg>
        <p>${trial.count} blocks · 48 kHz · CRC ${trial.burst.crc.toString(16).padStart(8,'0')} · ${trial.peak?'Peak '+trial.peak.toFixed(3):'No audio at output 1'}</p>`;
   }
   return `<section class="fw-card"><h4>Try and export</h4>
     <div class="fw-tools">${button('play','▶ Try in browser','',!canBuild)+button('build','Build · '+host.model().settings.board.toUpperCase(),'hot',!canBuild)+(ready&&trial.peak?button('listen','▶ Replay')+button('stop','Stop'):'')}</div>
     <p role="status" id="fwProgress" class="${notice?'fw-error':''}">${esc(notice||status||'The browser compiles C++ locally. The first build downloads the compiler.')}</p>
     ${ready&&project.root==='instrument'&&project.format==='q15'?button('apcPlay','Play build on APC','hot'):''}
     ${plot}
     ${firmware?.music?`<div class="fw-tools">${button('group','MM2 group')+button('elf','ELF')}</div>`:firmware?`<p>${esc(project.name)} · ${firmware.arm.target.toUpperCase()} · USB serial test firmware. Silent at startup. Run <code>preview</code> over USB to check the digital output. No automatic installation.</p>
         <div class="fw-tools">${button('uf2',wave()?'Download serial test UF2':'Download UF2',wave()?'':'hot')+(project.circuit?'':button('group','MM2 group'))+button('elf','ELF')}</div>
         ${navigator.serial?`<div class="fw-tools">${project.circuit?'':button('test','Test in RAM','',testing)}${button('verify','Check installed UF2','',testing)}
          ${button('capture','Capture from Pico','',testing)}
          ${testing?button('cancelCapture','Cancel capture'):''}
          ${take?button('hearDevice','▶ Pico output')+button('wav','Download WAV'):''}</div>
          <p>Use a trusted, idle MM2 board. ${project.circuit?'Install the scene UF2 before testing.':'A RAM test replaces the temporary group.'} Checking flash runs the installed preset. Capture reads the first audio output of the installed preset, one block at a time. This can take longer than playback. These tests leave flash unchanged.</p>`:'<p>Open in a browser with Web Serial to compare against your board.</p>'}
         ${wave()?'<p>Serial tests use a separate receiver. The performance image uses Board Live instead.</p>':details('Installation and recovery','<p>For a stock Pico or Pico 2 only. Installing a UF2 replaces the firmware in flash. Use a matching board and trusted code. Hold BOOTSEL while connecting it and copy the UF2. The receiver accepts id, preview and bootsel over USB serial. Preview reports the checksum, total and peak microseconds and late blocks. It does not drive an audio jack.</p>')}`:''}
     ${project?`<div class="fw-tools">${button('source','C++ project')+(ready&&!project.circuit?button('wasm','WebAssembly'):'')}</div>`:''}
     </section>`;
 }
 function render(){
   const signature=JSON.stringify([host.rack(),host.model().settings]);
   if(signature!==key){invalidate();comparison=[];checking++;key=signature}
   return `<div id="fwWorkshop">${boards()}<div class="fw-tools"><a href="usb/" class="nativeLink">APC Live · USB &amp; simulator</a> ${button('apc','Open APC instrument')}</div><div class="fw-grid"><div><section class="fw-card">${choose()}</section>${boardPanel()}${results()}</div><div>${readiness()}${memory()}</div></div></div>`;
 }
 function paint(){
   const box=$('fwWorkshop');
   if(box)box.outerHTML=render();
 }
 function download(name,contents,type='application/octet-stream'){
   const a=document.createElement('a');
   a.download=name;a.href=URL.createObjectURL(new Blob([contents],{type}));a.click();
   setTimeout(()=>URL.revokeObjectURL(a.href),30000);
 }
 function play(source=trial?.audio){
   if(!source||!audio)return;
   stop();
   const buffer=audio.createBuffer(1,source.length,48000);
   buffer.copyToChannel(source,0);
   sound=audio.createBufferSource();sound.buffer=buffer;
   const gain=audio.createGain();gain.gain.value=.45;
   sound.connect(gain);gain.connect(audio.destination);sound.start();
 }
 async function prepare(listen){
   if(busy)return;
   if($('fwTarget').value!==host.model().settings.board)throw Error('The board setting changed. Select the target again.');
   if(listen){audio??=new AudioContext();audio.resume()}
   const token=++revision,ctx=context(),selection={...state,performance:musicBoard()};
   busy=true;status='Preparing the source…';notice='';trial=firmware=take=project=null;stop();paint();
   try{
     const build=await api();
     const src=await build.source(ctx,selection);
     if(src.layout?.samples?.length){
       const {mediaImage}=await import('./sample-media.js');
       const files={};
       for(const entry of src.layout.samples){
         const file=previews.get(entry.id);
         if(file?.path===entry.path)files[entry.id]=file.wav;
       }
       src.previewMedia=await mediaImage(src.layout.samples,files);
     }
     if(token!==revision)return;
     project=src;status='Compiling and running WebAssembly…';paint();
     const result=await build.run(src);
     if(token!==revision)return;
     trial=result;
     if(listen){status='Browser replay ready.';play();return}
     status='Linking '+ctx.model.settings.board.toUpperCase()+' and packaging USB firmware…';paint();
     const image=await build.build(src,ctx.model,hardware,wave(),ctx);
     if(token!==revision)return;
     if(image.arm.target!==host.model().settings.board)throw Error('The board changed. Rebuild before downloading.');
     firmware=image;status=image.music?'Performance UF2 ready above.':'Firmware ready · '+bytes(image.uf2.length)+' UF2 file.';
   }catch(e){if(token===revision)notice=e.message}
   finally{if(token===revision){busy=false;paint()}}
 }


 async function testBoard(installed,record=false){
   if(testing||!firmware||firmware.music||!trial)return;
   const token=revision,expected=trial,image=firmware,src=project;
   if(!installed&&src.circuit)throw Error('Use the UF2 for scenes with flash assets.');
   const pending=navigator.serial.requestPort();
   testing=true;cancelCapture=false;notice='';status='Select an idle MM2 board…';paint();
   try{
     const port=await pending;
     const {Connection}=await import('../native/protocol.js');
     const board=new Connection(port);
     const who=await board.open();
     try{
       if(token!==revision)return;
       if(who.target!==image.arm.target||who.live)throw Error('Connect an idle '+image.arm.target.toUpperCase()+' receiver.');
       const {testGroup}=await import('../native/test-group.js');
       const {files}=await import('../native/projects.js');
       if(token!==revision)return;
       status=installed?'Checking the installed preset…':'Testing the linked group in RAM…';paint();
       const report=installed?await board.preview():await testGroup(board,image.arm,files(src),expected);
       if(report.crc!==expected.burst.crc||report.block!==expected.count)throw Error('Output differs. Check the installed preset and target.');
       if(record&&token===revision){
         const {capture}=await import('./capture.js');
         const {parseCommands}=await import('../native/test-group.js');
         take=null;
         const result=await capture(board,src.format,parseCommands(src.commands||''),report,(n,total)=>{
           if(cancelCapture||revision!==token)throw Error('Capture cancelled.');
           status='Capturing '+who.target.toUpperCase()+' · '+Math.floor(100*n/total)+'%';
           if($('fwProgress'))$('fwProgress').textContent=status;
         });
         if(token===revision)take=result.audio;
       }
       if(token===revision)status=who.target.toUpperCase()+' matched · '+report.block+' blocks · '+(report.total/report.block).toFixed(1)+' µs mean · '+report.peak+' µs peak · '+report.late+' late.';
     }finally{await board.close()}
   }catch(e){if(token===revision)notice=e.message}
   finally{testing=false;paint()}
 }

 function select(mode,id){
   invalidate();state.mode=mode;
   if(id){state.id=id;query=''}
   if(mode==='project'||mode==='clip'){
      if(state.projectType!==mode){state.project=null;state.input='';state.projectType=mode}
   }
   paint();
 }
 async function attach(file){
   const lib=await api(),info=await lib.inspect(file);
   const target=lib.processor(info);
   if(!target)throw Error('Choose a hardware design with an RP2040 or RP2350 as its main processor.');
   const text=await file.text();
   invalidate();comparison=[];checking++;hardware=info;hardwareText=text;boardName=lib.performanceBoard(info);
   host.target(target);
   status=info.processors.length+' processor'+(info.processors.length===1?'':'s')+' in '+info.name+'. Review the target and memory before building.';
   paint();
 }
 function native(mode){
   const url=new URL('native/',location.href);
   url.searchParams.set('designer',mode);
   if(mode==='sample')url.hash='sampler';
   if(mode==='editor'&&state.mode==='project'&&state.project?.root==='instrument')url.searchParams.set('instrument','apc');
   if(mode==='editor'&&state.mode==='module'&&state.id)url.searchParams.set('module',state.id);
   if(!dialog){
     dialog=document.createElement('dialog');
     dialog.className='fw-dialog';
     dialog.setAttribute('aria-label','Native workbench');
     dialog.innerHTML='<div><strong>Firmware Designer</strong><button type="button">Close</button></div><iframe title="Native modules and samples"></iframe>';
     document.body.append(dialog);
     frame=dialog.querySelector('iframe');
     dialog.querySelector('button').onclick=()=>dialog.close();
     dialog.onclose=()=>frame.contentWindow.postMessage({kind:'designer-stop'},location.origin);
   }
   if(frameMode!==url.href){frameMode=url.href;frame.src=url.href}
   dialog.showModal();
 }
 async function accept(next,mode){
   const {check}=await import('../native/projects.js');
   check(next,host.model().settings.board);
   const {parseCommands}=await import('../native/test-group.js');
   parseCommands(next.commands||'');
   invalidate();
   state={...state,mode,projectType:mode,project:next,slot:1,input:''};
   if(dialog?.open)dialog.close();
   host.show();paint();
 }
 async function openFile(file){
   if(file.size>24*1024*1024)throw Error('Project exceeds 24 MiB.');
   const data=rackYaml.load(await file.text(),{schema:rackYaml.JSON_SCHEMA});
   if(['miniMIDI.block-plan','miniMIDI.rack'].includes(data?.format)){
     delete state.events;state.loopback=false;
   }
   if(data?.format==='miniMIDI.block-plan'){state.input='';host.open(data);select('rack');return}
   if(data?.format==='miniMIDI.rack'){state.input='';host.open({format:'miniMIDI.block-plan',version:1,rack:data,frames:32,rate:48000,settings:BlockPlan.fresh()});select('rack');return}
   if(data?.format!=='miniMIDI.firmware-project')return accept(data,'project');
   const {input,plan}=data;
   if(data.version!==1||!['rack','module','clip','project','gain','song'].includes(input?.mode)||
     !Number.isInteger(input.slot)||input.slot<1||input.slot>520||!Object.hasOwn(RackModel.types,input.id))
       throw Error('Invalid firmware project settings.');
   const info=data.hardware?await (await api()).inspect(new Blob([data.hardware])):null;
   if(input.input&&(!input.project?.circuit||typeof input.input!=='string'))throw Error('Missing Circuit player for the assigned input.');
   if(input.project){
     const {check}=await import('../native/projects.js');
     check(input.project,plan.settings.board);
   }
   const lib=await api(),name=lib.performanceBoard(info);
   // Older wizard tabs exported the stock Pico budget. Keep custom allocations.
   const cpu=plan.settings.cpus?.[0];
   const legacy=name==='RP2040-PiZero'&&input.mode==='rack'&&cpu?.kib===128&&
     cpu.moduleKiB===64&&cpu.mhz===125&&!cpu.otherKiB&&cpu.unitKiB===2&&
     plan.rack.nodes.some(n=>n.on&&['mpkMini3','midiKeys','circuitTracks','microFreak','pads8','apcMk2','apc'].includes(n.module));
   if(legacy)Object.assign(cpu,lib.performanceCPU(name));
   host.open(plan);invalidate();boardName=name;state=input;query='';comparison=[];checking++;hardware=info;hardwareText=data.hardware||'';
   if(legacy)status='Applied PiZero defaults to the stock Pico plan. Review the 28 KiB buffer and 44 KiB module budgets in Memory.';
   paint();
 }
 function save(){
   const data={format:'miniMIDI.firmware-project',version:1,
     plan:BlockPlan.exportPlan(host.model(),host.rack()),input:state,hardware:hardwareText};
   const yaml=rackYaml.dump(data,{noRefs:true,lineWidth:120});
   if(new Blob([yaml]).size>24*1024*1024)throw Error('This project exceeds 24 MiB. Save the plan and project files separately.');
   download('firmware.yaml',yaml,'application/yaml');
 }
 // Assess each candidate independently against the current processor budgets.
 // Do not execute user-supplied sources on import or replace the current design.
 async function compareRacks(files){
   const ticket=++checking;
   const settings=host.model().settings,candidates=[];
   for(const file of files){
     if(ticket!==checking)return;
     try{
       if(file.size>24*1024*1024)throw Error('Project exceeds 24 MiB.');
       const data=rackYaml.load(await file.text(),{schema:rackYaml.JSON_SCHEMA});
       const fw=data?.format==='miniMIDI.firmware-project';
       if(fw&&(data.version!==1||data.input?.mode!=='rack'))throw Error('Choose a firmware project in Rack mode.');
       const doc=fw?data.plan:data;
       const plain=doc?.format==='miniMIDI.rack';
       if(!plain&&(doc?.format!=='miniMIDI.block-plan'||doc.version!==1||doc.frames!==32||doc.rate!==48000))throw Error('Choose a rack or a 48 kHz block plan.');
       const rack=plain?doc:doc.rack,graph=RackModel.compile(rack);
       const cfg=plain?BlockPlan.fresh():structuredClone(BlockPlan.validate(doc.settings));
       if(cfg.board!==settings.board)BlockPlan.selectBoard(cfg,settings.board,graph);
       cfg.cpus=structuredClone(settings.cpus);
       const model=BlockPlan.calculate(graph,cfg);
       const selection={mode:'rack',id:'sound.piano',slot:1};
       if(fw){
         if(!Number.isInteger(data.input.slot)||data.input.slot<1||data.input.slot>520)throw Error('Invalid first module slot.');
         selection.slot=data.input.slot;selection.loopback=data.input.loopback===true;
         selection.events=data.input.events;
         if(data.input.input)Object.assign(selection,{input:data.input.input,project:data.input.project,projectType:'clip'});
       }
       const {lines,bad,notes}=assess(model,selection);
       const plan=BlockPlan.exportPlan(model,rack);
       for(const a of model.arenas){
         lines.push(['P'+a.cpu+' · buffer headroom',bytes(a.limit-a.used)]);
       }
       if(!bad.length){
         try{
           const lib=await api();
           const src=await lib.source({...context(),model,graph,name:rack.name},selection);
           lines.push(['Local buffer rings',bytes(src.layout.bytes)]);
           lines.push(['Local instance state',bytes(src.layout.state)]);
         }catch(e){notes.push('Local build · '+e.message)}
       }
       candidates.push({name:rack.name||file.name,plan,selection,lines,verdict:bad.length?'Conflict':notes.length?'Review':'Within plan',messages:[...bad,...notes,'Build the rack for final linked sizes.']});
     }catch(e){candidates.push({name:file.name,verdict:'Cannot read',messages:[e.message],lines:[]})}
   }
   if(ticket===checking){comparison=candidates;paint()}
 }
 function fail(e){notice=e.message;paint()}
 async function action(key,arg){
   switch(key){
     case 'clear':comparison=[];checking++;paint();return;
     case 'apply':{
       const row=comparison[Number(arg)];
       if(!row?.plan||!confirm('Open '+row.name+' using the current hardware and memory budgets? Save current edits first if needed.'))return;
       host.open(row.plan);state=row.selection;query='';select('rack');return;
     }
     case 'patch':{
       if(!confirm('Replace the current rack with the test connections for '+RackModel.types[state.id].name+'? Save the current project first if needed.'))return;
       const {testPatch}=await import('./patch.js');
       const {rack,commands,loopback}=testPatch(RackModel,state.id);
       const settings=BlockPlan.fresh();settings.board=host.model().settings.board;
       host.open({format:'miniMIDI.block-plan',version:1,rack,frames:32,rate:48000,settings});
       state.events=commands;state.loopback=loopback;state.input='';
       select('rack');return;
     }
     case 'route':{
       if(!state.project?.circuit||!confirm('Replace the current rack with a Circuit input, a level control and an output? Save the current project first if needed.'))return;
       const r=RackModel.blank(state.project.name.slice(0,60));
       const src=RackModel.add(r,'audioIn',state.project.name.slice(0,32));
       const level=RackModel.add(r,'audioChannel','Scene level'),sink=RackModel.add(r,'audioOut');
       RackModel.wire(r,src.id,'out',level.id,'in');
       RackModel.wire(r,level.id,'out',sink.id,'in');
       RackModel.bind(r.pages[0],level.id,'knob',1,{pin:'level'});
       const settings=BlockPlan.fresh();settings.board=host.model().settings.board;
       host.open({format:'miniMIDI.block-plan',version:1,rack:r,frames:32,rate:48000,settings});
       delete state.events;state.loopback=false;state.input=src.id;select('rack');return;
     }
     case 'resident':{
       const image=firmware;
       if(!image?.music?.profile)return;
       const port=await navigator.serial.requestPort();
       if(image!==firmware)return;
       const {sendRack}=await import('../native/resident.js');
       notice='';
       const ok=await sendRack(port,image.music.profile,image.record,(n,total)=>{
         if(image!==firmware)return;
         status='Loading · '+Math.floor(n*100/total)+'%';
         if($('fwProgress'))$('fwProgress').textContent=status;
       });
       if(ok&&image===firmware){status='Rack loaded into RAM. Use Board Live to play.';paint()}
       return;
     }
     case 'host':if(firmware?.music)download(boardName+'-Performance.uf2',firmware.music.uf2);return;
     case 'boot':case 'drive':{
       const music=firmware?.music;
       const target=firmware?.arm.target;
       if(!music)return;
       const device=await (key==='boot'?navigator.serial.requestPort():window.showDirectoryPicker({mode:'readwrite'}));
       const tools=await import('./ws34641.js');
       if(music!==firmware?.music)return;
       const ok=key==='boot'?await tools.requestBoot(device,target,boardName):await tools.writeDrive(device,music.uf2,target,boardName);
       if(ok)status=key==='boot'?'Wait for the BOOTSEL drive, then copy or write the performance UF2.':'File sent. Check the drive disappears and the board restarts.';
       paint();return;
     }
     case 'addCC':return addControl();
     case 'dropCC':mappingOpen=true;return host.revise(r=>host.remove(r,arg));
     case 'save':return save();
     case 'mode':return select(arg);
     case 'detach':comparison=[];checking++;hardware=null;hardwareText='';boardName='';invalidate();return paint();
     case 'module':host.show();return select('module',arg);
     case 'apcPlay':return playApcBuild(trial.wasm,'usb/');
     case 'apc':return accept(await (await import('../native/projects.js')).example('instrument'),'project');
     case 'edit':return native('editor');
     case 'samples':return native('sample');
     case 'gain':case 'song':return select(key);
     case 'verify':case 'test':case 'capture':return testBoard(key!=='test',key==='capture');
     case 'cancelCapture':cancelCapture=true;return;
     case 'hearDevice':audio??=new AudioContext();await audio.resume();return play(take);
     case 'wav':return download('miniMIDI-'+firmware.arm.target+'.wav',(await import('./capture.js')).monoWav(take),'audio/wav');
     case 'play':case 'build':return prepare(key==='play');
     case 'listen':audio??=new AudioContext();await audio.resume();return play();
     case 'stop':return stop();
     case 'source':return download('module.json',JSON.stringify({...project,previewMedia:undefined},null,2),'application/json');
     case 'wasm':return download('module.wasm',trial.wasm);
     case 'uf2':case 'group':case 'elf':{
       const f=firmware;
       if(!f||f.arm.target!==$('fwTarget').value)throw Error('Select the target and rebuild before downloading.');
       const name='miniMIDI-'+f.arm.target;
       if(key==='uf2'&&f.uf2)download(name+'.uf2',f.uf2);
       if(key==='group')download(name+'.mmg',f.payload);
       if(key==='elf')download(name+'.elf',f.arm.elf);
       return;
     }
   }
 }
 root.addEventListener('click',e=>{
   const cmd=e.target.closest('[data-fw]')?.dataset.fw;
   if(cmd)action(...cmd.split(':')).catch(fail);
 });
 root.addEventListener('change',async e=>{
   const el=e.target;
   try{
     const box=el.closest('[data-sample]');
     if(box){
       const id=box.dataset.sample;
       const {path,root,kib,wav}=box.elements;
       const file=wav.files[0];
       const sample={path:path.value||file?.name||'',root:root.valueAsNumber,kib:kib.valueAsNumber};
       const previous=previews.get(id);
       if(file)previews.set(id,{path:sample.path,wav:file});
       else if(previous?.path!==sample.path)previews.delete(id);
       try{host.revise(r=>{r.nodes.find(n=>n.id===id).sample=sample})}
       catch(error){if(previous)previews.set(id,previous);else previews.delete(id);throw error}
       return;
     }
     if(el.id==='fwCCSource'){
       const n=host.plan().nodes.get(el.value);
       $('fwCCNumber').value=n.values.cc??1;
       $('fwCCChannel').value=n.values.channel||0;
       return;
     }
     if(el.id==='fwTarget'){host.target(el.value);return}
     if(el.dataset.fwParam&&!el.checkValidity())el.reportValidity();
     if(el.dataset.mute){
       invalidate();
       state.project.commands=Array.from(root.querySelectorAll('[data-mute]:checked'),v=>v.dataset.mute+' 1').join('\n');
       paint();
     }
     if(el.id==='fwLoopback'){invalidate();state.loopback=el.checked;paint()}
     if(el.id==='fwInput'){invalidate();state.input=el.value;paint()}
     if(el.id==='fwSlot'){invalidate();state.slot=+el.value;paint()}
     if(el.id==='fwModule'){invalidate();state.id=el.value;paint()}
     if(!el.files?.length)return;
     const file=el.files[0];
     if(el.id==='fwCompare')await compareRacks([...el.files]);
     if(el.id==='fwHardware')await attach(file);
     if(el.id==='fwOpen'||el.id==='fwJson')await openFile(file);
   }catch(e){fail(e)}
 });
 root.addEventListener('input',e=>{
   const el=e.target;
   if(el.id==='fwEvents'){
     state.events=el.value;invalidate();
     $('fwWorkshop').querySelector('.fw-grid>div>.fw-card:last-child').outerHTML=results();
     $('fwWorkshop').querySelector('.fw-memory').outerHTML=memory();return;
   }
   if(el.dataset.fwParam){
     const overrides=state.overrides??={};
     const values=overrides[state.id]??={};
     values[el.dataset.fwParam]=el.value&&el.checkValidity()?Number(el.value):null;
     const insert=$('fwSpec').querySelector('[data-initial]');
     insert.dataset.initial=JSON.stringify(values);insert.disabled=Object.values(values).includes(null);
     invalidate();
     if(insert.disabled)notice='Enter a value within the parameter range.';
     $('fwWorkshop').querySelector('.fw-grid>div>.fw-card:last-child').outerHTML=results();
     $('fwWorkshop').querySelector('.fw-memory').outerHTML=memory();
     return;
   }
   if(el.id!=='fwFind')return;
   query=e.target.value;
   invalidate();
   $('fwModule').innerHTML=options();$('fwSpec').innerHTML=moduleDetail();
   const old=$('fwWorkshop').querySelector('.fw-grid>div>.fw-card:last-child');
   old.outerHTML=results();
   $('fwWorkshop').querySelector('.fw-memory').outerHTML=memory();
 });
 let fromHardware=new URL(location.href).searchParams.get('handoff');
 const origin=location.port==='8103'?location.origin.replace(/:8103$/,':8115'):location.origin;
 window.addEventListener('message',e=>{
   if(dialog?.open&&e.source===frame.contentWindow&&e.origin===location.origin&&e.data?.kind==='designer-project'){
     accept(e.data.project,e.data.mode==='sample'?'clip':'project').catch(fail);
   }
   if(fromHardware&&window.opener&&e.source===window.opener&&e.origin===origin&&
      ['designer-hardware','designer-rack'].includes(e.data?.kind)&&e.data.token===fromHardware&&e.data.file instanceof Blob){
     fromHardware=null;
     const load=e.data.kind==='designer-rack'?openFile:attach;
     load(e.data.file).catch(fail);
     const here=new URL(location.href);here.searchParams.delete('handoff');history.replaceState(null,'',here.href);
   }
 });
 if(fromHardware&&window.opener)window.opener.postMessage({kind:'designer-ready',token:fromHardware},origin);
 function fetchSizes(){
   if(sizes.size)return;
   Promise.all(['measurements','linked','scope'].map(name=>fetch('designer/'+name+'.json').then(r=>r.json()))).then(data=>{
     [sizes,testRacks,scope].forEach((dest,i)=>{for(const [id,v] of Object.entries(data[i]))dest.set(id,v)});
     if($('fwSpec')&&!$('fwSpec').contains(document.activeElement))$('fwSpec').innerHTML=moduleDetail();
   }).catch(()=>{});
 }
 return {render(){fetchSizes();return render()},stop};
}
