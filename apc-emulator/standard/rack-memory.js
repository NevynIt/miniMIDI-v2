'use strict';
// SRAM planning is local to a processor. Slot numbers here are one-based offsets
// in a load pool. Only the linker can turn them into target addresses.
const RackMemory=(()=>{
  const sramKiB=board=>board==='rp2040'?264:520;
  // Base allocation per node includes 64 state words and a 36-byte Call.
  // Reserve additional state for the largest permitted replacement below.
  const instanceBytes=256+36;
  // Detect stale size records after a source edit in an external YAML editor.
  function sourceTag(text,board){
    let tag=0;
    for(const ch of board+'-q15-v1-'+ArmStudy.expanded(text)) tag=(Math.imul(tag,31)+ch.codePointAt(0))>>>0;
    return tag.toString(16);
  }
  const validSize=f=>f&&[f.code,f.data,f.zero,f.bytes].every(n=>Number.isInteger(n)&&n>=0)&&
    f.bytes<=65536&&f.code>0&&f.code+f.data+f.zero<=f.bytes;
  function describe(settings,id,module){
    const src=settings.sources.find(s=>s.id===id&&s.module===module);
    const custom=src&&src.text!==ArmStudy.source(module);
    const measured=src?.sizes?.[settings.board];
    const footprint=custom?(measured?.tag===sourceTag(src.text,settings.board)?measured:null):
      RackImageSizes[module]?.[settings.board];
    const shareable=footprint&&!footprint.data&&!footprint.zero;
    return {module,footprint,identity:shareable?module+'\n'+(custom?src.text:''):null};
  }
  function firstRun(map,slots,start=0,reuse=null){
    if(!slots) return 0;
    let length=0;
    for(let i=start?start-1:0;i<map.length;i++){
      if(map[i]!==null&&map[i]!==reuse){
        if(start) return 0;
        length=0;
      }else if(++length===slots) return i+2-slots;
    }
    return 0;
  }
  function allocate(a,settings,nodes,reasons){
    const unit=a.unitKiB*1024,capacity=Math.floor(a.moduleKiB*1024/unit);
    const map=Array(capacity).fill(null),allocations=[],shared=new Map(),items=[];
    const name='P'+a.cpu;
    for(const job of settings.jobs.filter(j=>j.cpu===a.cpu)){
      const choices=nodes.get(job.id).choices.map(k=>describe(settings,job.id,k));
      const active=choices.find(c=>c.module===job.module);
      const reserve=job.reserve&&choices.length>1,first=job.pin||0;
      const required=reserve?choices:[active];
      const bytes=required.every(c=>c.footprint)?Math.max(...required.map(c=>c.footprint.bytes)):null;
      // A guaranteed switch owns its entire range. A shared old module must
      // remain available to every other instance when this one changes.
      const key=!reserve&&active.identity;
      let group=key&&shared.get(key);
      if(group&&first&&group.pin&&first!==group.pin) group=null;
      if(!group){
        group={ids:[],module:job.module,active:active.footprint,bytes,
          slots:bytes?Math.ceil(bytes/unit):0,first:0,pin:0,reserve:!!reserve};
        allocations.push(group);
        if(key) shared.set(key,group);
      }
      group.ids.push(job.id);
      if(first) group.pin=first;
      const frameBytes=Math.max(...required.map(c=>RackModel.types[c.module].frameBytes||0));
      const extra=Math.max(...required.map(c=>4*((RackModel.types[c.module].stateWords||64)-64)));
      items.push({id:job.id,pin:first,group,choices,frameBytes,extra});
    }
    let demand=0,pending=0,totalBytes=0;
    // Pins take precedence. Auto placement fills the first available run
    // without joining holes or moving a pinned module.
    for(const g of [...allocations].sort((a,b)=>Number(!!b.pin)-Number(!!a.pin))){
      const label=name+' '+g.ids.join(', ');
      if(!g.slots){
        pending++;
        reasons.push(label+' needs an Arm build to size its module slots.');
        continue;
      }
      demand+=g.slots;totalBytes+=g.active.bytes;
      g.first=firstRun(map,g.slots,g.pin);
      if(!g.first){
        reasons.push(label+' needs '+g.slots+' consecutive module slot'+(g.slots===1?'':'s')+
          (g.pin?' starting at M'+g.pin+' (overlap or outside the pool).':'.'));
        continue;
      }
      map.fill(g,g.first-1,g.first-1+g.slots);
    }
    let largest=0,run=0,free=0;
    for(const g of map){
      if(g){run=0;continue}
      free++;largest=Math.max(largest,++run);
    }
    if(demand>capacity) reasons.push(name+' module pool is short by '+(demand-capacity)+' slots.');
    const frames=items.reduce((sum,item)=>sum+item.frameBytes,0);
    const state=items.length*instanceBytes+frames+items.reduce((sum,i)=>sum+i.extra,0),limit=sramKiB(settings.board)*1024;
    const committed=a.limit+a.moduleKiB*1024+state+a.otherKiB*1024;
    if(committed>limit) reasons.push(name+' SRAM reservations exceed '+sramKiB(settings.board)+' KiB by '+(committed-limit)+' B.');
    const complete=!pending&&allocations.every(g=>g.first);
    // Inspect an individual live replacement against this exact layout.
    // Only the selected instance can release an unshared allocation.
    for(const {group:g,choices,pin,extra} of items) for(const c of choices){
      if(c.footprint){
        c.slots=Math.ceil(c.footprint.bytes/unit);
        const existing=shared.get(c.identity);
        if(!complete) c.first=0;
        else if(g.reserve||c.module===g.module) c.first=g.first;
        else if(existing&&(!pin||pin===existing.first)) c.first=existing.first;
        else c.first=firstRun(map,c.slots,pin,g.ids.length===1?g:null);
      }
      if(committed-extra+4*((RackModel.types[c.module].stateWords||64)-64)>limit)c.first=0;
      delete c.identity;
    }
    a.pool={unit,capacity,map,allocations,items,demand,pending,free,largest,totalBytes,complete,
      remainder:a.moduleKiB*1024-capacity*unit,state,frames,limit,committed};
  }
  function exportArena(a){
    const p=a.pool;
    return {cpu:a.cpu,sramBytes:p.limit,reservedBytes:p.committed,bufferBytes:a.limit,
      buffersUsed:a.used,moduleBytes:a.moduleKiB*1024,slotBytes:p.unit,slots:p.capacity,
      moduleSlotsNeeded:p.demand,pendingSizes:p.pending,freeSlots:p.free,largestFreeRun:p.largest,
      fits:p.complete&&a.used<=a.limit&&p.committed<=p.limit,
      otherBytes:a.otherKiB*1024,instanceBytes,privateBytes:p.state,placed:p.complete,
      extendedState:p.items.filter(i=>i.extra).map(i=>({node:i.id,bytes:i.extra})),
      displayBuffers:p.items.filter(i=>i.frameBytes).map(i=>({node:i.id,bytes:i.frameBytes})),
      allocations:p.allocations.map(g=>({instances:g.ids,module:g.module,
        imageBytes:g.active?.bytes??null,reserveLargest:g.reserve,requiredBytes:g.bytes,
        firstSlot:g.first||null,slots:g.slots||null,offset:g.first?(g.first-1)*p.unit:null}))};
  }
  return {allocate,exportArena,sramKiB,validSize,instanceBytes,sourceTag};
})();
