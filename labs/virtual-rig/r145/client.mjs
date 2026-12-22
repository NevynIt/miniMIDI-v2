import {Contacts} from '../r116/midi.mjs'
import {score,phraseKeys,note,pedal,encoder} from './player.mjs'

// A deliberately smaller subset than the general R116 APC browser.
export function allowed(port,[s,n,v,...rest]) {
  if(rest.length || !Number.isInteger(v) || v<0 || v>127) return false
  if(s===176) return (port===0 && n===64 && (v===127||v===0)) ||
    (port===1 && n===55 && (v===1||v===127))
  if(s!==144 && s!==128) return false
  return (port===0 && phraseKeys.includes(n)) ||
    (port===1 && [98,32,37,16,17,24,25].includes(n))
}

export class Client {
  constructor(report) {
    this.report=report
    this.log=[]
    this.link=null
    this.pending=[]
    this.generation=0
  }
  join(link) {
    if(this.link) throw Error('Leave the previous destination first.')
    this.link=link
    this.contacts=new Contacts((port,bytes)=>{
      if(!allowed(port,bytes) || this.link!==link) return false
      // Shift is used only as a tap. Do not send a shifted panel chord.
      if(port===1 && bytes[1]!==98 && this.contacts.held.has(128+98)) return false
      const ok=link.write(port,bytes)
      if(ok!==false) {
        this.log.push([link.name,port,...bytes])
        if(this.log.length>256) this.log.shift()
      }
      return ok
    })
  }
  send(port,bytes) {
    if(!this.link) return false
    try {return this.contacts.input(port,bytes)}
    catch {this.leave();this.report('MIDI write failed. Check releases at the player.');return false}
  }
  release() {
    this.pending=[]
    const missed=this.contacts?.release()||0
    if(missed) this.report('Some releases could not be sent. Check the player before rejoining.')
    return missed
  }
  leave() {
    this.generation++
    const link=this.link
    const missed=this.release()
    this.link=null
    this.contacts=null
    link?.close?.()
    return missed
  }
  phrase(now) {
    if(!this.link || this.pending.length || this.contacts.held.size) return false
    this.pending=score().map(([at,port,bytes])=>[now+at,port,bytes])
    this.advance(now)
    return true
  }
  advance(now) {
    // Never queue a future MIDI attack in the OS. Abort a suspended page
    // instead of compressing a sequence of late notes into one burst.
    if(this.pending.length && now-this.pending[0][0]>120) {
      this.leave()
      this.report('Phrase interrupted. Check the MIDI page before retrying.')
      return
    }
    while(this.pending.length && this.pending[0][0]<=now) {
      const [,port,bytes]=this.pending.shift()
      if(!this.send(port,bytes)) {
        this.leave()
        this.report('Phrase stopped. Check the player and MIDI page.')
        return
      }
    }
  }
  chord() {
    if(!this.link || this.pending.length || this.contacts.held.size) return
    const keys=phraseKeys.slice(0,3)
    const packets=[pedal(true),...keys.map(n=>note(n,88)),...keys.map(n=>note(n,0))]
    for(const bytes of packets) if(!this.send(0,bytes)) { this.release();return false }
    return true
  }
  // Optimistic comparison only for a model where state is observable. No
  // revision token exists on native R110. Never retry a relative turn.
  draft(state,delta) {
    if(!this.link?.device) return
    return {link:this.link,base:state.master,delta}
  }
  apply(edit) {
    const device=this.link?.device
    if(!device || edit?.link!==this.link || device.state().master!==edit.base) return false
    return this.send(1,encoder(edit.delta))
  }
}

export function outputs(access) {
  return Array.from(access.outputs.values()).filter(port=>port.type==='output' &&
    port.state==='connected' && /\bR110\b/i.test(port.name||''))
}

// Plain Web MIDI only. Require two specifically selected outputs even if
// enumeration happens to put them in the expected order.
export async function nativeLink(access,keys,panel,onLoss) {
  const available=outputs(access)
  if(!keys || !panel || keys===panel || keys.id===panel.id ||
     !available.includes(keys) || !available.includes(panel))
    throw Error('Choose distinct R110 Keys and Panel outputs.')
  const ports=[keys,panel]
  if(/^(.+) MIDI 2$/i.test(keys.name) && keys.name.replace(/2$/,'1')===panel.name)
    throw Error('The numbered MIDI outputs appear reversed. Check the cable mapping.')
  let closed=false
  const changed=()=>{if(!closed && ports.some(p=>p.state!=='connected')) onLoss()}
  function close() {
    if(closed) return
    closed=true
    for(const port of ports) {
      port.removeEventListener('statechange',changed)
      port.close().catch(()=>{})
    }
  }
  try {
    for(const port of ports) await port.open()
    if(ports.some(p=>p.state!=='connected')) throw Error('R110 disconnected during join.')
    for(const port of ports) port.addEventListener('statechange',changed)
    return {name:'MIDI',close,sent:[0,0],write(port,bytes) {
      if(closed || !allowed(port,bytes) || ports[port].state!=='connected') throw Error('Missing output')
      ports[port].send(bytes)
      this.sent[port]++
      this.last=bytes.map(b=>b.toString(16).padStart(2,'0')).join(' ')
      return true
    }}
  } catch(e) {close();throw e}
}
