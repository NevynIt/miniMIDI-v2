// Inputs are the trusted, reduced R253/R252 bundle produced by prepare.mjs.
export function assess(inputs,p){
 const cores=[],jobs={}
 const result={format:'miniMIDI.TIME-REPORT/1',strict:false,physical:false,
   qualification:'unqualified',reason:'No final cycle bound or physical interference evidence',cores,jobs}
 function require(ok,why){if(!ok)throw Error(why)}
 function fields(o,keys,label){
  require(o&&typeof o==='object'&&!Array.isArray(o)&&
   Object.keys(o).sort().join('|')===keys.split(' ').sort().join('|')&&
   Object.keys(o).length===keys.split(' ').length,label+' fields')
 }
 function num(v,key,min=0,max=0xffffffff){
  require(Number.isSafeInteger(v)&&v>=min&&v<=max,key+' bound')
  return v
 }
 try{
  fields(p,'format mode node image frames rate hz events cores jobs service','profile')
  require(p.format==='miniMIDI.TIME/1'&&p.mode==='synthetic','synthetic profiles only')
  const n=inputs.nodes.find(n=>n.id===p.node)
  require(n&&n.hash===p.image,'allocation or image mismatch')
  require(p.frames===32&&n.frames===32&&p.rate===n.rate,'clock mismatch')
  num(p.events,'events',0,4)
  const period=Math.floor(num(p.hz,'clock',1)*32/p.rate)
  require(period>0&&period<=0xffffffff,'period')
  result.period=period
  fields(p.jobs,n.entries.map(e=>e.id).join(' '),'job')
  const active=new Set()
  function charge(entry,pb){
   const id=entry.id,j=p.jobs[id]
   require(!active.has(id),'recursive '+id)
   active.add(id)
   fields(j,'self memory calls',id)
   require(j.memory==='sram'||j.memory==='bounded',id+' memory')
   require(!pb||(!entry.psram&&j.memory==='sram'),id+' outside PB SRAM')
   require(!entry.psram||j.memory==='bounded',id+' placement mismatch')
   let cost=num(j.self,id,1)
   const deps=n.entries.filter(e=>entry.requires.includes(e.id)&&e.kind==='Callable')
   require(j.calls&&typeof j.calls==='object'&&!Array.isArray(j.calls)&&Object.keys(j.calls).length===deps.length,id+' call closure')
   for(const dep of deps){
    const count=num(j.calls[dep.id],dep.id+' multiplicity',1,32)
    cost=num(cost+count*charge(dep,pb),id+' inclusive',1)
   }
   active.delete(id)
   jobs[id]=cost
   return cost
  }
  require(Array.isArray(p.cores)&&p.cores.length===2,'two cores required')
  for(const [core,c] of p.cores.entries()){
   const keys='pb rr service irq contention dispatch margin'
   fields(c,keys,'core '+core+' interference and budget')
   const reserved=keys.split(' ').reduce((s,k)=>s+num(c[k],k),0)
   let pb=0,rr=0,turns=0
   for(const e of n.entries.filter(e=>e.core===core)){
    if(e.kind==='PB')pb+=charge(e,true)
    if(e.kind==='RR'){turns++;rr=Math.max(rr,charge(e,false))}
   }
   cores.push({core,pb,rr,turns,reserved,spare:period-reserved})
   require(pb<=c.pb,'core '+core+' PB reservation exceeded')
   require(rr<=c.rr,'core '+core+' RR reservation exceeded')
   require(reserved<=period,'core '+core+' period exceeded')
  }
  const s=p.service
  fields(s,'deferrals waitFrames jitterFrames leadFrames','service')
  for(const k of Object.keys(s))num(s[k],k)
  // Worst request just after its turn, plus a full block for completion.
  const interval=(Math.max(...cores.map(c=>c.turns))+s.deferrals+1)*32+s.waitFrames+s.jitterFrames
  result.requiredFrames=interval
  require(interval<=s.leadFrames,'insufficient service lead')
  return {...result,accepted:true}
 }catch(e){return {...result,accepted:false,error:e.message}}
}
