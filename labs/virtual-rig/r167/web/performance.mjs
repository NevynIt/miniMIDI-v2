// One serialized owner per WASM instance. No browser audio or file access here.
export const frames=960
export const seats=['A','B']
export const roles=[[101,102,103],[104,105,106]]
export const programs=['Tines','Script','Brass','Cascade','Velvet','Kit','Hybrid']
export const instantiate=module=>{
  const x=new WebAssembly.Instance(module,{}).exports
  x._initialize()
  return x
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
    case 'slot':return op.length===3&&between(a,1,16)&&between(b,-2,6)
    case 'command':return op.length===3&&between(a,1,6)&&between(b,0,[0,0,0,1,3,1,31][a])
    case 'project':return op.length===2&&between(a,0,1)
  }
  return false
}
export class Performance {
  constructor(module,projects){
    this.x=instantiate(module)
    this.projects=projects
    this.tickets=new Map()
    this.open(projects[0])
  }
  open(data){
    const x=this.x
    if(!data.length||data.length>600000)throw Error('Choose a project of 1–600,000 bytes.')
    new Uint8Array(x.memory.buffer,x.staging(),data.length).set(data)
    if(!x.openProject(data.length))throw Error(this.reason()||'Unknown project')
    this.tickets.clear()
    // Digital processing only. Output is a separate, local browser decision.
    x.command(0,1)
  }
  save(){
    const n=this.x.exportProject()
    if(!n)throw Error('Cannot save this project within 600,000 bytes.')
    return new Uint8Array(this.x.memory.buffer,this.x.staging(),n).slice()
  }
  reason(){
    const s=new Uint8Array(this.x.memory.buffer,this.x.message(),160)
    return new TextDecoder().decode(s.subarray(0,s.indexOf(0)))
  }
  apply([kind,a,b,n,v]){
    const x=this.x
    switch(kind){
      case 'attach':
        for(const role of roles[a]){
          const t=x.connectPort(role)
          if(!t)throw Error('Port unavailable '+role)
          this.tickets.set(role,t)
        }
        break
      case 'detach':
        for(const role of roles[a]){
          if(!x.disconnectPort(role,this.tickets.get(role)))throw Error('Port lost '+role)
          this.tickets.delete(role)
        }
        break
      case 'midi':return x.midi(a,this.tickets.get(a),b,n,v)?'':this.reason()||'Gesture unavailable'
      case 'command':return x.command(a,b)?'':a===5?'Load a printed take first':'Command unavailable'
      case 'slot':return x.selectSound(a,b)?'':this.reason()||'Free a slot and retry'
      default:throw Error('Unknown action')
    }
    return ''
  }
  block(){
    return new Int16Array(this.x.memory.buffer,this.x.renderBlock(frames),frames*2)
  }
  lights(seat){
    const p=this.x.paint(seat)
    if(p)return new Uint8Array(this.x.memory.buffer,p,293)
  }
}
// Lightweight drift detection on the actual live block. The reference replay
// additionally compares all four complete output files with SHA-256.
export function fingerprint(pcm){
  let h=0
  for(const sample of pcm)h=(Math.imul(h,31)+sample)|0
  return h
}
