import {compile,example,resources} from './compiler.mjs'
import {images} from './images.mjs'
const check=(ok,msg)=>{if(!ok)throw Error(msg)}
const base=0x20000000
const align=n=>Math.ceil(n/64)*64
const mem=k=>k==='sram'||k==='psram'
const valid=id=>typeof id==='string'&&/^[A-Za-z][A-Za-z0-9_]{0,31}$/.test(id)
export function fixture(model='RP2350',reserve=4096,expanded=false){
 const profile=example(model,expanded)
 profile.performance.entries[0].needs={sram:2048,dma:1}
 profile.performance.entries.push({id:'bus',kind:'Callable',needs:{gpio:1,pioSM:1,dma:1,sram:512}})
 if(expanded)profile.performance.entries[1].needs.psram=8192
 return {id:'Alpha',profile,roots:['voice'],reserve,
  providers:{
   voice:{core:1,requires:['panel','bus'],fixed:{dma:[1]}},
   panel:{core:0,requires:['bus'],fixed:{gpio:[2,3],pioSM:[1]}},
   bus:{core:0,requires:[],fixed:{gpio:[5],pioSM:[0],dma:[0]}}
  }}
}
function build(spec,trace){
 const {id,profile,roots,reserve,providers}=spec
 const {board,performance:p}=JSON.parse(compile(JSON.stringify(profile)))
 const cpu=board.model==='RP2350'?'cortex-m33':'cortex-m0plus'
 check(Number.isInteger(reserve)&&reserve>=0&&reserve%64===0&&reserve<=board.sram,'invalid SRAM reservation')
 const entries=new Map(p.entries.map(e=>[e.id,e])),seen=new Set(),active=new Set(),order=[]
 function visit(name){
  if(seen.has(name))return
  check(valid(name)&&entries.has(name)&&Object.hasOwn(providers,name),'missing provider '+name)
  check(!active.has(name),'dependency cycle '+name)
  const d=providers[name]
  check([0,1].includes(d.core)&&Array.isArray(d.requires)&&d.requires.length<=64,'invalid provider '+name)
  active.add(name)
  for(const dep of d.requires)visit(dep)
  active.delete(name);seen.add(name)
  const e=entries.get(name)
  const fixed=d.fixed??{}
  for(const k of Object.keys(fixed))check(Object.hasOwn(e.needs,k),'undeclared resource '+k)
  order.push({...e,core:d.core,requires:d.requires,fixed,placement:{}})
 }
 check(Array.isArray(roots)&&roots.length>0&&roots.length<=64,'invalid roots')
 roots.forEach(visit)
 trace(id+' · '+order.map(e=>e.id).join(' → '))
 const used=Object.fromEntries(resources.map(k=>[k,[]]))
 function claim(k,start,size,owner){
  const end=start+size
  check(Number.isInteger(start)&&start>=0&&end<=board[k]&&(!mem(k)||start%64===0),owner+' invalid '+k+' range')
  const hit=used[k].find(r=>start<r.end&&r.start<end)
  check(!hit,k+' overlap at '+Math.max(start,hit?.start??0)+' · '+owner+' / '+hit?.owner)
  used[k].push({start,end,owner})
  trace(owner+' · '+k+' ['+start+', '+end+')')
 }
 if(reserve)claim('sram',0,reserve,'bootstrap')
 // All fixed claims precede first fit, independent of dependency order.
 for(const e of order)for(const [k,v] of Object.entries(e.fixed)){
  if(mem(k)){
   claim(k,v,align(e.needs[k]),e.id)
  }else{
   check(Array.isArray(v)&&v.length===e.needs[k],e.id+' wrong count '+k)
   for(const n of v)claim(k,n,1,e.id)
  }
  e.placement[k]=v
 }
 const voice=order.find(e=>e.id==='voice')
 let image=null
 if(voice){
  check(voice.kind==='PB'&&voice.needs.sram>=2048,'voice requires PB and 2048 SRAM bytes')
  image=images.find(im=>{
   const off=im.base-base
   return im.cpu===cpu&&im.bytes<=voice.needs.sram&&
    (Object.hasOwn(voice.fixed,'sram')?off===voice.fixed.sram:
     off+align(voice.needs.sram)<=board.sram&&!used.sram.some(r=>off<r.end&&r.start<off+align(voice.needs.sram)))
  })
  check(image,'no compatible linked SRAM placement')
  if(!Object.hasOwn(voice.fixed,'sram'))claim('sram',image.base-base,align(voice.needs.sram),'voice')
  voice.placement.sram=image.base-base
  trace('Pulse · 0x'+image.base.toString(16)+' · '+image.bytes+' bytes')
 }
 for(const e of order){
  for(const [k,count] of Object.entries(e.needs)){
   if(Object.hasOwn(e.placement,k))continue
   const size=mem(k)?align(count):1,slots=[]
   for(let i=0;i<(mem(k)?1:count);i++){
    let pos=0
    for(const r of used[k].sort((a,b)=>a.start-b.start)){
     if(pos+size<=r.start)break
     pos=r.end
    }
    check(pos+size<=board[k],e.id+' exhausted '+k)
    claim(k,pos,size,e.id);slots.push(pos)
   }
   e.placement[k]=mem(k)?slots[0]:slots
  }
  delete e.fixed
 }
 return {id,board,cpu,rate:p.rate,frames:p.frames,entries:order,regions:used,image,qualified:false}
}
export function allocate(nodes,trace=()=>{}){
 check(Array.isArray(nodes)&&nodes.length>0&&nodes.length<=8,'expected 1..8 nodes')
 const names=new Set()
 return {format:'miniMIDI.ALLOC/1',nodes:nodes.map(n=>{
  check(valid(n.id)&&!names.has(n.id),'invalid or duplicate node')
  names.add(n.id)
  return build(n,trace)
 })}
}
