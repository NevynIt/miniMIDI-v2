// R10's directed cables, due/order queue and acknowledgement trail. The server
// alone assigns generations and ancestry. A controller can never mint a return.
import {appendTrace, clock, devices, inputs, ports, starter, valid} from './web/ports.js'
import {applyLevel, cables, delays, isControl, isNote, padKeys} from './web/protocol.mjs'

const exact = (obj, ...fields)=>obj && typeof obj==='object' &&
  Object.keys(obj).length===fields.length && fields.every(f=>Object.hasOwn(obj,f))
const same = (a,b)=>Array.isArray(a) && a.length===b.length && b.every((v,i)=>a[i]===v)
const cmp = (a,b)=>a.at-b.at || a.order-b.order

export class Room {
  peers=new Set()
  cables=new Set(starter)
  trace=[]
  pending=[]
  generation=0
  revision=0
  epoch=0
  delay=0
  paused=false
  sequence=0
  row=0
  ticket=0
  stamp=0
  level=60
  version=0
  editor=0

  constructor(now=clock, automatic=true) {
    this.now=now
    this.automatic=automatic
  }
  broadcast(msg) {
    for (const p of this.peers) p.write(msg)
  }
  log(fields) {
    const entry={time:this.now(),row:fields.row ?? ++this.row,...fields}
    appendTrace(this.trace,entry)
    this.broadcast({type:'trace',entry})
  }
  state() {
    this.broadcast({type:'state',peers:[...this.peers].map(({role,gen})=>({role,gen})),
      cables:[...this.cables],revision:this.revision,epoch:this.epoch,paused:this.paused,
      delay:this.delay,level:this.level,version:this.version,editor:this.editor})
  }
  join(role, write, close) {
    if (typeof role!=='string' || !Object.hasOwn(devices,role)) return
    const limit=role==='controller' ? 4 : 1
    if ([...this.peers].filter(p=>p.role===role).length>=limit) return
    const p={role,gen:++this.generation,write,close,seen:this.now(),id:0,
             inflight:new Map(),tail:0}
    this.peers.add(p)
    p.write({type:'joined',gen:p.gen,trace:this.trace.slice()})
    this.state()
    this.log({kind:'joined',role,gen:p.gen})
    return p
  }
  retire(p,kind='detached') {
    if (!this.peers.delete(p)) return
    this.pending=this.pending.filter(e=>e.dest!==p && !e.via.includes(p.gen))
    for (const dest of [...this.peers,p]) {
      for (const [seq,m] of dest.inflight) {
        if (dest!==p && !m.via.includes(p.gen)) continue
        // A gain already handed to the live synth belongs to that synth.
        // Honour its one receipt even when the editor has since gone away.
        if (dest!==p && m.to==='gain' && m.sent!==undefined) continue
        dest.inflight.delete(seq)
        this.log({...m,kind:'retired'})
      }
    }
    this.state()
    this.log({kind,gen:p.gen,role:p.role})
    p.close()
    this.schedule()
  }
  pulse() {
    for (const p of this.peers) {
      if (this.now()-p.seen>8000) this.retire(p,'expired')
      else p.write({type:'ping'})
    }
  }
  stop() {
    clearTimeout(this.timer)
    this.pending=[]
    for (const p of this.peers) p.close()
    this.peers.clear()
  }
  handle(p,m) {
    if (!this.peers.has(p)) return
    const error=reason=>p.write({type:'error',reason})
    if (m?.type==='bye' && exact(m,'type')) return this.retire(p)
    if (m?.type==='alive' && exact(m,'type')) {p.seen=this.now(); return}
    if (m?.type==='panic' && exact(m,'type','paused') && typeof m.paused==='boolean') {
      if (m.paused===this.paused) return
      this.epoch++
      this.paused=m.paused
      this.pending=[]
      clearTimeout(this.timer)
      for (const peer of this.peers) { peer.inflight.clear(); peer.tail=0 }
      this.state()
      this.log({kind:this.paused?'panic':'resume',gen:p.gen})
      return
    }
    if (m?.type==='edit' && exact(m,'type','cable','enabled','revision') &&
        cables.includes(m.cable) && typeof m.enabled==='boolean') {
      if (m.revision!==this.revision) return error('Wiring changed. Try again.')
      if (this.cables.has(m.cable)===m.enabled) return
      if (m.enabled) this.cables.add(m.cable)
      else this.cables.delete(m.cable)
      this.revision++
      this.state()
      this.log({kind:m.enabled?'patch':'cut',cable:m.cable,gen:p.gen})
      return
    }
    if (m?.type==='delay' && exact(m,'type','ms') && delays.includes(m.ms)) {
      this.delay=m.ms
      this.state()
      this.log({kind:'delay',ms:m.ms,gen:p.gen})
      return
    }
    if (m?.type==='send' && exact(m,'type','epoch','id','events') && p.role!=='synth') {
      if (this.paused || m.epoch!==this.epoch) return
      if (!Number.isSafeInteger(m.id) || m.id<=p.id) return error('Old batch')
      const now=this.now()
      const batch=m.events
      if (!Array.isArray(batch) || !batch.length || batch.length>256 ||
          batch.some(e=>!exact(e,'bytes','due') || !Number.isFinite(e.due) ||
            Math.abs(e.due-now)>30000 || !(isNote(e.bytes) ||
            (p.role==='controller' && isControl(e.bytes))))) return error('Invalid MIDI or time')
      if (batch.length+this.pending.filter(e=>!e.dest && e.via[0]===p.gen).length>512)
        return error('Queue full')
      p.id=m.id
      for (const e of batch) {
        this.ingress(isControl(e.bytes)?'panel':devices[p.role].send,e.bytes,e.due,[p.gen],this.generation)
      }
      this.schedule()
      return
    }
    if (m?.type==='ack' && exact(m,'type','seq','epoch','received','reply') && Number.isFinite(m.received)) {
      if (this.paused || m.epoch!==this.epoch) return
      const frame=p.inflight.get(m.seq)
      if (!frame || frame.sent===undefined) return
      p.inflight.delete(m.seq)
      this.log({...frame,kind:'received',received:m.received})
      const {to,due,bytes,via,born}=frame
      const reply=m.reply
      if (to==='gain') {
        const value=applyLevel(this.level,bytes)
        if (!same(reply,[0xbf,7,value])) return this.retire(p,'gain mismatch')
        this.level=value
        this.version++
        this.editor=via[0]
        this.state()
        this.log({kind:'applied',bytes:reply,version:this.version,gen:p.gen,editor:this.editor})
        return
      }
      if (!reply) return
      const through=to==='capture' && same(reply,bytes)
      const light=to==='voices' && valid('lights',reply) && reply[1]===padKeys.indexOf(bytes[1])
      if (!through && !light) return error('Invalid reply')
      this.ingress(through?'play':'lights',reply,due,[...via,p.gen],born)
      this.schedule()
      return
    }
    error('Unsupported message')
  }
  ingress(from,bytes,due,via,born) {
    this.pending.push({at:due,order:++this.ticket,from,bytes,due,via,born})
  }
  route({from,bytes,due,via,born}) {
    this.stamp=Math.max(this.stamp,due)
    const frame={seq:++this.sequence,stamp:this.stamp,due,from,bytes,via,born}
    const targets=from==='panel'?['gain']:inputs.filter(to=>this.cables.has(from+'>'+to))
    if (!targets.length) this.log({...frame,kind:'unpatched'})
    for (const to of targets) {
      const role=to==='gain'?'synth':ports[to].role
      const dests=[...this.peers].filter(p=>p.role===role && p.gen<=born)
      if (!dests.length) this.log({...frame,kind:'pending',to})
      for (const dest of dests) {
        const row={...frame,row:++this.row,to,gen:dest.gen}
        // Lights terminate at Pads. A traversed musical binding cannot be
        // entered twice, even if a cable is edited during a round trip.
        if (to!=='pads' && via.includes(dest.gen)) this.log({...row,kind:'loop blocked'})
        else if (dest.inflight.size>=128) this.log({...row,kind:'sink full'})
        else {
          dest.inflight.set(frame.seq,row)
          dest.tail=Math.max(dest.tail,this.now()+this.delay)
          this.pending.push({at:dest.tail,order:++this.ticket,dest,via,row})
        }
      }
    }
  }
  schedule() {
    clearTimeout(this.timer)
    this.pending.sort(cmp)
    while (this.pending.length && this.pending[0].at<=this.now()) {
      const task=this.pending.shift()
      if (task.dest) {
        task.row.sent=this.now()
        task.dest.write({type:'midi',epoch:this.epoch,...task.row})
      } else {
        this.route(task)
        this.pending.sort(cmp)
      }
    }
    if (this.automatic && this.pending.length)
      this.timer=setTimeout(()=>this.schedule(),Math.max(1,Math.ceil(this.pending[0].at-this.now())))
  }
}
