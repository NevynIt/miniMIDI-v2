'use strict';
// A placement is a separate, editable input. The rack never owns physical addresses.
const BlockPlan=(()=>{
  const tick=32000/48, frames=32, sizes=[2,4,8,16,32,64,128,256];
  const cpuName=p=>['Base','Compute','Processing'][p]||'P'+p;
  const lane=j=>'P'+j.cpu+' · C'+j.core;
  const pad=i=>String(i).padStart(2,'0');
  const fmt=t=>'B'+pad(t.id);
  const check=(test,msg)=>{if(!test) throw Error(msg)};
  const integer=(n,min,max)=>Number.isInteger(n)&&n>=min&&n<=max;
  const defCPU=(cpu,board)=>({cpu,format:'Q15',kib:board==='rp2040'?128:200,
    moduleKiB:board==='rp2040'?64:128,unitKiB:2,otherKiB:0,
    irq0:cpu?15:55,irq1:10,mhz:board==='rp2040'?125:150,cpi:1.5});
  const fresh=()=>({jobs:[],tracks:[],cpus:[],lead:2,goal:95,sources:[],requests:[],board:'rp2350',wasm:false});
  function exampleSettings(){
    const config=fresh();
    config.tracks.push({from:'n5',port:'sound',type:'audio',cpu:0,id:5,slots:16,future:4,ahead:1,cells:1,alias:'Send B'});
    return config;
  }
  const estimates={gate:14,split:6,cc:3,surface:12,tdmMidi:18,tdmAudio:24,sequencer:25,
    audioOut:10,blend:18,biquad:46,drive:26,room:135,echo:42,pan:18,transpose:5};
  // Compare the local and distributed versions of the same chain.
  function distributed(){
    const m=RackModel,r=m.example();
    r.name='Split keys · TDM';
    for(const [a,b,type,bus] of [['n2','n4','tdmMidi',5],['n4','n5','tdmAudio',7]]){
      const x=m.add(r,type);x.bus=bus;
      const e=r.cables.find(c=>c.from===a&&c.to===b);
      m.wire(r,x.id,'read',b,e.in);
      e.to=x.id;e.in='write';
    }
    return r;
  }
  const lookup=(a,k)=>new Map(a.map(x=>[k(x),x]));
  const trackKey=t=>[t.from,t.port,t.cpu].join('.');
  function executionOrder(plan){
    // The musical compiler breaks every delayed edge. Keep feed-forward delays
    // in the placement order, cutting only those that actually close a loop.
    const feedback=new Set();
    for(const edge of plan.edges.filter(e=>e.delayed)){
      const walk=[edge.to],seen=new Set(walk);
      for(const id of walk) for(const e of plan.nodes.get(id).outgoing){
        if(!seen.has(e.to)&&!feedback.has(e.id)){seen.add(e.to);walk.push(e.to)}
      }
      if(seen.has(edge.from)) feedback.add(edge.id);
    }
    if(feedback.size===plan.edges.filter(e=>e.delayed).length) return {order:plan.order,feedback};
    const pending=new Map(plan.order.map(n=>[n.id,0]));
    for(const e of plan.edges) if(!feedback.has(e.id)) pending.set(e.to,pending.get(e.to)+1);
    const order=plan.order.filter(n=>!pending.get(n.id));
    for(const n of order) for(const e of n.outgoing) if(!feedback.has(e.id)){
      pending.set(e.to,pending.get(e.to)-1);
      if(!pending.get(e.to)) order.push(plan.nodes.get(e.to));
    }
    return {order,feedback};
  }
  function jobDefaults(n,plan){
    const audio=Object.values(n.outputs).includes('audio')||Object.values(n.inputs).includes('audio');
    const remote=n.kind==='generator'&&plan.edges.some(e=>e.to===n.id&&plan.nodes.get(e.from).bus)&&
      n.outgoing.some(e=>plan.nodes.get(e.to).bus);
    const us=n.kind==='generator'?100:(estimates[n.kind]??(n.definition.op?2:8));
    return {id:n.id,module:n.module,cpu:remote?1:0,core:audio?1:0,us,basis:'Estimate'};
  }
  // The two boards share routing and source edits. Keep their clock assumptions
  // and applied timings separate. A WASM export leaves both boards untouched.
  function selectBoard(config,board,plan){
    if(board===config.board) return;
    check(['rp2040','rp2350'].includes(board),'Unknown board.');
    function swap(item,keys,defaults){
      const previous={},saved={...defaults,...item.alternate};
      for(const key of keys){
        if(item[key]!==undefined) previous[key]=item[key];
        if(saved[key]===undefined) delete item[key];
        else item[key]=saved[key];
      }
      item.alternate=previous;
    }
    for(const p of config.cpus) swap(p,['mhz','cpi','kib','moduleKiB','unitKiB','otherKiB'],defCPU(p.cpu,board));
    for(const j of config.jobs)
      swap(j,['us','basis','asm','quantile','evidence'],jobDefaults(plan.nodes.get(j.id),plan));
    config.board=board;
  }
  function calculate(plan,config=fresh()){
    const jobs=lookup(config.jobs,j=>j.id),tracks=lookup(config.tracks,trackKey);
    const cpus=lookup(config.cpus,x=>x.cpu),mapped=new Map(),ledger=[],reasons=[],warnings=[];
    const settings=fresh();
    settings.requests=[...(config.requests||[])];
    if(settings.requests.length) warnings.push('Additional firmware requests are outside these budgets · '+settings.requests.join(', '));
    settings.board=config.board??'rp2350';settings.wasm=config.wasm??false;
    settings.lead=config.lead;settings.goal=config.goal;
    settings.sources=config.sources.filter(s=>plan.nodes.get(s.id)?.choices.includes(s.module));
    const {order,feedback}=executionOrder(plan);
    const steps=order.map(n=>{
      const seed=jobDefaults(n,plan),old=jobs.get(n.id),exampleCost=n.on?seed.us:0;
      if(n.bus){
        const writer=plan.edges.find(e=>e.to===n.id);
        seed.cpu=mapped.get(writer?.from)?.cpu??0;
      }
      if(old){
        seed.cpu=old.cpu;seed.core=old.core;
        if(old.reserve&&n.choices.length>1) seed.reserve=true;
        if(old.pin) seed.pin=old.pin;
        if(old.module===n.module){
          seed.us=old.us;seed.basis=old.basis;
          if(old.evidence) seed.evidence=old.evidence;
          if(old.quantile) seed.quantile=old.quantile;
          if(old.asm) seed.asm=old.asm;
          if(old.alternate) seed.alternate=old.alternate;
        }
      }
      // A playable register and a bypassable insert remain scheduled even
      // when initially silent. Budget for enabling them all during playback.
      const live=n.switchable&&(n.kind==='generator'&&(n.choices.length>1||n.layerList)||
        n.group==='Audio'&&RackModel.bypass(n.kind));
      if(live&&n.choices.length>1)seed.reserve=true;
      settings.jobs.push(seed);
      const bypass=!live&&RackModel.bypass(n.kind);
      const step={...seed,name:n.label,bus:n.bus||0,on:n.on,bypass:!n.on&&bypass,
        run:n.on||bypass||live,inputs:[],outputs:[],deps:[],cost:n.on||live?seed.us:0,exampleCost};
      mapped.set(n.id,step);
      return step;
    });
    const cpuIds=[...new Set([0,...steps.map(j=>j.cpu)])].sort((a,b)=>a-b);
    const arenas=cpuIds.map(cpu=>{
      const profile={...defCPU(cpu,settings.board),...cpus.get(cpu)};
      settings.cpus.push(profile);
      return {...profile,payload:0,meta:0,limit:profile.kib*1024,tracks:[]};
    });
    const memory=lookup(arenas,x=>x.cpu);
    const connections=[],outputs=new Map();
    for(const e of plan.edges){
      const src=mapped.get(e.from),dst=mapped.get(e.to);
      const remote=src.cpu!==dst.cpu;
      const link={id:e.id,src,dst,type:e.type,output:e.fromPort,port:e.toPort,active:e.on&&src.run&&dst.run,delayed:e.delayed};
      if(remote&&!src.bus) reasons.push(src.name+' → '+dst.name+' needs an explicit TDM stream between processors.');
      if(e.type==='audio'||e.type==='midi'){
        const data={from:e.from,port:e.fromPort,cpu:src.bus?dst.cpu:src.cpu};
        const key=trackKey(data);
        if(!outputs.has(key)){
          const entry={...data,type:e.type,writer:src,readers:[],links:[],bus:src.bus,key};
          ledger.push(entry);outputs.set(key,entry);src.outputs.push(entry);
        }
        const t=outputs.get(key);t.links.push(e.id);link.track=t;
        if(!t.readers.includes(dst)) t.readers.push(dst);
        if(!dst.inputs.includes(t)) dst.inputs.push(t);
      }
      if(link.active) dst.deps.push(link);
      connections.push(link);
    }
    // Preserve IDs during graph edits. Only connected output ports need a rotating track.
    for(const arena of arenas){
      const list=ledger.filter(t=>t.cpu===arena.cpu),used=new Set();
      for(const t of list){
        const prev=tracks.get(t.key);
        if(prev&&prev.type===t.type){
          check(!used.has(prev.id),'Two local tracks use B'+pad(prev.id)+' on '+cpuName(t.cpu)+'.');
          used.add(prev.id);t.id=prev.id;
        }
      }
      for(const t of list){
        let id=t.id||1;
        if(!t.id){
          while(used.has(id)) id++;
          used.add(id);
        }
        const prev=tracks.get(t.key);
        const initial={from:t.from,port:t.port,cpu:t.cpu,type:t.type,id,slots:16,future:4,
          ahead:0,cells:1,alias:''};
        const pref=prev&&prev.type===t.type?Object.fromEntries(Object.keys(initial).map(k=>[k,prev[k]])):initial;
        Object.assign(t,pref);
        t.history=t.slots-t.future-1;
        if(t.type==='audio'){
          t.channels=t.writer.module==='audioMux'?2:1;
          if(t.channels===2&&t.readers.some(j=>!['audioDemux','audioOut'].includes(j.module)))
            reasons.push(t.writer.name+' needs Audio DEMUX before a mono module or TDM stream.');
          t.stride=t.channels*(arena.format==='Float32'?128:64);
        }else t.stride=64*t.cells;
        t.bytes=t.slots*t.stride;
        t.title=t.alias||t.writer.name+' · '+t.port;
        t.offset=arena.payload;
        arena.payload+=t.bytes;arena.meta+=32;
        arena.tracks.push(t);
        settings.tracks.push(pref);
      }
      arena.used=arena.payload+arena.meta;
      if(arena.used>arena.limit) reasons.push(cpuName(arena.cpu)+' exceeds the shared arena by '+(arena.used-arena.limit)+' B.');
      RackMemory.allocate(arena,settings,plan.nodes,reasons);
    }
    ledger.sort((a,b)=>a.cpu-b.cpu||a.id-b.id);
    const cores=new Map();
    for(const j of steps){
      j.lane=lane(j);
      if(!cores.has(j.lane)){
        const irq=memory.get(j.cpu)['irq'+j.core];
        cores.set(j.lane,{id:j.lane,irq,cursor:irq,busy:irq,jobs:[]});
      }
      const core=cores.get(j.lane);
      core.jobs.push(j);
      // A transport is sent at block b + lead and visible at the next boundary.
      // A delayed back-edge reads a previous slot, so it cannot impose a zero-lag dependency.
      for(const link of j.deps){
        const a=link.src;
        link.feedback=feedback.has(link.id);
        link.hop=(link.track?.ahead||0)+(a.bus?settings.lead+1:0)+(link.delayed?1:0);
        link.ready=link.feedback?0:a.phase+link.hop;
      }
      j.phase=Math.max(0,...j.deps.map(l=>l.ready));
      j.start=core.cursor;
      for(const l of j.deps) if(!l.feedback&&l.src.phase===j.phase) j.start=Math.max(j.start,l.src.end);
      j.end=j.start+j.cost;
      core.cursor=j.end;core.busy+=j.cost;
      if(j.end>tick&&j.run) warnings.push(j.name+' finishes '+Math.ceil(j.end-tick)+' µs past the '+j.lane+' deadline.');
      j.finish=j.phase*tick+j.end;
      j.boundary=j.phase+Math.max(1,Math.ceil(j.end/tick));
    }
    for(const l of connections.filter(e=>e.active)){
      const t=l.track;
      l.age=l.feedback?0:l.dst.phase-l.ready;
      if(t&&l.age>t.history) reasons.push('P'+t.cpu+' '+fmt(t)+' needs '+l.age+' past slots for '+l.dst.name+' but has '+t.history+'.');
      // Parameters and commands are sampled from current local state instead of a rotating track.
    }
    const sinks=steps.filter(s=>s.run&&(['audioOut','midiOut'].includes(s.module)||plan.nodes.get(s.id).display));
    const paths=[];
    function trace(job,chain){
      if(paths.length>=128) return;
      const next=[job,...chain];
      const inputs=job.deps.filter(l=>!l.feedback&&l.track);
      if(!inputs.length) paths.push(next);
      else for(const l of inputs) trace(l.src,next);
    }
    for(const s of sinks) trace(s,[]);
    const lanes=[...cores.values()],peak=Math.max(0,...lanes.map(c=>c.cursor));
    return {settings,steps,mapped,connections,tracks:ledger,arenas,lanes,peak,paths,sinks,reasons,warnings};
  }
  function validate(c){
    check(c?.requests===undefined||Array.isArray(c.requests)&&new Set(c.requests).size===c.requests.length&&
      c.requests.every(k=>typeof k==='string'&&Object.hasOwn(FirmwareCatalogue,k)),'Unknown or duplicate firmware request.');
    check(c&&Array.isArray(c.cpus)&&Array.isArray(c.jobs)&&Array.isArray(c.tracks)&&Array.isArray(c.sources)&&
      integer(c.lead,1,8)&&Number.isFinite(c.goal)&&c.goal>=0&&c.goal<=100,'Invalid placement settings.');
    for(const [list,key] of [[c.cpus,x=>x.cpu],[c.jobs,x=>x.id],[c.tracks,trackKey],[c.sources,x=>x.id+'.'+x.module]]){
      check(list.length===lookup(list,key).size,'Duplicate placement key.');
    }
    check((c.board===undefined||['rp2040','rp2350'].includes(c.board))&&
      (c.wasm===undefined||typeof c.wasm==='boolean'),'Invalid compiler target.');
    const profile=p=>integer(p.mhz,1,10000)&&Number.isFinite(p.cpi)&&p.cpi>=.1&&p.cpi<=100&&
      integer(p.kib,0,4096)&&integer(p.moduleKiB,0,4096)&&[1,2].includes(p.unitKiB)&&integer(p.otherKiB,0,4096);
    for(const p of c.cpus) check(integer(p.cpu,0,31)&&['Q15','Float16','Float32'].includes(p.format)&&
      [p.irq0,p.irq1].every(v=>integer(v,0,10000))&&profile({...defCPU(p.cpu,c.board),...p})&&
      (p.alternate===undefined||p.alternate&&profile({...defCPU(p.cpu),...p.alternate})),
      'Check processor clock, CPI, memory budgets, slot size and storage format.');
    const timing=j=>j&&Number.isFinite(j.us)&&j.us>=0&&j.us<=10000&&
      ['Estimate','Declared bound','Trace p95','Trace max','Percentile','Arm estimate'].includes(j.basis)&&
      (!j.asm||integer(j.asm.count,1,1000000)&&integer(j.asm.weighted,1,100000000)&&
        integer(j.asm.calls,1,100000000))&&
      (j.quantile===undefined||Number.isFinite(j.quantile)&&j.quantile>0&&j.quantile<=100)&&
      (j.evidence===undefined||typeof j.evidence==='string');
    for(const j of c.jobs) check(integer(j.cpu,0,31)&&integer(j.core,0,1)&&timing(j)&&
      (j.pin===undefined||integer(j.pin,0,4096))&&(j.reserve===undefined||typeof j.reserve==='boolean')&&
      (j.alternate===undefined||timing(j.alternate)),'Check core, budget and cost source.');
    for(const t of c.tracks) check(integer(t.cpu,0,31)&&integer(t.id,1,65535)&&sizes.includes(t.slots)&&
      integer(t.future,0,t.slots-1)&&integer(t.ahead,0,t.future)&&integer(t.cells,1,64)&&
      typeof t.alias==='string'&&t.alias.length<=40,'Use a power-of-two ring. Write offset must fit in the future window.');
    for(const s of c.sources){
      check(typeof s.text==='string'&&s.text.length<=100000,'Source limit is 100,000 characters per node.');
      if(s.sizes!==undefined) check(s.sizes&&Object.entries(s.sizes).every(([board,f])=>
        ['rp2040','rp2350'].includes(board)&&RackMemory.validSize(f)),'Invalid linked module footprint.');
    }
    return c;
  }
  function exportPlan(model,rack){
    return {format:'miniMIDI.block-plan',version:1,rack,frames,rate:48000,settings:model.settings,
      memory:model.arenas.map(RackMemory.exportArena),
      buffers:model.tracks.map(t=>({cpu:t.cpu,id:t.id,links:t.links,offset:t.offset,stride:t.stride,
        slots:t.slots,bytes:t.bytes,channels:t.channels,descriptorBytes:32,
        payload:t.bytes,past:t.history,tdm:t.bus||undefined})),
      schedule:model.steps.map(j=>({node:j.id,phase:j.phase,startUs:j.start,endUs:j.end,
        read:j.deps.filter(l=>l.track).map(l=>({id:l.track.id,cpu:l.track.cpu,age:l.age})),
        write:j.outputs.map(t=>({cpu:t.cpu,id:t.id,ahead:t.ahead}))})),
      conflicts:model.reasons,timingWarnings:model.warnings};
  }
  // Only order and bindings cross this boundary. A planning cost never becomes a timer.
  function execution(m){
    return {format:'miniMIDI.execution-order',version:1,frames,rate:48000,
      cores:m.lanes.map(lane=>({cpu:lane.jobs[0].cpu,core:lane.jobs[0].core,
        jobs:lane.jobs.filter(j=>j.run).map(j=>({node:j.id,module:j.module,bypass:j.bypass,
          after:j.deps.filter(l=>!l.feedback&&l.src.phase===j.phase&&l.src.lane!==j.lane).map(l=>l.src.id),
          inputs:j.deps.map(l=>l.track?
            {port:l.port,local:l.track.id,age:l.age,tdm:l.track.bus||undefined}:
            {port:l.port,source:l.src.id,output:l.output,type:l.type}),
          outputs:j.bus?[{tdm:j.bus,lead:m.settings.lead}]:j.outputs.map(t=>({port:t.port,local:t.id,ahead:t.ahead}))}))}))};
  }
  const estimate=(job,profile)=>Math.ceil(job.asm.calls*profile.cpi*10000/profile.mhz)/10000;
  // All columns of a sample describe one wall-clock tick, including across cores.
  // Never multiply marginal module probabilities to estimate system reliability.
  const columns=m=>['block','load',...m.steps.map(s=>s.id)];
  function exampleCSV(m,count=6000){
    let seed=202609;
    const random=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
    const rows=[columns(m).join(',')];
    for(let i=0;i<count;i++){
      const load=Math.floor(i*4/count);
      const pressure=[.53,1,1.52,1.88][load]*(.80+.35*random())*(random()<.024?1.7:1);
      // Replaying the same synthetic load must remain independent of the chosen budget.
      const costs=m.steps.map(j=>+(j.exampleCost*pressure*(.85+.30*random())).toFixed(2));
      rows.push([i,['light','normal','dense','peak'][load],...costs].join(','));
    }
    return rows.join('\n');
  }
  function parseCSV(m,text){
    check(text.length<=24000000,'Trace is larger than 24 MB.');
    const lines=text.trim().split(/\r?\n/);
    let probe=null;
    if(lines[0].startsWith('#miniMIDI-probe,')){
      const [,v,board,frequency,tag]=lines.shift().split(',');
      check(v==='2'&&/^[\w.-]{1,48}$/.test(board)&&integer(+frequency,1,2000000000)&&/^[0-9a-f]{8}$/.test(tag),
        'Invalid probe identification.');
      probe={board,frequency:+frequency,tag};
    }
    if(lines.at(-1)==='END') lines.pop();
    check(lines.length>0,'Missing trace column names.');
    const header=lines.shift().trim().split(','),names=columns(m),actual=header.at(-1)==='lostFrames';
    check(header.join(',')===names.join(',')+(actual?',lostFrames':''),'Use the header from the trace template and one row per block.');
    check(lines.length>0&&lines.length<=500000,'Provide between 1 and 500,000 consecutive blocks.');
    let last;
    const samples=lines.map((l,i)=>{
      const x=l.split(','),block=Number(x[0]),load=x[1];
      check(x.length===header.length&&x.every(k=>k.trim().length)&&/^[\w.-]{1,28}$/.test(load)&&
        Number.isSafeInteger(block)&&block>=0&&(i===0||block===last+1),'Bad or missing block at row '+(i+2)+'.');
      last=block;
      const lost=actual?Number(x.pop()):null;
      const values=x.slice(2).map(Number);
      check(values.every(v=>Number.isFinite(v)&&v>=0&&v<=1e7)&&(!actual||integer(lost,0,frames)),'Invalid timings or lostFrames at row '+(i+2)+'.');
      return {block,load,values,lost};
    });
    return {samples,actual,probe};
  }
  const percentile=(xs,p)=>xs[Math.max(0,Math.ceil(xs.length*p/100)-1)];
  // A zero records a skipped job. Keep its slot in the block replay only.
  const durations=(samples,i)=>samples.map(row=>row.values[i]).filter(x=>x>0).sort((a,b)=>a-b);
  function analyse(m,trace,filter=''){
    const samples=trace.samples.filter(row=>!filter||row.load===filter);
    const count=samples.length;
    check(count>0,'No samples for this load.');
    const cores=m.lanes.map(c=>c.irq),lanes=m.steps.map(j=>m.lanes.findIndex(c=>c.id===j.lane));
    const indices=lookup(m.steps.map((j,i)=>({id:j.id,i})),x=>x.id);
    const deps=m.steps.map(j=>j.deps.filter(l=>!l.feedback&&l.src.phase===j.phase).map(l=>indices.get(l.src.id).i));
    const ends=new Float64Array(m.steps.length),carry=cores.map(()=>0);
    const totals=[],bins=Array.from({length:Math.min(count,80)},()=>({peak:0,late:0,lost:0,total:0}));
    const paths=m.paths.map(jobs=>({jobs,count:0,late:0,indices:jobs.map(j=>indices.get(j.id).i)}));
    const horizon=1+Math.max(0,...m.steps.map(j=>j.phase));
    const history=Array.from({length:horizon},()=>new Uint8Array(m.steps.length));
    let contiguous=0;
    let late=0,under=0,lost=0,worst=0,longest=0,streak=0,prev;
    const modules=m.steps.map((j,i)=>{
      const list=durations(samples,i);
      return {id:j.id,calls:list.length,p50:percentile(list,50),p95:percentile(list,95),p99:percentile(list,99),max:list.at(-1),
        within:list.length?list.filter(x=>x<=j.us).length/list.length:null};
    });
    for(const [i,row] of samples.entries()){
      if(row.block!==prev+1){carry.fill(0);streak=0;contiguous=0}
      prev=row.block;
      contiguous++;
      const clocks=cores.slice();
      for(let k=0;k<clocks.length;k++) clocks[k]+=carry[k];
      const current=history[i%horizon];
      for(let k=0;k<m.steps.length;k++){
        const c=lanes[k];
        for(const x of deps[k]) clocks[c]=Math.max(clocks[c],ends[x]);
        clocks[c]+=row.values[k];ends[k]=clocks[c];
        current[k]=ends[k]>tick;
      }
      // Follow the same musical input through each stage, offsetting rows by its block phase.
      for(const path of paths){
        const out=path.jobs.at(-1).phase;
        if(contiguous<=out) continue;
        path.count++;
        if(path.indices.some(k=>history[(i-out+m.steps[k].phase)%horizon][k])) path.late++;
      }
      const elapsed=Math.max(0,...clocks),miss=elapsed>tick;
      for(let k=0;k<clocks.length;k++) carry[k]=Math.max(0,clocks[k]-tick);
      const bin=bins[Math.floor(i*bins.length/count)];
      bin.peak=Math.max(bin.peak,elapsed);bin.total++;
      if(miss){late++;bin.late++;streak++;longest=Math.max(longest,streak)}else streak=0;
      if(row.lost){under++;lost+=row.lost;bin.lost+=row.lost}
      worst=Math.max(worst,elapsed);
      totals.push(elapsed);
    }
    totals.sort((a,b)=>a-b);
    const ratio=1-late/count;
    return {modules,paths,bins,count,ratio,late,under,lost,longest,worst,actual:trace.actual,
      p95:percentile(totals,95),lateMs:300000*(late/count),lostMs:trace.actual?300000*lost/(count*frames):null};
  }
  return {calculate,selectBoard,validate,exportPlan,execution,estimate,percentile,durations,fresh,exampleSettings,cpuName,lane,pad,fmt,tick,sizes,check,distributed,exampleCSV,parseCSV,analyse,columns};
})();
