// FW-T01 v1. A descriptor is a declaration, never an allocation.
export const boards = Object.freeze({
  RP2040: Object.freeze({sram:270336, psram:0, gpio:30, dma:12, pioSM:8}),
  RP2350: Object.freeze({sram:532480, psram:8388608, gpio:30, dma:16, pioSM:12})
})
export const resources = Object.keys(boards.RP2040)
export function example(model, expanded=false) {
  return {schema:1,board:{model,...boards[model],psram:expanded?8388608:0},
    performance:{rate:48000,frames:32,entries:[
      {id:'voice',kind:'PB',needs:{sram:4096,dma:1}},
      {id:'panel',kind:'RR',needs:{gpio:2,pioSM:1}}]}}
}
export function compile(text, trace=()=>{}) {
  function fail(path,reason){throw new Error(path+': '+reason)}
  if(typeof text!=='string'||text.length>65536)fail('$','expected up to 65536 characters')
  let root
  try {root=JSON.parse(text)} catch {fail('$','invalid JSON')}
  // Reject ambiguous keys and numeric coercion before consuming the parsed tree.
  const scopes=[]
  for(const [token] of text.matchAll(/"(?:[^"\\]|\\.)*"\s*:?|[{}]|-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?/g)){
    if(token==='{')scopes.push(new Set())
    else if(token==='}')scopes.pop()
    else if(token.endsWith(':')){
      const key=JSON.parse(token.slice(0,-1)),keys=scopes.at(-1)
      if(keys.has(key))fail('$','duplicate field '+key)
      keys.add(key)
    }else if(token[0]!=='"'&&!/^\d+$/.test(token))fail('$','unsigned integer literals only')
  }
  function shape(obj,path,fields,optional=false){
    if(!obj||typeof obj!=='object'||Array.isArray(obj))fail(path,'expected object')
    for(const k of Object.keys(obj))if(!fields.includes(k))fail(path+'.'+k,'unknown field or resource')
    if(!optional)for(const k of fields)if(!Object.hasOwn(obj,k))fail(path+'.'+k,'required')
  }
  function size(x,path,min,max){
    if(!Number.isSafeInteger(x)||x<min||x>max)fail(path,'expected integer '+min+'..'+max)
    return x
  }
  shape(root,'$',['schema','board','performance'])
  if(root.schema!==1)fail('schema','unsupported version')
  trace('Schema 1')
  const {board:b,performance:p}=root
  shape(b,'board',['model',...resources])
  if(typeof b.model!=='string'||!Object.hasOwn(boards,b.model))fail('board.model','unknown target')
  const board={model:b.model}
  for(const k of resources)board[k]=size(b[k],'board.'+k,+(k==='sram'),boards[b.model][k])
  trace(board.model+' · SRAM '+board.sram+' B · PSRAM '+board.psram+' B')
  shape(p,'performance',['rate','frames','entries'])
  size(p.rate,'performance.rate',1,4294967295)
  size(p.frames,'performance.frames',32,32)
  trace(p.rate+' Hz · 32 frames')
  const ids=new Set()
  if(!Array.isArray(p.entries)||!p.entries.length||p.entries.length>64)fail('performance.entries','expected 1..64 entries')
  const entries=p.entries.map((entry,i)=>{
    const path='performance.entries['+i+']'
    shape(entry,path,['id','kind','needs'])
    const {id,kind,needs:n}=entry
    if(typeof id!=='string'||!/^[A-Za-z][A-Za-z0-9_]{0,31}$/.test(id)||ids.has(id))fail(path+'.id','invalid or duplicate identifier')
    ids.add(id)
    if(!['PB','RR','Callable'].includes(kind))fail(path+'.kind','unknown entry')
    shape(n,path+'.needs',resources,true)
    const needs={}
    for(const k of resources)if(Object.hasOwn(n,k)){
      if(!board[k])fail(path+'.needs.'+k,'resource absent')
      needs[k]=size(n[k],path+'.needs.'+k,1,board[k])
    }
    trace(kind+' '+id+' · '+JSON.stringify(needs))
    return {id,kind,needs}
  })
  return JSON.stringify({schema:1,board,performance:{rate:p.rate,frames:32,entries}},null,2)+'\n'
}
