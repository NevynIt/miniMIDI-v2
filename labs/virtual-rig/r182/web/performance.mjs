// One serialized owner per WASM instance. No browser audio or file access here.
export const frames=960
export const seats=['A','B']
export const roles=[[101,102,103],[104,105,106]]
import names from './names.mjs'
export const programs=['Tines','Script','Brass','Cascade','Velvet','Kit','Hybrid','Custom','Bass','Reed','Pad','Lead','Bell','Pluck','Organ','Glass',...names]
export const titles=['Crossing','Overdub','Glass-Harbour','Moon-Kite','Red-Line','Drum-Room']
export const assets=['Crossing.mmp','After.mmp',...titles.slice(2).map(t=>t+'.mmp'),'Pocket.pcm','TimGM6mb.sf2']
// Synchronous ABI of the pinned R178 Emscripten module. No WASI or devices.
export function instantiate(module){
  const w=new WebAssembly.Instance(module,{a:{
    a:n=>{if(n>134217728)return 0;w.d.grow(Math.ceil((n-w.d.buffer.byteLength)/65536));return 1},
    b:(dst,src,n)=>new Uint8Array(w.d.buffer).copyWithin(dst,src,src+n),
    c:()=>{throw Error('Player capacity exceeded')}
  }}).exports
  w.e()
  return {memory:w.d,start:w.g,input:w.i,output:w.j,sizeOut:w.k,audio:w.l,trace:w.m,rows:w.n,
    view:w.o,buffer:w.p,install:w.q,load:w.r,save:w.s,data:w.t,cmd:w.u,message:w.v,render:w.x,drain:w.y}
}
const between=(n,min,max)=>Number.isInteger(n)&&n>=min&&n<=max
export function validAction(op,seat){
  if(!Array.isArray(op))return false
  const [kind,a,b,n,v]=op
  switch(kind){
    case 'midi':
      return op.length===5&&roles[seat].includes(a)&&between(n,0,127)&&between(v,0,127)&&
        (a===101?between(b,128,159)||between(b,176,191)||[248,250,251,252].includes(b):
          [128,144,176].includes(b))
    case 'page':return op.length===3&&a===seat&&b===7
    case 'slot':return op.length===3&&between(a,1,16)&&between(b,-2,151)&&b!==7
    case 'command':return op.length===3&&between(a,1,9)&&between(b,a===7?1:0,[0,0,0,1,3,1,31,10,0,0][a])
    case 'edit':
      if(op.length!==4)return false
      if(a===34)return between(n,1,8)&&between(b,0,8**n-1)&&Array.from({length:n},(_,i)=>(b>>(3*i)&7)).every(v=>v<5)
      return (a===35&&between(b,0,4)&&between(n,1,32))||
        (a===32&&between(b,0,63)&&between(n,0,100))||
        (a===28&&between(b,0,7)&&between(n,0,127))||
        (a===29&&seat===0&&between(b,0,1)&&n===0)||
        (a===30&&between(b,0,7)&&n===0)
    case 'project':return op.length===2&&between(a,0,5)
  }
  return false
}
export class Performance {
  constructor(module,projects){
    this.x=instantiate(module)
    this.tickets=new Map()
    const x=this.x
    for(let i=0;i<2;i++){
      this.push(projects[6+i])
      if(!x.install(i))throw Error('Missing bank')
    }
    this.pcm=new Int16Array(frames*2)
    this.open(projects[0])
  }
  push(data){
    const x=this.x,p=x.buffer(data.length)
    new Uint8Array(x.memory.buffer,p,data.length).set(data)
  }
  open(data){
    const x=this.x
    this.push(data)
    if(!data.length||!x.load())throw Error(this.reason()||'Unknown project')
    this.tickets.clear()
    this.trims=Array(64).fill(100)
    x.cmd(0,1)
    this.ptr=x.buffer(2048)
  }
  save(){
    const x=this.x,n=x.save()
    if(!n)throw Error(this.reason()||'Cannot save yet')
    return new Uint8Array(x.memory.buffer,x.data(),n).slice()
  }
  reason(){
    const s=new Uint8Array(this.x.memory.buffer,this.x.message(),160)
    return new TextDecoder().decode(s.subarray(0,s.indexOf(0)))
  }
  apply([kind,a,b,n,v]){
    const x=this.x
    if(kind==='attach'||kind==='detach'){
      for(const role of roles[a]){
        if(kind==='attach')this.tickets.set(role,true)
        else{
          if(!x.cmd(20,role,0))throw Error('Port lost')
          this.tickets.delete(role)
        }
      }
      return ''
    }
    const ok=kind==='page'?x.cmd(19,a,b):kind==='slot'?x.cmd(10,a,b,0):x.cmd(a,b,n,v)
    if(ok&&kind==='edit'&&a===32)this.trims[b]=n
    return ok?'':this.reason()||'Action refused'
  }
  block(){
    const x=this.x
    for(const offset of [0,960]){
      const p=x.render()
      this.pcm.set(new Int16Array(x.memory.buffer,p,960),offset)
      while(x.drain(this.ptr,128)){}
    }
    return this.pcm
  }
  view(seat){
    const x=this.x,p=this.ptr
    x.view(p,p+1500,seat)
    return new Int32Array(x.memory.buffer,p,352)
  }
  lights(){return new Uint8Array(this.x.memory.buffer,this.ptr+1500,293)}
}
// Lightweight drift detection on the actual live block. The reference replay
// additionally compares all four complete output files with SHA-256.
export function fingerprint(pcm){
  let h=0
  for(const sample of pcm)h=(Math.imul(h,31)+sample)|0
  return h
}
