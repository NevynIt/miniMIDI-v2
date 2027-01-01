'use strict';
function initBlockPlanner(host){
  const B=BlockPlan,E=escapeRack,{tick,fmt,pad,cpuName,check}=B;
  const tabs=['Cycle','Paths','Memory','Budgets','Risk','C++','Inventory','Build'];
  const root=$('rackEditor');
  let view='Cycle',cfg=B.fresh(),model,assignment,trace,filter='',chosen='',clock=0,sourceJob='',build,worker;
  let serialPort,reader,session=0,error='',redrawing=false;
  const pct=(n,total=tick)=>100*n/total+'%';
  const us=n=>Number(n.toFixed(Math.abs(n)<10?4:2))+' µs';
  const ms=n=>Number((n/1000).toFixed(3))+' ms';
  const kb=n=>Number((n/1024).toFixed(3))+' KiB';
  const label=t=>'P'+t.cpu+' '+fmt(t);
  const btn=(key,name,on=false,cls='')=>`<button data-plan="${E(key)}" class="${cls}" ${on?'aria-pressed="true"':''}>${E(name)}</button>`;
  const field=(key,name,value,attrs='')=>`<label>${E(name)}<input data-tune="${E(key)}" value="${E(value)}" ${attrs}></label>`;
  const num=(key,name,v,min,max,step=1)=>field(key,name,v,`type="number" min="${min}" max="${max}" step="${step}"`);
  const choices=(key,name,val,opts)=>`<label>${E(name)}<select data-tune="${key}">${opts.map(o=>{
    const [v,s]=Array.isArray(o)?o:[o,o];
    return `<option value="${E(v)}" ${String(val)===String(v)?'selected':''}>${E(s)}</option>`;
  }).join('')}</select></label>`;
  const file=(id,name,ext)=>`<label class="file-label">${name}<input type="file" id="${id}" accept="${ext}"></label>`;
  const info=text=>`<p class="rack-hint">${E(text)}</p>`;
  const metric=(name,value,cls='')=>`<div><span>${E(name)}</span><b class="${cls}">${E(value)}</b></div>`;
  const tile=(key,value,on,cls)=>btn(key,value,on,'planChip '+cls);
  const type=j=>j.bus?'bus':j.outputs[0]?.type||j.inputs[0]?.type||'parameter';
  const ids=j=>j.outputs.map(t=>j.cpu===t.cpu?fmt(t):label(t)).join(' ');
  const track=id=>model.tracks.find(t=>t.key===id);
  const entry=()=>model.mapped.get(host.selected())||track(chosen)?.writer||model.steps[0];
  const editables=(j)=>choices('job','Module',j.id,model.steps.map(k=>[k.id,k.name+' · '+k.id]))+
    choices('cpu','Processor',j.cpu,Array.from({length:32},(_,i)=>[i,'P'+i+' · '+cpuName(i)]))+
    choices('core','Core',j.core,[0,1])+num('us','Budget µs',j.us,0,10000,.0001)+
    choices('basis','Cost source',j.basis,[...new Set(['Estimate','Declared bound',j.basis])])+
    num('lead','TDM lead',cfg.lead,1,8);
  const io=(ts)=>ts.map(t=>tile('track:'+t.key,label(t),chosen===t.key,t.type)).join('');
  const access=j=>{
    const at=Math.floor(clock/1000);
    const reads=j.deps.filter(l=>l.track).map(l=>{
      const t=l.track;
      return label(t)+'['+((at-l.age+t.slots)%t.slots)+']'+(l.age?' (−'+l.age+')':'');
    });
    const writes=j.outputs.map(t=>t.bus?'TDM '+pad(t.bus)+' → '+label(t)+' on receive':
      label(t)+'['+(at+t.ahead)%t.slots+']'+(t.ahead?' (+'+t.ahead+')':''));
    return 'Block '+at+' · '+(reads.join(', ')||'input')+' → '+(writes.join(', ')||'output')+
      (j.evidence?' · '+j.evidence:'');
  };
  const readout=(j)=>`<div class="job-inspect"><div class="rack-row">${editables(j)}
      ${btn('source','Edit C++')}</div>
    <div class="io">Reads ${io(j.inputs)||'—'} <span>→</span> <b>${E(j.name)}</b> <span>→</span>
      Writes ${io(j.outputs)||'—'} · ${us(j.start)} to ${us(j.end)} ${j.bus?' · TDM '+pad(j.bus):''}</div>
      ${view==='Cycle'?'<div class="access">'+E(access(j))+'</div>':''}</div>`;
  const stateTag=(a,b)=>a>b?'red':'good';
  function alerts(){
    const report=[...model.reasons,...model.warnings];
    return report.length?`<details class="fault"><summary>${model.reasons.length} placement conflicts · ${model.warnings.length} timing warnings · ${E(report[0])}</summary>${report.slice(1).map(info).join('')}</details>`:'';
  }
  function summary(){
    const end=Math.max(0,...model.sinks.map(s=>s.boundary));
    return `<div class="metrics">${metric('32 frames · 48 kHz','666.67 µs')+metric('Busiest core',us(model.peak),stateTag(model.peak,tick))+
      metric('Core margin',us(tick-model.peak),stateTag(model.peak,tick))+metric('Shared rings',model.tracks.length)+
      metric('Last output boundary',end?ms(end*tick):'—')}</div>${alerts()}`;
  }
  const period=()=>Math.max(16,...model.tracks.map(t=>t.slots))*1000;
  function cursor(){
    const block=Math.floor(clock/1000),time=(clock%1000)/1000*tick;
    return `<div class="clockRow">${btn('prev','− Block')}<b>Block ${block} · ${us(time)}</b>
      <input id="blockCursor" aria-label="Block and phase" type="range" min="0" max="${period()-1}" value="${clock}">
      ${btn('next','+ Block')}</div>`;
  }
  function axis(){
    return `<div class="scale">${[0,1,2,3,4].map(i=>`<span>${Number((i*tick/4).toFixed(1))}${i===4?' µs':''}</span>`).join('')}</div>`;
  }
  function cycle(j){
    const t=track(chosen),fraction=clock%1000/1000,now=fraction*tick;
    const rings=model.tracks.map(b=>{
      const w=b.writer,slot=(Math.floor(clock/1000)+b.ahead)%b.slots;
      const read=b.readers.find(r=>r.deps.some(l=>l.track===b)&&r.start<=now&&now<r.end);
      const dep=read?.deps.find(l=>l.track===b);
      const atRead=(Math.floor(clock/1000)-(dep?.age||0)+b.slots)%b.slots;
      const event=b.bus?'RX '+pad(b.bus):!w.run?'Off':now<w.start?'Queued':now<w.end?'Write':'Ready';
      const spotlight=j.inputs.includes(b)||j.outputs.includes(b);
      return `<button data-plan="track:${b.key}" class="local ${b.type} ${spotlight?'related':''}" aria-pressed="${b===t}">
        <strong>${label(b)}</strong><span>${E(b.title)}</span><small>${read?'Read':event} · ${read?atRead:slot}</small></button>`;
    }).join('');
    const jobs=model.lanes.map(c=>`<div class="coreLabel"><b>${c.id}</b> ${E(cpuName(c.jobs[0].cpu))} · IRQ / service ${us(c.irq)}
      <span class="${stateTag(c.cursor,tick)}">${pct(c.cursor).replace(/(\.\d).*(%)/,'$1$2')} used</span></div>`+
      c.jobs.map(k=>{
        const active=k.start<=now&&k.end>now;
        const lit=t&&(t.writer===k||t.readers.includes(k));
        const upset=k.end>tick;
        const name=k.name+(k.run?(k.bypass?' · bypass':''):' · off');
        return `<button class="jobLane ${type(k)} ${lit?'related':''} ${active?'executing':''} ${upset?'missed':''}"
          data-plan="job:${k.id}" aria-pressed="${j===k}" title="${E(name+' · '+us(k.start)+' → '+us(k.end))}">
          <span>${E(name)}<small>${k.inputs.map(fmt).join(' ')||'—'} → ${ids(k)||'—'}</small></span>
          <i><em style="width:${pct(Math.min(c.irq,tick))}"></em>
          <u style="left:${pct(Math.min(k.start,tick))};width:${pct(Math.min(k.cost,Math.max(0,tick-k.start)))};opacity:${k.run?1:0}"></u></i>
          <strong>${us(k.cost)}</strong></button>`;
      }).join('')).join('');
    return cursor()+`<div class="timeView"><section><h3>Local buffers · access slot</h3><div class="bufferList">${rings||info('No connected audio or MIDI ports yet.')}</div></section>
      <div class="laneWrap"><div class="lanes" style="--cursor:${pct(fraction,1)}"><div class="laneHead"><h3>Execution order</h3>${axis()}<h3>Cost</h3></div>${jobs}</div></div></div>`+
      readout(j)+info('Scrub the block to inspect reads and writes. The shaded region is service time. Costs are editable planning inputs. Overlapping rows on different cores run in parallel.');
  }
  function pathView(j){
    const last=Math.max(2,...model.steps.map(s=>s.boundary));
    const steps=Array.from({length:last},(_,i)=>`<span>+${i} · ${ms(i*tick)}</span>`).join('');
    const rows=model.steps.map(k=>{
      const title=k.name+' · '+k.lane+' · '+us(k.cost);
      const time=k.phase*tick+k.start;
      const path=model.paths.find(p=>p.includes(j));
      return `<button data-plan="job:${k.id}" class="pathJob ${type(k)} ${path?.includes(k)?'related':''}" aria-pressed="${j===k}" title="${E(title)}">
        <b>${E(k.name)} <small>${k.lane} ${ids(k)}</small></b><span>
        ${Array.from({length:last},(_,i)=>`<i class="${i===k.phase?'mainBlock':''}"></i>`).join('')}
        <em style="left:${pct(time,last*tick)};width:${pct(k.cost,last*tick)}"></em>
        <u style="left:${pct(time+k.cost,last*tick)}">${k.bus?'TDM '+pad(k.bus)+' · RX +'+(k.phase+cfg.lead+1):ms(k.finish)}</u>
        </span></button>`;
    }).join('');
    const timeline=`<div class="laneWrap"><div class="pipe" style="--length:${last};min-width:${146+last*119}px">
      <div class="pathScale"><b>Input at block 0</b><div>${steps}</div></div>${rows}</div></div>`;
    const list=model.paths.map(path=>{
      const out=path.at(-1);
      return `<div class="pathLine"><div>${path.map((k,i)=>{
        const dep=k.deps.find(l=>l.src===path[i-1]);
        const delay=dep&&k.phase-dep.src.phase;
        return (i?`<span>${delay?' +'+delay+' →':' →'}</span>`:'')+tile('job:'+k.id,k.name,k===j,type(k));
      }).join('')}</div><span>Ready ${ms(out.finish)} · boundary <b>${ms(out.boundary*tick)}</b></span></div>`;
    }).join('');
    return timeline+info('Follow one input across consecutive blocks. Local readers can run later in the same block. TDM arrival includes the send lead and one complete wire block. Playback uses the next block boundary. External latency is excluded.')+
      readout(j)+`<h3>Signal paths · ${model.paths.length}${model.paths.length===128?' shown (limit)':''}</h3>`+
      (list||info('Connect an audio or MIDI destination to compare paths.'))+
      model.connections.filter(l=>l.feedback).map(l=>info('Feedback · '+l.src.name+' → '+l.dst.name+' reads the previous block.')).join('');
  }
  let memoryTab='tracks';
  const moduleRange=g=>!g.slots?'Build needed':!g.first?'Unplaced':
    'M'+pad(g.first)+(g.slots>1?'–M'+pad(g.first+g.slots-1):'');
  function memoryOverview(a,t){
    const p=a.cpu,pool=a.pool,scale=Math.max(pool.committed,pool.limit);
    const segment=(name,bytes,cls)=>`<i class="${cls}" title="${name} · ${kb(bytes)}" style="width:${pct(bytes,scale)}"></i>`;
    const free=pool.limit-pool.committed;
    const buffers=a.tracks.map(x=>`<button style="width:${pct(x.bytes,a.used)}" class="${x.type}"
      title="${E(label(x)+' · '+x.title)}" data-plan="track:${x.key}" aria-label="${label(x)}" aria-pressed="${x===t}"></button>`).join('');
    const usage=pool.demand+' / '+pool.capacity+' slots'+(pool.pending?' · '+pool.pending+' pending':'');
    return `<section class="arena">
      <div class="ramTitle"><h3>P${p} · ${cpuName(p)} · ${kb(pool.limit)}</h3>
        <strong class="${stateTag(pool.committed,pool.limit)}">${kb(Math.abs(free))} ${free<0?'over':'unassigned'}</strong></div>
      <div class="memBar sramBar" aria-label="SRAM reservations">${segment('Buffers',a.limit,'ramBuffers')+
        segment('Module slots',a.moduleKiB*1024,'ramModules')+segment('Instance state',pool.state,'ramState')+
        segment('Other',a.otherKiB*1024,'ramOther')}</div>
      <div class="ramInputs">${num('kib:'+p,'Buffers KiB',a.kib,0,4096)+num('moduleKiB:'+p,'Modules KiB',a.moduleKiB,0,4096)+
        choices('unitKiB:'+p,'Module slot',a.unitKiB,[[2,'2 KiB'],[1,'1 KiB']])+num('otherKiB:'+p,'Other KiB',a.otherKiB,0,4096)}</div>
      <div class="ramStats">
        <button data-plan="memory:tracks"><span>Buffer tracks · ${a.tracks.length}</span>
          <b class="${stateTag(a.used,a.limit)}">${kb(a.used)} / ${a.kib} KiB</b></button>
        <button data-plan="pool:${p}"><span>Module slots</span>
          <b class="${pool.complete?'good':'red'}">${usage}</b></button>
        <div><span>Private state · ${pool.items.length} instances</span><b>${pool.state} B</b>
        ${pool.frames?'<small>Includes '+pool.frames+' B for displays</small>':''}</div></div>
      ${memoryTab==='tracks'?`<div class="memBar" aria-label="Used buffer memory by track">${buffers}<i style="width:${pct(a.meta,Math.max(1,a.used))}"></i></div>
        <div class="rack-row">${choices('format:'+p,'Audio storage',a.format,['Q15','Float32','Float16'])}
          <small>${kb(a.payload)} data + ${a.meta} B descriptors · ${kb(Math.abs(a.limit-a.used))} ${a.used>a.limit?'over':'free'}</small></div>`:''}
      <details class="ramDetail"><summary>SRAM and service details</summary>
        ${info('Other KiB reserves space for the engine, stacks, DMA and queues. Set this to your firmware’s needs. Each node has a 36 B call record and at least 256 B private state. Steps, Echo and Room also reserve their own history buffers.')}
        <div class="rack-row">${num('irq0:'+p,'C0 service µs',a.irq0,0,10000)+num('irq1:'+p,'C1 service µs',a.irq1,0,10000)}</div>
      </details></section>`;
  }
  function moduleMemory(j){
    const a=model.arenas.find(p=>p.cpu===j.cpu),p=a.pool;
    const selected=p.items.find(item=>item.id===j.id),g=selected.group;
    const image=g.active;
    const options=selected.choices.map(c=>{
      const active=c.module===j.module;
      const status=!c.footprint?'Build needed':!p.complete?'Check layout':c.first?moduleRange(c):'No free run';
      return `<div class="variant"><span>${E(RackModel.types[c.module].name)}${active?' · active':''}</span>
        <span>${c.footprint?c.footprint.bytes+' B · '+c.slots+' slot'+(c.slots===1?'':'s'):'—'}</span>
        <b class="${c.first?'good':'red'}">${status}</b></div>`;
    }).join('');
    const cells=p.map.map((group,i)=>{
      if(!group) return `<i title="Free · M${i+1}">${i+1}</i>`;
      const title='M'+(i+1)+' · '+group.ids.join(', ')+' · '+RackModel.types[group.module].name;
      return `<button data-plan="job:${group.ids[0]}" aria-pressed="${group===g}" aria-label="${E(title)}"
        title="${E(title)}" class="${group.reserve?'reserved':''}">${i+1}</button>`;
    }).join('');
    const rows=p.allocations.map(group=>{
      const name=model.mapped.get(group.ids[0]).name;
      return `<button class="moduleLine" data-plan="job:${group.ids[0]}" aria-pressed="${group===g}">
        <span>${E(name)} <small>${E(group.ids.join(', '))}${group.reserve?' · reserved':''}${group.pin?' · pinned':''}</small></span>
        <span>${group.active?group.active.bytes+' B':'—'}</span>
        <span class="${group.first?'':'red'}">${moduleRange(group)}</span></button>`;
    }).join('');
    return `<div class="rack-row">${choices('job','Module / instance',j.id,modules())}
      ${num('pin','First slot · 0 auto',j.pin||0,0,4096)}
      ${selected.choices.length>1?choices('reserve','Reserve space for',Number(g.reserve),[[0,'Current choice'],[1,'Largest choice']]):''}
      ${btn('source','Edit C++')}</div>
      <div class="moduleDetail"><strong>P${a.cpu} · ${moduleRange(g)} · ${E(j.name)}</strong>
      ${image?info(image.bytes+' B linked image · '+image.code+' B code · '+(image.bytes-image.code-image.data-image.zero)+' B read-only and padding · '+
        image.data+' B data · '+image.zero+' B zeroed.'+(g.slots?' '+(g.slots*p.unit-image.bytes)+' B spare in this allocation.':'')):
        info('Build the edited source for '+cfg.board.toUpperCase()+' to measure this image.')}
      ${selected.choices.length>1?options+info('Each change checks contiguous space with other modules in place. Sample and CPU costs are separate.') :''}</div>
      <div class="ramTitle"><h3>P${a.cpu} · Module slots</h3><span>${p.free} free · largest run ${p.largest}</span></div>
      <div class="slotGrid">${cells}</div>
      ${info((p.pending?'Known images · ':'')+p.totalBytes+' B linked · '+kb(p.demand*p.unit)+' required in whole slots'+
        (p.remainder?' · '+p.remainder+' B outside complete slots':'')+'. Select a numbered slot or a row to inspect it.')}
      <div class="moduleList"><div class="moduleLine"><span>Loaded code · nodes</span><span>Image</span><span>Slots</span></div>${rows}</div>
      ${info('Copies of the same read-only module share code on one processor. Reserved ranges and writable images are private. Muting a node keeps it loaded.')}`;
  }
  function memory(j){
    const t=track(chosen)||j.outputs[0]||j.inputs[0]||model.tracks[0];
    const block=Math.floor(clock/1000);
    const overview=`<div class="rack-row memoryTabs">${choices('board','Planner board',cfg.board,boards.map(([k])=>[k,k.toUpperCase()]))}
      ${btn('memory:tracks','Buffer tracks',memoryTab==='tracks')+btn('memory:modules','Module slots',memoryTab==='modules')}
      ${btn('sizeModules',worker?'Cancel':'Rebuild sizes')}</div>
      ${progress?'<div class="budget-note" role="status">'+E(progress)+'</div>':''}`+
      model.arenas.map(a=>memoryOverview(a,t)).join('');
    if(memoryTab==='modules') return overview+moduleMemory(j);
    if(!t) return overview+info('Connect a MIDI or audio port to allocate a ring.');
    const table=model.tracks.map(b=>{
      const current=block%b.slots,write=(block+b.ahead)%b.slots;
      const blocks=Array.from({length:b.slots},(_,i)=>{
        const distance=(i-current+b.slots)%b.slots,rel=distance<=b.future?distance:distance-b.slots;
        return `<i title="Slot ${i} · ${rel>0?'+':''}${rel}" class="${i===current?'now':rel>0?'future':'past'} ${i===write?'write':''}">${b.slots<=16?i:''}</i>`;
      }).join('');
      return `<button class="memLine ${b.type}" data-plan="track:${b.key}" aria-pressed="${b===t}">
        <strong>${label(b)} · ${E(b.title)}</strong><span>${blocks}</span>
        <b>${b.slots} × ${b.stride} B <small>+0x${b.offset.toString(16).padStart(4,'0')}</small></b></button>`;
    }).join('');
    const edit=`<div class="rack-row">${field('alias','Track name',t.alias,'maxlength="40"')+num('id','Local buffer',t.id,1,65535)+
      choices('slots','Buffers / track',t.slots,B.sizes.map(n=>[n,n+' · '+ms(n*tick)]))+num('future','Future',t.future,0,t.slots-1)+num('ahead','Write at +',t.ahead,0,t.future)+
      (t.type==='midi'?num('cells','64 B cells / slot',t.cells,1,64):'')}
      <strong>${t.history} past · 1 now · ${t.future} future</strong></div>`;
    return overview+`<h3>${label(t)} · ${E(t.title)}</h3>`+edit+`<div class="io">${E(t.writer.name+' › '+t.port)} → ${E(t.readers.map(k=>k.name).join(', '))}
      · ${t.channels===2?'Stereo · ':''}${t.bus?'TDM '+pad(t.bus)+' · ':''}${t.slots} × ${t.stride} B + 32 B = ${t.bytes+32} B · ${t.links.join(', ')}</div>
      ${cursor()}
      <div class="ringKey">History <i></i> Current <i></i> Future <i></i> Write <i></i></div><div class="memoryRows">${table}</div>`+
      info('Physical slots rotate by a masked index. A write offset delays this track. Future capacity alone adds no latency. Each mono ring has one 32 B descriptor in this Arm model.');
  }
  function probability(v){return (v*100).toFixed(4).replace(/\.?0+$/,'')+'%'}
  const equivalent=t=>t>=1000?Number((t/1000).toFixed(3))+' s':Number(t.toFixed(4))+' ms';
  let q=95,progress='',showDistribution=false;
  const profileFor=(s,j)=>s.cpus.find(p=>p.cpu===j.cpu);
  function costFromCode(j,p){
    j.us=B.estimate(j,p);
    j.basis='Arm estimate';delete j.quantile;
    j.evidence=j.asm.count+' static · '+j.asm.calls+' per call · '+p.mhz+' MHz · '+p.cpi+' cycles / instruction';
  }
  function valuesFor(j){
    const i=model.steps.indexOf(j);
    return B.durations(trace.samples.filter(row=>!filter||row.load===filter),i);
  }
  const modules=()=>model.steps.map(k=>[k.id,k.name+' · '+k.id]);
  const boards=[['rp2350','RP2350 · Cortex-M33'],['rp2040','RP2040 · Cortex-M0+']];
  const targets=[...boards,['wasm32','WebAssembly · wasm32']];
  const buildTarget=()=>cfg.wasm?'wasm32':cfg.board;
  const buildLabel=()=>cfg.wasm?'Build WASM':'Build for '+cfg.board.toUpperCase();
  function budgetView(j){
    const p=profileFor(cfg,j),a=j.asm;
    const tag=ArmStudy.tag(model,host.plan());
    const available=ArmStudy.available();
    const stock=tag===ArmStudy.stockTag;
    const [pico,name]=cfg.board==='rp2040'?['pico','Pico']:['pico2','Pico 2'];
    const probe=trace?.probe;
    const caution=!probe?'':probe.board==='host-ns'?'Host timings only. Measure on the target before relying on this budget.':
      probe.frequency!==p.mhz*1e6?'Probe and planned clocks differ. Check the target. Times remain in measured microseconds.':'';
    const loads=trace?[['','All loads'],...[...new Set(trace.samples.map(s=>s.load))].map(k=>[k,k])]:[];
    const tools=`<div class="rack-row budgetHead">${choices('job','Selected module',j.id,modules())}
      ${num('us','Budget µs',j.us,0,10000,.0001)}<b class="good">${E(j.basis)}</b>
      <div class="rack-row budgetActions">${btn('count',worker?'Cancel':'Count all modules')+
        btn('simulate','Simulate')+btn('serial',serialPort?'End capture':'Read serial')}</div></div>`+
      (j.evidence?info(j.evidence):'');
    const arm=`<section><h3>Arm instructions</h3>
      <div class="rack-row">${choices('board','Planner board',cfg.board,boards)}${btn('source','Edit C++')}</div>
      <div class="rack-row">${num('mhz:'+j.cpu,'P'+j.cpu+' MHz',p.mhz,1,10000)}${num('cpi:'+j.cpu,'Avg. cycles / instruction',p.cpi,.1,100,.1)}</div>
      <div class="budget-note" role="status">${E(progress)}</div>
      ${a?`<div class="rack-row">${metric('Static instructions',a.count)}
      ${num('calls','Instructions / call',a.calls,1,100000000)}${metric('Estimated time',us(B.estimate(j,p)))}</div>
      <div class="rack-row">${btn('useCode','Use estimate for '+j.name,false,'hot')+btn('useAll','Apply all counts')}</div>
      ${info('Loop estimate · '+a.weighted+' instructions. Adjust the instruction count for the actual path and repetitions.')}`:
      info(available?'Build the selected C++ module or count the whole rack with the local compiler (19 MB on first use).':'Open the site or the offline kit on localhost to count instructions.')}
      ${info('Counts come from linked Thumb code. Estimates expand simple 32-frame and 128-key loops. Branches, cache and bus contention affect timing.'+(cfg.board==='rp2040'?' Software division can repeat inside loops. Check its cost with the Pico probe.':''))}</section>`;
    let dist=info('Read individual calls from a compatible board, import a trace or try a synthetic distribution.');
    const samples=trace&&valuesFor(j);
    if(trace&&!samples.length){
      dist=info(trace.name+' · No calls to this module at the selected load. Skipped calls have zero cost.')+choices('load','Load',filter,loads);
    }else if(trace){
      const value=B.percentile(samples,q),last=samples.at(-1),ceiling=last||1;
      const bins=Array(40).fill(0);
      for(const cost of samples) bins[Math.min(39,Math.floor(40*cost/ceiling))]++;
      const peak=Math.max(...bins);
      const pctAt=v=>probability(samples.filter(cost=>cost<=v).length/samples.length);
      const bars=bins.map((n,i)=>`<i title="${us(i*ceiling/40)} – ${us((i+1)*ceiling/40)} · ${n} samples"
        style="height:${n?Math.max(3,100*n/peak):0}%" class="${i*ceiling/40>value?'over':''}"></i>`).join('');
      dist=`<div class="budget-note">${E(trace.name)} · ${samples.length} calls</div>
        <div class="rack-row">${choices('load','Load',filter,loads)}${num('quantile','Percentile',q,.01,100,.01)}
          ${metric('P'+q,us(value))}${metric('Within budget',pctAt(j.us))}</div>
        <div class="histogram">${bars}<span style="left:clamp(0px,${pct(value,ceiling)},calc(100% - 2px))"></span></div>
        <div class="scale"><span>0 µs</span><span>P${q} covers ${pctAt(value)}</span><span>${us(last)} max</span></div>
        <div class="rack-row">${[50,90,95,99,100].map(v=>btn('q:'+v,'P'+v,q===v)).join('')}
          ${btn('applyQ','Use P'+q+' for '+j.name,false,'hot')}</div>`;
    }
    const hardware=`<section><h3>Duration distribution</h3>
      <div class="rack-row">${file('traceFile','Import CSV','.csv,.txt')+
      (trace?btn('traceSave','Save CSV'):'')}</div>${caution?info(caution):''}${dist}
      <div class="rack-row">${btn('bench','C++ benchmark')}
      ${available&&stock?'<a class="probeDownload" href="./split-keys-probe-'+pico+'.uf2" download>Split keys probe · '+name+' UF2</a>':''}</div>
      ${info(stock?'Dedicated '+name+' benchmark. Installing the UF2 replaces the board application. Read serial collects 1,024 samples per module.':'Use the C++ benchmark for this exact set of modules. Read serial accepts a matching timing stream.')}</section>`;
    const rows=model.steps.map(k=>{
      const basis=k.quantile?'P'+k.quantile:k.basis;
      return `<tr class="${k===j?'selected':''}"><td>${btn('job:'+k.id,k.name,k===j)}</td><td>${k.lane}</td>
        <td>${k.asm?.count??'—'}</td><td>${k.asm?us(B.estimate(k,profileFor(cfg,k))):'—'}</td>
        <td>${E(basis)}</td><td>${us(k.us)}</td></tr>`;
    }).join('');
    return tools+'<div class="budgetPair'+(showDistribution?' showDistribution':'')+'">'+arm+hardware+'</div>'+
      '<div class="rack-row">'+btn('order','Export execution order')+
      info('Budgets validate this plan. The exported order keeps the jobs and buffer bindings without per-module timers.')+'</div>'+
      `<div class="laneWrap"><table class="traceTable"><thead><tr><th>Module</th><th>Core</th><th>Static</th><th>Arm estimate</th><th>Source</th><th>Budget</th></tr></thead><tbody>${rows}</tbody></table></div>`;
  }
  function adopt(stats,id,module){
    const src=cfg.sources.find(s=>s.id===id&&s.module===module);
    if(src&&stats.footprint) (src.sizes??={})[cfg.board]={...stats.footprint,tag:RackMemory.sourceTag(src.text,cfg.board)};
    const v=cfg.jobs.find(t=>t.id===id);
    if(v&&v.module===module){
      const adjusted=v.asm&&v.asm.calls!==v.asm.weighted;
      v.asm={count:stats.count,weighted:stats.weighted,calls:adjusted?v.asm.calls:stats.weighted};
      if(v.basis==='Arm estimate') costFromCode(v,profileFor(cfg,v));
    }
  }
  function countAll(includeChoices=false){
    showDistribution=false;
    if(worker){stopBuild();progress='';return update()}
    check(ArmStudy.available(),'Open the hosted study to count instructions.');
    const items=model.steps.flatMap(k=>(includeChoices?host.plan().nodes.get(k.id).choices:[k.module])
      .map(module=>({id:k.id,module,text:ArmStudy.textFor(model,{id:k.id,module})})));
    progress='Loading compiler…';
    worker=ArmStudy.start({items,target:cfg.board},result=>{
      progress=result.log||'';
      if(result.done){
        stopBuild();
        if(result.reports){
          for(const row of result.reports) adopt(row,row.id,row.module);
          progress=result.reports.length+(includeChoices?' module choices measured for ':' modules counted for ')+cfg.board.toUpperCase()+'.';
          return apply(cfg);
        }
      }
      if(view==='Budgets'||view==='Memory'||view==='C++'&&result.done) update();
    });
    update();
  }
  function risk(j){
    const header=B.columns(model).join(',')+',lostFrames';
    const options=trace?[['','All loads'],...[...new Set(trace.samples.map(r=>r.load))].map(x=>[x,x])]:[];
    const tools=`<div class="rack-row">${num('goal','Target on time %',cfg.goal,0,100,.001)}
      ${trace?choices('load','Load',filter,options):''}
      ${btn('simulate','Simulate 6,000 blocks')+file('traceFile','Import CSV','.csv,.txt')+
      btn('serial',serialPort?'End capture':'Read serial')+btn('template','CSV header')+btn('bench','C++ benchmark')+
      (trace?btn('traceSave','Save CSV'):'')}</div>`;
    const how=`<details class="instructions"><summary>Measure a connected processor</summary>
      ${info('C++ benchmark downloads a Pico SDK timing harness for the current study kernels. It runs a sequential stress sweep, without playback or TDM. Use a compatible test build that emits one timing row per consecutive block. Record elapsed microseconds per node on the same tick, excluding the service allowance. Use 0 for skipped nodes. The last column is optional. It counts lost output frames (0–32), once per frame across all outputs.')}
      <code>${E(header)}</code>
      ${info('Read serial listens at 115200 baud. The board sends CSV and finishes with END on its own line. Buffer the test first and transmit after playback stops. No firmware or commands are sent. Recheck that the rack, workload and clock match the device.')}
      </details>`;
    if(!trace) return tools+info('Replay a joint trace for all modules, or run the illustrative load sweep. A percentile is an observed cost, never a guaranteed upper bound.')+how;
    const r=B.analyse(model,trace,filter),pass=r.ratio*100+1e-10>=cfg.goal;
    const caveat=trace.probe?info('Sequential benchmark replay. Each module runs in isolation. The timing target below is a projection for this workload. Measure the running rack to assess real audio delivery.'):'';
    const summary=caveat+`<div class="riskCaption"><b>${E(trace.name)}</b> · ${r.count.toLocaleString('en')} blocks · ${equivalent(r.count/1.5)} replayed ·
      <strong class="${pass?'good':'red'}">${pass?'Meets':'Below'} ${cfg.goal}% timing target</strong></div>
      <div class="metrics">${metric('On time',probability(r.ratio),pass?'good':'red')+metric('Late blocks',r.late)+metric('Longest late run',r.longest)+
        metric('P95 finish',us(r.p95))+metric('Worst finish',us(r.worst))}</div>`;
    const chart=r.bins.map((b,i)=>`<i class="${b.lost?'lost':b.late?'late':''}" style="height:${Math.min(100,Math.max(1,b.peak/tick*50))}%"
      title="${i+1} · ${us(b.peak)} peak · ${b.late}/${b.total} late · ${b.lost} lost frames"></i>`).join('');
    const impact=r.actual?
      `<b>${equivalent(r.lostMs)} of lost output per 5 min</b> at this rate · ${r.lost} lost frames in ${r.under} sampled blocks`:
      'No output counter supplied. Audible dropouts cannot be inferred from timing alone.';
    const rates=r.paths.map(path=>`<div class="pathLine"><div>${path.jobs.map(k=>E(k.name)).join(' → ')}</div>
      <span>${path.count?`<b>${probability(1-path.late/path.count)}</b> · ${path.late} late of ${path.count}`:'Need more consecutive blocks'}</span></div>`).join('');
    const rows=r.modules.map((s,i)=>{
      const job=model.steps[i];
      return `<tr class="${j===job?'selected':''}"><td>${btn('job:'+job.id,job.name,j===job)}</td>
        <td>${job.us}</td>${s.calls?`<td>${s.p50}</td><td>${s.p95}</td><td>${s.p99}</td><td>${s.max}</td><td>${probability(s.within)}</td>`:'<td colspan="5">No calls</td>'}</tr>`;
    }).join('');
    return tools+summary+`<div class="distribution">${chart}</div>
      <div class="io">Peak finish per group · dashed line at 666.67 µs · amber late · pink lost frames</div>
      <div class="impact"><b>${equivalent(r.lateMs)} of late blocks per 5 min</b> at this rate · ${probability(1-r.ratio)} late<br>${impact}</div>`+
      info('Replay uses the actual joint rows, the configured service allowance, same-block dependencies and unfinished core work from the previous block. A late block may still meet a buffered output deadline. Short tests cannot establish rare-event rates.')+
      `<div class="rack-row"><h3>Module times · µs</h3>${btn('p95','Use P95 budgets')+btn('max','Use maxima')}</div>
      <div class="laneWrap"><table class="traceTable"><thead><tr><th>Module</th><th>Budget</th><th>P50</th><th>P95</th><th>P99</th><th>Max</th><th>Within</th></tr></thead><tbody>${rows}</tbody></table></div><h3>On time by signal path</h3>${rates}`+
      info('Each path follows the same input across its scheduled blocks. All its steps must finish on time. Paths can share a late step, so their counts overlap.')+how;
  }
  const linkSource=()=>cfg.sources.find(s=>s.id===sourceJob.id&&s.module===sourceJob.module);
  const cpp=()=>linkSource()?.text??ArmStudy.source(sourceJob.module);
  const guide=ModuleGuide.create({E,btn,saveFile});
  let replacement;
  function replaceSource(text,restore=false){
    const old=cpp();
    if(text===old) return;
    replacement=restore?null:{id:sourceJob.id,module:sourceJob.module,text:old};
    cfg.sources=cfg.sources.filter(x=>x!==linkSource());
    if(text!==ArmStudy.source(sourceJob.module))
      cfg.sources.push({id:sourceJob.id,module:sourceJob.module,text});
    invalidateKernel();
  }
  function source(j){
    sourceJob=j;
    const target=buildTarget(),available=ArmStudy.available();
    const next=build&&build.id===j.id&&build.text===cpp()&&build.module===j.module&&build.target===target?build:null;
    const ready=next?.elf||next?.wasm;
    const slotSize=model.arenas.find(a=>a.cpu===j.cpu).pool.unit;
    const needed=next?.footprint&&Math.ceil(next.footprint.bytes/slotSize);
    const space=needed?'\n\nP'+j.cpu+' · '+needed+' module slot'+(needed===1?'':'s')+' × '+kb(slotSize):'';
    const downloads=cfg.wasm?btn('wasm','Download .wasm')+btn('testWasm','Test 32 frames'):
      btn('elf','ARM ELF')+btn('binary','Image .bin');
    const hint=cfg.wasm?'Standalone wasm32 · 128 KiB linear memory. Test a block with a C4 note and an audio ramp. Arm budgets stay on '+cfg.board.toUpperCase()+'.':
      'Thumb soft-float · linked at 0x20010000. Budgets use this board’s clock and instruction counts.';
    const message=available?'Compiler loads on first build ('+(cfg.wasm?'22':'19')+' MB). Source stays local.':'Open the hosted editor or the offline kit through localhost to compile.';
    const undo=replacement?.id===j.id&&replacement.module===j.module?btn('cppUndo','Undo replacement'):'';
    return `<div class="rack-row buildControls">${choices('job','Module / instance',j.id,modules())}
      ${choices('target','Compile for',target,targets)}${btn('compile',worker?'Cancel':buildLabel(),false,'hot')}</div>
      ${guide.render(host.plan().nodes.get(j.id))}
      ${ready&&!worker?'<div class="rack-row buildFiles">'+downloads+btn('object','Object .o')+btn('package','Module package')+'</div>':''}
      ${info('C++17 · 32 frames · local Clang + LLD. '+hint)}
      <div class="rack-row sourceActions"><a class="nativeLink" href="${location.protocol==='file:'?'https://ai.dweomyr.it/minimidi/apc-emulator/standard/native/':'native/'}">Multi-file C++ &amp; USB ↗</a>${btn('cppStarter','Use template')+btn('cppReset','Reset source')+undo+
        btn('cppSave','Download .cpp')+btn('cppHeader','Download .hpp')}</div>
      <div class="codePane"><textarea id="rackCpp" spellcheck="false" maxlength="100000" aria-label="C++ module source">${E(cpp())}</textarea>
      <pre id="compileReport" role="status">${E(next?.log?next.log+space:worker?'Building…':message)}</pre></div>
      <div class="rack-row">${btn('moduleSlots','Module slots')+btn('view:Budgets','Set budget')}</div>
      ${next?.listing?`<details class="disassembly"><summary>${cfg.wasm?'WASM':'Arm'} disassembly · ${next.stats.count} instructions</summary><pre>${E(next.listing)}</pre></details>`:''}
      ${info('Save the plan to keep source edits. These reference kernels use the study ABI. The instrument plays the built-in generators through a WebAssembly worklet when available. Use Multi-file C++ & USB to build a movable group for the MM2 receiver.')}`;
  }
  function headline(k){
    if(!model||view==='Inventory') return '';
    const j=model.mapped.get(k.id);
    if(!j) return '';
    return j.bus?'TDM '+pad(j.bus)+' · P'+j.cpu:'P'+j.cpu+' C'+j.core+' · '+(ids(j)||us(j.cost));
  }
  const workshop=firmwareWorkshop({
    model:()=>model,plan:host.plan,rack:host.rack,open,revise:host.revise,remove:host.remove,
    show(){view='Build';update()},target:value=>input('board',value)
  });
  function refreshView(){
    const n=entry();
    const content=view==='Build'?workshop.render():view==='Inventory'?host.inventory():!n?info('Add modules in Design to prepare the execution plan.'):
      view==='Cycle'?cycle(n):view==='Paths'?pathView(n):view==='Memory'?memory(n):
      view==='Budgets'?budgetView(n):view==='Risk'?risk(n):source(n);
    return `<section class="blockPlan"><div class="planTabs">${tabs.map(x=>btn('view:'+x,x,x===view)).join('')}
      <div>${btn('save','Save plan')+file('planUpload','Open plan','.yaml,.yml')+(view==='Inventory'?'':'<button data-rack="manifest">Export requirements</button>')}<a class="nativeLink" href="${location.protocol==='file:'?'https://ai.dweomyr.it/minimidi/apc-emulator/standard/inventory.html':'inventory.html'}" target="_blank" rel="noopener">Module report</a></div></div>
      <div id="planStatus" role="status" ${error?'':'hidden'}>${E(error)}</div>${view!=='Build'&&view!=='Inventory'&&view!=='C++'&&n?summary():''}${content}</section>`;
  }
  function update(){
    if(!host.visible()) return;
    const box=root.querySelector('.laneWrap'),x=box?.scrollLeft||0,y=box?.scrollTop||0;
    redrawing=true;
    try{root.innerHTML=refreshView()}finally{redrawing=false}
    if(box&&root.querySelector('.laneWrap')) root.querySelector('.laneWrap').scrollTo(x,y);
    host.paint();
  }
  function render(plan,rack){
    const key=JSON.stringify([rack.nodes,rack.cables]);
    if(key!==assignment){stopBuild();progress='';trace=null;filter='';assignment=key;build=null}
    model=B.calculate(plan,cfg);cfg=model.settings;
    const id=host.selected(),step=model.mapped.get(id);
    if(view==='Budgets') q=step?.quantile||95;
    const target=model.connections.find(l=>l.id===id);
    if(!track(chosen)||step&&![...step.outputs,...step.inputs].includes(track(chosen)))
      chosen=step?.outputs[0]?.key||step?.inputs[0]?.key||model.tracks[0]?.key||'';
    if(target?.track) chosen=target.track.key;
    return refreshView();
  }
  function apply(next){
    const result=B.calculate(host.plan(),B.validate(next));
    model=result;cfg=result.settings;
    update();
  }
  function input(key,value){
    const [field,id]=key.split(':'),next=structuredClone(cfg),n=Number(value);
    const j=entry(),job=next.jobs.find(z=>z.id===j?.id);
    const selected=track(chosen);
    const t=next.tracks.find(z=>z.id===selected?.id&&z.cpu===selected.cpu);
    if(field==='job') return pick(value);
    if(field==='target'||field==='board'){
      build=null;progress='';stopBuild();
      next.wasm=value==='wasm32';
      if(!next.wasm&&value!==cfg.board){
        B.selectBoard(next,value,host.plan());
        session++;if(reader) reader.cancel();
        trace=null;filter='';showDistribution=false;q=job?.quantile||95;
      }
      return apply(next);
    }
    if(field==='load'){filter=value;return update()}
    if(field==='quantile'){check(n>0&&n<=100,'Choose a percentile above zero up to 100.');q=n;return update()}
    if(field==='lead'||field==='goal') next[field]=n;
    else if(id!==undefined){
      const p=next.cpus.find(x=>x.cpu===+id);p[field]=field==='format'?value:n;
      if(field==='mhz'||field==='cpi'){
        for(const v of next.jobs) if(v.cpu===p.cpu&&v.basis==='Arm estimate'&&v.asm) costFromCode(v,p);
      }
    }else if(field==='pin'||field==='reserve'){
      job[field]=field==='pin'?n:!!n;
    }else if(field==='calls'){
      job.asm.calls=n;
      if(job.basis==='Arm estimate') costFromCode(job,profileFor(next,job));
    }else if(['cpu','core','us','basis'].includes(field)){
      job[field]=field==='basis'?value:n;
      delete job.evidence;delete job.quantile;
      if(field!=='basis') job.basis='Estimate';
    }else if(t){
      t[field]=field==='alias'?value:n;
      if(field==='slots') t.future=Math.min(t.future,n-1);
      t.ahead=Math.min(t.future,t.ahead);
    }
    if(['cpu','core','format'].includes(field)){trace=null;filter=''}
    apply(next);
  }
  function pick(id,key=''){
    const k=model.mapped.get(id);
    if(key) chosen=key;
    else if(k) chosen=k.outputs[0]?.key||k.inputs[0]?.key||'';
    q=k?.quantile||95;host.select(id);update();
  }
  function saveFile(data,name){
    const el=document.createElement('a');
    el.href=URL.createObjectURL(new Blob([data]));el.download=name;el.click();
    setTimeout(()=>URL.revokeObjectURL(el.href),5000);
  }
  function loadTrace(text,name){
    const rows=B.parseCSV(model,text);
    if(rows.probe){
      const p=rows.probe;
      check(p.tag===ArmStudy.tag(model,host.plan()),'Probe and module sources or parameters differ. Rebuild the benchmark for this plan.');
      const board={pico:'rp2040',pico2:'rp2350'}[p.board];
      check(!board||board===cfg.board,'This probe ran on '+p.board+'. Select the matching planner board.');
      name+=' · '+(p.board==='host-ns'?'Host timer':p.board+' · '+p.frequency/1e6+' MHz')+' · '+p.tag;
    }
    trace={...rows,name,text};filter='';showDistribution=true;update();
  }
  async function measure(){
    if(reader){session++;await reader.cancel();return}
    check(navigator.serial,'Web Serial needs a supported browser on HTTPS or localhost.');
    const current=session,identity=assignment;
    const port=await navigator.serial.requestPort();
    await port.open({baudRate:115200});
    if(current!==session||assignment!==identity){await port.close();return}
    const decoder=new TextDecoder();let input,data='';
    try{
      check(port.readable,'No serial input from this port.');
      input=port.readable.getReader();reader=input;serialPort=port;
      error='Listening for a timing CSV. Send END on its own line to finish.';update();
      if(port.setSignals) await port.setSignals({dataTerminalReady:true});
      while(true){
        const {value,done}=await input.read();
        if(done) break;
        data+=decoder.decode(value,{stream:true});
        check(data.length<=24000000,'Trace is larger than 24 MB.');
        if(/\nEND\r?\n/.test(data.slice(-1024))) break;
      }
    }finally{
      input?.releaseLock();serialPort=reader=null;await port.close();
      if(current!==session||assignment!==identity){error='';update()}
    }
    if(current!==session||assignment!==identity) return;
    error='';loadTrace(data.split(/\r?\nEND(?:\r?\n|$)/)[0],'Serial capture');
  }
  function stopBuild(){
    clearTimeout(testTimeout);
    worker?.terminate();worker=null;
  }
  let testTimeout;
  function compile(){
    if(worker){stopBuild();build=null;progress='';return update()}
    check(ArmStudy.available(),'Open the hosted study to use its browser compiler.');
    const task={id:sourceJob.id,module:sourceJob.module,text:cpp(),target:buildTarget(),log:'Loading compiler…'};
    build=task;
    worker=ArmStudy.start({target:task.target,text:task.text},data=>{
      Object.assign(task,data);
      if(data.done){
        stopBuild();
        if(data.elf){
          adopt({...data.stats,footprint:data.footprint},task.id,task.module);
          model=B.calculate(host.plan(),cfg);cfg=model.settings;
        }
      }
      if(view==='C++'||view==='Budgets'||view==='Memory') update();
    });
    update();
  }
  function testWasm(){
    const task=build;
    const controls=Object.values(host.plan().nodes.get(task.id).params);
    const params=Array.from({length:4},(_,i)=>Math.round((controls[i]??0)*1024));
    task.report??=task.log;
    task.log='Testing one block…';
    function finish(report){
      stopBuild();
      task.log=task.report+'\n\n'+report;
      update();
    }
    worker=ArmStudy.start({test:task.wasm,params,module:task.module},data=>{
      if(!data.windows) return finish('Test failed. '+data.log);
      const first=data.windows[0];
      if(first.line!==undefined) return finish('32 frames processed · OLED · '+first.line);
      if(first.right!==undefined) return finish('32 frames processed · Q15 peak · L '+first.peak+' · R '+first.right);
      if(RackModel.types[task.module].pixels) return finish('32 frames processed · '+first.notes+' lit pixels');
      const testNote=task.module==='apc'||task.module==='apcMk2'?'pad 24':'C4';
      finish('32 frames processed · '+testNote+' velocity 100\n'+data.windows.map((w,i)=>
        'Out '+(i+1)+' · peak '+w.peak+' Q15 · '+w.notes+' active keys · value '+w.value).join('\n'));
    });
    testTimeout=setTimeout(()=>finish('Test stopped after 5 seconds.'),5000);
    update();
  }
  function action(cmd){
    const [key,arg]=cmd.split(':');
    switch(key){
      case 'view':guide.stop();workshop.stop();view=arg;q=entry()?.quantile||95;break;
      case 'lesson':guide.stop();guide.show(arg);break;
      case 'guideRun':return guide.run(update);
      case 'guideSave':return guide.download();
      case 'cppHeader':return saveFile(globalThis.miniMidiHeader,'minimidi.hpp');
      case 'request':{
        const next=structuredClone(cfg),list=next.requests;
        if(list.includes(arg)) list.splice(list.indexOf(arg),1);
        else list.push(arg);
        const open=[...root.querySelectorAll('#libraryResults details')].map(d=>d.open);
        apply(next);
        root.querySelectorAll('#libraryResults details').forEach((d,i)=>d.open=open[i]);
        root.querySelector('[data-plan="request:'+arg+'"]')?.focus({preventScroll:true});
        return;
      }
      case 'order':return host.save(B.execution(model),'-order');
      case 'count':return countAll();
      case 'sizeModules':return countAll(true);
      case 'moduleSlots':view='Memory';memoryTab='modules';break;
      case 'memory':memoryTab=arg;break;
      case 'pool':{
        const job=model.steps.find(j=>j.cpu===+arg);
        if(!job) return;
        memoryTab='modules';return pick(job.id);
      }
      case 'useCode':case 'useAll':{
        const next=structuredClone(cfg);
        for(const v of next.jobs) if(v.asm&&(key==='useAll'||v.id===entry().id)) costFromCode(v,profileFor(next,v));
        return apply(next);
      }
      case 'q':q=+arg;break;
      case 'applyQ':{
        const j=entry(),values=valuesFor(j),next=structuredClone(cfg);
        const v=next.jobs.find(x=>x.id===j.id);
        v.quantile=q;v.us=B.percentile(values,q);v.basis='Percentile';
        v.evidence=trace.name+' · '+(filter||'all loads')+' · '+values.length+' calls · P'+q;
        return apply(next);
      }
      case 'job':if(view==='Build')view='Cycle';return pick(arg);
      case 'track':return pick(track(arg).from,arg);
      case 'prev':clock=Math.max(0,clock-1000);break;
      case 'next':clock=(clock+1000)%period();break;
      case 'save':return host.save(B.exportPlan(model,host.rack()),'-plan');
      case 'manifest':return host.requirements();
      case 'simulate':return loadTrace(B.exampleCSV(model),'Synthetic sweep · illustrative only');
      case 'serial':return measure().catch(fail);
      case 'bench':return saveFile(ArmStudy.benchmark(model,host.plan()),'rack_benchmark.cpp');
      case 'template':return saveFile(B.columns(model).join(',')+',lostFrames\n','timing-header.csv');
      case 'traceSave':return saveFile(trace.text,'block-trace.csv');
      case 'p95':case 'max':{
        const stats=B.analyse(model,trace,filter),next=structuredClone(cfg);
        next.jobs.forEach((v,i)=>{
          if(!stats.modules[i].calls) return;
          v.quantile=key==='max'?100:95;v.us=stats.modules[i][key];v.basis=key==='max'?'Trace max':'Trace p95';
          v.evidence=trace.name+' · '+(filter||'all loads')+' · '+stats.modules[i].calls+' calls';
        });
        return apply(next);
      }
      case 'source':if(view==='Budgets'||view==='Memory') cfg.wasm=false;view='C++';break;
      case 'cppReset':replaceSource(ArmStudy.source(sourceJob.module));break;
      case 'cppUndo':replaceSource(replacement.text,true);break;
      case 'cppStarter':
        replaceSource(ModuleGuide.starter(sourceJob.module));
        guide.open=false;update();
        $('rackCpp').focus({preventScroll:true});
        $('rackCpp').scrollIntoView({block:'center'});
        return;
      case 'cppSave':return saveFile(cpp(),sourceJob.module+'.cpp');
      case 'compile':return compile();
      case 'testWasm':return testWasm();
      case 'binary':case 'elf':case 'object':case 'wasm':{
        const ext={binary:'bin',elf:'elf',object:'o',wasm:'wasm'}[key];
        return saveFile(build[ext],build.module+'-'+build.target+'.'+ext);
      }
      case 'package':return host.save(ArmStudy.pack(build),'-'+build.id+'-'+build.target);
    }
    update();
  }
  function fail(e){
    error=e.message;
    if(host.visible()) update();
  }
  function invalidateKernel(){
    const job=cfg.jobs.find(k=>k.id===sourceJob.id);
    job.basis='Estimate';delete job.evidence;delete job.quantile;delete job.asm;delete job.alternate;
    build=trace=null;filter=progress='';stopBuild();
    model=B.calculate(host.plan(),cfg);cfg=model.settings;
  }
  function reset(useExample=false){
    guide.reset();replacement=null;
    q=95;progress='';showDistribution=false;memoryTab='tracks';
    session++;if(reader) reader.cancel();stopBuild();build=trace=model=null;
    cfg=useExample?B.exampleSettings():B.fresh();error='';filter='';chosen='';clock=0;
  }
  function open(data){
    check(data.format==='miniMIDI.block-plan'&&data.version===1&&data.frames===32&&data.rate===48000,'Expected a version 1 block plan.');
    const graph=RackModel.compile(data.rack);
    const prepared=B.calculate(graph,B.validate(data.settings));
    reset();cfg=prepared.settings;host.open(data.rack);
  }
  root.addEventListener('toggle',e=>{
    if(e.target.id==='moduleGuide'&&e.target.isConnected) guide.open=e.target.open;
  },true);
  root.addEventListener('click',e=>{
    if(!host.visible()) return;
    const cmd=e.target.closest('[data-plan]')?.dataset.plan;
    if(cmd){error='';try{action(cmd)}catch(e){fail(e)}}
  });
  root.addEventListener('change',async e=>{
    if(redrawing||!host.visible()) return;
    const el=e.target;
    try{
      error='';
      if(el.id==='moduleLesson'){guide.select(Number(el.value));update();return}
      if(el.dataset.tune){
        if(el.type==='number'&&!el.value) throw Error('Enter a value.');
        input(el.dataset.tune,el.value);
      }
      if(el.files?.length&&['planUpload','traceFile'].includes(el.id)){
        const f=el.files[0];check(f.size<=24000000,'File too large.');
        const contents=await f.text();
        if(el.id==='planUpload') open(rackYaml.load(contents,{schema:rackYaml.JSON_SCHEMA}));
        else loadTrace(contents,'Imported · '+f.name);
      }
    }catch(e){fail(e)}
  });
  root.addEventListener('input',e=>{
    if(e.target.id==='blockCursor'){
      clock=+e.target.value;
      const next=document.createElement('template');next.innerHTML=refreshView();
      const displayed=root.querySelector('.clockRow b');
      displayed.textContent=next.content.querySelector('.clockRow b').textContent;
      if(root.querySelector('.access')) root.querySelector('.access').textContent=access(entry());
      for(const q of ['.timeView','.memoryRows']){
        const box=root.querySelector(q);
        if(box){
          const x=box.querySelector('.laneWrap')?.scrollLeft;
          const offset=box.querySelector('.bufferList')?.scrollTop;
          const y=box.scrollTop;
          box.replaceWith(next.content.querySelector(q));
          if(x) root.querySelector('.laneWrap').scrollLeft=x;
          if(offset) root.querySelector('.bufferList').scrollTop=offset;
          if(y) root.querySelector(q).scrollTop=y;
        }
      }
    }
    if(e.target.id==='rackCpp'){
      replacement=null;
      root.querySelector('[data-plan=cppUndo]')?.remove();
      let s=linkSource();
      if(!s){s={id:sourceJob.id,module:sourceJob.module};cfg.sources.push(s)}
      s.text=e.target.value;delete s.sizes;
      invalidateKernel();root.querySelector('.disassembly')?.remove();
      $('compileReport').textContent='Source changed. Rebuild and remeasure this kernel.';
      root.querySelector('.buildFiles')?.remove();
      root.querySelector('[data-plan="compile"]').textContent=buildLabel();
    }
  });
  return {render,reset,headline,show(key){
    if(/^guide$/i.test(key)){view='C++';guide.show();return}
    if(/^modules$/i.test(key)){view='Memory';memoryTab='modules';return}
    if(/^memory$/i.test(key)) memoryTab='tracks';
    view=/^c(\+\+|pp|  )$/i.test(key)?'C++':tabs.find(x=>x.toLowerCase()===key.toLowerCase())||'Cycle';
  },
    get model(){return model}};
}
