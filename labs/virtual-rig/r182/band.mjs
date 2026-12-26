import {readFileSync} from 'node:fs'
import {assets,Performance,validAction,seats,frames,fingerprint} from './web/performance.mjs'
import {roomId} from './web/protocol.mjs'

const asset=name=>readFileSync(new URL('./web/'+name,import.meta.url))
const module=new WebAssembly.Module(asset('player.wasm'))
const projects=assets.map(asset)
export const files=['crossing.html','panel.js','crossing.mjs','crossing.css','performance.mjs','replay.mjs',
                    'player.wasm','names.mjs',...assets]
const period=frames/48
export function findBand(rooms,id){
  if(typeof id!=='string'||!roomId.test(id))return
  const key='band/'+id
  if(!rooms.has(key)){
    if(rooms.size>=32||Array.from(rooms.keys()).filter(k=>k.startsWith("band/")).length>=6)return
    rooms.set(key,new Band())
  }
  return rooms.get(key)
}

// Journal only the shared controls. A new player can run them silently to the
// current block without a memory dump, private file transfer or old audio.
class Band {
  peers=new Set()
  epoch=0
  cue=0
  lastCue=-Infinity
  constructor(){
    this.reset(0)
  }
  reset(project){
    this.project=project
    this.engine=new Performance(module,projects)
    if(project)this.engine.open(projects[project])
    if(project>=2)this.engine.x.cmd(31)
    this.block=0
    this.log=[]
    this.epoch++
    for(const p of this.peers)this.record(['attach',p.seat])
    for(const p of this.peers)this.sync(p)
  }
  broadcast(message){
    for(const p of this.peers)p.write(message)
  }
  sync(p){
    p.write({type:'sync',seat:p.seat,epoch:this.epoch,project:this.project,block:this.block,log:this.log})
  }
  record(op){
    const reason=this.engine.apply(op)
    // A refusal can still consume a paired release. Replay attempts in order.
    this.log.push([this.block,...op])
    return reason
  }
  apply(op,by){
    const reason=this.record(op)
    this.broadcast({type:'apply',op,by,reason,epoch:this.epoch,block:this.block,index:this.log.length})
    if(this.log.length===16000){
      this.epoch++
      this.apply(['command',1,0],by)
      this.broadcast({type:'notice',reason:'Session full. Save locally, then have A reload a project.'})
    }
  }
  join(role,write,close){
    const seat=seats.indexOf(role)
    if(seat<0||[...this.peers].some(p=>p.seat===seat))return
    if(!this.peers.size&&(this.block>=90000||this.log.length>=15998))this.reset(this.project)
    if(this.block>=90000||this.log.length>=15998)return
    this.emptySince=null
    const p={seat,write,close,seen:performance.now()}
    if(!this.guard(()=>{this.apply(['attach',seat],seat);return true}))return
    this.peers.add(p)
    this.sync(p)
    if(!this.timer){
      this.next=performance.now()+period
      this.timer=setInterval(()=>this.guard(()=>this.tick()),period/2)
    }
    return p
  }
  // A trapped instance must never interrupt another room or the Labs host.
  guard(run){
    try{return run()}
    catch(error){
      this.stop()
      console.error('Crossing instance stopped',error.message)
      const peers=[...this.peers]
      this.peers.clear()
      for(const p of peers)p.close()
      this.reset(0)
    }
  }
  tick(){
    const now=performance.now()
    // Bound catch-up after host suspension. Never skip a musical block.
    if(now-this.next>period*4)this.next=now
    while(this.next<=now){
      const samples=this.engine.block()
      this.broadcast({type:'tick',block:++this.block,hash:fingerprint(samples)})
      this.next+=period
    }
  }
  handle(p,m){
    if(!this.peers.has(p))return
    p.seen=performance.now()
    const size=Object.keys(m).length
    if(m.type==='alive'&&size===1)return
    if(m.type==='replay'&&size===1){
      if(p.seat!==0||p.seen-this.lastCue<3000)return
      this.lastCue=p.seen
      return this.broadcast({type:'replay',cue:++this.cue})
    }
    if(m.type==='result'&&size===3&&this.cue&&m.cue===this.cue&&p.result!==this.cue&&typeof m.ok==='boolean'){
      p.result=m.cue
      return this.broadcast({type:'result',seat:p.seat,cue:m.cue,ok:m.ok})
    }
    if(m.type!=='action'||size!==3||!validAction(m.op,p.seat))return p.write({type:'notice',reason:'Outside this seat’s musical ports'})
    if(m.epoch!==this.epoch)return p.write({type:'notice',reason:'Stale gesture discarded'})
    const [kind,id]=m.op
    if(kind==='project'){
      if(p.seat!==0)return p.write({type:'notice',reason:'Only A can replace the shared project'})
      if(p.seen-(this.lastLoad??-Infinity)<500)return p.write({type:'notice',reason:'Please retry in a moment'})
      this.lastLoad=p.seen
      return this.guard(()=>this.reset(id))
    }
    if(this.log.length>=16000)return p.write({type:'notice',reason:'Session full. A can reload a project.'})
    if(kind==='command'&&id===1)this.epoch++
    this.guard(()=>this.apply(m.op,p.seat))
  }
  pulse(){
    for(const p of this.peers)if(performance.now()-p.seen>12000)this.retire(p)
  }
  retire(p){
    if(!this.peers.delete(p))return
    this.guard(()=>this.apply(['detach',p.seat],p.seat))
    p.close()
    if(!this.peers.size){
      this.stop()
    }
  }
  stop(){
    clearInterval(this.timer)
    this.timer=null
  }
}
