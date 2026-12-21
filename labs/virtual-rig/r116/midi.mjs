// Port 0 is the virtual keybed, 1 the APC panel. The device port selectors
// map those logical ports to *explicit* outputs, never by enumeration order.
export const lamps = [...Array.from({length:40}, (_,i)=>i),64,65,66,67,68,69,70,71,82,83,84,85,86,91,93]
const byte = n => Number.isInteger(n) && n >= 0 && n < 128

export function feedback(bytes) {
  if (bytes?.length !== 3) return false
  const [s,n,v] = bytes
  return Number.isInteger(s) && s >= 144 && s <= 159 && lamps.includes(n) && byte(v)
}

export function musical(port,bytes) {
  if ((port !== 0 && port !== 1) || bytes?.length !== 3) return false
  const [s,n,v] = bytes
  if (!byte(n) || !byte(v)) return false
  if (s === 176) return port ? n >= 48 && n <= 55 : n === 64
  return (s === 144 || s === 128) && (!port || lamps.includes(n) || n === 81 || n === 98)
}

// No scheduled attacks, no channel-wide reset, no implicit Play or Stop.
// One set per connection. Drop orphan ups (including a previous view's).
export class Contacts {
  constructor(write) {
    this.write = write
    this.held = new Map()
  }
  input(port,packet) {
    if (!musical(port,packet)) return false
    const [s,n,v] = packet
    if (s === 176 && port) return this.write(port,[s,n,v]) !== false
    const id = s === 176 ? 256 : port * 128 + n
    const down = s === 176 ? v >= 64 : s === 144 && v > 0
    if (this.held.has(id) === down) return false
    if (this.write(port,[s,n,v]) === false) return false
    if (down) this.held.set(id,[port,[s === 176 ? 176 : 128,n,0]])
    else this.held.delete(id)
    return true
  }
  release() {
    // Lift sustain last. Still release the other cable if a port disappeared.
    let missed = 0
    const edges = Array.from(this.held).sort(([a],[b]) => a-b)
    this.held.clear()
    for (const [,edge] of edges) {
      try { if (this.write(...edge) === false) missed++ }
      catch { missed++ }
    }
    return missed
  }
}

export function requestPorts(api = navigator) {
  if (!api.requestMIDIAccess) throw Error('Web MIDI needs a compatible browser on a secure page.')
  return api.requestMIDIAccess({sysex:false})
}

// The UI calls this after a separate port selection. R105 alone does not
// echo its host lamps to PC. No LED is inferred from a transmitted event.
// Only the opt-in R105-M1-L build consumes Panel CC119 before musical
// dispatch. Require its tag and a complete unique set before repainting.
export class LampReader {
  constructor(write,paint,clear,seed=1) {
    this.write=write
    this.paint=paint
    this.clear=clear
    this.tag=seed
    this.due=0
    this.pending=false
  }
  poll(now) {
    if (now<this.due) return
    if (this.pending) this.clear()
    this.due=now+350
    this.tag=this.tag%127+1
    this.frame=undefined
    this.pending=true
    this.write([176,119,this.tag])
  }
  receive(bytes,now) {
    if (!this.pending || now>=this.due || bytes?.length!==3) return
    const [s,n,v]=bytes
    if (s===176 && n===119) {
      this.frame=v===this.tag?new Map():undefined
      return
    }
    if (!this.frame || !feedback(bytes)) return
    if (this.frame.has(n)) { this.frame=undefined; return }
    this.frame.set(n,Array.from(bytes))
    if (this.frame.size===lamps.length) {
      for (const packet of this.frame.values()) this.paint(packet)
      this.pending=false
      this.due=now+75
    }
  }
}

export async function connectMidi({keys,panel,returns,onLamp,onLoss,pull=false,onClear}) {
  if (!keys || !panel || keys.id === panel.id || keys.type !== 'output' ||
      panel.type !== 'output' || (returns && returns.type !== 'input'))
    throw Error('Choose separate Alpha Keys and Panel outputs.')
  const ports = [keys,panel,...returns ? [returns] : []]
  if (pull && (!returns || !onClear)) throw Error('A lamp input is required.')
  const read=pull && new LampReader(bytes=>panel.send(bytes),onLamp,onClear,
                                    Math.floor(Math.random()*127))
  let closed = false
  const contacts = new Contacts((p,bytes) => {
    if (closed || ports[p].state !== 'connected') return false
    ports[p].send(bytes)
  })
  const lamp = event => {
    if (closed) return
    if (read) read.receive(event.data,performance.now())
    else if (feedback(event.data)) onLamp(Array.from(event.data))
  }
  const changed = () => {
    if (!closed && ports.some(p=>p.state !== 'connected')) onLoss(close())
  }
  function close() {
    if (closed) return 0
    const missed = contacts.release()
    closed = true
    returns?.removeEventListener('midimessage',lamp)
    for (const port of ports) {
      port.removeEventListener('statechange',changed)
      port.close().catch(()=>{})
    }
    return missed
  }
  try {
    for (const port of ports) await port.open()
    if (ports.some(p=>p.state !== 'connected')) throw Error('Alpha port missing.')
    returns?.addEventListener('midimessage',lamp)
    for (const port of ports) port.addEventListener('statechange',changed)
    return {contacts,close,poll(now){
      if (!closed && read) {
        try { read.poll(now) } catch { onLoss(close()) }
      }
    }}
  } catch (error) {
    close()
    throw error
  }
}
